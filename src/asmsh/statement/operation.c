// A statement's operation field: the mnemonic or the directive, its
// qualifier and its size, and the tables they are found in.
#include "asmsh_diagnostic.h"
#include "asmsh_dsp.h"
#include "asmsh_field.h"
#include "asmsh_macro.h"
#include "asmsh_option.h"
#include "asmsh_statement.h"

// The longest operation name identify_opcode reads, and the longest
// qualifier.
#define NAME_BYTES 32
#define QUALIFIER_BYTES 3

#if SHC_VC4
// R26's original loads the statement's kind for each test. VC4.0 at /O2 does
// so only for a volatile object. R10's code is the same either way.
#define STATEMENT_KIND (*(volatile signed char *)&g_statement_kind)
#else
#define STATEMENT_KIND g_statement_kind
#endif

int SHC_CDECL parse_opcode(void)
{
    int status;
    short qualifier;

    if (!g_field_status) {
        status = identify_opcode();
        if (STATEMENT_KIND == STATEMENT_MACRO_CALL ||
            STATEMENT_KIND == STATEMENT_DSP ||
            STATEMENT_KIND == STATEMENT_REPEAT) {
            return 0;
        }
        // Both originals test status again before each step. With one
        // test, R10's code is 20 bytes shorter and R26's 21.
        if (!status) {
            qualifier = (short)match_opcode_qualifier();
            if (qualifier == 1) {
                return 0;
            }
        }
        if (!status) {
            while (FIELD_LENGTH > 0) {
                match_opcode_suffix();
            }
        }
        if (!status) {
            if ((signed char)g_statement_kind == STATEMENT_INSTRUCTION) {
                select_opcode_form();
                select_instruction_suffix();
                return 0;
            }
            if ((signed char)g_statement_kind == STATEMENT_DIRECTIVE) {
                select_directive_suffix();
                return 0;
            }
        }
        return 0;
    } else {
        g_statement_kind = STATEMENT_NONE;
        return 1;
    }
}

int SHC_CDECL identify_opcode(void)
{
    const char *begin;
    char spelling[NAME_BYTES];
    int len;
    const asmsh_operation *selected;
    short dsp_check, repeat;
    int id, status;

    begin = g_field_text;
    if (*g_field_text != '.') {
        g_statement_kind = STATEMENT_INSTRUCTION;
        apply_shcpu();
        g_cpu_settled = 1;
    } else {
        g_statement_kind = STATEMENT_DIRECTIVE;
        g_field_text++;
        g_field_length--;
    }
    len = read_opcode_name(NAME_BEFORE_QUALIFIER, spelling, NAME_BYTES);
    if (len) {
        if ((signed char)g_statement_kind == STATEMENT_INSTRUCTION) {
            if (len >= 1 && len <= NAME_BYTES) {
                selected = (const asmsh_operation *)find_opcode(spelling);
                if (selected) {
                    g_operation = selected;
                    status = 0;
                    return status;
                }
                dsp_check = identify_dsp_opcode(spelling, len);
                if (dsp_check == 1) {
                    g_statement_kind = STATEMENT_DSP;
                    status = 0;
                    return status;
                } else if (!dsp_check) {
                    repeat = identify_dsp_repeat(spelling, len);
                    if (repeat == 1) {
                        g_statement_kind = STATEMENT_REPEAT;
                        status = 0;
                        return status;
                    } else if (!repeat && *g_field_text != '/') {
                        status = lookup_macro_call(spelling, 1);
                        if (!status) {
                            g_statement_kind = STATEMENT_MACRO_CALL;
                            status = 0;
                            return status;
                        }
                    }
                }
            }
        } else if (len >= 1 && len <= NAME_BYTES) {
            selected = (const asmsh_operation *)find_directive(spelling);
            if (selected) {
                g_operation = selected;
                if (selected->directive.settles_cpu == 1) {
                    apply_shcpu();
                    g_cpu_settled = 1;
                }
                // Nothing reads this 0. R10's original stores it, and VC4.0
                // at /Od builds the store only while it is written.
                id = 0;
                id = g_operation->directive.code;
                if (id == DIRECTIVE_END || id == DIRECTIVE_AIF ||
                    id == DIRECTIVE_AELSE || id == DIRECTIVE_AENDI ||
                    id == DIRECTIVE_AELIF || id == DIRECTIVE_AIFDEF) {
                    g_statement_skipped = 0;
                }
                status = 0;
                return status;
            }
        }
    }
    report_error(ASMSH_ILLEGAL_MNEMONIC, begin);
    g_operation = NULL;
    status = 1;
    return status;
}

