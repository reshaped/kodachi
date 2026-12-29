"""What the tests of the stages after SHCPRM share. Each runs SHCPRM as the driver does, then one or more
stages on the request it writes."""

from __future__ import annotations

from pathlib import Path
import re
from struct import pack, pack_into, unpack_from
import subprocess
from typing import NamedTuple

from data import banner, messages


class Release(NamedTuple):
    """What the tests need of a release."""

    number: int  # its SHC_RELEASE
    windows_size: int  # the header length that opens a request on Windows
    host_size: int  # the header length on a 64-bit host, whose pointers take eight bytes


RELEASES = {
    "10": Release(5010, 0x160, 0x218),
    "26": Release(5026, 0x16C, 0x228),
    "28": Release(5028, 0x16C, 0x228),
    "31": Release(5031, 0x174, 0x238),
    "32": Release(5032, 0x178, 0x240),
    "01": Release(5101, 0x17C, 0x248),
    "03": Release(5103, 0x17C, 0x248),
    "04": Release(5104, 0x17C, 0x248),
    "08": Release(5108, 0x17C, 0x248),
    "11": Release(5111, 0x17C, 0x248),
    "13": Release(5113, 0x17C, 0x248),
}

ENV = {"SHC_LIB": "lib", "SHC_TMP": "tmp"}
C_DRIVER, CPP_DRIVER = "_shc_", "_shcplusplus_"
# Exit codes follow SHC_STAGE_EXIT_CODE. Success is nonzero. ERROR means a source error.
OK, WARN, ERROR, FATAL = 1, 5, 7, 9
# Each stage leaves its phase_mode in the request. See shc_cmn_phase.h.
CMN_FRT, CMN_MDL, CMN_GEN, CMN_PEP, CMN_ASM, CMN_PREP = 0, 1, 2, 3, 4, 8
# Unknown bytes after a request's last path, among them a Ctrl-Z, a NUL and a bare LF.
TAIL = b"\x1a\0\n\xff"

# On 5.0 the stage writes its own entry in the trailer's phase table to stderr.
PHASES = {
    "shcfrt": CMN_FRT,
    "shcmdl": CMN_MDL,
    "shcgen": CMN_GEN,
    "shcpep": CMN_PEP,
    "shcasm": CMN_ASM,
    "shcprep": CMN_PREP,
}

# The byte offset in shc_cmn_info of each field that the tests read. The columns are for R10 on Windows, later
# releases on Windows and a 64-bit host. In a request, the two bytes before shc_cmn_info give the structure's length.
CMN_FIELDS = {
    "label_count": (0x0A8, 0x0AC, 0x128),
    "symbol_count": (0x0AC, 0x0B0, 0x12C),
    "initial_symbol_count": (0x0B0, 0x0B4, 0x130),
    "warn_count": (0x0C4, 0x0C8, 0x154),
    "aux_count": (0x10C, 0x110, 0x1A0),
    "phase_mode": (0x114, 0x118, 0x1B0),
    "next_switch_table": (0x14A, 0x14E, 0x1FE),
}


class Stage:
    """A stage's native build in one release, run as the driver runs it."""

    def __init__(self, build: Path, name: str, release: str, env: dict[str, str] = ENV) -> None:
        self.path = build / name
        self.phase = b""
        if RELEASES[release].number < 5101:
            title = messages(build, "shctil")[f"s_phase_{PHASES[name]}"]
            self.phase = title.encode("ascii") + b"\n"
        self.env = {**env, "SHC_PROFILE": "r26"} if build.name in ("saturn", "sf3") else env

    def run(self, work: Path, *args: str, status: int = OK) -> None:
        """Run the stage in WORK on ARGS. It must exit with STATUS and print nothing but its phase line."""
        result = subprocess.run([self.path, *args], cwd=work, env=self.env, capture_output=True, timeout=10)
        assert result.returncode == status and not result.stdout and result.stderr == self.phase, result


def make_request(build: Path, work: Path, release: str, args: list[str], *, driver: str = C_DRIVER,
                 env: dict[str, str] = ENV) -> tuple[str, Path]:
    """Run SHCPRM in WORK on ARGS, as DRIVER does, with the C driver's banner. Return the request's name, as
    a later stage takes it, and its path."""
    title, rights = banner(build)
    (work / "lib").mkdir(exist_ok=True)
    (work / "tmp").mkdir(exist_ok=True)
    # The driver's response file is a count, then the new argv. Spaces in the banner become underscores.
    argv = ["shcprm", "a.stk", driver, title.replace(" ", "_"), rights.replace(" ", "_"), *args]
    (work / "response").write_text("".join(f"{arg}\n" for arg in [len(argv), *argv]), encoding="ascii")
    result = subprocess.run([build / "shcprm", "response"], cwd=work, env=env,
                            capture_output=True, timeout=10)
    assert result.returncode == OK and not result.stdout, result
    name, = (work / "a.stk").read_text(encoding="ascii").splitlines()
    return name, work / name.replace("\\", "/")


