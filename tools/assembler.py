"""Import ASMSH, LNK and CNVS from the original Windows tools."""

from pathlib import Path
from struct import Struct

from pe import addresses, quote


MAP = Path(__file__).resolve().parents[1] / 'config' / 'assembler.txt'


def initializer(value):
    if isinstance(value, (tuple, list)):
        return '{' + ', '.join(map(initializer, value)) + '}'
    if isinstance(value, bytes):
        return quote(value.rstrip(b'\0'))
    if isinstance(value, int) and value > 0x7fffffff:
        return f'0x{value:x}U'
    return str(value)


def groups(rows, size):
    return [rows[i:i + size] for i in range(0, len(rows), size)]


class Tables:
    def __init__(self, program, release, image, out):
        # R31, R32 and R03 carry R10's assembler and linker.
        # All five releases that ship CNVS use the same executable.
        if program == 'cnvs':
            profile = 'r26'
        else:
            profile = 'r10' if release in ('r31', 'r32', 'r03') else release
        self.r10 = profile == 'r10'
        self.image = image
        self.out = out
        self.symbols = addresses(MAP, program, profile, image.base)
        self.handlers = {va: name for name, va in self.symbols.items()
                         if not name.startswith(('g_', 'TEXT_'))}
        self.handlers[0] = 'NULL'

    def handler(self, va):
        if va not in self.handlers:
            raise ValueError(f'unknown command handler at {va:#x}')
        return self.handlers[va]

    def address(self, name):
        return self.symbols['g_' + name]

    def rows(self, source, count, layout):
        va = self.address(source) if isinstance(source, str) else source
        record = Struct('<' + layout)
        return record.iter_unpack(self.image.read(va, count * record.size))

    def vector(self, name, count, layout='i'):
        return [value for value, in self.rows(name, count, layout)]

    def string(self, va):
        return quote(self.image.cstring(va)) if va else '0'

    def write(self, name, values):
        body = ''.join(f'    {initializer(v)},\n' for v in values)
        (self.out / (name + '.inc')).write_text(body, encoding='ascii')

    def array(self, name, count, layout='i'):
        self.write(name, self.vector(name, count, layout))

    def strings(self, name, count):
        self.write(name, map(self.string, self.vector(name, count, 'I')))

    def table(self, name, count, layout, convert=None):
        rows = self.rows(name, count, layout)
        self.write(name, map(convert, rows) if convert else rows)

    def text(self):
        lines = [f'#define {name} {self.string(va)}\n' for name, va in self.symbols.items()
                 if name.startswith('TEXT_')]
        (self.out / 'text.h').write_text(''.join(lines), encoding='ascii')


def extract(release, program, image, out):
    t = Tables(program, release, image, out)
    t.text()
    if program == 'cnvs':
        converter(t)
    elif program == 'asmsh':
        instructions(t)
        dsp(t)
        expressions(t)
        options(t)
        macros(t)
        t.strings('months', 12)
        t.strings('elf_section_names', 7)
        t.array('elf_record_sizes', 9)
        t.array('elf_name_offsets', 7)
    elif program == 'lnk':
        commands(t)
        lexer(t)
        parser(t)
        names(t)
        linker(t)


def converter(t):
    t.table('messages', 14, 'iI', lambda r: (r[0], t.string(r[1])))
    t.table('options', 4, 'BB2xII', lambda r: (r[0], r[1], t.string(r[2]), t.handler(r[3])))
    t.array('extensions', 4, '5s')
    for name in ('elf_ends', 'elf_data_types', 'sysrof_ends', 'sysrof_data_types'):
        # Width zero overlaps the previous object. Only widths 2 to 4 are used.
        ptrs = t.vector(t.address(name) + 4, 4, 'I')
        t.write(name, [0, *map(t.string, ptrs)])