int SHC_CDECL match_opcode_qualifier(void)
{
    const asmsh_opcode *opcode;
    int name_size;
    const asmsh_qualifier *allowed;
    char text[QUALIFIER_BYTES];
    int status;

    status = 0;
    opcode = &g_operation->instruction;
    if (!g_field_length) {
        if ((signed char)g_statement_kind == STATEMENT_INSTRUCTION &&
            opcode->qualifiers) {
            if (INSTRUCTION_HAS(opcode, INSTRUCTION_OPTIONAL_QUALIFIER)) {
                status = 0;
                return status;
            }
            report_error(ASMSH_ILLEGAL_MNEMONIC, NULL);
            g_operation = NULL;
            status = 1;
        }
        return status;
    }
    if (*g_field_text == '/') {
        if ((signed char)g_statement_kind == STATEMENT_DIRECTIVE) {
            report_error(ASMSH_ILLEGAL_MNEMONIC, NULL);
            g_operation = NULL;
            status = 1;
            return status;
        }
        if (!opcode->qualifiers) {
            report_error(ASMSH_ILLEGAL_MNEMONIC, NULL);
            g_operation = NULL;
            status = 1;
            return status;
        }
    } else if (*g_field_text == '.') {
        if ((signed char)g_statement_kind == STATEMENT_INSTRUCTION &&
            opcode->qualifiers) {
            if (INSTRUCTION_HAS(opcode, INSTRUCTION_OPTIONAL_QUALIFIER)) {
                status = 0;
                return status;
            }
            report_error(ASMSH_ILLEGAL_MNEMONIC, NULL);
            g_operation = NULL;
            status = 1;
        }
        return status;
    }
    g_field_text++;
    g_field_length--;
    name_size = read_opcode_name(NAME_BEFORE_QUALIFIER, text, QUALIFIER_BYTES);
    if (name_size) {
        if (g_field_length > 0 && *g_field_text == '/') {
            status = 1;
        } else if (name_size >= 1 && name_size <= QUALIFIER_BYTES) {
            if (opcode->qualifiers) {
                allowed = opcode->qualifiers;
                status = 1;
                while ((signed char)allowed->name[0] != -1 &&
                       (signed char)allowed->name[1] != -1 &&
                       (signed char)allowed->name[2] != -1) {
                    if ((signed char)allowed->name[0] == text[0] &&
                        (signed char)allowed->name[1] == text[1] &&
                        (signed char)allowed->name[2] == text[2]) {
                        g_qualifier = allowed;
                        g_form_mask = allowed->forms;
                        status = 0;
                        break;
                    }
                    allowed++;
                }
            } else {
                status = 1;
            }
        } else {
            status = 1;
        }
    } else {
        status = 1;
    }
    if (status == 1) {
        report_error(ASMSH_ILLEGAL_MNEMONIC, NULL);
        g_operation = NULL;
    }
    return status;
}

// Set g_suffix to text[0]'s entry in the size list sizes, and return from
// match_opcode_suffix. A size the list lacks, or a second one, reports
// ASMSH_ILLEGAL_OPERATION_SIZE_807 at start. next names the walk's label.
// The originals spell the lookup out for each kind of
// operation. R10's leaves the walk at the list's end in one jump, and
// VC4.0 at /Od builds a loop's break as a jump over a jump out.
#define MATCH_SIZE(sizes, next)                                                \
    if (sizes) {                                                               \
        if (g_suffix) {                                                        \
            report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, start);             \
            return;                                                            \
        }                                                                      \
        candidate = sizes;                                                     \
    next:                                                                      \
        if (candidate->letter == text[0]) {                                    \
            g_suffix = candidate;                                              \
            return;                                                            \
        }                                                                      \
        if (candidate->letter != -1) {                                         \
            candidate++;                                                       \
            goto next;                                                         \
        }                                                                      \
    }                                                                          \
    report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, start)

