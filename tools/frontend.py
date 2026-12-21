"""Rebuild SHCPRM, SHCPREP, SHCFRT and SHCMDL tables from their PE images."""

from pathlib import Path
import struct

from pe import addresses, quote


CONFIG = Path(__file__).resolve().parents[1] / 'config' / 'frontend.txt'
PRE_R31 = ('r10', 'r26', 'r28')
V50 = PRE_R31 + ('r31', 'r32')


def braces(*values):
    return '{' + ', '.join(map(str, values)) + '}'


def index(addr, start, stride, count):
    i, offset = divmod(addr - start, stride)
    if offset or not 0 <= i < count:
        raise ValueError(f'{addr:#x} is not an entry in the table at {start:#x}')
    return i


class Tables:
    def __init__(self, program, release, image):
        self.program = program
        self.release = release
        self.image = image
        self.addr = addresses(CONFIG, program, release, image.base)
        self.callbacks = {va: name for name, va in self.addr.items() if not name.startswith('g_')}
        self.lines = []

    def records(self, source, layout, count):
        va = self.addr[source] if isinstance(source, str) else source
        record = struct.Struct('<' + layout)
        return record.iter_unpack(self.image.read(va, count * record.size))

    def callback(self, va):
        if not va:
            return '0'
        if va not in self.callbacks:
            raise ValueError(f'unknown {self.program} callback at {va:#x}')
        return self.callbacks[va]

    def string(self, va):
        # From R04 the scan tables point at BSS for an empty spelling.
        if va and self.image.zero_filled(va):
            return '""'
        return quote(self.image.cstring(va)) if va else '0'

    def array(self, declaration, rows):
        body = ',\n    '.join(map(str, rows))
        self.lines.append(f'{declaration} = {{\n    {body}\n}};')

    def names(self, name, count, kind='char'):
        rows = self.records(name, 'I', count)
        self.array(f'{kind} *{name}[]', (self.string(va) for va, in rows))

    def matrix(self, name, kind, fmt, height, width):
        rows = self.records(name, f'{width}{fmt}', height)
        self.array(f'{kind} {name}[{height}][{width}]', (braces(*row) for row in rows))

    def numbers(self, name, kind, fmt, count, capacity=None):
        values, = self.records(name, f'{count}{fmt}', 1)
        self.lines.append(f'{kind} {name}[{capacity or count}] = {braces(*values)};')


def messages(t):
    # A single executable can report different versions in the request,
    # listing title and sign-on banner.
    for name, va in t.addr.items():
        if name.startswith(('g_str_', 'g_shc_', 'g_fmt_', 'g_list_', 'g_trace_')):
            t.lines.append(f'char {name}[] = {t.string(va)};')
        elif name.startswith('g_title_') or name.endswith('_title_str'):
            t.lines.append(f'char *{name} = {t.string(t.image.u32(va))};')
        elif name in ('g_c_banner_table', 'g_cpp_banner_table'):
            t.names(name, 4)

    kind = 'const char' if t.program == 'shcfrt' else 'char'
    for name in ('g_phase_banners', 'g_phase_banner_table'):
        if name in t.addr:
            t.names(name, 8 if t.release == 'r10' else 10, kind)

    if t.program != 'shcprm':
        # Only slots 300..303 are present, immediately before the internal
        # error pointer. Earlier indices would reach into unrelated objects.
        va = t.addr['g_fatal_internal_msg']
        slots = ['0'] * 300 + [t.string(ptr) for ptr, in t.records(va - 16, 'I', 4)]
        t.array(f'{kind} *g_fatal_msg_table[304]', slots)
        t.lines.append(f'{kind} *g_fatal_internal_msg = {t.string(t.image.u32(va))};')


