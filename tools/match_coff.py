"""Link a single i386 COFF function at its original PE address."""

from bisect import bisect_left
from dataclasses import dataclass
from struct import iter_unpack, pack_into, unpack_from

from pe import Image

DIR32 = 6
REL32 = 20


class Executable(Image):
    """The PE loader rebases each four-byte HIGHLOW field, except in fixed images."""

    def __init__(self, data):
        super().__init__(data)
        header, = unpack_from('<I', data, 60)
        flags, = unpack_from('<H', data, header + 22)
        self.fixed = bool(flags & 1)
        rva, size = unpack_from('<II', data, header + 24 + 96 + 5 * 8)
        table = self.read(self.base + rva, size) if size else b''
        sites = []
        pos = 0
        while pos < size:
            page, length = unpack_from('<II', table, pos)
            if length < 8 or pos + length > size or length % 2:
                raise ValueError('invalid PE relocation block')
            for (entry,) in iter_unpack('<H', table[pos + 8:pos + length]):
                if entry >> 12 == 3:
                    sites.append(page + (entry & 4095))
                elif entry >> 12:
                    raise ValueError('unsupported PE relocation')
            pos += length
        self.sites = sorted(sites)

    def relocations(self, start, size):
        first = bisect_left(self.sites, start - 3)
        last = bisect_left(self.sites, start + size)
        return self.sites[first:last]


@dataclass
class Symbol:
    name: str
    offset: int
    section: int
    kind: int


class Object:
    """MSVC emits a section per function under /Gy. /Od can share one."""

    def __init__(self, data):
        machine, count, symbols, total, extra = unpack_from('<HH4xIIH', data)
        if machine != 0x14c or extra:
            raise ValueError('expected an i386 object')
        self.sections = {}
        for i in range(count):
            name, size, pos, rel, n = unpack_from('<8s8xIII4xH', data, 20 + 40 * i)
            if pos + size > len(data) or rel + 10 * n > len(data):
                raise ValueError('truncated COFF section')
            records = list(iter_unpack('<IIH', data[rel:rel + 10 * n]))
            # VC6 can put the empty string in a one-byte BSS section.
            self.sections[i + 1] = name, data[pos:pos + size] if pos else bytes(size), records

        self.symbols = {}
        strings = symbols + 18 * total
        index = 0
        while index < total:
            raw, offset, section, kind, aux = unpack_from('<8sIhHxB', data, symbols + index * 18)
            if raw[:4] == bytes(4):
                pos = strings + int.from_bytes(raw[4:], 'little')
                raw = data[pos:data.index(b'\0', pos)]
            name = raw.rstrip(b'\0').decode('latin-1')
            self.symbols[index] = Symbol(name, offset, section, kind)
            index += 1 + aux

    def function(self, fn):
        matches = [s for s in self.symbols.values() if s.name == '_' + fn.name and s.section > 0]
        if len(matches) != 1:
            raise ValueError(f'expected one definition, got {len(matches)}')
        symbol = matches[0]
        name, code, records = self.sections[symbol.section]
        if not name.startswith(b'.text'):
            raise ValueError('expected a text section')
        start = symbol.offset
        end = min((s.offset for s in self.symbols.values() if s.section == symbol.section
                   and s.kind == 0x20 and s.offset > start), default=len(code))
        if end - start < fn.size or any(b not in (0, 0x90, 0xcc) for b in code[start + fn.size:end]):
            raise ValueError(f'expected {fn.size} bytes, found {end - start} including padding')
        return symbol, bytearray(code[start:start + fn.size]), [
            (site - start, self.symbols[key], kind)
            for site, key, kind in records if start <= site < end
        ]

    def literal(self, symbol):
        _, data, _ = self.sections[symbol.section]
        return data[symbol.offset:data.index(b'\0', symbol.offset) + 1]

    def compare(self, fn, image, bindings):
        """Apply each relocation, then check both the bytes and loader fixups."""
        symbol, body, records = self.function(fn)
        address = image.base + fn.start
        expected = image.read(address, fn.size)
        sites = []
        for offset, dest, kind in records:
            if offset + 4 > fn.size:
                raise ValueError(f'relocation exceeds function at +{offset:#x}')
            addend, = unpack_from('<i', body, offset)
            if dest.name.startswith(('??_C@', '$SG')):
                # The linker pools identical strings. Compare the bytes
                # at the target address, including the terminator.
                data = self.literal(dest)
                va = image.u32(address + offset) - addend
                empty = data == bytes(1) and image.zero_filled(va)
                if not empty and image.read(va, len(data)) != data:
                    raise ValueError(f'literal differs at +{offset:#x}')
                target = va - image.base
            elif fn.name + '/' + dest.name in bindings:
                target = bindings[fn.name + '/' + dest.name]
            elif dest.name in bindings:
                target = bindings[dest.name]
            elif dest.section == symbol.section and 0 <= dest.offset - symbol.offset < fn.size:
                target = fn.start + dest.offset - symbol.offset
            else:
                raise ValueError(f'unknown {dest.name} in relocation at +{offset:#x}')

            if kind == DIR32:
                value = image.base + target + addend
                sites.append(fn.start + offset)
            elif kind == REL32:
                value = target + addend - (fn.start + offset + 4)
            else:
                raise ValueError(f'unsupported COFF relocation {kind}')
            pack_into('<I', body, offset, value & 0xffffffff)

        if not image.fixed and sorted(sites) != image.relocations(fn.start, fn.size):
            raise ValueError('COFF addresses disagree with PE base relocations')
        if body != expected:
            i = next(i for i, (a, b) in enumerate(zip(body, expected)) if a != b)
            raise ValueError(f'+{i:#x} expected {expected[i]:02x}, got {body[i]:02x}')
