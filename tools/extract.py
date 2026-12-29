"""Build one release's private C initializers from its original executables."""

import argparse
import hashlib
import re
import sys
import tarfile
from http.client import HTTPException
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.request import urlopen

from pe import Image


ROOT = Path(__file__).resolve().parents[1]
SUMS = ROOT / 'config' / 'SHA256SUMS'
ARCHIVES = ROOT / 'config' / 'archives.sha256'
DOWNLOAD = 'https://github.com/decompme/compilers/releases/download/compilers'


def releases():
    """Index the supported releases by the revision used on the make command line."""
    result = {}
    for row in SUMS.read_text().splitlines():
        digest, path = row.split()
        version, name = path.split('/')
        result.setdefault(version, {})[name] = digest
    return {version[-3:]: (version, files) for version, files in result.items()}


def fetch(archive):
    """Only a complete, verified download may appear under the archive name."""
    hashes = {name: digest for digest, name in map(str.split, ARCHIVES.read_text().splitlines())}
    if archive.name not in hashes:
        raise ValueError(f'{archive.name}: no SHA-256 in {ARCHIVES}')
    url = f'{DOWNLOAD}/{archive.name}'
    print(f'  FETCH  {url}', file=sys.stderr)
    try:
        with urlopen(url, timeout=30) as response:
            # The largest release is just over 2 MiB.
            data = response.read(4 * 1024 * 1024)
    except (OSError, HTTPException) as error:
        raise ValueError(f'cannot download {archive.name}: {error}') from error
    if hashlib.sha256(data).hexdigest() != hashes[archive.name]:
        raise ValueError(f'{archive.name}: download does not match its SHA-256 in {ARCHIVES}')

    archive.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=archive.parent) as tmp:
        path = Path(tmp) / archive.name
        path.write_bytes(data)
        path.replace(archive)
    return archive


def source_path(root, version, files):
    """An explicit path always stays offline, even when it names an empty directory."""
    base = root or ROOT / 'orig'
    directory = base / version
    archive = base / f'shc-{version}.tar.gz'
    if directory.is_dir():
        return directory
    if archive.is_file() or archive.is_symlink():
        return archive
    if root is not None:
        if root.is_file() or root.is_dir():
            return root
        raise ValueError(f'{root}: expected {archive.name} or a directory of original executables')

    # A loose copy in orig/ takes precedence, even if it is incomplete.
    if base.is_dir() and any(path.name.lower() in files for path in base.iterdir()):
        return base
    return fetch(archive)


def read_files(source, names):
    """Read only the requested files. Never unpack archive paths onto disk."""
    if source.is_dir():
        for path in source.iterdir():
            name = path.name.lower()
            if name in names:
                yield name, path.read_bytes()
    else:
        with tarfile.open(source, 'r:gz') as archive:
            for member in archive:
                name = Path(member.name).name.lower()
                if name in names and member.isfile():
                    yield name, archive.extractfile(member).read()


def originals(root, version, files):
    """Read and validate the entire release before generating any headers."""
    source = source_path(root, version, files)
    result = {}
    for name, data in read_files(source, files):
        if name in result:
            raise ValueError(f'{source}: duplicate {name}')
        if hashlib.sha256(data).hexdigest() != files[name]:
            raise ValueError(f'{source}: {name} does not match its hash for {version} in config/SHA256SUMS')
        result[name] = data
    for name in files:
        if name.endswith('.exe') and name not in result:
            raise ValueError(f'{source}: missing {name} for {version}')
    for prefix in ('shcerr', 'shcpperr'):
        if (prefix + '.off' in result) != (prefix + '.msg' in result):
            raise ValueError(f'{source}: supply both {prefix}.off and {prefix}.msg')
    return result


