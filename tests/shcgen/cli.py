"""Drive the native generator with SHCMDL output and check its handoff to SHCPEP and SHCASM."""

from __future__ import annotations

import hashlib
from pathlib import Path
from struct import pack, unpack_from
import subprocess
import tempfile

from data import messages
from pipeline import CMN_GEN, ENV, FATAL, TAIL, Constant, Stage, cmn_field, make_request


CONSTANT = "int f(void) { return 42; }\n"
STRESS = (
    "struct Bits { unsigned a:3; int b:5; unsigned c:9; unsigned d:15; };\n"
    "struct Big { int arr[8]; short tag; char pad[2]; };\n"
    "struct Bits g_bits = { 5, -7, 300, 12345 };\n"
    "struct Big g_big1 = { {1,2,3,4,5,6,7,8}, 99, {1,2} };\n"
    "struct Big g_big2;\n"
    "static const float g_scale = 1.5f;\n"
    "int g_bss[4];\n"
    "int gen_stress(struct Bits *p, const int *src, int n, int mode) {\n"
    "    int i, acc = g_big1.tag;\n"
    "    g_big2 = g_big1;\n"
    "    for (i = 0; i < n; i++) {\n"
    "        int v = src[i];\n"
    "        switch (mode & 3) {\n"
    "        case 0: acc += v * 17 + (int)g_bits.c; break;\n"
    "        case 1: acc ^= (v / (mode | 1)) + g_big2.arr[i & 7]; break;\n"
    "        case 2: p->a = (unsigned)(v & 7); acc += (int)((float)v * g_scale); break;\n"
    "        default: g_bss[i & 3] = v; acc -= v >> 2; break;\n"
    "        }\n"
    "    }\n"
    "    return acc + (int)p->a + g_bss[0];\n"
    "}\n"
)

