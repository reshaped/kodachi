"""Check the tracked checkout without reading local SHC inputs or builds."""

from pathlib import Path
import re
import subprocess


files = subprocess.check_output(['git', 'ls-files', '-z'], text=True).split('\0')[:-1]
generated = set()
for name in files:
    path = Path(name)
    if path.parts[0].lower() in ('orig', 'build', 'msvc'):
        raise SystemExit(f'private directory in Git: {name}')
    if path.suffix.lower() in ('.exe', '.dll', '.msg', '.off', '.obj', '.bin'):
        raise SystemExit(f'original or compiled file in Git: {name}')
    data = path.read_bytes()
    if b'\0' in data or data.startswith((b'MZ', b'PK\x03\x04', b'\x1f\x8b')):
        raise SystemExit(f'binary or archive in Git: {name}')

    # The importer owns "program/file" includes. Relative includes are source.
    if path.parts[0] == 'src' and path.suffix in ('.c', '.h', '.inc'):
        includes = re.findall(r'^\s*#\s*include\s*"(\w+/[\w.]+)"', data.decode(), re.M)
        generated.update(include.lower() for include in includes)

for name in files:
    if '/'.join(name.lower().split('/')[-2:]) in generated:
        raise SystemExit(f'extracted include in Git: {name}')
