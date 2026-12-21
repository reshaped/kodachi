"""Look up a Windows function or rebuild and compare it with the original."""

import argparse
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile

import extract
import vc4_names
from match_coff import Executable, Object

ROOT = Path(__file__).resolve().parents[1]
MAPS = ROOT / 'config' / 'match'
DEFINES = {
    '10': '10', '26': '', '28': '28', '31': '31', '32': '32',
    '01': '32 01', '01b': '32 03 01', '03': '32 03',
    '04': '32 03 08 04', '08': '32 03 08', '11': '32 03 08 11',
    '13': '32 03 08 11 13',
}


@dataclass(frozen=True)
class Recipe:
    source: str
    compiler: str
    variant: str
    optimization: str
    included: bool

    @classmethod
    def parse(cls, source, tag):
        """Decode a recipe separately from the target it builds."""
        compiler, variant = tag.split('r')
        included = variant.endswith('+')
        variant = variant.removesuffix('+')
        opt = '/Od' if variant.endswith('d') else '/O2'
        variant = variant.removesuffix('d')
        if compiler not in ('40', '41', '42', '50', '60') or variant not in DEFINES:
            raise ValueError(f'invalid recipe {tag}')
        return cls(source, 'vc' + compiler, variant, opt, included)

    @property
    def flags(self):
        defines = [f'/DSHC_R{n}' for n in DEFINES[self.variant].split()]
        return ['/nologo', '/c', '/TC', '/W3', self.optimization, *defines]


@dataclass(frozen=True)
class Function:
    name: str
    start: int
    size: int
    recipe: Recipe


class Program:
    """All distinct builds of one program, indexed by target release."""

    def __init__(self, program):
        self.name = program
        self.functions = defaultdict(dict)
        self.symbols = defaultdict(dict)
        self.names = defaultdict(list)
        self.old_style = set()
        path = MAPS / f'{program}.txt'
        section = source = None
        for line, text in enumerate(path.read_text().splitlines(), 1):
            fields = text.split()
            if not fields:
                continue
            key, *values = fields
            if key.startswith('['):
                section, columns = key, values
                if section not in ('[functions]', '[symbols]', '[names]') or len(set(columns)) != len(columns):
                    raise ValueError(f'{path}:{line} invalid header')
                source = None
                continue
            if not section:
                raise ValueError(f'{path}:{line} expected a section')
            if not values:
                source = key
                continue
            if section != '[symbols]' and not source:
                raise ValueError(f'{path}:{line} missing source')
            if len(values) != len(columns):
                raise ValueError(f'{path}:{line} needs {len(columns)} entries')
            cells = {col: v for col, v in zip(columns, values) if v != '-'}
            if section == '[names]':
                counts = {col: int(v) for col, v in cells.items()}
                self.names[source].append((line, key, counts))
                continue
            if section == '[functions]' and key.endswith('()'):
                key = key[:-2]
                self.old_style.add(key)
            for target, value in cells.items():
                if section == '[functions]':
                    address, size, tag = value.split(':')
                    fn = Function(key, int(address, 16), int(size), Recipe.parse(source, tag))
                    if key in self.functions[target] or fn.size <= 0:
                        raise ValueError(f'{path}:{line} invalid function {target}/{key}')
                    self.functions[target][key] = fn
                    self.symbols[target]['_' + key] = fn.start
                else:
                    # Incremental links call through a thunk. The symbol then
                    # names the thunk while the function still names the body.
                    self.symbols[target][key] = int(value, 16)

    def stage(self, folder, generated):
        shutil.copytree(ROOT / 'src' / self.name, folder)
        # Each distinct include costs a name in VC4. Expand recovered data in
        # place so the extraction boundary cannot affect register selection.
        includes = re.compile(rf'^#include "({self.name}/[^"]+)"', re.M)

        def expand(include):
            source = generated / include[1]
            return source.read_text() if source.is_file() else include[0]

        for path in folder.rglob('*'):
            if path.suffix not in ('.c', '.h', '.inc'):
                continue
            original = path.read_text()
            text = vc4_names.restore(original, self.old_style, path.suffix == '.h')
            text = includes.sub(expand, text)
            if text != original:
                path.write_text(text)

        for source, entries in self.names.items():
            vc4_names.insert(folder / source, entries)


def build(recipe, folder, msvc, loader, work, generated):
    """Compile one translation unit in its own directory for VC's temporary files."""
    root = (msvc / recipe.compiler).resolve()
    driver = next((root / d / 'CL.EXE' for d in ('Bin', 'bin', '') if (root / d / 'CL.EXE').is_file()), None)
    if driver is None:
        raise ValueError(f'CL.EXE not found under {root}')
    include = root / 'include' if (root / 'include').exists() else root / 'Include'
    env = dict(PATH=os.environ['PATH'], INCLUDE=str(include), CL='', LIB='', LINK='')
    source = os.path.relpath(folder / recipe.source, work)
    includes = [ROOT / 'src/common', folder / 'include', generated]
    work.mkdir(parents=True)
    if recipe.included:
        # One R10 LNK function needs an extra include. Its name precedes
        # every header declaration in the translation unit.
        (work / 'unit.c').write_text(f'#include "{source}"\n')
        source = 'unit.c'
    command = [*loader, str(driver), *recipe.flags, *(f'/I{x}' for x in includes), '/Founit.obj', source]
    result = subprocess.run(command, cwd=work, env=env, capture_output=True)
    if result.returncode:
        raise ValueError((result.stdout + result.stderr).decode(errors='replace').strip())
    return (work / 'unit.obj').read_bytes()


