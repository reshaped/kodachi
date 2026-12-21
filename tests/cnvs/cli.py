"""Exercise the converter as a process, with all data confined to scratch directories."""

from __future__ import annotations

from pathlib import Path
import struct
import subprocess
import tempfile

from data import catalog, labels


def segmented_object(*, header_kind: int = 0x84, data_kind: int = 0x9a, shift: int = 16) -> bytes:
    """Two sections and an entry address, with selectable SYSROF records."""
    def record(kind: int, payload: bytes = b"") -> bytes:
        data = bytes([kind, len(payload) + 3]) + payload
        return data + bytes([~sum(data) & 0xff])

    header = bytearray(29)
    header[14] = 1
    header[21:] = bytes.fromhex("90 00 08 10 01 12 56 78")
    header[24] = shift
    sections = b"".join([
        record(0x80, b"\0"), record(header_kind, bytes(header)), record(0x8c),
        record(0x06, b"\0\0\2"), record(0x86),
        record(0x08, b"\0\x12"), record(0x88), record(0x88, b"\0\x34"),
    ])
    if data_kind != 0x9a:
        return sections + record(data_kind)
    return (sections + record(0x9a, b"\0\0\0\1")
            + record(0x9c, bytes.fromhex("80 12 34 02 ab cd")) + record(0xb0))


def elf_image(endian: str, address: int = 0x8c011234, data: bytes = b"\xab\xcd",
              *more: tuple[int, bytes]) -> bytes:
    ident = b"\x7fELF\x01" + (b"\x01" if endian == "<" else b"\x02") + b"\x01"
    segments = ((address, data), *more)
    header = struct.pack(endian + "16sHHIIIIIHHHHHH", ident, 2, 42, 1, address,
                         52, 0, 0, 52, 32, len(segments), 0, 0, 0)
    offset = len(header) + 32 * len(segments)
    table = bytearray()
    for start, payload in segments:
        size = len(payload)
        # The packed payloads can start at an unaligned file offset.
        align = 4 if start % 4 == offset % 4 else 1
        table.extend(struct.pack(endian + "8I", 1, offset, start, start, size, size, 5, align))
        offset += size
    return header + table + b"".join(payload for _, payload in segments)


def run(command: list[Path], args: list[str]) -> tuple[int, bytes, dict[str, bytes]]:
    with tempfile.TemporaryDirectory(prefix="cnvs-cli-") as temp:
        cwd = Path(temp)
        inputs = {
            "seg.ABS": segmented_object(),
            "shift32.ABS": segmented_object(shift=32),
            "shift35.ABS": segmented_object(shift=35),
            "badhead.ABS": segmented_object(header_kind=0x8c),
            "stop.ABS": segmented_object(data_kind=0x88),
            "end.ABS": segmented_object(data_kind=0xb0),
            "last.ABS": segmented_object(data_kind=0xff),
            "batch.SUB": b"seg\r\nsample.mot\r\n-LOG=batch.log\r\n",
            "two.elf": elf_image("<", 0x1234, b"\xf7A"),
            "dos.SUB": b"two.elf\r\nelf.mot\r\n\x1a" + b"Z" * 1024,
            "partial.SUB": b"two.elf\r\nelf.mot\r\n-record=S3\x1a-bad\r\n",
            "wide.SUB": b"two.elf\r\nelf.mot\r\n" + b" " * 290 + b"-record=S3\r\n",
            "le.elf": elf_image("<"),
            "be.elf": elf_image(">"),
            "s1.elf": elf_image("<", 0xfff0, bytes(range(17))),
            "s2.elf": elf_image(">", 0xfffff0, bytes(range(17))),
            "tail.elf": elf_image("<", 0xfff1, b"\0"),
            "multi.elf": elf_image(">", 0x1234, b"\xab\xcd", (0xfff0, bytes(range(17))),
                                   (0x10010, b"\x12\x34")),
            "range.elf": elf_image("<", 0x1234, bytes(range(16))),
        }
        for name, data in inputs.items():
            (cwd / name).write_bytes(data)
        result = subprocess.run([*command, *args], cwd=cwd, capture_output=True, timeout=20)
        if result.stderr:
            raise RuntimeError(f"{args} produced {result.stderr!r}")
        # CNVS 2.0 writes binary S-record files with LF even on Windows.
        files = {}
        for path in cwd.iterdir():
            if path.name not in inputs:
                data = path.read_bytes()
                files[path.name] = data.replace(b"\r\n", b"\n") if path.suffix.lower() == ".log" else data
        return result.returncode, result.stdout.replace(b"\r\n", b"\n"), files


