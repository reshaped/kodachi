"""Run the native SHCPRM as the driver does, with all files confined to a scratch directory."""

from __future__ import annotations

from pathlib import Path
import subprocess
import tempfile

from data import banner as driver_banner, parameter_message

C_DRIVER, CPP_DRIVER = "_shc_", "_shcplusplus_"


def exit_code(status: int) -> int:
    """Return the exit code SHC_STAGE_EXIT_CODE gives a run's status."""
    return status * 2 + 1


# A clean run, SHC_STAGE_STATUS_WARNING, SHC_STAGE_STATUS_FATAL and SHCPRM_STATUS_HELP.
OK, WARNING, FATAL, HELP = (exit_code(status) for status in (0, 2, 4, 0x20))


def run(binary: Path, banner: tuple[str, str], args: list[str], driver: str = C_DRIVER,
        files: dict[str, str] | None = None) -> tuple[int, str, list[bytes]]:
    """Return the exit status, what stdout got, and each .cmn file the list file names. FILES gives the
    text of each file to put beside a.c and b.c."""
    with tempfile.TemporaryDirectory(prefix="shcprm-cli-") as temp:
        cwd = Path(temp)
        for name in ("lib", "tmp"):
            (cwd / name).mkdir()
        for name in ("a.c", "b.c"):
            (cwd / name).write_text("int x;\n")
        for name, text in (files or {}).items():
            (cwd / name).write_text(text)
        # The driver's response file: a count, then the new argv, with each space of the banner as '_'.
        argv = ["shcprm", "list.txt", driver, *(line.replace(" ", "_") for line in banner), *args]
        (cwd / "resp.txt").write_text("".join(f"{line}\n" for line in [len(argv), *argv]))
        # R31 and R32 limit directory names to 111 bytes.
        done = subprocess.run([binary.resolve(), "resp.txt"], cwd=cwd, capture_output=True, timeout=30,
                              env={"SHC_LIB": "lib", "SHC_TMP": "tmp", "SHCPP_LIB": "lib", "SHCPP_TMP": "tmp"})
        listed = (cwd / "list.txt").read_text().split()
        return (done.returncode, done.stdout.decode("latin-1"),
                [(cwd / name.replace("\\", "/")).read_bytes() for name in listed])


def check(build: Path) -> None:
    binary = build / "shcprm"
    banner = driver_banner(build)
    invalid = parameter_message(build, 3305)

    status, out, requests = run(binary, banner, ["a.c"])
    assert status == OK and not out and len(requests) == 1, (status, out)
    # The request holds its source and default object, the defines of the default CPU and byte order, and
    # the library directory.
    for text in (b"a.c\0", b"a.obj\0", b"_SH1\0", b"_BIG\0", b"lib\\\0"):
        assert text in requests[0], text

    status, out, requests = run(binary, banner, ["a.c", "b.c", "-debug"])
    assert status == OK and len(requests) == 2 and b"b.c\0" in requests[1], (status, out)

    status, out, requests = run(binary, banner, ["a.c", "-help", "b.c"])
    assert status == HELP and not requests, (status, out)

    status, out, requests = run(binary, banner, ["a.c", "-bogus"])
    assert status == FATAL and invalid + '"bogus"' in out and not requests, (status, out)

    # An option name need only start as its row's does: -showxyz is -show.
    status, out, requests = run(binary, banner, ["a.c", "-showxyz=source"])
    assert status == OK and not out and len(requests) == 1, (status, out)

    status, out, requests = run(binary, banner, ["nosuch.c"])
    assert status == FATAL and parameter_message(build, 3019) + '"nosuch.c"' in out, (status, out)

    # Only the last pass's warnings reach the exit status.
    twice = parameter_message(build, 1300)
    status, out, requests = run(binary, banner, ["a.c", "-debug", "-debug"])
    assert status == WARNING and twice in out and len(requests) == 1, (status, out)
    status, out, requests = run(binary, banner, ["a.c", "-debug", "-debug", "b.c"])
    assert status == OK and twice in out and len(requests) == 2, (status, out)

    # A subcommand file's text takes the option's place in the line.
    status, out, requests = run(binary, banner, ["-subcommand=opts.sub", "b.c"], files={"opts.sub": "a.c\n-debug\n"})
    assert status == OK and len(requests) == 2 and b"a.c\0" in requests[0], (status, out)
    # -ws takes the rest of the line as its file's name, and the line ends with a space. The file is the
    # one named without it, as Windows opens it.
    both = {"opts.sub": "a.c -debug\n", "opts.sub ": "b.c\n"}
    status, out, requests = run(binary, banner, ["-ws=opts.sub"], files=both)
    assert status == OK and len(requests) == 1 and b"a.c\0" in requests[0], (status, out)
    status, out, requests = run(binary, banner, ["-ws=nosuch.sub"])
    assert status == FATAL and invalid + '"nosuch.sub "' in out, (status, out)
    status, out, requests = run(binary, banner, ["a.c", "-ws=opts.sub"], files=both)
    assert status == FATAL and invalid in out, (status, out)

    status, out, requests = run(binary, ("different version", banner[1]), ["a.c"])
    assert status == FATAL and parameter_message(build, 3307) in out, (status, out)

    # R26 and R28 accept the prefix "sh2". R31 recognizes the full CPU name.
    status, out, requests = run(binary, banner, ["a.c", "-cpu=sh2e"])
    assert status == OK and not out and len(requests) == 1, (status, out)
    if build.name in ("r26", "r28", "saturn", "sf3"):
        assert b"_SH2\0" in requests[0]
        status, out, requests = run(binary, banner, ["a.c", "-lang=c"])
        assert status == FATAL and invalid in out, (status, out)
    else:
        assert b"_SH2E\0" in requests[0]
        # From R31 on, -lang belongs to the C driver.
        status, out, requests = run(binary, banner, ["a.c", "-lang=cpp"])
        assert status == OK and len(requests) == 1, (status, out)
        status, out, requests = run(binary, banner, ["a.c", "-lang=c"], CPP_DRIVER)
        assert status == FATAL and invalid in out, (status, out)
