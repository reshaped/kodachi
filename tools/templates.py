"""Recover SHCGEN's instruction templates and operand selectors."""

import re
import struct


# Name directory RVA, number of pairs, first selector data RVA, ROOTS column.
LAYOUT = {
    'r10': (0x54930, 538, 0x43468, 0),
    'r26': (0x5a378, 597, 0x47778, 1),
    'r28': (0x437d8, 597, 0x4c648, 1),
    'r31': (0x4d2b8, 597, 0x491e8, 1),
    'r32': (0x4c2b8, 597, 0x481e8, 1),
    'r01': (0x44d40, 603, 0x4ce78, 1),
    'r03': (0x45dd8, 617, 0x4e080, 2),
    'r04': (0x5b070, 617, 0x58a44, 3),
    'r08': (0x5b070, 617, 0x58a44, 3),
    'r11': (0x5b070, 617, 0x58a44, 3),
    'r13': (0x5b070, 617, 0x58a44, 3),
}

# These transfers are in use before they appear in the directory. Follow
# the pointers in the move, load and store code that selects them.
UNLISTED = {
    'r10': {0x2b5c8: 'amv025'},
    'r31': {0x2a3d4: 'ald047', 0x2a3e3: 'ald048',
            0x29c87: 'ast031', 0x29c96: 'ast032'},
    'r32': {0x2a724: 'ald047', 0x2a733: 'ald048',
            0x29fd7: 'ast031', 0x29fe6: 'ast032'},
}


def directory(release, image):
    """Map header addresses to C identifiers, in directory order first."""
    start, count, _, _ = LAYOUT[release]
    names = {}
    for header, pointer in struct.iter_unpack('<II', image.read(image.base + start, count * 8)):
        name = image.cstring(pointer).decode('ascii')
        if not re.fullmatch('a[a-z]+[0-9]+', name):
            raise ValueError(f'invalid template name at {pointer:#x}')
        names[header] = 'g_tmpl_' + name
    missing = UNLISTED.get(release, {})
    for rva, name in missing.items():
        names[image.u32(image.base + rva)] = 'g_tmpl_' + name
    if len(set(names.values())) != count + len(missing):
        raise ValueError('duplicate template name or address')
    return names


def fields(values):
    return ', '.join(map(str, values))


def array(values):
    return '{' + fields(values) + '}'


def definition(decl, rows):
    return decl + ' = {\n    ' + ',\n    '.join(rows) + '\n};\n'


# Lists end in SHCGEN_TEMPLATE_END. The next header or list starts on
# an eight-byte boundary, even after an odd number of entries.
def entries(image, start, limit, decl):
    rows = []
    while start + 12 <= limit:
        op, flags, a, b, c, pad = struct.unpack('<6H', image.read(start, 12))
        rows.append(array((hex(op), hex(flags), array(map(hex, (a, b, c))), pad)))
        start += 12
        if op == 0xff00:
            return definition(decl + '[]', rows), (start + 7) & ~7
    raise ValueError(f'unterminated entry list for {decl}')


def template(image, va, name, width):
    # The offsets are those of shcgen_tmpl_header in shcgen_node.h.
    data = image.read(va, width).ljust(72, b'\0')
    start = image.u32(va + 56)
    label = 's_entries_' + name.removeprefix('g_tmpl_')
    code, end = entries(image, start, va, 'static shcgen_tmpl_entry ' + label)
    if end != va:
        raise ValueError(f'entry list does not lead to {name}')
    return code + definition('shcgen_tmpl_header ' + name, [
        fields(data[:4]),
        array(map(hex, struct.unpack_from('<5I', data, 4))),     # reg_spec
        array(map(hex, struct.unpack_from('<4I', data, 24))),    # move_reg_spec
        array(struct.unpack_from('<4b', data, 40)),              # move_entry_index
        fields(struct.unpack_from('<2H6B', data, 44)),
        array(data[54:56]), label,
        fields(struct.unpack_from('<2H', data, 60)),
        array(data[64:66]), str(data[66]), array(data[67:]),
    ])


# These condition tests live between the builtin and load templates.
# emit_branch_on_node_value uses their entry lists directly, without headers.
TESTS = ('short_reg', 'short_mem', 'int_reg', 'double_soft', 'int_mem',
         'float_soft_reg', 'float_soft_mem', 'short_fixed_reg', 'float_fpu', 'double_fpu')