def with_fixed_date(data: bytes) -> bytes:
    """Return the request DATA with a fixed date and time for its listing, which debug records copy."""
    data, count = re.subn(rb"[ 0-3]\d-[A-Z][a-z]{2}-\d{4} \d\d:\d\d:\d\d", b" 9-Sep-1999 11:22:33", data)
    assert count == 1
    return data


def cmn_field(release: str, data: bytes, field: str) -> int:
    """Return where FIELD lies in the request DATA, whose first two bytes give its header's length."""
    size, = unpack_from("<H", data)
    sizes = RELEASES[release].windows_size, RELEASES[release].host_size
    assert size in sizes, (release, hex(size))
    layout = 2 if size == sizes[1] else 0 if release == "10" else 1
    return 2 + CMN_FIELDS[field][layout]


def temp_paths(work: Path, data: bytes, *suffixes: str) -> dict[str, Path]:
    """Return the tmp files that the request DATA names with one of SUFFIXES, by suffix."""
    names = re.findall(rb"tmp[/\\][^\\/\0]+?\.(?:" + "|".join(suffixes).encode() + rb")", data)
    return {name[-3:].decode(): work / name.decode().replace("\\", "/") for name in names}


class Constant:
    """SHCGEN's streams for `int f(void) { return VALUE; }` with -cpu=sh2, as the originals write them. Its
    records stay apart, since SHCPEP's test builds SHCPEP's expected outputs from them."""

    def __init__(self, release: str, value: int) -> None:
        self.release = release
        self.value = value
        self.entry = 230 if release == "10" else 232
        self.end = self.entry + 2
        # From R03 on, a FUNCTION record gives its symbol's type, 0x48 for f. It also gives the number of calls
        # f makes, here 0.
        from_r03 = RELEASES[release].number >= 5103
        symbols = b"\x06"
        if release == "10":
            for number, name in [(215, b"_builtin_frchg"), (216, b"_builtin_fschg")]:
                symbols += pack("<BH6xB", 0xCB, number, len(name)) + name + b"\0\xff"
        symbols += pack("<BH", 0x8C, self.entry) + (b"\x48" if from_r03 else b"")
        symbols += pack("<19xI", 1) + b"\x01f" + pack("<I23xBB", 1, 0, 0xFF) + (pack("<H", 0) if from_r03 else b"")
        self.symbols = symbols + pack("<BHH32xBH", 14, 1, 2 if release == "10" else 0, 13, self.end)

        self.program = pack("<BH", 12, 1)
        self.line = pack("<BHHB", 0x1D, 1, 1, 0)
        enter = pack("<BHI", 0x1B, self.entry, 0) + pack("<BHH", 0x20, 1, 1)
        self.body = enter + self.line + pack("<BHHB", 0x1D, 1, 1, 9)
        self.movi = pack("<BHHI", 0x2A, 1, 1, 1)
        self.immediate = pack("<2xBII", 7, value & 0xFFFFFFFF, 0)
        self.leave = pack("<BHH", 0x21, 1, 1)
        # SHCGEN leaves the RETURN and the exit label for SHCPEP.
        ret = pack("<BHHIH", 0x22, 1, 1, 1, self.end)
        exit_label = pack("<BHI", 0x18, self.end, 0)
        self.asa = pack("<BHHI", 0x81, self.entry, 1, 0) + pack("<BHHI", 2, self.end, 1, 72) + self.symbols
        self.sua = (self.program + self.line + self.body + self.movi + b"\x02" + self.immediate + ret + self.line
                    + exit_label + self.leave)

    def after_shcgen(self, data: bytes) -> bytearray:
        """Return the request DATA with the counts and the phase that SHCGEN leaves for f."""
        data = bytearray(data)
        pack_into("<I", data, cmn_field(self.release, data, "label_count"), self.end)
        pack_into("<I", data, cmn_field(self.release, data, "aux_count"), 1)
        pack_into("<I", data, cmn_field(self.release, data, "phase_mode"), CMN_GEN)
        return data
