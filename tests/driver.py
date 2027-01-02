"""Compile outside the build tree with the real stages of one SHC release."""

from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile

from shcasm.cli import parse_sysrof_records
from shcgen.cli import STRESS


# The original Windows drivers produce four different objects for this
# function on SH-4. R01 still uses R32's back end.
OBJECTS = {
    ("r10",): "8afe2e44fcfca77b9b90f0de1e8beeec1d71ffa8898bde69029ab19eb67383d5",
    ("r26", "r28", "saturn", "sf3"): "81404556d026da455c1d0c61a208884842e2b488c598f1d6e9cfcc2555db10cd",
    ("r31", "r32", "r01"): "abcab13439dc9992101148021351e39f8fa70f55a64ca84b7b8f8463aa3ba2a7",
    ("r03", "r04", "r08", "r11", "r13"): "0913ff7c6472bdf837d7c89ccd576ef455e833843765022ed3508eba703f35c6",
}


def check_optimizer(driver: Path, work: Path) -> None:
    (work / "demo.c").write_text(STRESS)
    extra = ["-profile=r26"] if driver.parent.name in ("saturn", "sf3") else []
    subprocess.run([driver, *extra, "-cpu=sh4", "-endian=little", "-op=1", "-speed", "demo.c", "-object=demo.obj"],
                   cwd=work, env={}, check=True, capture_output=True, timeout=30)
    records = parse_sysrof_records((work / "demo.obj").read_bytes())
    # Omit the headers with source and time information. Keep section
    # definitions, symbol names, data, relocations and record boundaries.
    body = b"".join(bytes([tag, len(data)]) + data for tag, data in records
                    if tag & 0x7f not in (0, 4, 6))
    expected = next(digest for releases, digest in OBJECTS.items() if driver.parent.name in releases)
    assert sha256(body).hexdigest() == expected, (driver, sha256(body).hexdigest())


def text_records(obj: Path) -> list[tuple[int, bytes]]:
    """Byte offsets and contents of a single program section with no relocations."""
    records = parse_sysrof_records(obj.read_bytes())
    return [(int.from_bytes(data[1:5], "big"), data[6:])
            for tag, data in records if tag & 0x7f == 0x1c]


def check_switch(driver: Path, carver: Path, work: Path) -> None:
    # Give the carver only the code. It must find the table and recover
    # the case count from the instructions that guard the indexed load.
    cases = "".join(f"case {i}: return (bonus ^ {i + 1}) + {i};\n" for i in range(16))
    (work / "score.c").write_text("int score(unsigned rank, int bonus) { switch (rank) {\n"
                                  + cases + "default: return -1; } }\n")
    for shc_flags, carve_flags in (
        (("-cpu=sh4", "-endian=little"), ()),
        (("-cpu=sh2",), ("--sh2",)),
    ):
        for opt in ("-op=0", "-op=1"):
            (work / "score.obj").unlink(missing_ok=True)
            subprocess.run([driver, *shc_flags, "-speed", opt, "score.c", "-object=score.obj"],
                           cwd=work, env={}, check=True, capture_output=True, timeout=30)
            image = bytearray()
            for offset, chunk in text_records(work / "score.obj"):
                gap = offset - len(image)
                assert gap in (0, 2), (offset, len(image))
                image.extend(bytes(gap))
                image.extend(chunk)
            (work / "score.bin").write_bytes(image)
            report = subprocess.check_output([carver, "carve", *carve_flags, "--base", "0", "score.bin"],
                                             cwd=work, text=True, timeout=10)
            table, = [line.split() for line in report.splitlines() if "case.w" in line]
            assert int(table[1], 16) - int(table[0], 16) == 16 * 2, report
            assert "unknown" not in report, report