def instruction_tables(release, image, names):
    # Each translation unit's templates form one contiguous block.
    # VC6 lays out the blocks in a different order.
    first = {'g_tmpl_acast001': 'arith', 'g_tmpl_ainlin001': 'transfer',
             'g_tmpl_aaadd001' if release == 'r10' else 'g_tmpl_aaadd036': 'assign'}
    _, count, matrices, _ = LAYOUT[release]
    tests = TESTS[:-1] if release == 'r10' else TESTS
    tables = {}
    group = None
    previous = None
    for va, name in sorted(names.items()):
        if name in first:
            group = first[name]
            tables[group] = []
        if name == 'g_tmpl_ald000':
            start = previous + 72
            limit = image.u32(va + 56)
            for test in tests:
                decl = f'shcgen_tmpl_entry g_test_{test}_entries'
                code, start = entries(image, start, limit, decl)
                tables[group].append(code)
            if start != limit:
                raise ValueError('condition tests do not lead to the first load')
        # R10 places a file mode in the last assignment header's tail
        # padding. VC6 puts the first matrix at the end of the transfers.
        short = ((release == 'r10' and name == 'g_tmpl_acomp011')
                 or va + 68 == image.base + matrices)
        tables[group].append(template(image, va, name, 68 if short else 72))
        previous = va

    # The Windows image includes the name table even though SHCGEN never reads it.
    rows = [array(('&' + n, '"' + n.removeprefix('g_tmpl_') + '"'))
            for n in list(names.values())[:count]]
    directory_data = definition('shcgen_tmpl_name_entry g_tmpl_name_table[]', rows)
    tables['assign'].append('#if defined(_MSC_VER)\n' + directory_data + '#endif\n')
    return tables


# The public selectors are the roots of a graph. All private selectors,
# conditions, matrices and rule arrays can be reached through their pointers.
# Offsets are relative to the first selector data in LAYOUT.
#    C symbol                          kind       R10     R26–01  R03     R04–13
ROOTS = (
    ('g_select_post_inc',              'type',    0x0108, 0x0140, 0x0140, 0x013c),
    ('g_select_post_dec',              'type',    0x0218, 0x0288, 0x0288, 0x027c),
    ('g_select_minus_cmpl',            'type',    0x02a0, 0x0320, 0x0320, 0x030c),
    ('g_select_pre_inc',               'type',    0x0330, 0x03c0, 0x03c0, 0x03a4),
    ('g_select_pre_dec',               'type',    0x03c8, 0x0468, 0x0468, 0x0444),
    ('g_cast_select',                  'pair',    0x0598, 0x06e0, 0x06e0, 0x06a4),
    ('g_variant_mul',                  'variant', 0x0828, 0x0980, 0x0980, 0x093c),
    ('g_select_mod',                   'type',    0x08d0, 0x0a38, 0x0a70, 0x0a2c),
    ('g_variant_div',                  'variant', 0x0990, 0x0af8, 0x0b30, 0x0adc),
    ('g_select_add',                   'type',    0x0a38, 0x0bb0, 0x0be8, 0x0b94),
    ('g_select_sub',                   'type',    0x0ad8, 0x0c60, 0x0c98, 0x0c44),
    ('g_select_shl_legacy',            'type',    0x0b40, 0x0cc8, 0x0d00, 0x0cac),
    ('g_variant_shl',                  'variant', 0x0c18, 0x0da0, 0x0dd8, 0x0d84),
    ('g_variant_shr',                  'variant', 0x0d68, 0x0ef0, 0x0f28, 0x0ed4),
    ('g_select_bitop',                 'type',    0x0e40, 0x0fc8, 0x1000, 0x0fac),
    ('g_select_add_assign',            'pair',    0x0f88, 0x1168, 0x11a0, 0x1144),
    ('g_select_sub_assign',            'pair',    0x1070, 0x1250, 0x1288, 0x1224),
    ('g_variant_mul_assign',           'variant', 0x12d8, 0x14c8, 0x1500, 0x148c),
    ('g_select_mod_assign',            'pair',    0x1420, 0x1610, 0x1690, 0x161c),
    ('g_variant_div_assign',           'variant', 0x16b8, 0x18c8, 0x1948, 0x18c4),
    ('g_select_shl_assign_legacy',     'type',    0x1740, 0x1950, 0x19d0, 0x194c),
    ('g_variant_shl_assign',           'variant', 0x1850, 0x1a60, 0x1ae0, 0x1a54),
    ('g_variant_shr_assign',           'variant', 0x19f0, 0x1c00, 0x1c80, 0x1bf4),
    ('g_select_bitop_assign',          'type',    0x1aa0, 0x1cb0, 0x1d30, 0x1ca4),
    ('g_compare_eq_select',            'type',    0x1b68, 0x1d88, 0x1e08, 0x1d74),
    ('g_compare_rel_select',           'type',    0x1be0, 0x1e10, 0x1e90, 0x1dfc),
    ('g_not_select',                   'type',    0x1c88, 0x1ec8, 0x1f48, 0x1eb4),
    ('g_assign_big_endian_select',     'type',    0x1d70, 0x1fc0, 0x2040, 0x1fac),
    ('g_assign_little_endian_select',  'type',    0x1df8, 0x2058, 0x20d8, 0x2044),
)


