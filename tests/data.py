"""Use the imported copy of a release's text for exact console checks."""

from ast import literal_eval
from functools import cache
from pathlib import Path
import re


@cache
def messages(build: Path, program: str) -> dict[str, str]:
    source = (build / "include" / program / "messages.inc").read_text("ascii")
    return {name: literal_eval(text) for name, text in re.findall(r'char (\w+)\[\] = (".*");', source)}


def banner(build: Path) -> tuple[str, str]:
    driver = messages(build, "shc")
    return driver["g_shc_version_str"], driver["g_shc_copyright_str"]


@cache
def labels(build: Path, program: str) -> dict[str, str]:
    source = (build / "include" / program / "text.h").read_text("ascii")
    return {name: literal_eval(text) for name, text in re.findall(r'#define TEXT_(\w+) (".*")', source)}


def catalog(build: Path, program: str) -> dict[int, str]:
    """Look up a diagnostic by code. LNK's unnumbered notices use their slot."""
    source = (build / "include" / program / "messages.inc").read_text("ascii")
    result = {}
    for slot, (key, literal) in enumerate(re.findall(r'(?:\{(\d+), )?(".*")', source)):
        text = literal_eval(literal)
        if program == "asmsh":
            code = int(key)
        else:
            match = re.match(r"\*\* (\d+) ", text)
            code = int(match[1]) if match else slot
        result[code] = text
    return result


@cache
def parameter_message(build: Path, code: int) -> str:
    """The text after SHCPRM's message code precedes any offending argument."""
    tables = (build / "include/shcprm/tables.inc").read_text("ascii")
    entries = tables.split("g_error_table[] = {", 1)[1].split("};", 1)[0]
    row = next(line for line in entries.splitlines() if line.strip().startswith(f"{{{code},"))
    fields = literal_eval(row[row.index("{") + 1:row.index("}")])
    return str(code) + fields[4]
