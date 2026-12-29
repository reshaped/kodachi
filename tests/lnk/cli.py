"""Check the linker's map, diagnostics and memory layout for small SYSROF modules."""

from __future__ import annotations

from pathlib import Path
from struct import pack, unpack_from
import subprocess
import tempfile

from data import catalog, labels

STAMP = b"261217000000"
SH4 = 5 << 3
# lnk_types.h names the record types. LAST marks the last record of its kind.
LAST = 0x80
ATTRIBUTES, MODULE, SECTION, IMPORT, EXPORT, SELECTION, DATA, RELOCATION, END = (
    4, 6, 8, 0x0c, 0x14, 0x1a, 0x1c, 0x20, 0x7f)
# A relocation of four unsigned slices, each a bit offset and a width, which make a little-endian longword.
LONGWORD = bytes.fromhex("1808 1008 0808 0008")
SECTION_ADDRESS, IMPORT_VALUE, CONSTANT, ADD, END_OF_EXPRESSION = b"\0", b"\2", b"\3\4", b"\x20", b"\xff"

LINK = """input main.obj
input value.obj
output linked.abs
form a
start P(8c010000),D(8c020000)
"""
CODE = bytes.fromhex("01d0 0260 0b00 0900")
# main's code and value's data, each ending in the other's address.
LINKED = {0x8c010000: CODE + pack("<I", 0x8c020000), 0x8c020000: pack("<II", 0x12345678, 0x8c010000)}


def record(kind: int, payload: bytes) -> bytes:
    """Return a record, whose checksum makes its bytes sum to 0xff."""
    data = bytes([kind, len(payload) + 3]) + payload
    return data + bytes([~sum(data) & 0xff])


def counted(name: str) -> bytes:
    return bytes([len(name)]) + name.encode()


def relocation(offset: int, *expression: bytes) -> bytes:
    """Return the entry that stores EXPRESSION, in postfix order, at OFFSET."""
    value = b"".join(expression) + END_OF_EXPRESSION
    return pack(">BI", 0x35, offset) + LONGWORD + bytes([len(value)]) + value


def module(name: str, sections: list[tuple[str, bytes, list[bytes]]], imports: list[str],
           exports: list[tuple[int, int, str]]) -> bytes:
    """Return an object of one module. A section is its name, its data and its relocations, and an export is
    its section's index, its offset and its name."""
    kinds = bytes.fromhex("0080 0080 0080 00") + bytes([LAST if imports else 0]) + bytes([LAST] * 4) + bytes(18)
    attributes = bytes([SH4]) + STAMP + b"\0\1\0" + b"0200" + b"\x08  " + bytes(5)
    out = [record(LAST, kinds),
           record(LAST | ATTRIBUTES, attributes + counted(name) + counted("SH")),
           record(LAST | MODULE, pack(">BHHH", 0x40, len(sections), len(imports), len(exports)) + counted(name)
                  + counted("A_SH") + STAMP + b"\0")]
    for title, data, _ in sections:
        kind = b"\0" if title == "P" else b"\x10"
        out.append(record(LAST | SECTION, pack(">BIII", 0x40, 0, len(data), 4) + kind + b"\xff\xc0" + counted(title)))
    if imports:
        out.append(record(LAST | IMPORT, b"".join(b"\xc0" + counted(each) for each in imports)))
    out.append(record(LAST | EXPORT, b"".join(pack(">HBI", at, 0x20, offset) + counted(each)
                                              for at, offset, each in exports)))
    for at, (_, data, relocations) in enumerate(sections):
        if data:
            out += [record(LAST | SELECTION, pack(">HH", 0, at)),
                    record(LAST | DATA, pack(">BIB", 0x80, 0, len(data)) + data)]
            if relocations:
                out.append(record(LAST | RELOCATION, b"".join(relocations)))
    return b"".join(out) + record(LAST | END, b"")


