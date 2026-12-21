"""Run SHCPREP on requests from SHCPRM and through the compiler driver."""

from __future__ import annotations

from pathlib import Path
from struct import pack, unpack_from
import subprocess
import tempfile

from data import messages
from pipeline import (RELEASES, CMN_PREP, CPP_DRIVER, ENV, ERROR, FATAL, OK, TAIL, Stage, cmn_field,
                      make_request, with_fixed_date)

# Before R31 the C driver omits the C++ block SHCPREP needs. Use the C++ driver for every direct test.
# R26's SHCPREP checks only a C request's banner. The R26 requests here carry the C driver's banner.
CPP_ENV = {**ENV, "SHCPP_LIB": "lib", "SHCPP_TMP": "tmp"}
START = b'#line 1 "a.c"\n'


def check(build: Path, release: str) -> None:
    version = RELEASES[release].number
    prep = Stage(build, "shcprep", release, CPP_ENV)

    def run(source: bytes | None, *args: str, headers: dict[str, bytes] | None = None,
            blocked: str | None = None, status: int = OK,
            counts: tuple[int, int, int] | None = None) -> dict[str, bytes]:
        """Return the output files by extension. Each run gets its own temporary directory."""
        with tempfile.TemporaryDirectory(prefix="prep-") as directory:
            work = Path(directory)
            (work / "a.c").write_bytes(source or b"")
            for name, data in (headers or {}).items():
                path = work / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)

            request, path = make_request(build, work, release, ["a.c", *args], driver=CPP_DRIVER, env=CPP_ENV)
            data = with_fixed_date(path.read_bytes())
            path.write_bytes(data + TAIL)
            if source is None:
                (work / "a.c").unlink()
            if blocked:
                (work / blocked).mkdir()
            prep.run(work, request, status=status)
            # The writer keeps the request's tail, even across its Ctrl-Z, NUL and bare LF.
            updated = path.read_bytes()
            assert updated[:2] == data[:2] and updated.endswith(TAIL)
            # SHCPREP sets its phase and leaves warning, error and source line counts for the trailer.
            assert unpack_from("<I", updated, cmn_field(release, data, "phase_mode")) == (CMN_PREP,)
            if counts is not None:
                assert unpack_from("<III", updated, cmn_field(release, data, "warn_count")) == counts
            assert not list((work / "tmp").glob("*.tmp"))
            outputs = [f for f in work.rglob("*") if f.is_file() and f.suffix not in ("", ".c", ".h", ".stk", ".cmn")]
            return {f.suffix: f.read_bytes() for f in outputs}

    # The original executables write two little-endian shorts after each of these tags.
    def record(tag: bytes, number: int, attr: int = 0) -> bytes:
        return pack("<cHH", tag, number, attr)

    first = record(b"r", 1, 1)
    second = record(b"r", 2, 1)
    name = record(b"i", 1)
    assign = record(b"o", 351)
    semicolon = record(b"o", 338)

    def declaration(identifier: int) -> bytes:
        return record(b"k", 299) + record(b"i", identifier) + semicolon

    out = run(b"#define CAT(x,y) x##y\nint CAT(a,b);\n")
    assert out == {".id": b"\x01\x00\x02ab", ".tkn": first + second + declaration(1)}

    # The token holds both the target bits and the spelling, including the suffix.
    literal = pack("<cBIH", b"c", 0x10, 0x3fa00000, 5) + b"1.25f\x00\x00"
    out = run(b"float f=1.25f;\n")
    assert out[".tkn"] == first + record(b"k", 303) + name + assign + literal + semicolon

    # R31 changed the lower limit test. The minus sign gets its own operator
    # token. The magnitude changes from zero to infinity, along with the diagnostic.
    out = run(b"float f=-1e-46f;\n", counts=(0, 0, 1))
    message, magnitude = (1015, 0) if version <= 5028 else (1012, 0x7f800000)
    prefix = first + record(b"k", 303) + name + assign + record(b"o", 367)
    diagnostic = pack("<cHHHH", b"e", message, 1, 1, 0)
    literal = pack("<cBIH", b"c", 0x10, magnitude, 6) + b"1e-46f\x00\x00"
    assert out[".tkn"] == prefix + diagnostic + literal + semicolon

    # The 18th digit carries through all 17 nines. Through R01, excess digits
    # give infinity. From R03 on the value rounds up to 10^18, high word first.
    digits = b"999999999999999995.0"
    out = run(b"double x=" + digits + b";\n", counts=(0, 0, 1))
    message, high, low = (1024, 0x43abc16d, 0x674ec800) if version >= 5103 else (2406, 0x7ff00000, 0)
    diagnostic = pack("<cHHHH", b"e", message, 1, 1, 0)
    literal = pack("<cBIIH", b"c", 8, high, low, len(digits)) + digits + b"\x00\x00"
    assert out[".tkn"] == first + record(b"k", 304) + name + assign + diagnostic + literal + semicolon

    # Forced double precision keeps the float tag. Through R01 only the high word survives.
    out = run(b"float f=1.25f;\n", "-cpu=sh4", "-fpu=double")
    value = pack("<I", 0x3ff40000)
    if version >= 5103:
        value += pack("<I", 0)
    literal = b"c\x10" + value + pack("<H", 5) + b"1.25f\x00\x00"
    assert out[".tkn"] == first + record(b"k", 303) + name + assign + literal + semicolon

    out = run(b"bool t = true;\n")
    if version >= 5103:
        assert out[".id"] == b"\x01\x00\x01t"
        assert out[".tkn"] == first + record(b"k", 333) + name + assign + record(b"k", 334) + semicolon
    else:
        assert out[".id"] == b"\x03\x00\x04bool\x01t\x04true"

    # A token run leaves #error for the front end. A text run reports the same error itself.
    bad = b"#error hi\nint n;\n"
    out = run(bad, counts=(0, 0, 2))
    diagnostic = pack("<cHHHH", b"e", 2600, 1, 1, 2) + b"hi"
    assert out[".tkn"] == first + diagnostic + second + declaration(1)
    out = run(bad, "-preprocessor", status=ERROR, counts=(0, 1, 2))
    assert out == {".pp": START + b"\nint n;\n", ".msg": pack("<HIHHB", 2600, 1, 0, 1, 3) + b"hi\0"}
    out = run(b"", status=ERROR, counts=(0, 0, 0))
    assert out == {".id": b"", ".tkn": pack("<cHHHH", b"e", 2117, 0, 1, 0)}

    # If the source disappears between stages, cleanup must still copy the request's tail.
    out = run(None, "-preprocessor", status=FATAL, counts=(0, 0, 0))
    assert out[".msg"] == pack("<HIHHB", 3019, 0, 0, 0, 4) + b"a.c\0"

    # The text output opens before the listing and debug streams.
    out = run(b"int x;\n", "-preprocessor", "-list", "-debug", blocked="a.pp", status=FATAL)
    assert out[".msg"] == pack("<HIHHB", 3300, 0, 0, 0, 0)

    # -extra=cnt=4 names the token file after the source. On a failed open
    # the native stage can still route 3300 to the trailer through .msg.
    out = run(b"int x;\n", "-extra=cnt=4", "-debug", blocked="a.tkn", status=FATAL)
    assert out[".msg"] == pack("<HIHHB", 3300, 0, 0, 0, 0)

    # The unchosen operand of && still divides by zero.
    out = run(b"#if 0 && (4/0)\n1\n#endif\nint ok;\n")
    assert out[".tkn"].startswith(first + pack("<cHHHH", b"e", 2501, 1, 1, 0))

    out = run(b"#define A B\n#define B A\nA B\n#define CAT(a,b) a ## b\nint CAT(name,3)=0;\n"
              b"#define SHOW(x) #x\nchar *s=SHOW(CAT(one,2));\n", "-preprocessor")
    assert out == {".pp": START + b'\n\nA  B \n\nint name3 =0;\n\nchar *s="CAT(one,2)" ;\n'}
    # Both names hash to 295. Unlinking ac at the head must leave cb reachable.
    out = run(b"#define ac 3\n#define cb 5\nint a=ac;\n#undef ac\nint b=cb;\n", "-preprocessor")
    assert out[".pp"] == START + b"\n\nint a=3 ;\n\nint b=5 ;\n"
    # A function name supplied by G takes its argument list from the enclosing replacement.
    out = run(b"#define F(z) z+1\n#define G F\n#define H(x) G(x)\nint t=H(H(3));\n", "-preprocessor")
    assert out[".pp"] == START + b"\n\n\nint t=3+1+1 ;\n"
    # Looking for the opening parenthesis at EOF loses the last bare macro name.
    out = run(b"#define PLUS(x) x+1\nint a=PLUS(2);\nPLUS", "-preprocessor")
    assert out[".pp"] == START + b"\nint a=2+1 ;\n"

    out = run(b"??=define N 8??/\r\n9\r\nint n=N;\r\n", "-preprocessor")
    assert out[".pp"] == START + (b"\n" if version <= 5028 else b"\n\n") + b"int n=89 ;\n"
    out = run(b'char *s="\x81\\";\r\nint i;\r\n', "-preprocessor")
    assert out[".pp"] == START + b'char *s="\x81\\";\nint i;\n'

    out = run(b"int x=N;\n", "-preinclude=opts.h", "-preprocessor", headers={"opts.h": b"#define N 3\n"})
    assert out[".pp"] == b'\n#line 1 "opts.h"\n\n' + START + b"int x=3 ;\n"
    out = run(b"#include <defs.h>\n#if HELLO\nint flag;\n#endif\n", "-preprocessor", "-include=headers",
              headers={"headers/defs.h": b"#define HELLO 1\r\n"})
    assert out[".pp"] == START + b'\n#line 1 "headers\\defs.h"\n\n#line 2 "a.c"\n\nint flag;\n\n'

    # A header's name may differ in case from its file. A name that opens no file is reported, and so
    # is an empty one, which leaves only the include folder's path.
    out = run(b'#include <DEFS.H>\nint v=COUNT;\n', "-preprocessor", "-include=headers",
              headers={"headers/defs.h": b"#define COUNT 8\n"})
    assert out[".pp"] == START + b'\n#line 1 "headers\\DEFS.H"\n\n#line 2 "a.c"\nint v=8 ;\n'
    for empty in (b'""', b"<>"):
        out = run(b"#include " + empty + b"\nint n;\n", "-preprocessor", "-include=headers",
                  headers={"headers/defs.h": b""}, status=ERROR)
        assert out[".msg"] == pack("<HIHHB", 2005, 1, 0, 1, 1) + b"\0"
        assert out[".pp"] == START + b"\nint n;\n"

    # On return from an include the marker must restore the whole name
    # given by #line. R01 raised its limit from 128 to 251 bytes.
    filename = b"x" * (128 if version < 5101 else 251)
    directive = b'#line 32765 "' + filename + b'"\n'
    out = run(directive + b'#include "t.h"\nint n;\n', "-preprocessor", headers={"t.h": b"int t;\n"})
    restored = b'#line 32766 "' + filename + b'"\n'
    assert out[".pp"] == START + directive + b'\n#line 1 "t.h"\nint t;\n' + restored + b"int n;\n"

    # A space in a quoted name gets error 2404. R26 reports the closing quote instead.
    out = run(b'#include "a b.h"\nint v=COUNT;\n', "-preprocessor", headers={"a b.h": b"#define COUNT 8\n"},
              status=ERROR)
    byte = b"22" if version <= 5028 else b"20"
    assert out[".msg"] == pack("<HIHHB", 2404, 1, 0, 1, 3) + byte + b"\0"
    assert out[".pp"] == START + b'\n#line 1 "a b.h"\n\n#line 2 "a.c"\nint v=8 ;\n'

    # At depth seven SHCPREP has to reopen h1.h. For a final block in text mode, the old
    # runtime counts the unread bare LF as two bytes and resumes one byte early.
    chain = {f"h{i}.h": f'#include "h{i+1}.h"\nint x{i};\n'.encode() for i in range(1, 6)}
    chain["h6.h"] = b"int x6;\n"
    out = run(b'#include "h1.h"\nint end;\n', "-preprocessor", headers=chain)
    gap = b"" if version >= 5103 else b"\n"
    assert out[".pp"].endswith(b'#line 2 "h1.h"\n' + gap + b'int x1;\n#line 2 "a.c"\nint end;\n')

    out = run(b"#pragma asm\nNOP\n#pragma endasm\nint n;\n", "-code=asm")
    assert out[".asl"] == pack("<HHHI", 1, 1, 1, 4) + b"NOP\n"
    out = run(b"#pragma global_register(x=R8)\nint x;\n")
    # Starting in R31 even an unqualified name has a part count.
    parts = b"" if version <= 5028 else pack("<H", 1)
    pragma = pack("<cBH", b"p", 13, 1) + parts + pack("<HB", 1, 8)
    assert out[".tkn"] == first + pragma + second + declaration(1)

    # All four lists use the same IDs. Each directive emits only the names it adds.
    def name_list(kind: int, *ids: int) -> bytes:
        return pack("<cBH", b"p", kind, len(ids)) + b"".join(parts + pack("<H", i) for i in ids)

    out = run(b"#pragma inline(f,g)\n#pragma inline(f)\n#pragma abs16(x,y)\n"
              b"#pragma gbr_base(x,y)\n#pragma regsave(f)\nint x;\n")
    assert out[".id"] == b"\x04\x00\x01f\x01g\x01x\x01y"
    lists = (first + name_list(4, 1, 2) + second + name_list(4, 1)
             + record(b"r", 3, 1) + name_list(11, 3, 4)
             + record(b"r", 4, 1) + name_list(6, 3, 4)
             + record(b"r", 5, 1) + name_list(10, 1))
    assert out[".tkn"] == lists + record(b"r", 6, 1) + declaration(3)

    # From R31 on, each component of a qualified name has its own ID. Both names start with N.
    out = run(b"#pragma inline(N::f)\n#pragma abs16(N::x)\nint x;\n")
    if version <= 5028:
        assert out[".id"] == b"\x02\x00\x01N\x01x"
        inline = pack("<cHHHH", b"e", 2807, 1, 1, 0)
        abs16 = pack("<cHHHH", b"e", 2819, 2, 1, 0)
        x = 2
    else:
        assert out[".id"] == b"\x03\x00\x01N\x01f\x01x"
        inline = pack("<cB4H", b"p", 4, 1, 2, 1, 2)
        abs16 = pack("<cB4H", b"p", 11, 1, 2, 1, 3)
        x = 3
    assert out[".tkn"] == first + inline + second + abs16 + record(b"r", 3, 1) + declaration(x)

    out = run(b"#define A 3\nint a = A;\nint b;\n", "-debug")
    assert out[".dtb"] == pack(">BIB", 0, 20, 0) + b"9909 9112233\0\0"
    if version >= 5031:
        assert out[".dwi"] == b"\0DISP9909 9112233\x02\0!\0"

    # The browser numbers files from zero. PLACE belongs to the header at line 1
    # and expands in the parent at line 2. Each record length excludes itself.
    out = run(b'#include "main.h"\nint t = PLACE;\n', "-browser", headers={"main.h": b"#define PLACE 3\r\n"})
    header = pack(">BIB", 0xc0, 106, 0) + b"9909 9112233\0\0"
    builtin = ">HH4sHHHBH"
    cpu = pack(builtin, 15, 4, b"_SH1", 0, 0, 0, 0xc0, 0)
    endian = pack(builtin, 15, 4, b"_BIG", 0, 0, 0, 0xc0, 0)
    include = pack(">5H", 8, 0, 0, 1, 1)
    definition = pack(">HH5sHHHB4H", 22, 5, b"PLACE", 1, 1, 9, 0, 0, 1, 15, 1)
    use = pack(">HH5sHHHB", 14, 5, b"PLACE", 0, 2, 9, 0x40)
    assert out[".dtb"] == header + cpu + endian + include + definition + use + b"\0\0"
    if version >= 5031:
        assert out[".dwi"] == b"\0DISP9909 9112233\x02\0!" + pack(">BHHB", 1, 0, 1, 0)

    # Before R04 text mode expands even the byte 10 in a binary line number.
    out = run(b"int a;\n" * 10, "-list", "-show=source")
    last = pack("<HI", 1, 10) + b"             a.c    10    int a;\n"
    assert out[".obl"].endswith(last if version >= 5104 else last.replace(b"\n", b"\r\n"))

    with tempfile.TemporaryDirectory(prefix="prep-") as directory:
        work = Path(directory)
        (work / "bad.cmn").write_bytes(b"\x02\x00\xff\xff")
        for args in ([], ["missing.cmn"], ["bad.cmn"]):
            prep.run(work, *args, status=FATAL)