void SHC_CDECL match_opcode_suffix(void)
{
    const char *start;
    int length;
    const asmsh_suffix *candidate;
    const asmsh_opcode *machine_row;
    char text[1];
    const asmsh_directive *directive_row;

    start = g_field_text;
    g_field_text++;
    g_field_length--;
    length = read_opcode_name(NAME_ALONE, text, 1);
    // With a limit of 1, a length is 0 or 1. The originals
    // still test for 1 inside the test for 0, with a report for each.
    if (length) {
        if (length == 1) {
            if ((signed char)g_statement_kind == STATEMENT_DIRECTIVE) {
                directive_row = &g_operation->directive;
                MATCH_SIZE(directive_row->sizes, next_directive_size);
            } else {
                machine_row = &g_operation->instruction;
                MATCH_SIZE(machine_row->sizes, next_instruction_size);
            }
        } else {
            report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, start);
        }
    } else {
        report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, start);
    }
}

void SHC_CDECL select_instruction_suffix(void)
{
    const asmsh_opcode *instruction;
    const asmsh_suffix *candidate;

    if (!g_suffix) {
        instruction = &g_operation->instruction;
        if (instruction->sizes) {
            candidate = instruction->sizes;
            while (candidate->letter != -1) {
                if (candidate->letter == ' ') {
                    g_suffix = candidate;
                    return;
                }
                candidate++;
            }
        }
    }
}

void SHC_CDECL select_directive_suffix(void)
{
    const asmsh_directive *directive;
    const asmsh_suffix *suffix;

    if (!g_suffix) {
        directive = &g_operation->directive;
        if (directive->sizes) {
            suffix = directive->sizes;
            while (suffix->letter != -1) {
                if (suffix->letter == ' ') {
                    g_suffix = suffix;
                    return;
                }
                suffix++;
            }
        }
    }
}

void SHC_CDECL select_opcode_form(void)
{
    const asmsh_opcode *opcode;
    const asmsh_opcode_form *form;
    const asmsh_operand_table *table;

    opcode = &g_operation->instruction;
    // Both originals test opcode, the address of a member, which can't be
    // NULL. Without the test, R10's code is 15 bytes shorter and R26's 9.
    if (!opcode) {
        return;
    }
    form = opcode->forms;
    if (g_form_mask) {
        while (form->mask != -1) {
            if (form->mask & g_form_mask) {
                break;
            }
            form++;
        }
    }
    g_opcode_form = form;
    table = form->table;
    g_opcode_table = table;
}

