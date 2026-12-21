"""Driver diagnostics, listing formats and the listing writer's C++ vocabulary."""

from pathlib import Path
from struct import Struct

from pe import addresses, quote


MAP = Path(__file__).resolve().parents[1] / 'config' / 'messages.txt'


def statistics(image, va):
    """The last two columns can point into the listing writer's scratch space."""
    row = Struct('<IIhhII')
    buffers = {
        7: 'err', 8: 'warn', 9: 'info', 15: 'lines',
        21: 'secsize', 22: 'secsize', 23: 'secsize', 24: 'secsize',
        26: 'totalsize', 32: 'extref', 33: 'extdef', 34: 'intext',
    }

    def text(pointer):
        return quote(image.cstring(pointer)) if pointer else '0'

    lines = ['shctil_stats_row g_stats_rows[SHCTIL_STATS_ROW_COUNT] = {']
    for i, fields in enumerate(row.iter_unpack(image.read(va, 35 * row.size))):
        label, suffix, left, right, mid, value = fields
        if bool(value) != (i in buffers) or bool(mid) != (i == 10 or 21 <= i <= 24):
            raise ValueError(f'unexpected statistics buffer at row {i}')
        title = text(label) if i else 's_stat_title_buf'
        field = 'g_stat_secname_buf' if 21 <= i <= 24 else text(mid)
        number = f'g_stat_{buffers[i]}_buf' if value else '0'
        lines.append(f'    {{{title}, {text(suffix)}, {left}, {right}, {field}, {number}}},')
    return '\n'.join(lines) + '\n};\n'


def demangle(release, image, va):
    """Six contiguous tables. R31 adds one type code and one builtin."""
    early = release in ('r26', 'r28')
    tables = [('code', 33 if early else 34), ('qual', 4), ('builtin', 10 if early else 11),
              ('decl', 4), ('op', 42), ('special_op', 2)]
    lines = []
    for name, count in tables:
        kind = 'code' if name == 'code' else 'pair'
        size = 'TYPE' if name == 'code' else name.upper()
        lines.append(f'shctil_demangle_{kind} g_dm_{name}_table[SHCTIL_DM_{size}_COUNT] = {{')
        row = Struct('<Ihh' if kind == 'code' else '<II')
        for first, second, *pad in row.iter_unpack(image.read(va, row.size * count)):
            key = quote(image.cstring(first))
            if kind == 'code':
                value = f'{second}, {pad[0]}'
            elif name == 'special_op' and image.zero_filled(second):
                # VC6 puts the empty constructor spelling in BSS.
                value = '""'
            else:
                value = quote(image.cstring(second))
            lines.append(f'    {{{key}, {value}}},')
        lines.append('};')
        va += row.size * count
    return '\n'.join(lines) + '\n'


def extract(release, program, image, out):
    with (out / 'messages.inc').open('w') as strings:
        for name, va in addresses(MAP, program, release, image.base).items():
            if name == 'g_stats_rows':
                (out / 'statistics.inc').write_text(statistics(image, va))
            elif name == 'g_dm_code_table':
                (out / 'demangle.inc').write_text(demangle(release, image, va))
            else:
                storage = 'static ' if name.startswith('s_') else ''
                strings.write(f'{storage}char {name}[] = {quote(image.cstring(va))};\n')
