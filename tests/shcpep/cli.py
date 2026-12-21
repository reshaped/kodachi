"""Run SHCPEP on a request from SHCPRM."""

from __future__ import annotations

from pathlib import Path
from struct import pack, unpack_from

from pipeline import CMN_PEP, FATAL, TAIL, Constant, Stage, cmn_field, make_request, temp_paths


def optimized(f: Constant) -> dict[str, bytes]:
    """Return the four outputs of the original SHCPEP for f. The RETURN and its label disappear. The MOVI
    fills the delay slot, since f's value fits in a MOVI's signed byte."""
    assert -128 <= f.value < 128, f.value
    return {
        "asb": pack("<BHHI", 0xa1, f.entry, 1, 0) + f.symbols,
        "sub": f.program + f.line + f.line + f.body + f.movi + b"\x42" + f.immediate + f.line + f.leave,
        "ofb": pack("<BHBB3BiI2B6x", 0x1b, f.entry, 0x20, 0, 0x2a, 0, 0x42, f.value, 0, 0x21, 4),
        "lit": b"\x01\x01",
    }


def check(build: Path, release: str, work: Path) -> None:
    (work / "a.c").write_text("int f(void) { return 42; }\n", encoding="ascii")
    request, path = make_request(build, work, release, ["-cpu=sh2", "a.c"])
    f = Constant(release, 42)
    data = f.after_shcgen(path.read_bytes())
    path.write_bytes(data + TAIL)
    files = temp_paths(work, data, "asa", "sua", "asb", "sub", "lit", "ofb")
    outputs = optimized(f)
    assert files.keys() == {"asa", "sua", *outputs}, files
    pep = Stage(build, "shcpep", release)

    # A missing instruction stream reports 3300 before any output is opened.
    files["asa"].write_bytes(f.asa)
    pep.run(work, request, status=FATAL)
    message, = (work / "tmp").glob("*.msg")
    assert message.read_bytes() == pack("<H9x", 3300)
    assert path.read_bytes() == data + TAIL
    assert not any(files[ext].exists() for ext in outputs)

    files["sua"].write_bytes(f.sua)
    pep.run(work, request)
    updated = path.read_bytes()
    assert updated[:2] == data[:2] and updated.endswith(TAIL)
    assert unpack_from("<I", updated, cmn_field(release, data, "phase_mode")) == (CMN_PEP,)
    assert unpack_from("<I", updated, cmn_field(release, data, "label_count")) == (f.end,)
    for ext, expected in outputs.items():
        got = files[ext].read_bytes()
        assert got == expected, (release, ext, got.hex(), expected.hex())
