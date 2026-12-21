"""Check the assembler's records, diagnostics and annotated listings against the corpus."""

from __future__ import annotations

from pathlib import Path
import re
from struct import unpack_from
import subprocess
import tempfile

from data import catalog, labels

CORPUS = Path(__file__).resolve().parent / "corpus"
# The SYSROF records that choose a section and that hold its data. LAST marks the last record of its kind.
LAST = 0x80
SELECTION, DATA = 0x1a, 0x1c

# What each source assembles to: by section, the bytes each data record holds at its offset. Each has a 0
# status and prints only the totals.
OBJECTS = {
    ("code", "-cpu=SH4"): {0: {0: "6143 5251 2f25 6364 0706 c602 c702 74ff 8800 8bf5 3216 8d02 4408 440b 4f22"
                                  " 412e f249 f420 f42c afeb 0009"}},
    # Each instruction's two bytes swap, and nothing else moves.
    ("code", "-cpu=SH4", "-endian=little"): {0: {0: "4361 5152 252f 6463 0607 02c6 02c7 ff74 0088 f58b 1632"
                                                    " 028d 0844 0b44 224f 2e41 49f2 20f4 2cf4 ebaf 0900"}},
    ("expr", "-cpu=SH4"): {0: {0: "00012343 00000f01 ffff0ff0 fffffffb 00000005 fffffffb 00000120 00000120"
                                  " 00000024 00000012 00000034 00001234 00005678 00000034 4142 ff 7f"}},
    # .RES leaves a gap, and .ALIGN another.
    ("data", "-cpu=SH4"): {0: {0: "010203", 4: "1234", 8: "4849 5a00 03414243",
                               0x14: "3fc00000 c002000000000000 00000020"}},
    # The first pool follows the first RTS's delay slot, a word then a long. .POOL places the second, after the
    # BRA's, with its own copy of H'12345678.
    ("pool", "-cpu=SH4"): {0: {0: "d002 9102 e27f 000b 0009 2345 12345678 d301 d402 a004 0009 87654321 12345678"
                                  " 9501 000b 0009 fed4"}},
    ("macro", "-cpu=SH4"): {0: {0: "0107 0108 07 03 03 03 09 0505 060606"}},
    ("dsp", "-cpu=SHDSP"): {0: {0: "f8848807 f8ca7502 f800b255 f800a345 f6a4 f59a f80000c7 f101 000b 0009"}},
    # Each halfword of a DSP code swaps its bytes, as an instruction does.
    ("dsp", "-cpu=SHDSP", "-endian=little"): {0: {0: "84f80788 caf80275 00f855b2 00f845a3 a4f6 9af5 00f8c700 01f1"
                                                     " 0b00 0900"}},
    # Each REPEAT is an LDRS, an LDRE and a SETRC.
    ("repeat", "-cpu=SHDSP"): {0: {0: "8c03 8e02 8204 0009 0009 0009 0009 8c02 8e04 4314 0009 0009 0009 0009 0009"
                                      " 000b 0009"}},
}


def sections(image: bytes) -> dict[int, dict[int, bytes]]:
    """Return the bytes each data record holds, by its section and its offset there."""
    found: dict[int, dict[int, bytes]] = {}
    at, section = 0, None
    while at < len(image):
        kind, size = image[at], image[at + 1]
        assert sum(image[at:at + size]) & 0xff == 0xff, f"the record at {at:#x} has a bad checksum"
        if kind & ~LAST == SELECTION:
            section = unpack_from(">H", image, at + 4)[0]
        elif kind & ~LAST == DATA:
            found.setdefault(section, {})[unpack_from(">I", image, at + 3)[0]] = image[at + 8:at + size - 1]
        at += size
    return found


