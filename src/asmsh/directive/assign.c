// The directives that name a value or a register: .EQU and .ASSIGN in
// both passes, and .REG.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_dsp.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_pass.h"
#include "asmsh_symbol.h"

// What g_row_flags has for a statement that lists its value, and for one
// whose value is the location in a section.
#define ROW_VALUE ROW_CODE
#define ROW_LOCATION (ROW_CODE | ROW_UNREAD)

// The value's words, high first, as the packet holds them.
#define VALUE_WORD(value, i) (((const int *)&(value))[(int)(i)])

// A value refused: the label is defined as 0, in no section.
#define CLEAR_VALUE()                                                          \
    result_value.high = 0;                                                     \
    result_value.low = 0;                                                      \
    section_id = 0;                                                            \
    related = NULL;                                                            \
    g_row_flags = ROW_VALUE

// The value read, and the row that shows it.
#define READ_VALUE()                                                           \
    read_operand_value(operand, &result_value, &section_id, &related);         \
    if (operand->flags & VALUE_LOCATION) {                                     \
        g_row_flags = ROW_LOCATION;                                            \
    } else {                                                                   \
        g_row_flags = ROW_VALUE;                                               \
    }

void SHC_CDECL queue_equate(void)
{
    asmsh_term *terms;
    short section_id;
    asmsh_symbol *label;
    short saved;
    asmsh_value result_value;
    int error;
    short needs_terms;
    char wi, byte_place;
    asmsh_section *related;
    short found;
    char byte;
    char cursor;
    asmsh_expression *operand;

    saved = 0;
    needs_terms = 0;
    g_row_flags = 0;
    if (!g_has_label) {
        report_error(ASMSH_SYMBOL_NOT_FOUND, NULL);
        return;
    } else if (g_label_local == 1) {
        report_error(ASMSH_ILLEGAL_LOCAL_LABEL, NULL);
        return;
    }
    read_operand_field(1);
    if (!g_field_status && g_field_length) {
        error = (short)parse_expression(PARSE_EXPRESSION, g_field_text,
                                        g_field_length, &operand, 4);
        if (!error) {
            if (operand->kind == EXPR_VALUE) {
                if (!(operand->flags & (VALUE_UNDEFINED | VALUE_LOW_BITS))) {
                    if (operand->place & PLACE_COMBINED) {
                        report_error(ASMSH_INVALID_RELATIVE_SYMBOL_IN_OPERAND,
                                     g_field_text);
                        CLEAR_VALUE();
                    } else if (operand->flags & VALUE_EXTERNAL) {
                        if (operand->place & (PLACE_SECTION | PLACE_COMBINED)) {
                            report_error(
                                ASMSH_INVALID_RELATIVE_SYMBOL_IN_OPERAND,
                                g_field_text);
                            CLEAR_VALUE();
                        } else {
                            needs_terms = 1;
                            saved = save_terms(operand, &terms);
                            READ_VALUE();
                        }
                    } else {
                        READ_VALUE();
                    }
                    error = check_field_end();
                } else {
                    report_error(ASMSH_INVALID_RELATIVE_SYMBOL_IN_OPERAND,
                                 g_field_text);
                    CLEAR_VALUE();
                }
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
                CLEAR_VALUE();
            }
        } else {
            CLEAR_VALUE();
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
        CLEAR_VALUE();
    }
    found = lookup_symbol(LOOKUP_DEFINE, &g_label, &label);
    if (!found) {
        label->flags |= SYMBOL_EQU;
        if (g_debug_symbols <= DEBUG_SYMBOLS_ON) {
            label->flags |= SYMBOL_DEBUG;
        }
        assign_symbol_section(label, &result_value, section_id, related);
        if (needs_terms == 1) {
            if (saved) {
                label->saved = terms;
                label->field_3c = operand->flags;
                label->place = operand->place;
            } else {
                label->saved = new_constant_term();
                if (!label->saved) {
                    report_error(ASMSH_MEMORY_OVERFLOW_958, NULL);
                }
            }
        }
        PACKET[0] = DIRECTIVE_EQU;
        for (wi = 0; wi < 2; ++wi) {
            for (byte_place = 0; byte_place < 4; ++byte_place) {
                byte = (char)(VALUE_WORD(result_value, wi) >>
                              (24 - byte_place * 8));
                cursor = (char)(4 * wi + byte_place + 1);
                PACKET[(int)cursor] = byte;
            }
        }
        queue_packet(TAG_DIRECTIVE, VALUE_PACKET_BYTES);
        check_repeat_bound(label, STATEMENT_DIRECTIVE,
                           g_operation->directive.code);
    } else if (found & FOUND_REGISTER) {
        report_at(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, g_label.line, 0);
    } else {
        report_at(ASMSH_MULTIPLE_SYMBOLS, g_label.line, 0);
    }
}

// The row shows the packet's low word.
#if SHC_VC4 && SHC_RELEASE == 5010
// R10's original copies the word a byte at a time.
#define LIST_LOW_WORD()                                                        \
    for (index = 0; index < 4; ++index) {                                      \
        g_render_bytes[index] = PACKET[index + VALUE_PACKET_LOW];              \
    }                                                                          \
    g_render_remaining = 4
#elif SHC_VC4
// R26's original copies the word whole and then stores the count. VC4.0 at
// /O2 stores the count first, unless both are volatile.
#define LIST_LOW_WORD()                                                        \
    *(volatile int *)g_render_bytes =                                          \
        *(volatile int *)(PACKET + VALUE_PACKET_LOW);                          \
    *(volatile int *)&g_render_remaining = 4
#else
#define LIST_LOW_WORD()                                                        \
    memcpy(g_render_bytes, PACKET + VALUE_PACKET_LOW, 4);                      \
    g_render_remaining = 4
#endif

void SHC_CDECL read_equate(void)
{
#if SHC_VC4 && SHC_RELEASE == 5010
    int index;
#endif

    LIST_LOW_WORD();
}

// .ASSIGN's packet after the value: the value's section id, its section and
// the symbol.
#define ASSIGN_ID VALUE_PACKET_BYTES
#define ASSIGN_SECTION (ASSIGN_ID + 2)
#define ASSIGN_SYMBOL (ASSIGN_SECTION + (int)sizeof(asmsh_section *))
#define ASSIGN_BYTES (ASSIGN_SYMBOL + (int)sizeof(asmsh_symbol *))

// Give the symbol the value, and queue the two. The originals write each
// field high byte first. The native build copies the two pointers as they
// are, at the host's width.
#if defined(_MSC_VER)
#define ASSIGN()                                                               \
    assign_symbol_section(binding, &value, ref, block);                        \
    PACKET[0] = DIRECTIVE_ASSIGN;                                              \
    for (i = 0; i < 2; ++i) {                                                  \
        for (j = 0; j < 4; ++j) {                                              \
            byte = (char)(VALUE_WORD(value, i) >> (24 - j * 8));               \
            position = (char)(4 * i + j + 1);                                  \
            PACKET[(int)position] = byte;                                      \
        }                                                                      \
    }                                                                          \
    for (i = 0; i < 2; ++i) {                                                  \
        PACKET[(int)i + ASSIGN_ID] = (char)(ref >> (8 - i * 8));               \
    }                                                                          \
    for (i = 0; i < 4; ++i) {                                                  \
        PACKET[(int)i + ASSIGN_SECTION] = (char)((int)block >> (24 - i * 8));  \
    }                                                                          \
    for (i = 0; i < 4; ++i) {                                                  \
        PACKET[(int)i + ASSIGN_SYMBOL] = (char)((int)binding >> (24 - i * 8)); \
    }                                                                          \
    queue_packet(TAG_DIRECTIVE, ASSIGN_BYTES);                                 \
    check_repeat_bound(binding, STATEMENT_DIRECTIVE,                           \
                       g_operation->directive.code)
#else
#define ASSIGN()                                                               \
    assign_symbol_section(binding, &value, ref, block);                        \
    PACKET[0] = DIRECTIVE_ASSIGN;                                              \
    encode_words((const int *)&value, PACKET + 1, 2);                          \
    PACKET[ASSIGN_ID] = (unsigned char)((unsigned short)ref >> 8);             \
    PACKET[ASSIGN_ID + 1] = (unsigned char)ref;                                \
    copy_bytes((const unsigned char *)&block, PACKET + ASSIGN_SECTION,         \
               sizeof(block));                                                 \
    copy_bytes((const unsigned char *)&binding, PACKET + ASSIGN_SYMBOL,        \
               sizeof(binding));                                               \
    queue_packet(TAG_DIRECTIVE, ASSIGN_BYTES);                                 \
    check_repeat_bound(binding, STATEMENT_DIRECTIVE,                           \
                       g_operation->directive.code)
#endif

void SHC_CDECL queue_assignment(void)
{
    asmsh_symbol *binding;
    asmsh_expression *operand;
    asmsh_section *block;
    asmsh_value value;
    short ref, found;
    int rc;
#if defined(_MSC_VER)
    char i, j, byte, position;
#endif

    g_row_flags = 0;
    if (!g_has_label) {
        report_error(ASMSH_SYMBOL_NOT_FOUND, NULL);
        return;
    } else if (g_label_local == 1) {
        report_error(ASMSH_ILLEGAL_LOCAL_LABEL, NULL);
        return;
    }
    value.high = 0;
    value.low = 0;
    ref = 0;
    block = NULL;
    g_row_flags = ROW_VALUE;
    read_operand_field(1);
    if (!g_field_status && g_field_length) {
        rc = (short)parse_expression(PARSE_EXPRESSION, g_field_text,
                                     g_field_length, &operand, 4);
        if (!rc) {
            if (operand->kind == EXPR_VALUE) {
                if (!(operand->flags &
                      (VALUE_EXTERNAL | VALUE_UNDEFINED | VALUE_LOW_BITS))) {
                    if (!(operand->place & PLACE_COMBINED)) {
                        read_operand_value(operand, &value, &ref, &block);
                        if (operand->flags & VALUE_LOCATION) {
                            g_row_flags = ROW_LOCATION;
                        } else {
                            g_row_flags = ROW_VALUE;
                        }
                    } else {
                        report_error(ASMSH_INVALID_RELATIVE_SYMBOL_IN_OPERAND,
                                     g_field_text);
                    }
                    rc = check_field_end();
                } else {
                    report_error(ASMSH_INVALID_RELATIVE_SYMBOL_IN_OPERAND,
                                 g_field_text);
                }
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
            }
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    found = lookup_symbol(LOOKUP_DECLARE, &g_label, &binding);
    if (found & FOUND_REGISTER) {
        report_at(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, g_label.line, 0);
        return;
    }
    if (binding->flags & SYMBOL_DEFINED) {
        if (!(binding->flags & SYMBOL_ASSIGN)) {
            report_at(ASMSH_MULTIPLE_SYMBOLS, g_label.line, 0);
            binding->flags |= SYMBOL_REDEFINED;
        } else {
            ASSIGN();
        }
    } else {
        binding->flags |= SYMBOL_DEFINED | SYMBOL_ASSIGN;
        if (g_debug_symbols <= DEBUG_SYMBOLS_ON) {
            binding->flags |= SYMBOL_DEBUG;
        }
        ASSIGN();
    }
}

void SHC_CDECL read_assignment(void)
{
    asmsh_value result;
    unsigned short number;
    asmsh_section *section;
    asmsh_symbol *binding, *source;
    int index;

    decode_words(PACKET + 1, (unsigned int *)&result, 2);
    number = 0;
    // R10's original sign-extends number. VC4.0 at /Od does that only from
    // the cast to short.
    for (index = 0; index < 2; ++index) {
        number =
            (unsigned short)((short)number |
                             (((signed char)PACKET[index + ASSIGN_ID] & 0xff)
                              << (8 - index * 8)));
    }
#if defined(_MSC_VER)
    decode_words(PACKET + ASSIGN_SECTION, (unsigned int *)&section, 1);
    decode_words(PACKET + ASSIGN_SYMBOL, (unsigned int *)&source, 1);
#else
    copy_bytes(PACKET + ASSIGN_SECTION, (unsigned char *)&section,
               sizeof(section));
    copy_bytes(PACKET + ASSIGN_SYMBOL, (unsigned char *)&source,
               sizeof(source));
#endif
    binding = source;
    LIST_LOW_WORD();
    if (binding->flags & SYMBOL_ASSIGN) {
        assign_symbol_section(binding, &result, number, section);
    }
}

// lookup_symbol's codes for R0 and R15. A .REG name's value has bit n set
// for Rn.
#define CODE_R0 1
#define CODE_R15 16

void SHC_CDECL assign_register(void)
{
    short length;
    asmsh_value reg_mask;
    const char *source;
    short need_close;
    char flags;
    asmsh_section *target_section;
    short lookup;
    asmsh_symbol_name given_name;
    short remaining;
    const char *operand_name;
    int status;
    unsigned short section_id;
    asmsh_symbol *dest;

#include "register_operand.inc"
    if (lookup & FOUND_REGISTER) {
        lookup &= FOUND_CODE;
        if (lookup <= CODE_R15) {
            reg_mask.high = 0;
            reg_mask.low = 1U << (lookup - CODE_R0);
        } else {
            report_error(ASMSH_ILLEGAL_REGISTER_NAME_513, operand_name);
            return;
        }
    } else if ((dest->flags & (SYMBOL_ALIAS | SYMBOL_REGISTER)) ==
               (SYMBOL_ALIAS | SYMBOL_REGISTER)) {
        reg_mask.high = dest->value.high;
        reg_mask.low = dest->value.low;
    } else {
        report_error(ASMSH_ILLEGAL_REGISTER_NAME_513, operand_name);
        return;
    }
    status = check_field_end();
    (void)status;
    lookup = lookup_symbol(LOOKUP_DEFINE, &g_label, &dest);
    if (lookup & FOUND_REGISTER) {
        report_at(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, g_label.line, 0);
        return;
    } else if (lookup & FOUND_REDEFINED) {
        report_at(ASMSH_MULTIPLE_SYMBOLS, g_label.line, 0);
        return;
    } else {
        dest->flags |= SYMBOL_DEFINED | SYMBOL_ALIAS | SYMBOL_REGISTER;
        section_id = 0;
        target_section = NULL;
        assign_symbol_section(dest, &reg_mask, section_id, target_section);
        if (g_debug_symbols <= DEBUG_SYMBOLS_ON) {
            dest->flags |= SYMBOL_DEBUG;
        }
        check_repeat_bound(dest, STATEMENT_DIRECTIVE,
                           g_operation->directive.code);
    }
}
