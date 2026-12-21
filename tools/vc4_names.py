"""Restore the Windows C dialect and declaration counts in temporary source copies."""

import re

INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]+"([^"]+)"')
TOP = 'top'
VERSIONS = dict(r10=5010, r26=5026, r28=5028, r31=5031, r32=5032, r01=5101, r03=5103)

# Prototypes in the program headers carry names for readers. VC4 counts each
# parameter, even if an earlier prototype has already used its spelling.
PROTOTYPE = re.compile(
    r'^([^;{}/#\n]*?(?:SHC_CDECL\s*\*?\s*(\w+)\)?|lnk_bind_table)\s*\()'
    r'([^;{}]*)(\)\s*;)', re.M)
PARAMETER = re.compile(r'\b([A-Za-z_]\w*[\s*]+)([A-Za-z_]\w*)(?=\s*(?:[,\[)]|SHCASM_LITERAL_MODE_PARAM|$))')
NARROW = re.compile(r'\b(?:(?:signed|unsigned)\s+)?(?:char|short)\b(?=\s+\w+\s*(?:,|$))')


def prototypes(text, old_style):
    """Restore unnamed parameters, keeping the names used by the callback types."""
    def prototype(declaration):
        name = declaration[2]
        if name in ('set_node_exhausted_handler', 'apply', 'g_field_reader'):
            return declaration[0]

        def unnamed(parameter):
            if parameter[2] in ('int', 'char', 'short', 'long', 'void'):
                return parameter[0]
            if name in ('emit_op1', 'emit_op2') and parameter[2] != 'op':
                return parameter[0]
            return parameter[1]

        arguments = declaration[3]
        if name in old_style:
            arguments = NARROW.sub('int', arguments)
        return declaration[1] + PARAMETER.sub(unnamed, arguments) + declaration[4]

    text = PROTOTYPE.sub(prototype, text)
    # Promotion can leave both branches with the same prototype.
    # One declaration lets the count above it apply to both branches.
    text = re.sub(r'^#if SHC_RELEASE [^\n]+\n([^#;{}]+SHC_CDECL[^#;{}]*;)\n#else\n\1\n#endif$',
                  r'\1', text, flags=re.M)
    return re.sub(r'(#define SHCASM_LITERAL_MODE_PARAM\s*,\s*int)\s+mode\b', r'\1', text)


DEFINITION = re.compile(
    r'\bSHC_CDECL\s+(\w+)\s*\(([^(){};]*)\)(?=\s*(?:\{|#else\b|#endif\b))')
PROMOTED = re.compile(r'(?:(?:signed|unsigned)\s+)?(?:short|char)\s+\w+$|NAME_LENGTH\s+\w+$')

# Most lists follow argument order. In these definitions an argument's
# declaration appears earlier, which matters to VC4's register selection.
FIRST = {
    'copy_string_to_line_width': 'dst',
    'append_iop_flow_site': 'table_label',
    'append_iop_indirect_branch': 'offset',
    'append_sized_value_to_data_record': 'size_code',
    'append_reloc_record_bytes': 'len',
    'select_push_template': 'src',
    'select_move_template': 'src',
    'push_macro_arg_to_buf': 'invocation_col',
}


def definitions(text, old_style):
    """Restore the marked functions' identifier lists in the private copy."""
    def definition(match):
        name = match[1]
        if name not in old_style:
            return match[0]
        args = [a.strip() for a in match[2].split(',')]
        # Two callbacks accept the full int required by their function type.
        # The flags byte also travels as an int, including bit 7.
        if name in ('emit_memory_operand', 'emit_signed_imm8_operand'):
            args[4] = 'short file_no'
        if name == 'init_expanded_record':
            args[2] = 'char flags'
        if not any(PROMOTED.fullmatch(arg) for arg in args):
            return match[0]  # alternate definition in a different release
        ids = [re.search(r'\w+$', arg)[0] for arg in args]
        signature = f"SHC_CDECL {name}({', '.join(ids)})"
        if name == 'select_node_template':
            args[2] = '#if SHC_VC6\nint layout;\n#else\nsigned char layout;\n#endif'
        if name == 'list_object_code_value':
            args.append(args.pop(0))
        elif FIRST.get(name) in ids:
            args.insert(0, args.pop(ids.index(FIRST[name])))
        return signature + '\n' + '\n'.join(a if a.startswith('#') else a + ';' for a in args)
    return DEFINITION.sub(definition, text)