def run(assembler: Path, arguments: list[str], files: dict[str, bytes]) -> tuple[int, str, dict[str, bytes]]:
    """Return the status, the console with LF line ends, and the files of a run in a directory of FILES."""
    with tempfile.TemporaryDirectory(prefix="asmsh-cli-") as temp:
        cwd = Path(temp)
        for name, data in files.items():
            (cwd / name).parent.mkdir(exist_ok=True)
            (cwd / name).write_bytes(data)
        done = subprocess.run([assembler, *arguments], cwd=cwd, capture_output=True, timeout=30)
        assert not done.stderr, done.stderr
        console = done.stdout.decode("latin-1").replace("\r\n", "\n")
        written = (path for path in cwd.rglob("*") if path.is_file())
        return done.returncode, console, {path.relative_to(cwd).as_posix(): path.read_bytes() for path in written}


def assemble(assembler: Path, banner: str, name: str, *options: str) -> tuple[int, str, dict[str, bytes]]:
    """Assemble corpus/NAME.src as NAME.SRC with OPTIONS. Return the status, the messages after the banner and the
    files the run wrote."""
    source = f"{name.upper()}.SRC"
    status, console, files = run(assembler, [source, *options], {source: (CORPUS / f"{name}.src").read_bytes()})
    assert console.startswith(banner), console
    del files[source]
    return status, console[len(banner):], files