int SHC_CDECL read_opcode_name(int mode, char *out, int limit)
{
    int i, bytes, overflow;
    char delimiter;
    char dot;
    char ch;
    char *text;

    delimiter = '.';
    dot = '.';
    text = out;
    for (i = 0; i < limit; i++) {
        *out++ = ' ';
    }
    bytes = 0;
    overflow = 0;
    out = text;
    if (mode == NAME_BEFORE_QUALIFIER) {
        delimiter = '/';
    }
    while (g_field_length > 0) {
#if SHC_VC4 && SHC_RELEASE == 5010
        // R10's original reads the byte again for each test and for the
        // store, where R26's keeps it in ch.
        if (*g_field_text != delimiter && *g_field_text != dot) {
#else
        ch = *g_field_text;
        if (ch != delimiter && ch != dot) {
#endif
            if (bytes >= limit) {
                overflow = 1;
            } else {
                bytes++;
#if SHC_VC4 && SHC_RELEASE == 5010
                ch = *g_field_text;
#endif
                if (ch >= 'a' && ch <= 'z') {
                    ch -= 'a' - 'A';
                }
                *out++ = ch;
            }
            g_field_text++;
            g_field_length--;
        } else {
            if (overflow) {
                bytes = 0;
            }
            return bytes;
        }
    }
    if (overflow) {
        bytes = 0;
    }
    return bytes;
}

// Set word to the next four bytes at p, the first in its high byte, and
// move p past them. A byte from 0x80 up is a negative char, which sets
// every bit above its own.
#define PACK_NAME(word, p)                                                     \
    word = (int)((unsigned int)*p++ << 24);                                    \
    word |= (int)((unsigned int)*p++ << 16);                                   \
    word |= (int)((unsigned int)*p++ << 8);                                    \
    word |= *p++

const asmsh_opcode *SHC_CDECL find_opcode(const char *name)
{
    int packed_name[3];
    const asmsh_opcode *entry;
    int mid, lower, high;

    if (!(signed char)g_opcodes_ready) {
        filter_opcodes();
        filter_registers();
        g_opcodes_ready = 1;
    }
    PACK_NAME(packed_name[0], name);
    PACK_NAME(packed_name[1], name);
    PACK_NAME(packed_name[2], name);
#if !defined(_MSC_VER)
    // With no rows, the originals compare rows 0 and -1.
    if (g_opcode_count <= 0) {
        return NULL;
    }
#endif
    lower = 0;
    high = g_opcode_count - 1;
    for (;;) {
        mid = lower + (high - lower) / 2;
        if (mid == lower) {
            if (g_opcodes[lower].name[0] == packed_name[0] &&
                g_opcodes[lower].name[1] == packed_name[1] &&
                g_opcodes[lower].name[2] == packed_name[2]) {
                entry = &g_opcodes[lower];
                return entry;
            }
            if (g_opcodes[high].name[0] == packed_name[0] &&
                g_opcodes[high].name[1] == packed_name[1] &&
                g_opcodes[high].name[2] == packed_name[2]) {
                entry = &g_opcodes[high];
                return entry;
            }
            entry = NULL;
            return entry;
        }
        if (g_opcodes[mid].name[0] == packed_name[0]) {
            if (g_opcodes[mid].name[1] == packed_name[1]) {
                if (g_opcodes[mid].name[2] == packed_name[2]) {
                    entry = &g_opcodes[mid];
                    return entry;
                }
                if (g_opcodes[mid].name[2] < packed_name[2]) {
                    lower = mid;
                } else {
                    high = mid;
                }
            } else if (g_opcodes[mid].name[1] < packed_name[1]) {
                lower = mid;
            } else {
                high = mid;
            }
        } else if (g_opcodes[mid].name[0] < packed_name[0]) {
            lower = mid;
        } else {
            high = mid;
        }
    }
}

const asmsh_directive *SHC_CDECL find_directive(const char *name)
{
    int packed_name[3];
    const asmsh_directive *entry;
    int mid, lower, high;

    PACK_NAME(packed_name[0], name);
    PACK_NAME(packed_name[1], name);
    PACK_NAME(packed_name[2], name);
#if !defined(_MSC_VER)
    if (g_directive_count <= 0) {
        return NULL;
    }
#endif
    lower = 0;
    high = g_directive_count - 1;
    for (;;) {
        mid = lower + (high - lower) / 2;
        if (mid == lower) {
            if (g_directives[lower].name[0] == packed_name[0] &&
                g_directives[lower].name[1] == packed_name[1] &&
                g_directives[lower].name[2] == packed_name[2]) {
                entry = &g_directives[lower];
                return entry;
            }
            if (g_directives[high].name[0] == packed_name[0] &&
                g_directives[high].name[1] == packed_name[1] &&
                g_directives[high].name[2] == packed_name[2]) {
                entry = &g_directives[high];
                return entry;
            }
            entry = NULL;
            return entry;
        }
        if (g_directives[mid].name[0] == packed_name[0]) {
            if (g_directives[mid].name[1] == packed_name[1]) {
                if (g_directives[mid].name[2] == packed_name[2]) {
                    entry = &g_directives[mid];
                    return entry;
                }
                if (g_directives[mid].name[2] < packed_name[2]) {
                    lower = mid;
                } else {
                    high = mid;
                }
            } else if (g_directives[mid].name[1] < packed_name[1]) {
                lower = mid;
            } else {
                high = mid;
            }
        } else if (g_directives[mid].name[0] < packed_name[0]) {
            lower = mid;
        } else {
            high = mid;
        }
    }
}

#if SHC_VC4
// The originals copy an instruction's flags as a word: the
// byte and the three after it.
#define FLAGS_WORD(row) (*(int *)&(row).flags)
#else
#define FLAGS_WORD(row) ((row).flags)
#endif

void SHC_CDECL filter_opcodes(void)
{
    int selected;
    short count;
    int i;

    switch ((signed char)g_cpu) {
    case CPU_SH1:
        selected = CPU_TARGET(CPU_SH1);
        break;
    case CPU_SH2:
        selected = CPU_TARGET(CPU_SH2);
        break;
    case CPU_SH3:
        selected = CPU_TARGET(CPU_SH3);
        break;
    case CPU_SHDSP:
        selected = CPU_TARGET(CPU_SHDSP);
        break;
    case CPU_SH3E:
        selected = CPU_TARGET(CPU_SH3E);
        break;
    case CPU_SH4:
        selected = CPU_TARGET(CPU_SH4);
        if ((signed char)g_private_option == 1) {
            selected |= TARGET_PRIVATE;
        }
        if ((signed char)g_emulation == 1) {
            selected |= TARGET_EMULATION;
        }
        break;
    case CPU_SH2E:
        selected = CPU_TARGET(CPU_SH2E);
        break;
    case CPU_SH3DSP:
        selected = CPU_TARGET(CPU_SH3DSP);
        break;
#if !defined(_MSC_VER)
    default:
        return;
#endif
    }
    count = 0;
#if SHC_VC4 && SHC_RELEASE != 5010
    // R26's original keeps selected, count, i, the bound and its walk of
    // the rows in the registers that VC4.0 at /O2 gives them only with
    // these locals. It copies the name by index and the rest through dest:
    // with the name copied through dest too, 206 bytes differ.
    {
        int mask, targets;
        short limit;

        limit = g_opcode_count;
        mask = selected;
        for (i = 0; limit > i; i++) {
            targets = g_opcodes[i].targets;
            if (targets & mask) {
                int index;

                index = count;
                if (i != index) {
                    asmsh_opcode *dest;

                    dest = &g_opcodes[index];
                    g_opcodes[index].name[0] = g_opcodes[i].name[0];
                    g_opcodes[index].name[1] = g_opcodes[i].name[1];
                    g_opcodes[index].name[2] = g_opcodes[i].name[2];
                    dest->qualifiers = g_opcodes[i].qualifiers;
                    dest->sizes = g_opcodes[i].sizes;
                    dest->forms = g_opcodes[i].forms;
                    FLAGS_WORD(*dest) = FLAGS_WORD(g_opcodes[i]);
                }
                count++;
            }
        }
    }
#else
    for (i = 0; i < g_opcode_count; i++) {
        if (selected & g_opcodes[i].targets) {
            if (i != count) {
                g_opcodes[count].name[0] = g_opcodes[i].name[0];
                g_opcodes[count].name[1] = g_opcodes[i].name[1];
                g_opcodes[count].name[2] = g_opcodes[i].name[2];
                g_opcodes[count].qualifiers = g_opcodes[i].qualifiers;
                g_opcodes[count].sizes = g_opcodes[i].sizes;
                g_opcodes[count].forms = g_opcodes[i].forms;
                FLAGS_WORD(g_opcodes[count]) = FLAGS_WORD(g_opcodes[i]);
            }
            // R10's original widens count to add 1. VC4.0 at /Od builds
            // count++ as an inc of the short in place.
            count = (short)(count + 1);
        }
    }
#endif
    g_opcode_count = count;
}