def memory(image: bytes) -> dict[int, bytes]:
    """Return the data an ELF or SYSROF output puts at each address."""
    if image.startswith(b"\x7fELF"):
        at, count = unpack_from("<I", image, 28)[0], unpack_from("<H", image, 44)[0]
        headers = [unpack_from("<8I", image, at + 32 * i) for i in range(count)]
        return {h[2]: image[h[1]:h[1] + h[4]] for h in headers}
    found = {}
    at = 0
    while at < len(image):
        kind, size = image[at], image[at + 1]
        assert sum(image[at:at + size]) & 0xff == 0xff, f"the record at {at:#x} has a bad checksum"
        if kind & ~LAST == DATA:
            found[unpack_from(">I", image, at + 3)[0]] = image[at + 8:at + size - 1]
        at += size
    return found


def run(linker: Path, script: str) -> tuple[int, str, dict[str, bytes]]:
    """Return the status, the messages after the banner, and the files that SCRIPT's link writes."""
    value = [("D", pack("<II", 0x12345678, 0), [relocation(4, IMPORT_VALUE, b"\0\0")])]
    inputs = {
        "main.obj": module("main", [("P", CODE + bytes(4), [relocation(8, IMPORT_VALUE, b"\0\0")])],
                           ["_value"], [(0, 0, "_entry")]),
        "value.obj": module("value", value, ["_entry"], [(0, 0, "_value")]),
        "patch.obj": module("value", [("D", pack("<II", 0x89abcdef, 0), value[0][2])], ["_entry"], [(0, 0, "_value")]),
        # P points at the longword 4 bytes into D and at 2 bytes after it. R is D's empty copy in RAM.
        "rom.obj": module("rom", [
            ("P", bytes(8), [relocation(0, SECTION_ADDRESS, b"\0\1", CONSTANT, pack(">I", 4), ADD),
                             relocation(4, SECTION_ADDRESS, b"\0\1", CONSTANT, pack(">I", 4), ADD,
                                        CONSTANT, pack(">I", 2), ADD)]),
            ("D", pack("<II", 0x89abcdef, 0x12345678), []), ("R", b"", [])], [], [(0, 0, "_start"), (1, 4, "_rom")]),
        "many.obj": module("many", [
            *(("S" + str(i), pack("<I", 0x100 + i), []) for i in range(7)),
            ("D", pack("<I", 0x55aa55aa), []),
        ], [], [(0, 0, "_s0")]),
    }
    with tempfile.TemporaryDirectory(prefix="lnk-cli-") as temp:
        cwd = Path(temp)
        for name, data in inputs.items():
            (cwd / name).write_bytes(data)
        done = subprocess.run([linker, "-noecho"], cwd=cwd, input=script.encode(), capture_output=True, timeout=30)
        console = done.stdout.decode("latin-1").replace("\r\n", "\n")
        text = labels(linker.parent, "lnk")
        banner = text["LOG_VERSION"] + text["LOG_COPYRIGHT"] + text["LOG_SYSTEMS"] + text["LOG_LICENSE"] + "\n"
        assert console.startswith(banner) and not done.stderr, (console, done.stderr)
        rest = console[len(banner):]
        for name, data in inputs.items():
            assert (cwd / name).read_bytes() == data, f"{name} changed"
        # The prompt is a colon and a space. Dropping it leaves the messages.
        said = "\n".join(line.lstrip(": ") for line in rest.split("\n")).strip("\n ")
        files = {path.name: path.read_bytes() for path in cwd.iterdir() if path.name not in inputs}
        return done.returncode, said, files


def link(linker: Path, script: str, *messages: str) -> dict[str, bytes]:
    """Return the files of a link that must succeed, reporting only MESSAGES."""
    status, said, files = run(linker, script + "exit\n")
    completed = labels(linker.parent, "lnk")["COMPLETED_MESSAGE"].strip()
    expected = "\n".join([*messages, "", completed]) if messages else completed
    assert status == 0 and said == expected, (script, status, said)
    return files


def refuse(linker: Path, script: str, message: str) -> None:
    """Check that SCRIPT's first command reports MESSAGE, and that aborting then writes nothing."""
    status, said, files = run(linker, script + "abort\n")
    aborted = labels(linker.parent, "lnk")["ABORT_MESSAGE"].strip()
    assert status == 1 and said == f"{message}\n\n{aborted}" and not files, (script, status, said, files)