def generate(release, files, directory):
    import assembler
    import backend
    import frontend
    import messages
    import templates

    for name, data in files.items():
        if not name.endswith('.exe'):
            (directory / name).write_bytes(data)
            continue
        program = name[:-4]
        out = directory / 'include' / program
        out.mkdir(parents=True)
        try:
            image = Image(data)
            if program in ('shc', 'shctil'):
                messages.extract(release, program, image, out)
            elif program in ('shcgen', 'shcpep', 'shcasm'):
                backend.extract(release, program, image, out)
                if program == 'shcgen':
                    templates.extract(release, image, out)
            elif program in ('asmsh', 'lnk', 'cnvs'):
                assembler.extract(release, program, image, out)
            else:
                frontend.extract(release, program, image, out)
        except ValueError as error:
            raise ValueError(f'{release}/{name}: {error}') from error


def install(directory, build):
    """Reconcile this import with the files installed by the previous one."""
    stamp = build / '.import'
    previous = set(stamp.read_text().splitlines()) if stamp.is_file() else set()
    current = set()
    updates = []
    for source in directory.rglob('*'):
        if not source.is_file():
            continue
        name = source.relative_to(directory).as_posix()
        current.add(name)
        dest = build / name
        if not dest.is_file() or dest.read_bytes() != source.read_bytes():
            updates.append((source, dest))
    if not updates and previous == current and stamp.exists():
        return

    # A stale stamp must never direct removal outside the generated files.
    removed = []
    for name in previous - current:
        dest = build / name
        header = re.fullmatch(r'include/\w+/[\w.-]+\.(h|inc)', name)
        catalog = re.fullmatch(r'shc(err|pperr)\.(msg|off)|shchlp\.msg', name)
        if not (header or catalog) or dest.resolve() != build.resolve() / name:
            raise ValueError(f'{stamp}: invalid generated path {name!r}')
        removed.append(dest)

    inventory = directory / '.import'
    inventory.write_text(''.join(name + '\n' for name in sorted(current)))
    # An interrupted install must never leave a successful stamp behind.
    stamp.unlink(missing_ok=True)
    for dest in removed:
        dest.unlink(missing_ok=True)
    for source, dest in updates:
        dest.parent.mkdir(parents=True, exist_ok=True)
        source.replace(dest)
    inventory.replace(stamp)


PROFILES = ('saturn', 'sf3')
R10_TOOLS = ('asmsh.exe', 'lnk.exe')


def profile_originals(root, versions):
    """Pair R26's compiler stages and converter with R10's assembler and linker."""
    v26_version, v26_expected = versions['r26']
    compiler_expected = {k: v for k, v in v26_expected.items() if k not in R10_TOOLS}
    compiler_files = originals(root, v26_version, compiler_expected)

    base = root or ROOT / 'orig'
    tool_release = 'r10'
    if base.is_dir():
        for candidate in ('r10', 'r31', 'r32', 'r03'):
            ver = versions[candidate][0]
            if (base / ver).is_dir() or (base / f'shc-{ver}.tar.gz').exists():
                tool_release = candidate
                break
    tool_version, tool_all = versions[tool_release]
    tool_expected = {k: tool_all[k] for k in R10_TOOLS}
    tool_files = originals(root, tool_version, tool_expected)
    return compiler_files, tool_files


def main():
    versions = releases()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('release', choices=[*versions, *PROFILES])
    parser.add_argument('originals', nargs='?', type=Path, help='local SHC archive or directory instead of downloading')
    parser.add_argument('build', type=Path, help='output directory for this release')
    args = parser.parse_args()
    try:
        if args.release == 'saturn':
            compiler_files, tool_files = profile_originals(args.originals, versions)
            args.build.mkdir(parents=True, exist_ok=True)
            with TemporaryDirectory(dir=args.build) as tmp:
                generate('r26', compiler_files, Path(tmp))
                generate('r10', tool_files, Path(tmp))
                install(Path(tmp), args.build)
        else:
            base_rel = 'r26' if args.release == 'sf3' else args.release
            version, expected = versions[base_rel]
            files = originals(args.originals, version, expected)
            args.build.mkdir(parents=True, exist_ok=True)
            with TemporaryDirectory(dir=args.build) as tmp:
                generate(base_rel, files, Path(tmp))
                install(Path(tmp), args.build)
    except (OSError, ValueError, tarfile.TarError, EOFError) as error:
        raise SystemExit(f'kodachi: {error}') from error


if __name__ == '__main__':
    main()