def scanner(t):
    p = t.program
    prep = p == 'shcprep'
    t.numbers('g_ctype_table', 'unsigned char', 'B', 256)
    t.numbers('g_if_op_prec', 'int', 'i', 32)
    t.array(f'{p}_trigraph g_trigraph_table[]',
            (braces(*row) for row in t.records('g_trigraph_table', 'BB', 10)))
    macros = t.records('g_predef_macros', 'i12s', 6 if prep else 5)
    t.array(f'{p}_predefined_macro g_predef_macros[]',
            (braces(size, quote(name[:size])) for size, name in macros))

    if t.release == 'r10':
        t.names('g_reg_name_table', 32)
    else:
        names = t.records('g_reg_name_table', 'bB2sI', 41)
        t.array(f'{p}_register_name g_reg_name_table[]',
                (braces(reg, length, braces(*pad), t.string(name)) for reg, length, pad, name in names))

    if prep:
        operators = t.records('g_alt_word_table', 'IiI', 12)
        t.array('shcprep_named_operator g_alt_word_table[]',
                (braces(t.string(op), size, t.string(word)) for op, size, word in operators))
        t.array('shcprep_digraph g_digraph_table[]',
                (braces(t.string(op), size) for op, size in t.records('g_digraph_table', 'Ii', 7)))
        count = {'r26': 93, 'r28': 93, 'r31': 95, 'r32': 95, 'r01': 96}.get(t.release, 97)
        keywords = t.records('g_kw_init_table', 'iI6B10shh', count)
        rows = (braces(size, t.string(word), *flags, braces(*pad), i, code)
                for size, word, *flags, pad, i, code in keywords)
    else:
        count = 63 if t.release in V50 else 64
        keywords = t.records('g_kw_init_table', 'iI16s', count)
        rows = (braces(size, t.string(word), braces(*token)) for size, word, token in keywords)
    t.array(f'{p}_keyword_init g_kw_init_table[]', rows)

    # The semicolon has its own descriptor, just before the indexed rows.
    layout = '7b3B6b2hi' if prep else '3b11B2b'
    stride = struct.calcsize('<' + layout)
    count = (55 if prep else 45) + (t.release not in ('r04', 'r08', 'r11', 'r13'))
    start = t.addr['g_op_table']
    semicolon, = t.records(start - stride, layout, 1)
    t.lines.append(f'static {p}_op_desc s_op_semicolon = {braces(*semicolon)};')
    t.array(f'{p}_op_desc g_op_table[]',
            (braces(*row) for row in t.records(start, layout, count)))
    chars = []
    for cls, mode, pad, desc, scan in t.records('g_char_table', 'bB2sII', 128):
        target = '0'
        if desc == start - stride:
            target = '&s_op_semicolon'
        elif desc:
            target = f'&g_op_table[{index(desc, start, stride, count)}]'
        chars.append(braces(cls, mode, braces(*pad), target, t.callback(scan)))
    t.array(f'{p}_char_entry g_char_table[]', chars)

    t.matrix('g_pow10_exp_table', 'short', 'h', 2, 8)
    mantissas = t.records('g_pow10_mant_table', '8s' * 8, 2)
    t.array('unsigned char g_pow10_mant_table[2][8][8]',
            (braces(*(braces(*part) for part in row)) for row in mantissas))
    t.matrix('g_pow5_table' if prep else 'g_small_pow10_table', 'unsigned char', 'B', 28, 8)


def types(t):
    # Native records reserve the full shcfrt_type. Windows records store
    # the prefix through next_type, plus one pointer from R31 on.
    count, stride = (48, 8) if t.release in PRE_R31 else (64, 12)
    pool = t.image.u32(t.addr['g_btyptbl'] + 4)
    descriptors = []
    for flag, code, refs, links in t.records(pool, f'bBh{stride - 4}s', count):
        if refs != -1 or any(links):
            raise ValueError('unexpected static type descriptor')
        descriptors.append(f'STATIC_TYPE({flag}, {code})')
    t.array('shcfrt_static_btyp g_static_btyp_pool[]', descriptors)
    entries = []
    for bits, pad, ptr in t.records('g_btyptbl', 'hhI', 100):
        target = '0'
        if ptr:
            target = f'(shcfrt_type *)&g_static_btyp_pool[{index(ptr, pool, stride, count)}]'
        entries.append(braces(bits, pad, target))
    t.array('shcfrt_btyp_entry g_btyptbl[]', entries)
    # The 20th native slot is padding. From R04 its position in the
    # executable already holds the first bytes of the conversion matrix.
    t.numbers('g_type_size_table', 'int', 'i', 19, 20)
    for suffix in ('std', 'f1', 'f2'):
        name = 'g_conv_loss_tbl_' + suffix
        if name in t.addr:
            t.matrix(name, 'signed char', 'b', 19, 19)

    ntypes = 60 if t.release == 'r10' else 61

    def builtin(ptr):
        if not ptr:
            return '0'
        i = index(ptr, t.addr['g_builtin_type_tbl'], 8, ntypes)
        return f'&g_builtin_type_tbl[{i}]'

    t.lines.append(f'char g_builtin_asm_name[] = {t.string(t.addr["g_builtin_asm_name"])};')
    builtins = t.records('g_builtin_type_tbl', 'BBhI', ntypes)
    t.array('shcfrt_imp_type g_builtin_type_tbl[]',
            (braces(derived, code, word, builtin(sub)) for derived, code, word, sub in builtins))
    symbols = t.records('g_builtin_sym_tbl', 'IibbBBI', 49)
    t.array('shcfrt_imp_sym g_builtin_sym_tbl[]',
            (braces(t.string(name), *fields, builtin(tp)) for name, *fields, tp in symbols))
    functions = t.records('g_builtin_func_tbl', 'bb2s7I', 33 if t.release == 'r10' else 34)
    t.array('shcfrt_imp_func g_builtin_func_tbl[]',
            (braces(argc, flags, braces(*pad), builtin(ret), braces(*map(builtin, args)))
             for argc, flags, pad, ret, *args in functions))