def instructions(t):
    """Rebuild the operand graph with C pointers, independent of host word size."""
    def table(name, count, layout, convert=None):
        t.table(name, count, layout, convert)
        stride = Struct('<' + layout).size

        def pointer(va):
            if va == 0:
                return 'NULL'
            if va == 0xffffffff:
                return '(const void *)-1'
            index, offset = divmod(va - t.address(name), stride)
            if offset or not 0 <= index < count:
                raise ValueError(f'{va:#x} does not name a row of {name}')
            return f'g_{name} + {index}'

        return pointer

    template = table('operand_templates', 217, '3B')
    field = table('operand_fields', 414, 'bbhhbb')
    sizes = table('size_lists', 56, 'bB')

    # A rule with fields terminates the instruction. Otherwise its result
    # names the list to search when matching the following operand.
    def rules(name, count, following=None):
        def rule(row):
            mask, fields, result, kind, suffix = row
            target = template if fields else following
            if target is None:
                raise ValueError('unexpected fourth operand')
            return mask, field(fields), target(result), kind, sizes(suffix)

        return table(name, count, 'iIIiI', rule)

    third = rules('third_operand_rules', 2)
    second = rules('second_operand_rules', 250, third)
    first = rules('operand_rules', 299, second)
    operands = table('operand_tables', 256, 'iI', lambda r: (r[0], first(r[1])))
    forms = table('opcode_forms', 251, 'h2xI', lambda r: (r[0], operands(r[1])))
    qualifier = table('qualifiers', 53, '4Bhb3B', lambda r: (r[:3], *r[3:7], r[7:]))
    t.table('opcodes', 123, '3i3IiB3x',
            lambda r: (r[:3], qualifier(r[3]), sizes(r[4]), forms(r[5]), r[6], r[7]))
    attribute = table('operand_attributes', 32, 'h', lambda r: r[0])
    metadata = table('operand_metadata', 12, 'h', lambda r: r[0])
    t.table('operand_forms', 30, 'i32bII',
            lambda r: (r[0], r[1:33], metadata(r[33]), attribute(r[34])))
    t.array('invalid_instruction', 3, 'b')
    t.table('register_names', 103, 'iib3xi', lambda r: (r[:2], *r[2:]))
    # Only the first 132 of the native array's 256 elements are on disk.
    t.table('register_tokens', 132, '3b')
    t.table('directives', 59, '3i3I4b',
            lambda r: (r[:3], sizes(r[3]), t.handler(r[4]), t.handler(r[5]), *r[6:]))


def dsp(t):
    def mnemonic(row):
        return row[:3], *row[3:]

    def form(row):
        return row[0], row[1], row[2:5], row[5], row[6:]

    def bits(row):
        return row[0], row[1], row[2:]

    t.table('dsp_conditions', 2, '3IhBB', mnemonic)
    t.table('dsp_mnemonics', 26, '3I3hbb', mnemonic)
    t.table('dsp_registers', 20, 'h22BI', lambda r: (r[0], r[1:23], r[23]))
    t.table('dsp_operation_forms', 12, '6h3I', form)
    t.table('dsp_transfer_forms', 21, '6h3I', form)
    t.table('dsp_operation_rows', 36, '3h')
    t.table('dsp_second_operation_rows', 1, '3h')
    t.table('dsp_transfer_rows', 22, '3h')
    t.table('dsp_operation_pairs', 38, '4h')
    t.table('dsp_transfer_pairs', 71, '4h')
    t.table('dsp_operation_fields', 14, '6h')
    t.table('dsp_transfer_fields', 20, '5h')
    t.table('dsp_operation_bits', 36, 'II6h', bits)
    t.table('dsp_transfer_bits', 71, 'hH4h', bits)


def expressions(t):
    t.table('grammar_classes', 2, '35b')
    t.table('grammar_actions', 26, '26b')
    t.table('precedence', 37, '37B')
    start = t.address('grammar_lists')
    links = {start + i * 8: f'g_grammar_lists + {i}' for i in range(162)}
    links.update({0: 'NULL', 1: '(asmsh_transition *)1'})
    t.table('grammar_lists', 162, 'b3xI', lambda r: (r[0], (0,), (links[r[1]],)))

    values = {0: 'NULL', t.address('eval_left'): '&g_eval_left',
              t.address('eval_right'): '&g_eval_right'}
    t.array('evaluation_classes', 37)
    rules = t.rows('evaluation_rules', 12, '4BI')
    t.write('evaluation_rules', groups([(r[:4], values[r[4]]) for r in rules], 4))


def options(t):
    # The option names occupy every byte, with no space for a terminator.
    def option(row):
        low, high, text, code = row
        return low, high, list(text), code

    t.table('messages', 193, 'h60s')
    t.table('options', 40, 'bb20sb', option)
    t.table('show_items', 6, 'bb20sb', option)
    for name in ('endian', 'abort', 'outcode', 'debug', 'round', 'denormal'):
        t.table(name + '_options', 3, 'bb20sb', option)
    t.table('literal_options', 5, 'bb10sI', option)
    t.table('literal_instructions', 6, '3iI', lambda r: (r[:3], r[3]))
    t.table('code_table', 4, '3b')


def macros(t):
    for name in ('quote_following', 'name_initial', 'name_following', 'argument_end'):
        t.array(name, 7, 'b')
    for name in ('name_class', 'macro_classes', 'quote_end'):
        t.array(name, 128, 'b')
    t.table('macro_delimiters', 5, '4B')
    t.array('string_functions', 3, '8s')
    t.array('relations', 6, '3s')
    t.table('condition_next', 8, '6b')
    t.table('condition_action', 8, '6b')
    t.table('condition_active', 8, '6b')
    t.array('iteration_directives', 5, '9s')
    t.table('iteration_codes', 5, '3b')
    t.array('macro_end_names', 3, '7s')
    t.array('macro_end_lengths', 3, 'b')
    t.table('loop_transitions', 4, '7b')
    t.table('loop_errors', 4, '7b')