def targets(versions, release, program):
    """Select release files, including the ones shared across releases."""
    for revision, (version, files) in versions.items():
        if release not in ('all', revision):
            continue
        for name, digest in files.items():
            if not name.endswith('.exe') or program and program != name[:-4]:
                continue
            yield revision, version, name, digest


def describe(revision, program, fn):
    recipe = fn.recipe
    number = recipe.variant[:2]
    family = '50' if number in ('10', '26', '28', '31', '32') else '51'
    print(f'{revision} {program}.exe  {fn.name}')
    print(f'src/{program}/{recipe.source}' + (' (included)' if recipe.included else ''))
    print(f'RVA 0x{fn.start:05x}  {fn.size} bytes')
    print(f'{recipe.compiler}  SHC_RELEASE={family}{number}  {" ".join(recipe.flags)}')


def verify(args, pool, program, revision, functions, image, work):
    groups = defaultdict(list)
    for fn in functions:
        groups[fn.recipe].append(fn)
    folder = work / revision / 'src' / program.name
    generated = work / revision / 'include'
    program.stage(folder, generated)
    loader = [args.loader] if args.loader else []

    def check(job):
        n, recipe = job
        unit = work / revision / program.name / str(n)
        try:
            obj = Object(build(recipe, folder, args.msvc, loader, unit, generated))
            for fn in groups[recipe]:
                try:
                    obj.compare(fn, image, program.symbols[revision])
                except ValueError as error:
                    raise ValueError(f'{fn.name} at {fn.start:#x} {error}') from error
        except ValueError as error:
            raise ValueError(f'{revision}/{program.name}/{recipe.source} {error}') from error

    for _ in pool.map(check, enumerate(groups)):
        pass


def run(args, versions):
    selection = list(targets(versions, args.release, args.program))
    if not selection:
        raise ValueError(f'unknown program {args.program!r} for {args.release}')
    names = {name for _, _, name, _ in selection}
    programs = {name: Program(name[:-4]) for name in names}
    # Identical executables use one map. Still hash every file the user supplied.
    maps = {versions[r][1][name]: r for name, p in programs.items() for r in p.functions}
    if not args.msvc:
        _, _, name, digest = selection[0]
        program = programs[name]
        fn = program.functions[maps[digest]].get(args.function)
        if not fn:
            raise ValueError(f'no {args.function} in {name} for {args.release}')
        describe(args.release, program.name, fn)
        return

    attempted = {}
    failures = []
    total = 0
    with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(args.jobs) as pool:
        work = Path(tmp)
        for revision, (version, _) in versions.items():
            wanted = {name: d for r, _, name, d in selection if revision == r}
            if not wanted:
                continue
            files = extract.originals(args.shc, version, wanted)
            for name, data in files.items():
                digest = wanted[name]
                target = maps[digest]
                program = programs[name]
                label = f'{revision}/{name}'
                if digest in attempted:
                    first = attempted[digest]
                    if first in failures:
                        failures.append(label)
                    print(f'{label} shares the image in {first}')
                    continue
                attempted[digest] = label
                rows = program.functions[target]
                if args.function and args.function not in rows:
                    raise ValueError(f'no {args.function} in {name} for {revision}')
                functions = [rows[args.function]] if args.function else rows.values()
                extract.generate(target, {name: data}, work / target)
                try:
                    verify(args, pool, program, target, functions, Executable(data), work)
                except ValueError as error:
                    print(error, file=sys.stderr, flush=True)
                    failures.append(label)
                    continue
                print(f'{revision} {name:<12} {len(functions):4} matched', flush=True)
                total += len(functions)
        if failures:
            raise ValueError('mismatches in ' + ', '.join(failures))
        if len(selection) > 1:
            print(f'{total:,} functions across {len(attempted)} images, {len(selection)} release files')


def main():
    versions = extract.releases()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('release', choices=[*versions, 'all'])
    parser.add_argument('program', nargs='?', help='program name without .exe, such as shc')
    parser.add_argument('function', nargs='?', help='function name from the program map')
    parser.add_argument('--msvc', type=Path, help='recompile with the Visual C++ installations under this path')
    parser.add_argument('--loader', help='Windows executable loader')
    parser.add_argument('--shc', type=Path, help='local SHC archive or directory instead of downloading')
    parser.add_argument('-j', '--jobs', type=int, default=4, help='maximum concurrent compilations (default: %(default)s)')
    args = parser.parse_args()
    if args.loader:
        loader = shutil.which(args.loader)
        if not loader:
            parser.error(f'cannot find loader {args.loader}')
        args.loader = str(Path(loader).resolve())
    if args.function and args.release == 'all':
        parser.error('choose one release to look up a function')
    if not args.msvc and not args.function:
        parser.error('specify a function or use --msvc to check the build')
    try:
        run(args, versions)
    except (ValueError, OSError, tarfile.TarError, EOFError) as error:
        sys.exit(str(error))


if __name__ == '__main__':
    main()