class Selectors:
    """Translate Win32 pointers into C references, sharing identical targets."""

    def __init__(self, release, image, names):
        self.image = image
        _, _, matrices, self.layout = LAYOUT[release]
        self.base = image.base + matrices
        self.headers = names
        self.refs = {va: '&' + name for va, name in names.items()}
        self.refs[0] = '0'
        self.objects = {}
        self.arrays = {}

    def visit(self, va, kind, name=None):
        if va in self.refs:
            return self.refs[va]
        scope = '' if name else 'static '
        if not name:
            name = f's_{kind}_{va - self.image.base:x}'
        self.refs[va] = '&' + name if kind in ('type', 'pair', 'matrix') else name
        if kind in ('type', 'pair'):
            rows = self.selector(va, kind, name)
            decl = f'shcgen_{kind}_select {name}'
        elif kind in ('variant', 'cond'):
            rows = self.conditions(va, kind)
            ctype = 'shcgen_cpu_variant_row' if kind == 'variant' else 'shcgen_tmpl_cond'
            decl = f'{ctype} {name}[]'
        elif kind == 'matrix':
            cells, stride, rules = struct.unpack('<IiI', self.image.read(va, 12))
            axes = list(struct.iter_unpack('<bb', self.image.read(va + 12, 16)))
            rows = [self.visit(cells, 'cells'), str(stride), self.visit(rules, 'rules'),
                    array(map(array, axes[:4])), array(map(array, axes[4:]))]
            decl = 'shcgen_tmpl_matrix ' + name
        else:
            # These arrays have no length field. The next object delimits
            # them, so emit them once the graph is complete.
            self.arrays[va] = kind
            return name
        self.objects[va] = definition(scope + decl, rows)
        return self.refs[va]

    def selector(self, va, kind, name):
        targets = self.image.u32(va)
        table = self.visit(targets, 'targets')
        size = 10 if kind == 'type' else 50
        choices = []
        for index, target_kind in struct.iter_unpack('<BB', self.image.read(va + 4, size)):
            if index != 0xff:
                target = self.image.u32(targets + 4 * index)
                self.target(target, target_kind)
            choices.append(array((index, target_kind)))

        # R03 adds a new %= matrix. Its two predecessors stay in the
        # target array even though no type pair chooses their slots.
        if self.layout >= 2 and name == 'g_select_mod_assign':
            for slot in (0, 6):
                self.visit(self.image.u32(targets + 4 * slot), 'matrix')
        rows = [table, array(choices)]
        if kind == 'type':
            rows.append(array(self.image.read(va + 14, 2)))
        return rows

    def target(self, va, kind):
        if kind == 1:
            if va not in self.headers:
                raise ValueError(f'unknown template header at {va:#x}')
            return self.refs[va]
        if kind not in (2, 3):
            raise ValueError(f'invalid selector target kind {kind} for {va:#x}')
        return self.visit(va, {2: 'matrix', 3: 'cond'}[kind])

    def conditions(self, va, kind):
        rows = []
        for i in range(3):
            test, tag, a, b, ptr = struct.unpack('<bb2BI', self.image.read(va + 8 * i, 8))
            if kind == 'variant':
                if tag not in (1, 2):
                    raise ValueError(f'invalid selector layout {tag} at {va:#x}')
                target = self.visit(ptr, {1: 'type', 2: 'pair'}[tag])
            else:
                target = self.target(ptr, tag)
            rows.append(array((test, tag, array((a, b)), target)))
            if kind == 'cond' and test == -1:
                return rows
        if kind == 'cond':
            raise ValueError(f'unterminated condition list at {va:#x}')
        return rows

    def emit_array(self, va, end):
        kind = self.arrays[va]
        data = self.image.read(va, end - va)
        if kind == 'rules':
            decl = 'unsigned char '
            rows = [fields(data)]
        else:
            decl = 'shcgen_tmpl_header *' if kind == 'cells' else 'void *'
            rows = []
            for ptr, in struct.iter_unpack('<I', data):
                if ptr not in self.refs or (kind == 'cells' and ptr and ptr not in self.headers):
                    raise ValueError(f'unknown pointer {ptr:#x} in {kind} at {va:#x}')
                rows.append(self.refs[ptr])
        return definition('static ' + decl + self.refs[va] + '[]', rows)

    def emit(self):
        for name, kind, *offsets in ROOTS:
            self.visit(self.base + offsets[self.layout], kind, name)
        addresses = sorted(self.objects.keys() | self.arrays.keys())
        if addresses[0] != self.base or len(addresses) != (314, 348, 354, 354)[self.layout]:
            raise ValueError('incomplete selector graph')
        for va, end in zip(addresses, addresses[1:]):
            if va in self.arrays:
                self.objects[va] = self.emit_array(va, end)
        return [self.objects[va] for va in addresses]


def extract(release, image, out):
    names = directory(release, image)
    tables = instruction_tables(release, image, names)
    tables['matrices'] = Selectors(release, image, names).emit()
    for group, data in tables.items():
        (out / (group + '.inc')).write_text('\n'.join(data))
    (out / 'templates.h').write_text(''.join(
        f'extern shcgen_tmpl_header {name};\n' for name in names.values()))