def commands(t):
    """The command and workstation tables share many, but not all, syntax lists."""
    commands = t.rows('commands', 42 + 42 + 1, '4I')
    names = {}
    records = []
    for i, (abbr, full, syntax, handler) in enumerate(commands):
        function = t.handler(handler)
        name = function.removeprefix('command_')
        if i == 84:
            name = 'ws'
        elif i >= 42:
            name = 'ws_' + name
        symbol = names.setdefault(syntax, name + '_syntax')
        records.append((t.string(abbr), t.string(full), symbol, function))

    # Syntax lists fill the range up to the first command record. Read them
    # in address order so equal rows in distinct lists remain distinct.
    starts = sorted(names)
    if len(starts) != 54:
        raise ValueError('unexpected number of linker syntax lists')
    lines = []
    for start, end in zip(starts, starts[1:] + [t.address('commands')]):
        count, remainder = divmod(end - start, 16)
        if not count or remainder:
            raise ValueError(f'bad syntax list at {start:#x}')
        lines.append(f'static const lnk_syntax {names[start]}[] = {{\n')
        for row in t.rows(start, count, '4i'):
            lines.append(f'    {initializer(row)},\n')
        lines.append('};\n')
    (t.out / 'syntax.inc').write_text(''.join(lines), encoding='ascii')
    t.write('commands', records[:42])
    t.write('ws_commands', records[42:84])
    t.write('ws_command', records[84])
    t.array('ws_switches', 2, '5s')


def lexer(t):
    """Convert lex's pointers to the signed offsets used by advance()."""
    count = 135 if t.r10 else 131
    compact = []
    for row, parent, stop in t.rows('states', count, '3I'):
        # A negative offset marks a compressed row. Only the winning action
        # matters here because the grammar never rejects a match.
        offset, a = divmod(row - t.address('transitions'), 8) if row else (0, 0)
        fallback, b = divmod(parent - t.address('states'), 12) if parent else (0, 0)
        if a or b or not -293 < offset < 293 or not 0 <= fallback < count:
            raise ValueError('invalid linker lexer state')
        compact.append((offset, fallback, t.image.u32(stop) if stop else 0))
    t.write('states', compact)
    t.table('transitions', 293, '2i')
    t.array('classes', 128, 'B')


def parser(t):
    states = 114 if t.r10 else 113
    base = t.vector('yy_base', states)
    check = t.vector('yy_check', states)
    default = t.vector('yy_default', states)
    t.write('parser_states', zip(base, check, default))

    rules = 92 if t.r10 else 91
    symbols = t.vector('yy_symbol', rules)
    lengths = t.vector('yy_length', rules)
    # Yacc puts the action flag in the low bit of a production's length.
    t.write('parser_rules', ((symbol, length >> 1) for symbol, length in zip(symbols, lengths)))
    t.write('parser_actions', t.vector('yy_actions', 213 if t.r10 else 200))
    t.write('parser_goto_base', t.vector('yy_goto', 38))
    t.array('yy_exceptions', 6)
    width = 13 if t.r10 else 12
    t.table('type_actions', width, f'{width}h')


def names(t):
    def pair(row):
        return t.string(row[0]), t.string(row[1]), *row[2:]

    t.table('mangle_tags', 34 if t.r10 else 33, 'Ii', lambda r: (t.string(r[0]), r[1]))
    t.table('default_types', 4, 'IIi', pair)
    t.table('modifiers', 4, 'II', pair)
    t.table('builtin_types', 11 if t.r10 else 10, 'II', pair)
    t.table('declarators', 4, 'II', pair)
    t.table('specials', 2, 'II', pair)
    t.table('operators', 42, 'II', pair)
    t.table('keywords', 59 if t.r10 else 58, 'II', pair)


def linker(t):
    t.array('table_quantum', 40)
    t.array('table_stride', 40)
    t.table('debug_modes', 2, '3i')
    t.write('debug_tables', groups(list(t.rows('debug_tables', 14, '10i')), 7))
    t.strings('debug_section_names', 9)
    t.array('extensions', 8, '5s')
    t.array('sidecar_extensions', 6, '5s')
    t.table('producers', 16, 'Iii', lambda r: (t.string(r[0]), r[1], r[2]))
    t.array('map_types', 16)
    t.array('map_accesses', 16)
    t.strings('messages', 106)
    t.strings('edit_kinds', 3)
    t.strings('type_names', 7)
    t.strings('access_names', 5)
    t.strings('rom_labels', 3)
    t.strings('symbol_kinds', 4)
    t.strings('symbol_titles', 2)
    t.strings('symbol_columns', 2)
    t.strings('undefined_titles', 2)