def restore(text, old_style, header):
    """Only temporary Windows inputs use promoted calls and K&R definitions."""
    if header:
        return prototypes(text, old_style)
    if old_style:
        return definitions(text, old_style)
    return text


def declarations(row, counts):
    """Declare names without defining storage or changing the native sources."""
    # A group holds up to seven blocks of 32 names. An unused group and
    # an empty tail each declare the same tag, which VC counts only once.
    def groups(count):
        return (count // 32 + 6) // 7

    longest = groups(max(counts.values(), default=0))
    yield '#if SHC_VC4 || SHC_VC5'
    for release, version in VERSIONS.items():
        yield f'#if SHC_RELEASE == {version}'
        count = counts.get(release, 0)
        if groups(count) < longest:
            yield 'struct shc_no_names;'
        for start in range(0, count, 32):
            names = [f'shc_name_{row}_{i}' for i in range(start, min(start + 32, count))]
            yield f"extern int {', '.join(names)};"
        if count % 32 == 0:
            yield 'struct shc_no_names;'
        yield '#endif'
    yield '#endif'


def insert(path, entries):
    """Put the declarations above the identifier or include named by each row."""
    lines = path.read_text(encoding='utf-8').split('\n')
    locate = declared if path.suffix == '.h' else place
    additions = {}
    for index, name, counts in entries:
        line = locate(lines, name)
        if line is None:
            raise ValueError(f'{path} has no {name}')
        additions.setdefault(line, []).append((index, name, counts))

    output = []
    for line, text in enumerate(lines):
        for index, name, counts in additions.get(line, ()):
            if name == TOP:
                output.append('#include "shc_release.h"')
            output.extend(declarations(index, counts))
        if line in additions:
            output.append(f'#line {line + 1}')
        output.append(text)
    path.write_text('\n'.join(output), encoding='utf-8')


def place(rows: list[str], name: str):
    """Find the paragraph that defines a name, or an include."""
    if name == TOP or name.endswith('.h'):
        for at, row in enumerate(rows):
            include = INCLUDE.match(row)
            if include and name in (TOP, include[1]):
                return at
        return None

    # A definition can have old-style parameter declarations before its
    # opening brace. Prefer the definition to a prototype or a macro call.
    def after(at):
        return '\n'.join(rows[at:at + 20]).split(name, 1)[1]

    mention = re.compile(rf'^(?:(?:[A-Za-z_]|#define ).*\b)?{re.escape(name)}\b')
    definition = re.compile(r'[^;{]*?(?:\)\s*(?:\w[^;{}()]*;\s*)+)?\{')
    found = [at for at, row in enumerate(rows) if mention.match(row)]
    body = [at for at in found if not rows[at].startswith('#define') and definition.match(after(at))]
    if not found:
        # clang-format can put the return type on a line by itself.
        wrapped = re.compile(rf'^\s+(?:SHC_CDECL )?{re.escape(name)}\(')
        body = [at - 1 for at, row in enumerate(rows)
                if at and wrapped.match(row) and re.match(r'[A-Za-z_][^;]*$', rows[at - 1])
                and re.match(r'[^;{]*\{', after(at))]
    at = next(iter(body or found), None)
    while at and rows[at - 1].strip() and rows[at - 1] != '}':
        at -= 1
    return at


def declared(rows: list[str], name: str):
    """Find the beginning of a declaration in a header."""
    if name.endswith('.h'):
        return place(rows, name)
    own = re.compile(r'(?:extern\b|typedef\b|struct\b|union\b|enum\b|[A-Za-z_]).*?'
                     rf'(?<!\[)\b{re.escape(name)}\b\s*(?:\[.*\])*\s*(?:[;({{]|$)')
    at = next((at for at, row in enumerate(rows) if own.match(row) or row.startswith(f'{name}(')), None)
    if at is None:
        return place(rows, name)
    while at and rows[at - 1].strip():
        if re.search(r'(?:[;}]|\*/)$', rows[at - 1]) or rows[at - 1].startswith('#'):
            break
        at -= 1
    return at