def optimizer(t):
    for name, count in [('g_builtin_names', 50), ('g_mac_builtin_names', 5),
                        ('g_vector_builtin_names', 8), ('g_memory_safe_builtins', 12),
                        ('g_op_names', 128), ('g_op_names_upper', 128)]:
        if name in t.addr:
            t.names(name, count)
    t.numbers('g_il_op_operand_count', 'short', 'h', 128)
    t.numbers('g_op_class', 'unsigned char', 'B', 128)
    t.matrix('g_iv_test_type_table', 'unsigned char', 'B', 11, 11)
    for name in ('g_gpr_alloc_order', 'g_fpr_alloc_order', 'g_preg_map_double_table'):
        if name in t.addr:
            t.numbers(name, 'unsigned char', 'B', 12, 16)


def options(t):
    """Walk primary option -> suboption -> value, retaining shared flags and actions."""
    t.names('g_shcpu_values', 9 if t.release in PRE_R31 else 10)
    count = {'r10': 17, 'r26': 18, 'r28': 18}.get(t.release, 19)
    errors = t.records('g_error_table', 'i4Ihh', count)
    t.array('shcprm_error_desc g_error_table[]',
            (braces(code, *map(t.string, text), token, severity)
             for code, *text, token, severity in errors))

    flags = {}
    action_ids = {}
    actions = []
    tables = []

    def seen(va):
        if not va:
            return '0'
        return f's_seen_flags[{flags.setdefault(va, len(flags))}]'

    def action(va):
        if not va:
            return '0'
        if va not in action_ids:
            row, = t.records(va, '4hII', 1)
            *fields, fn, target = row
            # R03 extends shcprm_opt_bindings through slot 62, case_mode.
            slot = index(target, t.addr['g_opt_ptrs'], 4, 63)
            action_ids[va] = len(actions)
            actions.append(braces(*fields, t.callback(fn), f'SHCPRM_SLOT({slot})'))
        return f'&s_actions[{action_ids[va]}]'

    def argument(row):
        kind, mode, name, lo, hi, char_check, value_check, *bounds = row
        return kind, mode, t.string(name), lo, hi, t.callback(char_check), t.callback(value_check), *bounds

    def values(va, count):
        if not va:
            return '0'
        rows = t.records(va, 'hhIhhII4iI', count)
        name = f's_values_{len(tables)}'
        data = [braces(*argument(head), action(apply)) for *head, apply in rows]
        tables.append((f'static shcprm_val_opt {name}[]', data))
        return name

    def suboptions(va, count):
        if not va:
            return '0'
        data = []
        for row in t.records(va, 'hhIhhII4iIIIiII', count):
            *head, delim, flag, table, size, apply, hook = row
            data.append(braces(*argument(head), t.string(delim), seen(flag),
                               values(table, size), size, action(apply), t.callback(hook)))
        name = f's_suboptions_{len(tables)}'
        tables.append((f'static shcprm_sub_opt {name}[]', data))
        return name

    count = {'r10': 48, 'r26': 52, 'r28': 52, 'r31': 53, 'r32': 53, 'r01': 56}.get(t.release, 57)
    primary = []
    for row in t.records('g_primary_opt_table', 'hhI4hIIIIiII', count):
        kind, mode, word, lo, hi, multi, pad, check, delim, flag, sub, size, apply, hook = row
        name = 'g_str_browser' if word == t.addr.get('g_str_browser') else t.string(word)
        primary.append(braces(kind, mode, name, lo, hi, multi, pad, t.callback(check),
                              t.string(delim), seen(flag), suboptions(sub, size), size,
                              action(apply), t.callback(hook)))
    t.lines.append(f'static short s_seen_flags[{len(flags)}][2];')
    t.array('static shcprm_opt_action s_actions[]', actions)
    for declaration, rows in tables:
        t.array(declaration, rows)
    t.array('shcprm_primary_opt g_primary_opt_table[SHCPRM_PRIMARY_OPT_COUNT]', primary)


def extract(release, program, image, out):
    t = Tables(program, release, image)
    messages(t)
    if program in ('shcprep', 'shcfrt'):
        scanner(t)
    if program in ('shcfrt', 'shcmdl'):
        for op in ('add', 'mul', 'div'):
            t.matrix(f'g_{op}_operand_class', 'short', 'h', 4, 4)
    if program == 'shcfrt':
        types(t)
    if program == 'shcmdl':
        optimizer(t)
    if program == 'shcprm':
        options(t)
    (out / 'tables.inc').write_text('\n\n'.join(t.lines) + '\n')
    if program != 'shcprm':
        # Keep these as literals at each call site. The Windows compilers
        # generate different code for a global pointer to the same text.
        trace = addresses(CONFIG.with_name('frontend-traces.txt'), program, release, image.base)
        lines = [f'#define TRACE_{name} {t.string(va)}' for name, va in trace.items()]
        (out / 'trace.h').write_text('\n'.join(lines) + '\n')
