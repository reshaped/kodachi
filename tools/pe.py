"""Read file-backed addresses in a 32-bit SHC executable."""

import struct


class Image:
    """Read by virtual address, including the image base stored in pointers."""

    def __init__(self, data):
        self.data = data
        if len(data) < 64 or data[:2] != b'MZ':
            raise ValueError('missing DOS header')
        pe, = struct.unpack_from('<I', data, 60)
        if pe + 24 > len(data) or data[pe:pe + 6] != b'PE\0\0L\x01':
            raise ValueError('expected an x86 executable')
        count, = struct.unpack_from('<H', data, pe + 6)
        size, = struct.unpack_from('<H', data, pe + 20)
        header = pe + 24
        table = header + size
        if size < 32 or not count or table + count * 40 > len(data):
            raise ValueError('truncated PE header or section table')
        if data[header:header + 2] != b'\x0b\x01':
            raise ValueError('expected PE32')
        self.base, = struct.unpack_from('<I', data, header + 28)
        self.sections = []
        self.zeros = []
        for i in range(count):
            length, rva, size, start = struct.unpack_from('<4I', data, table + i * 40 + 8)
            if size > len(data) - start:
                raise ValueError(f'section {i + 1} extends past the file')
            # The loader zero-fills a short section. A table must have bytes on disk.
            end = self.base + rva + min(size, length or size)
            self.sections.append((self.base + rva, end, start))
            if length > size:
                self.zeros.append((end, self.base + rva + length))

    def zero_filled(self, va):
        return any(first <= va < end for first, end in self.zeros)

    def _span(self, va):
        for first, end, start in self.sections:
            if first <= va < end:
                return start + va - first, end - va
        raise ValueError(f'no file data at {va:#x}')

    def offset(self, va):
        return self._span(va)[0]

    def read(self, va, size):
        at, left = self._span(va)
        if not 0 <= size <= left:
            raise ValueError(f'{size} bytes at {va:#x} cross a section boundary')
        return self.data[at:at + size]

    def u32(self, va):
        return int.from_bytes(self.read(va, 4), 'little')

    def cstring(self, va):
        at, left = self._span(va)
        end = self.data.find(b'\0', at, at + left)
        if end < 0:
            raise ValueError(f'unterminated string at {va:#x}')
        return self.data[at:end]


def quote(data):
    """An ASCII C literal. Three octal digits keep an adjacent digit out of the escape."""
    return '"' + ''.join(chr(b) if 32 <= b <= 126 and b not in b'"?\\' else f'\\{b:03o}'
                         for b in data) + '"'


def addresses(path, program, release, base):
    """Resolve a program's named RVAs for one release. A dash marks an absent symbol."""
    header, *rows = path.read_text().splitlines()
    columns = header.split()
    if columns[0] != 'RVA' or columns.count(release) != 1:
        raise ValueError(f'{path}: expected a single column for {release}')
    index = columns.index(release)
    active = False
    seen = set()
    result = {}
    for row in rows:
        if row.startswith('['):
            active = row == f'[{program}]'
        elif active and row.strip():
            fields = row.split()
            if len(fields) != len(columns) or fields[0] in seen:
                raise ValueError(f'{path}: invalid or repeated row for {fields[0]}')
            seen.add(fields[0])
            if fields[index] != '-':
                result[fields[0]] = base + int(fields[index], 16)
    if not result:
        raise ValueError(f'{path}: no symbols for {program} in {release}')
    return result