def check_driver(build: Path, release: str) -> None:
    """Stop at -preprocessor. The driver still runs SHCTIL and removes the request."""
    with tempfile.TemporaryDirectory(prefix="prep-") as directory:
        work = Path(directory)
        lib = work / "lib"
        lib.mkdir()
        for stage in ("shcprm.exe", "shcprep.exe", "shctil.exe"):
            (lib / stage).symlink_to(build / Path(stage).stem)
        (work / "tmp").mkdir()
        empty = messages(build, "shctil")["g_str_status_not_created"].encode()
        phase = Stage(build, "shcprep", release).phase

        def drive(*args: str) -> subprocess.CompletedProcess[bytes]:
            result = subprocess.run([build / "shc", "a.c", *args], cwd=work, env=CPP_ENV,
                                    capture_output=True, timeout=10)
            assert not list((work / "tmp").iterdir())
            return result

        (work / "a.c").write_bytes(b"#define TWICE(x) ((x)+(x))\nint a=TWICE(3);\n")
        for language in ("c", "cpp"):
            result = drive(f"-lang={language}", "-preprocessor=a.i")
            assert result.returncode == 0 and phase in result.stderr, result
            assert result.stdout == empty
            assert (work / "a.i").read_bytes() == START + b"\nint a=((3)+(3)) ;\n"
            (work / "a.i").unlink()

        # Index two one-entry catalogs. The index run exits with 1 and skips SHCPREP.
        (lib / "shcerr.msg").write_bytes(b"2600\r\n (E) #error @\r\n0\r\n")
        (lib / "shcpperr.msg").write_bytes(b"5001\r\n (I) Example\r\n0\r\n")
        result = drive("-extra=cnt=10000", "-lang=cpp")
        assert result.returncode == 1 and phase not in result.stderr, result
        assert (lib / "shcerr.off").read_bytes() == pack("<III", 1, 2600, 6)
        assert (lib / "shcpperr.off").read_bytes() == pack("<III", 1, 5001, 6)

        # The trailer gets the file and line from SHCPREP and the text from the C catalog.
        (work / "a.c").write_bytes(b'#line 42 "other.c"\n#error stop here\nint a;\n')
        result = drive("-lang=cpp", "-preprocessor=a.i")
        assert result.returncode == 1 and phase in result.stderr, result
        assert result.stdout == b"other.c(42) : 2600 (E) #error stop here\n" + empty
        assert not (work / "a.i").exists()
