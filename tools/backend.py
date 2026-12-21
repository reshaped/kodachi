"""Import the code generator, peephole optimizer and assembler tables.

Row formats follow struct in little-endian order. Here s denotes a pointer
to a C string. Named types have their own pointer or index rules.
"""

from pathlib import Path
import struct

from pe import addresses, quote
import templates


CONFIG = Path(__file__).resolve().parents[1] / 'config' / 'backend.txt'
VC6 = {'r04', 'r08', 'r11', 'r13'}


def shapes(program, release):
    """The initializer's C name selects its record format and on-disk row count."""
    r10 = release == 'r10'
    early = release in ('r26', 'r28')
    vc6 = release in VC6
    helpers = 180 if r10 else 182
    # Helpers are numbered from one. VC6 omits slot zero in the stack table.
    stack = ('stack', helpers if vc6 else helpers + 1)
    phases = ('s', 8 if r10 else 10)
    common = {
        'g_op_code_size_table': ('h', 256),
        'g_fatal_msg_table': ('fatal', 4),
        'g_fatal_internal_msg': ('ptr' if program == 'shcasm' else 'cptr', None),
    }

    if program == 'shcgen':
        # VC6 drops the trailing null in both the name list and the call
        # table. The call table has one extra row for ordinary calls.
        builtins = 48 if r10 else 50
        names = builtins - 1 if vc6 else builtins
        descriptors = 264 if early else 268 if release in ('r31', 'r32', 'r01') else 276
        return {
            **common,
            'g_builtin_table': ('shh', builtins),
            'g_builtin_ids': ('b', builtins),
            'g_builtin_names': ('s', names),
            'g_builtin_info': ('builtin', names + 1),
            'g_fixed_operands': ('BbbbiI', 62 if r10 else 50),
            'g_operand_desc_table': ('I', descriptors),
            'g_prepare_handler_kind': ('b', 48),
            'g_prepare_handler_index_by_op': ('b', 96),
            'g_add_fold_kind': ('9B', 9),
            'g_sub_fold_kind': ('9B', 9),
            'g_routine_stack_adjust': stack,
            'g_runtime_routine_names': ('s', helpers),
            'g_routine_clobbers': ('B', 184),
            'g_psd_op_sua_info': ('B', 488),
            'g_psd_op_written_operand': ('b', 256),
            'g_macro_written_operands': ('B', 54 if r10 else 64),
            'g_op_reachability_class': ('b', 256),
            'g_push_long_copy_templates': ('tmpl', 2),
            'g_push_short_copy_templates': ('tmpl', 2),
            'g_assign_long_copy_templates': ('tmpl', 4),
            'g_assign_short_copy_templates': ('tmpl', 4),
            'g_move_long_copy_templates': ('2tmpl', 2),
            'g_move_short_copy_templates': ('2tmpl', 2),
            'g_sua_op_table': ('bB', 244),
            'g_il_op_arity': ('b', 128),
            'g_phase_banners': phases,
        }

    if program == 'shcpep':
        effects = ('B', 181 if r10 else 184)
        return {
            **common,
            'g_sua_op_class_table': ('h', 256),
            'g_op_dest_operand': ('h', 256),
            'g_op_is_macro': ('h', 256),
            'g_sua_rec_type_table': ('h', 256),
            'g_sua_keep_op_table': ('h', 256),
            'g_runtime_call_reads_r0': effects,
            'g_runtime_call_reads_r1': effects,
            'g_runtime_call_changes_r0': effects,
            'g_helper_sptravel_table': stack,
            'g_reg_mask_table': ('I', 128),
            'g_op_reachability_class': ('b', 256),
            'g_mov_loc_size_table': ('8b', 8),
            'g_sub_op_table': ('bB', 244),
            'g_psd_op_names': ('s', 256),
            'g_phase_banner_table': phases,
        }

    return {
        **common,
        'g_backend_record_kind_table': ('h', 256),
        'g_runtime_helper_sp_adj': stack,
        'g_runtime_routine_names': ('s', helpers + 1),
        'g_rtlib_names': ('s', helpers),
        'g_opcode_format_index': ('opcode', 256),
        'g_instruction_format_table': ('format', 199 if r10 else 182),
        'g_pipeline_op_written_operand': ('b', 256),
        'g_pipeline_op_read_operands': ('b', 256),
        'g_pipeline_op_t_bit_use': ('b', 256),
        'g_pipeline_op_fpu_flags': ('b', 256),
        'g_pipeline_opcode_name_table': ('s', 240),
        'g_ss_reg_names': ('s', 116),
        'g_ss_opcode_names': ('s', 256),
        'g_ss_group_names': ('s', 22),
        'g_ss_pipe_names': ('s', 22),
        'g_record_kind_table_dbg': ('b', 32),
        'g_record_kind_table_nodbg': ('b', 32),
        'g_relax_mv_loc_size_table': ('8b', 8),
        'g_mv_loc_size_table': ('8b', 8),
        'g_register_names': ('s', 108 if r10 else 109),
        'g_size_suffixes': ('s', 3),
        'g_section_type_names': ('s', 4),
        'g_label_comment_prefixes': ('s', 6),
        'g_stmt_comment_names': ('s', 14),
        'g_dm_code_table': ('shh', 33 if early else 34),
        'g_dm_qual_table': ('ss', 4),
        'g_dm_builtin_table': ('ss', 10 if early else 11),
        'g_dm_decl_table': ('ss', 4),
        'g_dm_op_table': ('ss', 42),
        'g_dm_special_op_table': ('ss', 2),
        'g_phase_banner_table': phases,
        'g_c_title_str': ('ptr', None),
        'g_cpp_title_str': ('ptr', None),
        'g_page_label_buf': ('text', 32),
    }