def check_profiles(driver: Path, work: Path) -> None:
    if driver.parent.name not in ("saturn", "sf3"):
        return
    # Stock R26 tests p->flag in R2 (2228); pre-5.0 GEN_TST_R0 loads and tests in R0 (2008).
    (work / "mask.c").write_text(
        "struct pl { char flag; int bits; };\n"
        "extern struct pl pls[2];\n"
        "extern void on_hit(int);\n"
        "void scan(int i) { if (pls[i].flag) on_hit(i); }\n"
    )
    profiles = (
        ("saturn", "burning-rangers", "sbl601", "bup", "cpk", "adx", "ffs")
        if driver.parent.name == "saturn"
        else ("cps3", "sf3", "3s", "2i", "ng", "ng-sound")
    )
    subprocess.run(
        [driver, "-profile=r26", "-cpu=sh2", "-op=1", "-speed", "mask.c", "-object=r26.obj"],
        cwd=work, env={}, check=True, capture_output=True, timeout=30,
    )
    r26_code = b"".join(chunk for _, chunk in text_records(work / "r26.obj"))
    assert bytes.fromhex("2008") not in r26_code, r26_code.hex()

    for prof in (None, *profiles):
        out = work / "prof.obj"
        out.unlink(missing_ok=True)
        extra = [f"-profile={prof}"] if prof else []
        subprocess.run(
            [driver, *extra, "-cpu=sh2", "-op=1", "-speed", "mask.c", "-object=prof.obj"],
            cwd=work, env={}, check=True, capture_output=True, timeout=30,
        )
        code = b"".join(chunk for _, chunk in text_records(out))
        assert bytes.fromhex("2008") in code and code != r26_code, (prof, code.hex())

    bad = subprocess.run(
        [driver, "-profile=unknown", "-cpu=sh2", "mask.c", "-object=bad.obj"],
        cwd=work, env={}, capture_output=True, timeout=30,
    )
    assert bad.returncode != 0 and b"unknown profile" in bad.stderr, bad


def check(driver: Path, work: Path) -> None:
    args = ["-cpu=sh4", "-endian=little", "game.c", "-object=game.obj"]
    source = work / "game.c"
    obj = work / "game.obj"
    source.write_text("int answer(void) { return 42; }\n"
                      "unsigned long twin(void) { return 0xe02a000bUL; }\n")
    result = subprocess.run([driver, *args], cwd=work, env={}, capture_output=True, timeout=30)
    assert result.returncode == 0, result
    # The same four bytes encode answer's instructions and twin's literal.
    # SYSROF leaves the two alignment bytes before the literal unwritten.
    text = text_records(obj)
    assert text == [(0, bytes.fromhex("0b002ae0 01d00b00 0900")),
                    (12, bytes.fromhex("0b002ae0"))], text
    obj.unlink()

    # From R01 on, SHCFRT and SHCGEN accept strings past 512 bytes.
    if driver.parent.name in ("r01", "r03", "r04", "r08", "r11", "r13"):
        staff = "".join(chr(0x41 + (i % 26)) for i in range(0x587))
        pooled = "".join(chr(0x61 + (i % 26)) for i in range(700))
        source.write_text(f'const unsigned char staff[0x588] = "{staff}";\n'
                          "const int after = 0x12345678;\n"
                          f'const char *credits(void) {{ return "{pooled}"; }}\n')
        result = subprocess.run([driver, *args], cwd=work, env={}, capture_output=True, timeout=30)
        assert result.returncode == 0, result
        payload = b"".join(chunk for _, chunk in text_records(obj))
        assert staff.encode() + b"\0" in payload, len(payload)
        assert (0x12345678).to_bytes(4, "little") in payload, len(payload)
        assert pooled.encode() + b"\0" in payload, len(payload)
        obj.unlink()

    # Explicit SHC_LIB takes precedence. Never mix in another release's stages.
    result = subprocess.run([driver, *args], cwd=work, env={"SHC_LIB": "missing"},
                            capture_output=True, timeout=30)
    assert result.returncode == 1 and b"missing/shcprm" in result.stderr, result

    # The catalog is optional. Without it SHC reports a file error (3300).
    (work / "shc").symlink_to(driver)
    source.write_text("int f(void) { return +; }\n")
    result = subprocess.run(["shc", *args], cwd=work, env={"PATH": str(work)},
                            capture_output=True, timeout=30)
    catalog = all((driver.parent / name).is_file() for name in ("shcerr.msg", "shcerr.off"))
    expected = b"game.c(1) : 2500" if catalog else b"game.c(0) : 3300"
    assert result.returncode == 1 and expected in result.stdout, result
    assert {p.name for p in work.iterdir()} == {"game.c", "shc"}


if __name__ == "__main__":
    shc = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as tmp:
        check(shc, Path(tmp))
        check_optimizer(shc, Path(tmp))
        check_switch(shc, Path(sys.argv[2]).resolve(), Path(tmp))
        check_profiles(shc, Path(tmp))
    print(f"driver: {shc.parent.name} PASSED")