# R26 sizes and SHA-256 digests from the stock generator.
CASES = [
    (
        "op1",
        STRESS,
        ["-cpu=sh2", "-op=1", "-speed"],
        {
            ".sua": (1899, "aa702e64a5a58cb31014cccd7d8b20366b5e5587437040c12a5425c5b9366903"),
            ".asa": (278, "d303c4ef50e90a6ccebb736675d399f20809c00791a4affbba5fe82f77030d67"),
            ".sud": (182, "9da95b323c12d711e7a204a244663935d213c15157e5647604dc50a121dc2f77"),
        },
    ),
    (
        "op0",
        STRESS,
        ["-cpu=sh2", "-op=0"],
        {
            ".sua": (2199, "63efd9c07022362a159f13bb752efcf081c2d6a949364b385950237d828b6f54"),
            ".ofa": (890, "ee5ac00dc5d7317461a809710fb576dcc114c2a2fad79bd4c81045566c3e8b52"),
            ".asa": (278, "02c656ac1702853273a7443242b836120afe0288df5e4df8cbcd0bca74a4586b"),
            ".sud": (182, "9da95b323c12d711e7a204a244663935d213c15157e5647604dc50a121dc2f77"),
        },
    ),
    # Reusing the constant in R3 also updates the floating-point reuse mask.
    # R26 discards the bit for register 3 - 16 when narrowing to 16 bits.
    (
        "constant_reuse",
        "unsigned run(unsigned a, unsigned b)\n"
        "{\n"
        "    return (a & 0x80000000U) | (b ^ 0x80000000U);\n"
        "}\n",
        ["-cpu=sh2", "-op=0", "-speed"],
        {
            ".sua": (239, "52a9bf31553414dc3173946e12f093117d78b460f027e4744b5d5b7389f2091f"),
            ".ofa": (93, "51c9778263f819e34f5fdc87951e7a77811697200d654bbf88a785007e8080fe"),
            ".asa": (118, "a45eb59a46fe6ec89da270bbfcd2a0bfd25b3a3622f0f8205226ccb38ff3a8c1"),
            ".sud": (0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
        },
    ),
    # R26 marks both casts for unsigned byte and word memory comparisons.
    # Mixed widths, signed bytes and a register operand skip that rewrite.
    (
        "sh2_cast_compare",
        (Path(__file__).parent / "sh2_cast_compare.c.in").read_text(encoding="ascii"),
        ["-cpu=sh2", "-op=0", "-speed"],
        {
            ".sua": (1231, "7a8c7d9c88d22732053a23a651bc80c2ddbff052435c7e080449a935262dbef0"),
            ".ofa": (386, "30be56248beffeb401a4d5fa13fa343b44ca26d3a70b939cc90b5922549bdabb"),
            ".asa": (453, "c721000c45084ec4cbcfab776f182ab0154d2535d0c4002f923085f00e4409ae"),
            ".sud": (0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
        },
    ),
    # Exercise bit 31 in the field mask and a paired register above 31
    # when shuffling the double arguments before the call.
    (
        "sh4_field_transfer",
        (Path(__file__).parent / "sh4_field_transfer.c.in").read_text(encoding="ascii"),
        ["-cpu=sh4", "-op=0", "-speed"],
        {
            ".sua": (1410, "3c64c0f85b7134cf047582a0828fd0592637e2e06ae9612702898368ef0e9da7"),
            ".ofa": (569, "998b80250a8cf54118937204a77248ff27beeb4380b58241c328388b4f4578b6"),
            ".asa": (215, "a608ec1ecbee2689e5e548190c8cc0ad21c5a5c596267c98de399dac1d682ba5"),
            ".sud": (0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
        },
    ),
    # The indexed load lets R26 map R5 to R0 for two disjoint live ranges.
    # Losing the first-use flag drops both ten-byte records from .asa.
    (
        "sh4_r0_index",
        (Path(__file__).parent / "sh4_r0_index.c.in").read_text(encoding="ascii"),
        ["-cpu=sh4", "-op=1", "-speed", "-fpu=single", "-endian=little"],
        {
            ".sua": (404, "e50063f1ba56b9f018d59adf3da801d356d80dee14e18a2515e555b21d232cc8"),
            ".asa": (157, "67a0ddb9a69d91a92090a396b38a86ea928a2bb8bf2611b55a5395edde92d6ca"),
            ".sud": (0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
        },
    ),
]


def generate(build: Path, release: str, source: str, flags: list[str],
             ilb_error: str | None = None) -> dict[str, bytes]:
    with tempfile.TemporaryDirectory(prefix="gen-") as directory:
        work = Path(directory)
        scratch = work / "tmp"
        (work / "a.c").write_text(source, encoding="ascii")
        request, path = make_request(build, work, release, [*flags, "a.c"])
        Stage(build, "shcfrt", release).run(work, request)
        Stage(build, "shcmdl", release).run(work, request)
        before = path.read_bytes()
        phase = cmn_field(release, before, "phase_mode")
        path.write_bytes(before + TAIL)
        gen = Stage(build, "shcgen", release)
        if ilb_error:
            ilb, = scratch.glob("*.ilb")
            if ilb_error == "missing":
                ilb.unlink()
            else:
                # Leave the FILE opcode and one byte of its source position.
                # A short record must fail before the request is rewritten.
                assert ilb_error == "short"
                prefix = ilb.read_bytes()[:2]
                assert len(prefix) == 2 and prefix[0] == 0
                ilb.write_bytes(prefix)
            gen.run(work, request, status=FATAL)
            assert path.read_bytes() == before + TAIL
            return {}
        gen.run(work, request)
        after = path.read_bytes()
        assert after.endswith(TAIL)
        streams = {p.suffix[1:]: p.read_bytes() for p in scratch.iterdir() if p.is_file()}
        assert unpack_from("<I", after, phase) == (CMN_GEN,)
        if source == CONSTANT:
            assert unpack_from("<I", after, cmn_field(release, before, "label_count")) == (Constant(release, 42).end,)
            assert unpack_from("<I", after, cmn_field(release, before, "aux_count")) == (1,)

        # SHCGEN places literal pools itself only when the optimizer is skipped.
        if "-op=0" in flags:
            assert streams["ofa"] and streams["lit"].endswith(b"\x01")
        else:
            assert "ofa" not in streams and "lit" not in streams
        return streams


def check_driver(build: Path, release: str) -> None:
    """Check the SH-2 text bytes with and without the peephole optimizer."""
    created = messages(build, "shctil")["g_str_status_created"].encode()
    generator = Stage(build, "shcgen", release)
    peephole = Stage(build, "shcpep", release)
    with tempfile.TemporaryDirectory(prefix="gen-") as directory:
        work = Path(directory)
        (work / "tmp").mkdir()
        (work / "lib").symlink_to(build, target_is_directory=True)
        (work / "a.c").write_text(CONSTANT, encoding="ascii")
        for level, code in [(0, "e02a 000b 0009 000b 0009"), (1, "000b e02a")]:
            result = subprocess.run([build / "shc", "-cpu=sh2", f"-op={level}", "a.c"],
                                    env=ENV, cwd=work, capture_output=True, timeout=15)
            assert result.returncode == 0 and created in result.stdout, result
            assert generator.phase in result.stderr, result
            assert (peephole.phase in result.stderr) == bool(level), result
            # The object header has the build time. Match the complete text
            # record at section offset zero, including its checksum.
            data = bytes.fromhex(code)
            record = pack(">BBBIB", 0x9c, len(data) + 9, 0x80, 0, len(data)) + data
            obj = work / "a.obj"
            assert record + bytes([~sum(record) & 255]) in obj.read_bytes()
            obj.unlink()


def check(build: Path, release: str) -> None:
    actual = generate(build, release, CONSTANT, ["-cpu=sh2"])
    f = Constant(release, 42)
    for name, data in {"asa": f.asa, "sua": f.sua, "sud": b""}.items():
        assert actual[name] == data, (release, name)
    for error in ("missing", "short"):
        generate(build, release, CONSTANT, ["-cpu=sh2"], ilb_error=error)
    if release == "26":
        for case, source, flags, digests in CASES:
            actual = generate(build, "26", source, flags)
            for name, pair in digests.items():
                data = actual[name[1:]]
                assert (len(data), hashlib.sha256(data).hexdigest()) == pair, (case, name)
