"""Run a single release, from individual C routines through complete pipelines."""

from pathlib import Path
import os
import subprocess
import sys
import tempfile

from asmsh import cli as asmsh
from cnvs import cli as cnvs
from lnk import cli as lnk
from shc import cli as shc
from shcasm import cli as shcasm
from shcfrt import cli as shcfrt
from shcgen import cli as shcgen
from shcmdl import cli as shcmdl
from shcpep import cli as shcpep
from shcprep import cli as shcprep
from shcprm import cli as shcprm


def check(build: Path) -> None:
    release = "26" if build.name in ("saturn", "sf3") else build.name[1:]
    if release in ("26", "28", "31", "32"):
        shc.check(build)
        shcprm.check(build)
    if release != "10":
        shcprep.check(build, release)
    shcfrt.check(build, release)
    shcmdl.check(build, release)
    shcgen.check(build, release)
    with tempfile.TemporaryDirectory() as tmp:
        shcpep.check(build, release, Path(tmp))
    shcasm.check(build, release)
    if release in ("31", "32"):
        shcprep.check_driver(build, release)
        shcfrt.check_driver(build, release)
        shcgen.check_driver(build, release)
    if release in ("10", "26", "31", "32", "03"):
        asmsh.check(build)
        lnk.check(build)
        cnvs.check(build)


if __name__ == "__main__":
    target = Path(sys.argv[1]).resolve()
    if target.name in ("saturn", "sf3"):
        os.environ["SHC_PROFILE"] = "r26"
    for executable in sys.argv[2:]:
        with tempfile.TemporaryDirectory() as work:
            subprocess.run([Path(executable).resolve()], cwd=work, check=True, timeout=60)
    check(target)
