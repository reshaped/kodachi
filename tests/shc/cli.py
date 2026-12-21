"""Run the native SHC with the native SHCPRM and SHCTIL as its stages, and a script in each other stage's place."""

from __future__ import annotations

from pathlib import Path
import subprocess
import tempfile

from data import banner, messages, parameter_message

STAGES = ("shcprep", "shcfrt", "shcppfrt", "shcmdl", "shcgen", "shcpep", "shcasm")

# The value SHC_TIL_ALL_STAGES_RAN gives SHCTIL's flag word, in decimal.
ALL_STAGES_RAN = "65536"


def stage_script(name: str, code: int) -> str:
    """Return a stage that records its name and arguments in stages.txt, and exits with CODE."""
    return f'#!/bin/sh\nprintf "%s\\n" "{name} $*" >> stages.txt\nexit {code}\n'


def til_script(til: Path) -> str:
    """Return a SHCTIL that keeps a copy of its command file as til.txt, then runs TIL. The driver names
    the file with a backslash before its name, which the native build reads as a slash."""
    return f'#!/bin/sh\ncp "$(printf %s "$1" | tr "\\\\\\\\" /)" til.txt\nexec "{til}" "$@"\n'


def run(build: Path, args: list[str], codes: dict[str, int] | None = None
        ) -> tuple[int, str, list[str], list[str], list[str]]:
    """Return the exit status, what stdout got, each stage's line, SHCTIL's command file and what is left
    in the temporary directory. CODES gives a stage's exit code, 1 by default."""
    with tempfile.TemporaryDirectory(prefix="shc-cli-") as temp:
        cwd = Path(temp)
        lib = cwd / "lib"
        for name in ("lib", "tmp"):
            (cwd / name).mkdir()
        for source in (arg for arg in args if arg.endswith(".c")):
            (cwd / source).write_text("int x;\n")
        (lib / "shcprm.exe").symlink_to((build / "shcprm").resolve())
        (lib / "shctil.exe").write_text(til_script((build / "shctil").resolve()))
        (lib / "shctil.exe").chmod(0o755)
        for name in STAGES:
            (lib / f"{name}.exe").write_text(stage_script(name, (codes or {}).get(name, 1)))
            (lib / f"{name}.exe").chmod(0o755)
        # R31 and R32 limit directory names to 111 bytes.
        done = subprocess.run([(build / "shc").resolve(), *args], cwd=cwd, capture_output=True,
                              timeout=30, env={"SHC_LIB": "lib/", "SHC_TMP": "tmp/", "PATH": "/usr/bin:/bin"})
        stages = cwd / "stages.txt"
        til = cwd / "til.txt"
        return (done.returncode, done.stdout.decode("latin-1"),
                stages.read_text().splitlines() if stages.exists() else [],
                til.read_text().splitlines() if til.exists() else [],
                sorted(path.name for path in (cwd / "tmp").iterdir()))


def check(build: Path) -> None:
    title = banner(build)[0].replace(" ", "_")

    # Each stage gets the one request SHCPRM wrote. An optimized request runs SHCPEP before SHCASM.
    status, out, stages, til, left = run(build, ["a.c"])
    assert status == 0 and not left, (status, out, left)
    request = stages[0].split()[1]
    assert stages == [f"{name} {request}" for name in ("shcfrt", "shcmdl", "shcgen", "shcpep", "shcasm")], stages
    # SHCTIL's command file holds a count, then its own path, the request, the flag word and the banner.
    assert til[2:5] == [request, ALL_STAGES_RAN, title] and int(til[0]) == len(til) - 1, til
    # No front end ran, so the request names no source, and SHCTIL reports no object.
    assert messages(build, "shctil")["g_str_status_not_created"] in out, out

    status, out, stages, til, left = run(build, ["a.c", "-optimize=0"])
    assert status == 0 and [line.split()[0] for line in stages] == ["shcfrt", "shcmdl", "shcgen", "shcasm"], stages

    # Each source is a request of its own, compiled to the end before the next starts.
    status, out, stages, til, left = run(build, ["a.c", "b.c"])
    first, second = stages[0].split()[1], stages[5].split()[1]
    assert status == 0 and len(stages) == 10 and first != second and not left, (status, stages, left)

    # A stage's exit code is its status * 2 + 1. A status of 3, an error, ends the request's stages, but
    # SHCTIL still runs, without the flag that every stage ran.
    status, out, stages, til, left = run(build, ["a.c"], {"shcfrt": 7})
    assert status == 1 and [line.split()[0] for line in stages] == ["shcfrt"] and not left, (status, stages)
    assert til[3] == "0", til

    # A request SHCPRM refuses runs no stage, and the driver exits with SHCPRM's failure.
    status, out, stages, til, left = run(build, ["a.c", "-bogus"])
    assert status == 1 and not stages and not til and not left, (status, stages, til, left)
    assert parameter_message(build, 3305) + '"bogus"' in out, out

    # Kept files take the source's name, and one of 126 bytes leaves their extensions no room. The report
    # of that ends in the code that keeps the files, which must not try again.
    status, out, stages, til, left = run(build, ["x" * 124 + ".c", "-extra=cnt=4"])
    assert status == 1 and out.count("3300" + messages(build, "shc")["s_msg_open_failed"]) == 1, (status, out[-300:])
