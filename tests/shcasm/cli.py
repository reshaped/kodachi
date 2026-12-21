"""End-to-end native tests for SHCASM fed by SHCPRM and SHCPEP across releases."""

from __future__ import annotations

from pathlib import Path
from struct import pack, unpack_from
import tempfile

from pipeline import RELEASES, CMN_ASM, FATAL, TAIL, Constant, Stage, cmn_field, make_request, temp_paths


def parse_sysrof_records(blob: bytes) -> list[tuple[int, bytes]]:
    """Verify SYSROF record framing and one's-complement byte checksums."""
    pos = 0
    records: list[tuple[int, bytes]] = []
    while pos < len(blob):
        tag = blob[pos]
        length = blob[pos + 1]
        assert length >= 3 and pos + length <= len(blob), (pos, tag, length, len(blob))
        frame = blob[pos : pos + length]
        assert (sum(frame) & 0xFF) == 0xFF, (tag, frame.hex())
        payload = frame[2:-1]
        records.append((tag, payload))
        pos += length
    assert pos == len(blob)
    return records


def run_pipeline_case(build: Path, release: str, work: Path, extra_opts: list[str], value: int) -> None:
    """Run SHCPEP and SHCASM on `int f(void) { return VALUE; }`, given SHCGEN's streams for it."""
    (work / "a.c").write_text(f"int f(void) {{ return {value}; }}\n", encoding="ascii")
    request, path = make_request(build, work, release, ["-cpu=sh2", *extra_opts, "a.c"])
    f = Constant(release, value)
    data = f.after_shcgen(path.read_bytes())
    path.write_bytes(data + TAIL)

    files = temp_paths(work, data, "asa", "sua", "asb", "sub", "sud", "asl", "lit", "ofb", "obl")
    files["asa"].write_bytes(f.asa)
    files["sua"].write_bytes(f.sua)
    files["sud"].write_bytes(b"")
    files["asl"].write_bytes(b"")
    Stage(build, "shcpep", release).run(work, request)
    asm = Stage(build, "shcasm", release)

    # The assembler reports 3300 for a missing .sub file.
    saved_sub = files["sub"].read_bytes()
    files["sub"].unlink()
    asm.run(work, request, status=FATAL)
    (msg_file,) = (work / "tmp").glob("*.msg")
    msg_bytes = msg_file.read_bytes()
    assert msg_bytes == pack("<H9x", 3300), (release, msg_bytes.hex())
    msg_file.unlink()

    files["sub"].write_bytes(saved_sub)
    asm.run(work, request)
    updated = path.read_bytes()
    assert updated[:2] == data[:2] and updated.endswith(TAIL)
    phase = unpack_from("<I", updated, cmn_field(release, data, "phase_mode"))
    assert phase == (CMN_ASM,), (release, phase)


def check_iop(release: str, blob: bytes) -> None:
    """Check every byte of the .iop file of an optimized `int f(void)` but the time it was compiled."""
    endian = "<" if release == "03" else ">"  # R03 writes a short's low byte first, and a long's high byte.
    section = pack(f"{endian}h", 0)
    address = pack(">i", 0)
    name = b"\2_f"
    assert blob[1:13].isdigit(), blob.hex()
    assert blob[:1] + blob[13:] == b"".join([
        b"\0\1\x20",  # the header, whose last byte is SH-2
        b"\2" + section + b"\x80",  # the code section
        b"\4" + section + address + name + b"\0\x80" + pack(f"{endian}h", 0x400),  # f, whose type is a function
        pack(">iiII", 0, 0, 1, 0),  # which saves no register and uses R0
        b"\0\0\x08" + pack(">ii", 0, 0) + b"\0",  # with no push or pop, PR unsaved, and no literal, site or precision
        b"\6" + name + pack(">i", 0),  # and calls nothing
        b"\x0c" + section + address + b"\x0a",  # its label
        b"\x0c" + section + address + b"\7",  # its RTS
        b"\x7f",
    ]), (release, blob.hex())


def check(build: Path, release: str) -> None:
    version = RELEASES[release].number
    # 1. Machine-code SYSROF .obj + listing .lst for small immediate (42).
    with tempfile.TemporaryDirectory(prefix=f"asm-obj-{release}-") as td:
        work = Path(td)
        extra = ["-listfile=a.lst", "-show=object,nosource"]
        if version >= 5103:
            extra.append("-goptimize")
        run_pipeline_case(build, release, work, extra, 42)

        obj_bytes = (work / "a.obj").read_bytes()
        records = parse_sysrof_records(obj_bytes)
        tags = [t & 0x7F for t, _ in records]
        assert tags[0] == 0x00 and 0x04 in tags and 0x06 in tags and 0x08 in tags, tags
        assert 0x14 in tags and 0x1A in tags and 0x1C in tags and tags[-1] == 0x7F, tags

        data_payloads = b"".join(p[6:] for t, p in records if (t & 0x7F) == 0x1C)
        # RTS (00 0B) with MOV #42,R0 (E0 2A) in its delay slot.
        assert data_payloads == bytes.fromhex("000be02a"), (release, data_payloads.hex())

        (lst_file,) = [*work.glob("*.lst"), *(work / "tmp").glob("*.lst")]
        lst_text = lst_file.read_text(encoding="ascii")
        assert "000B" in lst_text and "E02A" in lst_text and "_f" in lst_text, lst_text

        if version >= 5103:
            (iop_file,) = [
                *work.glob("*.iop"),
                *(work / "tmp").glob("*.iop"),
                *(work / "shciop").glob("*.iop"),
            ]
            iop_bytes = iop_file.read_bytes()
            check_iop(release, iop_bytes)

    # 2. Assembly source .src + literal pool relaxation for 32-bit constant (0x12345678).
    with tempfile.TemporaryDirectory(prefix=f"asm-src-{release}-") as td:
        work = Path(td)
        run_pipeline_case(build, release, work, ["-code=asmcode"], 0x12345678)
        src_text = (work / "a.src").read_text(encoding="ascii")
        assert ".SECTION" in src_text and "_f:" in src_text and "RTS" in src_text, src_text
        assert "12345678" in src_text.upper() and ".END" in src_text, src_text

    # 3. SYSROF .obj literal pool emission for 32-bit constant (0x12345678).
    with tempfile.TemporaryDirectory(prefix=f"asm-lit-{release}-") as td:
        work = Path(td)
        run_pipeline_case(build, release, work, [], 0x12345678)
        records = parse_sysrof_records((work / "a.obj").read_bytes())
        data_payloads = b"".join(p[6:] for t, p in records if (t & 0x7F) == 0x1C)
        assert bytes.fromhex("12345678") in data_payloads, (release, data_payloads.hex())