def check(build: Path) -> None:
    linker = build / "lnk"
    messages = catalog(build, "lnk")
    text = labels(build, "lnk")
    version = "6.0" if build.name in ("r26", "sf3") else "6.0A"
    assert text["LIST_VERSION"].endswith(version)

    # Both outputs hold the same memory, with each module's import resolved. The entry is main's.
    files = link(linker, LINK)
    assert list(files) == ["linked.abs"] and memory(files["linked.abs"]) == LINKED, files
    image = link(linker, LINK + "elf\n")["linked.abs"]
    assert memory(image) == LINKED and unpack_from("<H", image, 18)[0] == 42, image
    assert unpack_from("<I", image, 24)[0] == 0x8c010000, image
    image = link(linker, LINK + "elf\nentry _value\n")["linked.abs"]
    assert unpack_from("<I", image, 24)[0] == 0x8c020000, image

    # The map gives the commands, each section's span and contents, then each exported symbol.
    files = link(linker, LINK + "print link.map\n")
    words = [" ".join(line.split()) for line in files["link.map"].decode("latin-1").split("\n")]
    assert words[0] == text["LIST_VERSION"] and "start P(8c010000),D(8c020000)" in words, words
    for line in ("P H'8C010000 - H'8C01000B H'0000000C", "main main", "D H'8C020000 - H'8C020007 H'00000008",
                 "value value", "_entry H'8C010000 DAT", "_value H'8C020000 DAT"):
        assert line in words, (line, words)

    # ROM sends references to D to R, and D's data keeps its own address.
    script = "input rom.obj\noutput linked.abs\nform a\nstart P(8c010000),D(8c020000),R(8c030000)\nrom (D,R)\n"
    assert memory(link(linker, script + "entry _start\n")["linked.abs"]) == {
        0x8c010000: pack("<II", 0x8c030004, 0x8c030006), 0x8c020000: pack("<II", 0x89abcdef, 0x12345678)}

    # Growing past the first eight output-section slots preserves the eighth section across ROM's ninth slot.
    starts = ",".join(f"S{i}({0x8c010000 + i * 0x100:08x})" for i in range(7))
    many_script = (f"rom (D,R)\nstart {starts},D(8c020000),R(8c030000)\n"
                   "input many.obj\noutput linked.abs\nform a\n")
    expected_many = {0x8c010000 + i * 0x100: pack("<I", 0x100 + i) for i in range(7)}
    expected_many[0x8c020000] = pack("<I", 0x55aa55aa)
    assert memory(link(linker, many_script)["linked.abs"]) == expected_many

    # EXCHANGE takes the module from another file. A module that INPUT finds twice keeps its first file.
    patched = {**LINKED, 0x8c020000: pack("<II", 0x89abcdef, 0x8c010000)}
    files = link(linker, LINK.replace("output", "exchange patch.obj\noutput"),
                 messages[1] % ("value", "value", "patch.obj"))
    assert memory(files["linked.abs"]) == patched, files
    status, said, files = run(linker, LINK.replace("output", "input patch.obj\noutput") + "exit\n")
    assert status == 0 and messages[4] % ("value", "patch.obj") in said, (status, said)
    assert memory(files["linked.abs"]) == LINKED, files

    # A relocatable output keeps a relocation record. Its 21 bytes hold one entry, as relocation() builds it.
    files = link(linker, "input main.obj,value.obj\noutput linked.rel\nform r\n")
    assert list(files) == ["linked.rel"] and bytes([LAST | RELOCATION, 21, 0x35]) in files["linked.rel"], files

    # These are only warnings. An unresolved import is 0.
    files = link(linker, LINK.replace("input value.obj\n", ""),
                 messages[105] % ("main", "_value"), messages[121] % "D")
    assert memory(files["linked.abs"]) == {0x8c010000: CODE + bytes(4)}, files
    link(linker, LINK.replace("8c020000", "8c010004"), messages[117])

    refuse(linker, "input missing.obj\n", messages[211] % "missing.obj")
    refuse(linker, "badcommand\n", messages[201])
