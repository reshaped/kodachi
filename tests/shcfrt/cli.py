"""Run SHCFRT on requests from SHCPRM and through the compiler driver."""

from __future__ import annotations

from pathlib import Path
from struct import pack, unpack_from
import subprocess
import tempfile

from data import messages
from pipeline import (RELEASES, CMN_FRT, ENV, ERROR, FATAL, OK, WARN, Stage, cmn_field, make_request,
                      with_fixed_date)


def check(build: Path, release: str) -> None:
    version = RELEASES[release].number
    frt = Stage(build, "shcfrt", release)

    def run(source: bytes | None, *args: str, headers: dict[str, bytes] | None = None,
            extra_tail: bytes = b"", status: int = OK,
            counts: tuple[int, int, int] | None = None) -> dict[str, bytes]:
        """Run SHCPRM then SHCFRT in a fresh temporary directory and return outputs by suffix."""
        with tempfile.TemporaryDirectory(prefix="frt-") as directory:
            work = Path(directory)
            (work / "a.c").write_bytes(source or b"")
            for name, content in (headers or {}).items():
                target = work / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(content)

            request, path = make_request(build, work, release, ["a.c", *args])
            data = with_fixed_date(path.read_bytes())
            phase = cmn_field(release, data, "phase_mode")
            # COUNTS gives warn_count and the two fields after it, err_count and source_lines.
            totals = cmn_field(release, data, "warn_count")
            path.write_bytes(data + extra_tail)
            if source is None:
                (work / "a.c").unlink()

            frt.run(work, request, status=status)
            if status in (OK, WARN, ERROR):
                updated = path.read_bytes()
                assert updated[:2] == data[:2]
                assert unpack_from("<I", updated, phase) == (CMN_FRT,)
                if counts is not None:
                    assert unpack_from("<III", updated, totals) == counts
            assert not list((work / "tmp").glob("*.tmp"))
            outputs = [f for f in work.rglob("*") if f.is_file() and f.suffix not in ("", ".c", ".h", ".stk", ".cmn")]
            return {f.suffix: f.read_bytes() for f in outputs}

    # Integrated preprocessing, trigraphs, and exact .ila AST / .sym emission.
    # Every .ila record ends with its six-byte (file_no, line_no, list_no) location.
    out = run(b"??=define CAT(a,b) a ## b\n#include \"ret.h\"\nint CAT(f,n)(void) { return VAL; }\n",
              headers={"ret.h": b"#define VAL 42\n"})
    loc = pack("<HHH", 1, 3, 4)
    expected_ila = (b"\x00" + loc + pack("<BH", 0x04, 50) + loc + pack("<BH", 0x08, 51) + loc
                    + b"\x18\x10" + loc + pack("<BBi", 0x71, 0x10, 42) + loc
                    + b"\x09" + loc + b"\x01" + loc)
    assert out[".ila"] == expected_ila
    assert b"\x32\x00\x01\x02fn" in out[".sym"]

    # Static array partial initialization emits trailing zero-pad (0xe0, 4 bytes),
    # followed by the deferred string literal block copied from the string temp file.
    out = run(b'int g_arr[3] = { 10, 20 };\nchar *g_str = "hi";\n')
    assert pack("<BiBiBi", 0x10, 10, 0x10, 20, 0xe0, 4) + b"\xf0" in out[".int"]
    assert b"\xe8\x98" + pack("<H", 3) + b"hi\x00\xf0" in out[".int"]

    # Switch BST serializes signed 32-bit case values in strictly ascending order.
    out = run(b"int sw(int x) { switch (x) { case 30: return 1; case -5: return 2; default: return 0; } }\n")
    swi = out[".swi"]
    table_no, has_def, _def_lbl, case_cnt, v0, _l0, v1, _l1 = unpack_from("<HBHHiHiH", swi, 0)
    assert table_no >= 1 and has_def == 1 and case_cnt == 2
    assert (v0, v1) == (-5, 30)

    # Float underflow: 1e-46f flushes to 0.0f with warning 1015; 1e-40f stays a
    # nonzero denormal on SH1 but flushes to 0.0f with warning 1015 on SH-4.
    out = run(b"float f = 1e-46f;\n", status=WARN)
    assert unpack_from("<H", out[".msg"], 0) == (1015,)
    assert pack("<BI", 0x28, 0) in out[".int"]
    out = run(b"float f = 1e-40f;\n")
    assert pack("<BI", 0x28, 0) not in out[".int"]
    if release != "10":
        out = run(b"float f = 1e-40f;\n", "-cpu=sh4", status=WARN)
        assert unpack_from("<H", out[".msg"], 0) == (1015,)
        assert pack("<BI", 0x28, 0) in out[".int"]

    # 18th significant digit: through R01 gives error 2406 and +infinity; from
    # R03 on warns 1024 and rounds half-up to 10^18 (high word first in .int).
    st, msg_code, hi, lo = (
        (WARN, 1024, 0x43abc16d, 0x674ec800)
        if version >= 5103
        else (ERROR, 2406, 0x7ff00000, 0x00000000)
    )
    out = run(b"double d = 999999999999999995.0;\n", status=st)
    assert unpack_from("<H", out[".msg"], 0) == (msg_code,)
    assert pack("<BII", 0x30, hi, lo) in out[".int"]

    # Leading 0 before 8 or 9 splits an integer token into 0 and 89, but keeps a
    # floating literal whole as 89.5.
    out = run(b"int bad[2] = { 089 };\n", status=ERROR)
    assert ".msg" in out
    out = run(b"double ok = 089.5;\n")
    assert pack("<BII", 0x30, 0x40566000, 0x00000000) in out[".int"]

    # An empty translation unit reports 2117 unless #pragma asm blocks are present.
    out = run(b"", status=ERROR, counts=(0, 1, 0))
    assert unpack_from("<H", out[".msg"], 0) == (2117,)
    out = run(b"#pragma asm\nNOP\n#pragma endasm\n", "-code=asmcode")
    assert out[".asl"] == pack("<HHHI", 1, 1, 1, 4) + b"NOP\n"

    # Debug output writes .db1 scope framing and, from R31 on, the .dwi DISC stream
    # (setting flag 0x80 when a symbol references an incomplete struct tag).
    out = run(b"struct S *p; int x = 7;\n", "-debug")
    assert out[".db1"].startswith(b"\x32") and b"\x34" in out[".db1"]
    if version >= 5031:
        assert out[".dwi"].startswith(b"\x00DISC9909 9112233\x02\x80")

    # In SHCFRT, #error accepts only a single quoted string literal (2600);
    # bare words report directive syntax error 2001. A missing source file
    # reports 3019 with file_tag 0 before a.c is interned into file_tags.
    out = run(b'#error "stop"\nint n;\n', status=ERROR)
    assert out[".msg"] == pack("<HIHHB", 2600, 1, 0, 1, 5) + b"stop\x00"
    out = run(b"#error stop\nint n;\n", status=ERROR)
    assert out[".msg"] == pack("<HIHHB", 2001, 1, 0, 1, 0)
    out = run(None, status=FATAL)
    assert out[".msg"] == pack("<HIHHB", 3019, 0, 0, 0, 4) + b"a.c\x00"

    # Trailing extra bytes on .cmn hit term_frontend's closed-temp bug and report 3303.
    out = run(b"int x;\n", extra_tail=b"\x1a\x00\n\xff", status=FATAL)
    assert unpack_from("<H", out[".msg"], 0) == (3303,)

    with tempfile.TemporaryDirectory(prefix="frt-") as directory:
        work = Path(directory)
        (work / "bad.cmn").write_bytes(b"\x02\x00\xff\xff")
        for bad_args in ([], ["missing.cmn"], ["bad.cmn"]):
            frt.run(work, *bad_args, status=FATAL)


def check_driver(build: Path, release: str) -> None:
    """Drive SHC -> SHCPRM -> SHCFRT -> SHCTIL on a C source error."""
    empty = messages(build, "shctil")["g_str_status_not_created"].encode()
    with tempfile.TemporaryDirectory(prefix="frt-") as directory:
        work = Path(directory)
        lib = work / "lib"
        lib.mkdir()
        (work / "tmp").mkdir()
        for stage in ("shcprm", "shcfrt", "shctil"):
            (lib / f"{stage}.exe").symlink_to(build / stage)
        (lib / "shcerr.msg").write_bytes(b"2600\r\n (E) #error @\r\n0\r\n")
        (lib / "shcerr.off").write_bytes(pack("<III", 1, 2600, 6))
        (work / "a.c").write_bytes(b'#line 42 "other.c"\n#error "stop here"\nint a;\n')
        result = subprocess.run([build / "shc", "a.c"], cwd=work, env=ENV, capture_output=True, timeout=10)
        assert result.returncode == 1 and Stage(build, "shcfrt", release).phase in result.stderr, result
        assert result.stdout == b"other.c(42) : 2600 (E) #error stop here\n" + empty, result
        assert not list((work / "tmp").iterdir())