# SHCASM keeps its listing and pipeline trace formats in read-only storage.
CONST = {
    'g_debug_file_name', 'g_str_semi_line', 'g_str_obj_listing_banner',
    'g_str_file_name_prefix', 'g_str_file_name_indent', 'g_str_listing_cols_1',
    'g_str_listing_cols_2', 'g_str_obj_prog_empty',
}


def rows(image, va, fmt, count):
    record = struct.Struct('<' + fmt)
    return record.iter_unpack(image.read(va, record.size * count))


def string(image, va):
    return quote(image.cstring(va)) if va else '0'


def resolve(symbols, va):
    if va not in symbols:
        raise ValueError(f'unknown pointer {va:#x} in backend table')
    return symbols[va]


def initializer(fields):
    return '{' + ', '.join(map(str, fields)) + '}'


def write(out, name, data):
    (out / (name + '.inc')).write_text(''.join('    ' + item + ',\n' for item in data))


def opcodes(image, va, count, out):
    """Follow the variant list of each opcode that has more than one encoding."""
    index, variants = [], []
    for op, (fmt, address) in enumerate(rows(image, va, 'B3xI', count)):
        name = '0'
        if address:
            name = f's_variants_{op:02x}'
            variants.append(f'static shcasm_opcode_match_entry {name}[] = {{')
            while True:
                match = struct.unpack('<Bbbbb3x', image.read(address, 8))
                variants.append('    ' + initializer((*match, '{0, 0, 0}')) + ',')
                if match[0] == 255:
                    break
                address += 8
            variants.append('};\n')
        index.append(initializer((fmt, '{0, 0, 0}', name)))
    (out / 'variants.inc').write_text('\n'.join(variants))
    return index


def formats(image, va, count, emitters):
    """Resolve both operand encoders to the corresponding C functions."""
    for base, group, lhs, rhs, a, b, c, d, text in rows(image, va, 'hhIIbbbbI', count):
        yield initializer((base, group, resolve(emitters, lhs), resolve(emitters, rhs),
                            a, b, c, d, string(image, text)))


def builtins(image, va, count, names, vc6, out):
    # Builtin 1 points at the first template run. VC6 omits two unused
    # slots from the pool. Translate each run address back to its C index.
    start = image.u32(va + 12)
    offsets = {}
    pool = []
    for index in range(48):
        if vc6 and index in (15, 19):
            pool.append('0')
            continue
        address = start + len(offsets) * 4
        offsets[address] = f'&g_builtin_tmpl_pool[{index}]'
        pool.append(resolve(names, image.u32(address)))
    write(out, 'builtin_tmpl_pool', pool)
    offsets[0] = '0'
    for flags, address in rows(image, va, 'II', count):
        yield initializer((flags, resolve(offsets, address)))


def table(image, va, kind, count, names):
    if kind in ('tmpl', '2tmpl'):
        for row in rows(image, va, 'I' if kind == 'tmpl' else 'II', count):
            fields = [resolve(names, p) for p in row]
            yield fields[0] if len(fields) == 1 else initializer(fields)
    elif kind in ('s', 'ss', 'shh'):
        for row in rows(image, va, kind.replace('s', 'I'), count):
            text = string(image, row[0])
            if kind == 's':
                yield text
            elif kind == 'ss':
                yield initializer((text, string(image, row[1])))
            else:
                yield initializer((text, *row[1:]))
    else:
        for row in rows(image, va, kind, count):
            if kind == 'I':
                yield f'0x{row[0]:08x}U'
            else:
                yield str(row[0]) if len(row) == 1 else initializer(row)


def extract(release, program, image, out):
    entries = addresses(CONFIG, program, release, image.base)
    schema = shapes(program, release)
    vc6 = release in VC6
    names = {0: '0'}
    if program == 'shcgen':
        names.update({va: '&' + name for va, name in templates.directory(release, image).items()})
    emitters = {va: name for name, va in entries.items() if name.startswith('emit_')}
    emitters[0] = '0'
    strings = []
    for name, va in entries.items():
        if name.startswith('emit_'):
            continue
        kind, count = schema.get(name, ('text', None))
        if kind in ('text', 'ptr', 'cptr'):
            readonly = kind == 'cptr' or name in CONST or name.startswith('g_str_pipe_')
            prefix = 'const ' if readonly else ''
            if kind in ('ptr', 'cptr'):
                definition = f'char *{name} = {string(image, image.u32(va))};'
            else:
                definition = f'char {name}[{count or ""}] = {string(image, va)};'
            strings.append(prefix + definition)
            continue

        if kind == 'opcode':
            data = opcodes(image, va, count, out)
        elif kind == 'format':
            data = formats(image, va, count, emitters)
        elif kind == 'builtin':
            data = builtins(image, va, count, names, vc6, out)
        elif kind == 'stack':
            # VC6 starts at label 1. Preserve direct indexing by label.
            data = (['0'] if vc6 else []) + list(table(image, va, 'i', count, names))
        elif kind == 'fatal':
            # Only codes 3300..3303 have text. The caller subtracts 3000.
            data = ['0'] * 300 + list(table(image, va, 's', count, names))
        else:
            data = list(table(image, va, kind, count, names))
            if name == 'g_phase_banners':
                # R26 and R28 reuse the empty phase 5 banner when the
                # temporary directory is unset.
                if data[5] != '""':
                    raise ValueError('expected an empty SHCGEN banner at phase 5')
                data[5] = 'g_empty_str'
            if name == 'g_builtin_names' and vc6:
                data.append('0')
        write(out, name[2:], data)
    (out / 'strings.inc').write_text('\n'.join(strings) + '\n')