def check(build: Path) -> None:
    assembler = build / "asmsh"
    text = labels(build, "asmsh")
    catalog_text = catalog(build, "asmsh")

    def totals(errors: int, warnings: int) -> str:
        return (text["TOTAL_ERRORS"].replace("nnnnn", f"{errors:5}") + "\n" +
                text["TOTAL_WARNINGS"].replace("nnnnn", f"{warnings:5}") + "\n")

    clean = totals(0, 0)
    year = text["COPYRIGHT_YEAR"]
    rights = text["BANNER_COPYRIGHT"] % year + text["BANNER_COMPANY"] % year + text["BANNER_LICENSE"]
    banner = text["BANNER_VERSION"] % text["ASSEMBLER_VERSION"] + rights
    for (name, *options), expected in OBJECTS.items():
        status, said, files = assemble(assembler, banner, name, *options)
        assert status == 0 and said == clean and list(files) == [f"{name.upper()}.OBJ"], (name, status, said, files)
        held = {section: {at: data.hex() for at, data in rows.items()}
                for section, rows in sections(files[f"{name.upper()}.OBJ"]).items()}
        want = {section: {at: text.replace(" ", "") for at, text in rows.items()} for section, rows in expected.items()}
        assert held == want, (name, options, held)

    # An error drops the object and leaves the status 2. The listing has each message under its line, and every
    # line of it ends in CR LF.
    status, said, files = assemble(assembler, banner, "errors", "-cpu=SH4", "-list")
    errors = [(3, 300), (4, 835), (5, 200), (7, 304), (8, 101)]
    expected = [f"ERRORS.SRC({line}) : {code}{catalog_text[code]}" for line, code in errors]
    assert status == 2 and said == "\n".join([*expected, totals(4, 1)]), (status, said)
    assert list(files) == ["ERRORS.LIS"], (status, said, files)
    listing = files["ERRORS.LIS"].decode("latin-1")
    assert re.fullmatch(r"(?s)([^\n]*\r\n)*", listing), "a line of the listing doesn't end in CR LF"
    # Only the page number, date and time vary.
    title = re.escape(text["PAGE_VERSION"] + text["ASSEMBLER_VERSION"])
    header = rf"\f\*\*\* {title} \*\*\*    \d\d/\d\d/\d\d \d\d:\d\d:\d\d +PAGE +\d+"
    lines = re.sub(header, "\fHEADER", listing).split("\r\n")
    for line, message in (("    3 00000000 0009                 3             BOGUS   R1,R2", expected[0]),
                          ("    4 00000002 E02C                 4             MOV     #300,R0", expected[1])):
        assert lines[lines.index(line) + 1] == message, (line, lines)
    assert lines[:3] == ["\fHEADER", text["PROGRAM_LABEL"], ""], lines[:3]

    # A row that holds too many bytes continues on the next.
    files = assemble(assembler, banner, "expr", "-cpu=SH4", "-list")[2]
    lines = files["EXPR.LIS"].decode("latin-1").split("\r\n")
    at = lines.index("    7 0000000C FFFFFFFB00000005     7             .DATA.L -17/3, -17/-3, 17/-3")
    assert lines[at + 1] == "      00000014 FFFFFFFB        ", lines[at:at + 2]

    # The object takes the name -OBJECT gives, and -NOOBJECT writes none. -DEBUG=DWARF adds a .DWF file, a 32-bit
    # big-endian ELF file for SuperH.
    assert list(assemble(assembler, banner, "code", "-cpu=SH4", "-object=OUT.OBJ")[2]) == ["OUT.OBJ"]
    assert assemble(assembler, banner, "code", "-cpu=SH4", "-noobject")[2] == {}
    files = assemble(assembler, banner, "code", "-cpu=SH4", "-debug=dwarf")[2]
    assert sorted(files) == ["CODE.DWF", "CODE.OBJ"], files
    assert files["CODE.DWF"][:6] == b"\x7fELF\x01\x02" and unpack_from(">H", files["CODE.DWF"], 18)[0] == 42

    # A subcommand file gives an argument a line, and an empty line gives none.
    source = (CORPUS / "code.src").read_bytes()
    status, console, files = run(assembler, ["-subcommand=CMD.SUB"],
                                 {"CODE.SRC": source, "CMD.SUB": b"CODE.SRC\n-cpu=SH4\n\n-list\n"})
    assert status == 0 and console == banner + clean, (status, console)
    assert sorted(files) == ["CMD.SUB", "CODE.LIS", "CODE.OBJ", "CODE.SRC"], files

    # A subcommand file's one line joins the argument after a ',', here as a second input.
    status, console, files = run(assembler, ["ONE.SRC-subcommand=CMD.SUB"], {
        "ONE.SRC": b" .SECTION P,CODE\n NOP\n",
        "TWO.SRC": b" RTS\n NOP\n .END\n",
        "CMD.SUB": b"TWO.SRC",
    })
    assert status == 0 and sections(files["ONE.OBJ"]) == {0: {0: bytes.fromhex("0009000b0009")}}, (status, console)

    # -INCLUDE gives a directory to search. -DEBUG adds a .DWI file in a directory of its own, and -LOG a file that
    # repeats the banner without its date, the totals and the status.
    status, console, files = run(assembler, ["TOP.SRC", "-include=INC", "-debug", "-log=RUN.LOG"], {
        "TOP.SRC": b' .INCLUDE "NOP.INC"\n .END\n',
        "INC/NOP.INC": b" .SECTION P,CODE\n NOP\n",
    })
    assert status == 0 and console == banner + clean, (status, console)
    assert sorted(files) == ["INC/NOP.INC", "RUN.LOG", "TOP.OBJ", "TOP.SRC", "dwfinf/TOP.DWI"], sorted(files)
    assert sections(files["TOP.OBJ"]) == {0: {0: b"\0\x09"}}, files["TOP.OBJ"]
    log = text["LOGGED_VERSION"] % text["ASSEMBLER_VERSION"] + rights + clean + "status=0\n"
    assert files["RUN.LOG"].decode("latin-1") == log.replace("\n", "\r\n"), files["RUN.LOG"]

    # A failure of the command line prints its message and ends the run with status 4.
    for arguments, message in (([], text["MISSING_INPUT"]),
                               (["NONE.SRC"], text["OPEN_ERROR"] + "NONE.SRC"),
                               (["CODE.SRC", "-bogus"], text["INVALID_COMMAND"])):
        status, console, files = run(assembler, arguments, {"CODE.SRC": source})
        assert status == 4 and console == f"{banner}{message}\n", (status, console)
        assert list(files) == ["CODE.SRC"], files