def check(build: Path, stock: list[Path] | None = None) -> None:
    native = [build / "cnvs"]
    text = labels(build, "cnvs")
    messages = catalog(build, "cnvs")
    expected = b"S00E000073616D706C6520206D6F74DF\nS206341234ABCD07\nS8041256781B\n"
    # Each 17-byte segment changes S-record width on the second line.
    # Even a one-byte tail reserves space for a full line at 0xfff1.
    elf_records = {
        # The first pass stops counting at DOS EOF. The second retains
        # a partial line and folds CRLF before its 300-character limit.
        ("-WS=dos",): b"S1051234F7417C\nS9031234B6\n",
        ("-WS=partial",): b"S30700001234F7417A\nS9031234B6\n",
        ("-WS=wide",): b"S30700001234F7417A\nS9031234B6\n",
        ("le.elf", "elf.mot"): b"S3078C011234ABCDAD\nS7058C01123427\n",
        ("be.elf", "elf.mot"): b"S3078C011234ABCDAD\nS7058C01123427\n",
        ("s1.elf", "elf.mot"): b"S113FFF0000102030405060708090A0B0C0D0E0F85\nS20501000010E9\nS903FFF00D\n",
        ("s2.elf", "elf.mot"): b"S214FFFFF0000102030405060708090A0B0C0D0E0F85\nS3060100000010E8\nS804FFFFF00D\n",
        ("tail.elf", "elf.mot"): b"S20500FFF1000A\nS903FFF10C\n",
        # Clip both ends inside a segment. Ending exactly at 0xffff
        # suppresses the second line that would overflow a forced S1.
        ("range.elf", "elf.mot=1238,123A"): b"S1061238040506A0\nS9031234B6\n",
        ("s1.elf", "elf.mot=FFF0,FFFF", "-record=S1"):
            b"S113FFF0000102030405060708090A0B0C0D0E0F85\nS903FFF00D\n",
        # The forced width applies only to data. -S9 adds an extra end
        # record unless the entry point already uses a two-byte address.
        ("s1.elf", "elf.mot", "-record=S3", "-S9"):
            b"S3150000FFF0000102030405060708090A0B0C0D0E0F83\nS3060001000010E8\nS903FFF00D\n",
        ("s2.elf", "elf.mot", "-record=S3", "-S9"):
            b"S31500FFFFF0000102030405060708090A0B0C0D0E0F84\nS3060100000010E8\nS804FFFFF00D\nS9030000FC\n",
        ("be.elf", "elf.mot=80000000,FFFFFFFF", "-record=S3", "-S9"):
            b"S3078C011234ABCDAD\nS7058C01123427\nS9030000FC\n",
        # Skip the first segment. Clipping at 0xfff1 makes one S2 line
        # cross 64 KiB. The second output selects only the last segment.
        ("multi.elf", "elf.mot=FFF1,10000", "next.mot=10010,10012"):
            b"S21400FFF10102030405060708090A0B0C0D0E0F1073\nS9031234B6\n",
    }
    cases = [
        (["seg.ABS", "sample.mot"], 0, "sample.mot"),
        (["shift32.ABS", "sample.mot"], 0, "sample.mot"),
        (["shift35.ABS", "sample.mot"], 0, "sample.mot"),
        (["seg"], 0, "seg.MOT"),
        (["seg", "sample.mot", "-log=job.log"], 0, "sample.mot"),
        (["-WS=batch"], 0, "sample.mot"),
        (["seg", "sample.mot", "-record=S3", "-S9"], 0, "sample.mot"),
        (["seg", "sample.mot=34:1200,34:1300"], 0, "sample.mot"),
        (["seg", "sample.mot=34:1200,34:1300", "other.mot=34:1200,34:1300"], 0, "sample.mot"),
        (['"seg.ABS"', '"sample.mot"'], 0, "sample.mot"),
        (["seg", "sample.mot", "-LOG=first.log", "-LOG=next.log"], 0, "sample.mot"),
        *((list(args), 0, "elf.mot") for args in elf_records),
        (["range.elf", "elf.mot=1200,1233"], 0, None),
        (["range.elf", "elf.mot=1244,1250"], 0, None),
        # A range in the gap warns and removes the otherwise empty file.
        (["multi.elf", "elf.mot=1236,FFEF"], 0, None),
        # A later width error must remove the first segment's output too.
        (["multi.elf", "elf.mot", "-record=S1"], 310, None),
        (["multi.elf", "elf.mot=1234,1235", "next.mot=FFF0,10000", "-record=S1"], 310, None),
        (["le.elf", "elf.mot=80000000,FFFFFFFF", "-record=S2"], 310, None),
        (["s1.elf", "elf.mot", "-record=S1"], 310, None),
        (["s2.elf", "elf.mot", "-record=S2"], 310, None),
        (["tail.elf", "elf.mot", "-record=S1"], 310, None),
        # Direct selection requires the expected header. A search for data
        # rejects a section record but accepts either end marker.
        (["badhead", "sample.mot"], 307, None),
        (["stop", "sample.mot"], 307, None),
        (["end", "sample.mot"], 0, "sample.mot"),
        (["last", "sample.mot"], 0, "sample.mot"),
        ([], 301, None),
        (["missing"], 302, None),
        (["seg", "-bad"], 301, None),
        (["seg", "-log=a.b.c"], 308, None),
        (["seg", "sample.mot=20,10"], 311, None),
        (["-WS=missing"], 303, None),
    ]
    for args, error, output in cases:
        result = run(native, args)
        status, console, files = result
        if stock:
            original = run(stock, args)
            if result != original:
                raise AssertionError(f"{args}\nnative {result}\nstock {original}")
        if error:
            if status != 1 or f"** {error} ".encode() not in console or files:
                raise AssertionError((args, result))
            continue
        if status != 0 or text["COMPLETED"].encode() not in console:
            raise AssertionError((args, result))
        if output is None:
            if (messages[101] % "elf.mot").encode() not in console or files:
                raise AssertionError((args, result))
            continue
        if output not in files:
            raise AssertionError((args, result))
        payload = expected
        if output == "seg.MOT":
            payload = b"S00E000073656720202020204D4F5422\n" + expected.split(b"\n", 1)[1]
        elif args[0] in ("shift32.ABS", "shift35.ABS"):
            # The entry uses segment 0x12 shifted by 0 or 3. The data
            # address 0x1234 is already outside either segment's window.
            end = b"S903568A1C\n" if args[0] == "shift32.ABS" else b"S90357089D\n"
            payload = b"S00E000073616D706C6520206D6F74DF\nS1051234ABCD3C\n" + end
        elif output == "sample.mot" and "-record=S3" in args:
            payload = (b"S00E000073616D706C6520206D6F74DF\n"
                       b"S30700341234ABCD06\nS8041256781B\nS9030000FC\n")
        elif output == "elf.mot":
            payload = b"S00E0000656C6620202020206D6F74CA\n" + elf_records[tuple(args)]
        elif args[0] in ("end", "last"):
            payload = b"S00E000073616D706C6520206D6F74DF\nS8041256781B\n"
        if files[output] != payload:
            raise AssertionError((args, result))
        if args[0] == "multi.elf":
            last = b"S00E00006E657874202020206D6F7462\nS2060100101234A2\nS9031234B6\n"
            if files != {"elf.mot": payload, "next.mot": last}:
                raise AssertionError((args, result))
        if len(args) > 2 and args[2].startswith("other.mot"):
            other = b"S00E00006F746865722020206D6F741F\n" + expected.split(b"\n", 1)[1]
            if files.get("other.mot") != other:
                raise AssertionError((args, result))
        if "-LOG=next.log" in args and (
            (messages[102] % "LOG").encode() not in console
            or "first.log" in files or not files["next.log"].endswith(b"status=0\n")
        ):
            raise AssertionError((args, result))
        if args[0] == "-WS=batch" or "-log=job.log" in args:
            log = "batch.log" if args[0] == "-WS=batch" else "job.log"
            if files[log] != console + b"status=0\n":
                raise AssertionError((args, result))
