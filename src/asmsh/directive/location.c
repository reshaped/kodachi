// The directives of the location and the sections: .ALIGN and .ORG in both
// passes, .SECTION in both, and an alignment's rounding of the location.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_symbol.h"
#include "asmsh_sysrof.h"

// The location's words, high first, as the packets hold them.
#define LOCATION_WORD(i) (((const unsigned int *)&LOCATION)[(int)(i)])

void SHC_CDECL queue_alignment(void)
{
    asmsh_expression *group;
#if SHC_VC4 && SHC_RELEASE != 5010
    unsigned int upper, amount;
#endif
    int n;
    asmsh_value param;
    int returned;
    int m;
    asmsh_value maximum;
    short parsed;
    asmsh_value saved, before;
    short error;
    int overflow;
    asmsh_value pair, gap;
    unsigned char byte;
    int position;

    ensure_current_section();
    g_row_flags = 0;
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    read_operand_field(1);
    if (!g_field_status && g_field_length) {
        parsed = (short)parse_expression(PARSE_EXPRESSION, g_field_text,
                                         g_field_length, &group, 4);
        if (!parsed) {
            if (group->kind == EXPR_VALUE) {
                if (!(group->flags & VALUE_NOT_PLAIN)) {
                    param.high = group->value.high;
                    param.low = group->value.low;
                    returned = normalize_word(&param);
#if SHC_VC4 && SHC_RELEASE != 5010
                    // R26's original loads n's low word once, for these
                    // tests and the last, and its high word once, for the
                    // two comparisons. VC4.0 at /O2 tests plain words in
                    // memory, and loads only volatile ones.
                    if (returned || !param.low ||
                        (((amount = *(volatile unsigned int *)&param.low) &
                          0x80000000U) &&
                         (amount & 0x7fffffff))) {
#else
                    if (returned || !param.low ||
                        ((param.low & 0x80000000U) &&
                         (param.low & 0x7fffffff))) {
#endif
                        report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510,
                                     g_field_text);
                    } else {
                        if (!(g_section->flags & SECTION_LOCATED)) {
                            maximum.high = g_section->alignment.high;
                            maximum.low = g_section->alignment.low;
#if SHC_VC4 && SHC_RELEASE != 5010
                            upper = *(volatile unsigned int *)&param.high;
                            if (maximum.high > upper) {
                                error = 0;
                            } else if (maximum.high < upper) {
                                error = 1;
                            } else if (maximum.low >= amount) {
                                error = 0;
                            } else {
                                error = 1;
                            }
#else
                            // The last test loads the alignment's low word
                            // and compares n's in memory, as R10's original
                            // does. VC4.0 at /Od does so only for a
                            // subscript, and loads a plain param.low.
                            if (maximum.high > param.high) {
                                error = 0;
                            } else if (maximum.high < param.high) {
                                error = 1;
                            } else if (maximum.low >= (&param.low)[0]) {
                                error = 0;
                            } else {
                                error = 1;
                            }
#endif
                        } else {
                            error = 0;
                        }
                        if (!error) {
                            saved.high = LOCATION.high;
                            saved.low = LOCATION.low;
                            normalize_alignment(&param.high);
                            align_location(&param);
                            overflow = value_subtract(&LOCATION, &saved, &gap);
                            (void)overflow;
                            if (gap.high || gap.low) {
                                pair.high = 0;
                                pair.low = 2;
                                overflow =
                                    value_subtract(&LOCATION, &pair, &before);
                                (void)overflow;
                                track_loop_statement(&before, TRACK_ALIGNMENT,
                                                     gap.low);
                            }
                            PACKET[0] = DIRECTIVE_ALIGN;
                            for (m = 0; m < 2; m++) {
                                for (n = 0; n < 4; n++) {
                                    byte = (unsigned char)(LOCATION_WORD(m) >>
                                                           (24 - n * 8));
                                    position = m * 4 + n + 1;
                                    PACKET[position] = byte;
                                }
                            }
                            queue_packet(TAG_DIRECTIVE, VALUE_PACKET_BYTES);
                            g_row_flags = ROW_LABEL;
                            returned = check_field_end();
                        } else {
                            report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510,
                                         g_field_text);
                        }
                    }
                } else {
                    report_error(ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502,
                                 g_field_text);
                }
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
            }
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
}

void SHC_CDECL align_location(const asmsh_value *alignment)
{
    asmsh_value next, base, quotient, one, excess;
    int result;

    result = value_divide(&LOCATION, alignment, &quotient);
    result = value_multiply(&quotient, alignment, &base);
    result = value_subtract(&LOCATION, &base, &excess);
    if (excess.high || excess.low) {
        one.high = 0;
        one.low = 1;
        result = value_add(&quotient, &one, &next);
        result = value_multiply(&next, alignment, &LOCATION);
    }
    (void)result;
}

// Write the gap's NOPs as object data at the location.
#define WRITE_GAP()                                                            \
    emit_object_data(record, from, bit_width, data, byte_count, repetition,    \
                     &LOCATION, write)

// A NOP, and the bytes it takes. emit_object_data may swap the two in
// place, so they are set again for each. A gap of at least NOP_RUN_BYTES
// goes out as one NOP and a repeat count.
#define NOP_HIGH 0
#define NOP_LOW 9
#define NOP_BYTES 2
#define NOP_RUN_BYTES 16

void SHC_CDECL write_alignment(void)
{
    int index;
    unsigned char write;
    unsigned char *data;
    asmsh_value target, repeat;
    signed char from;
    int byte_count;
    asmsh_value bytes_needed;
    void *record;
    asmsh_value old_location;
    signed char bit_width;
    const asmsh_value *repetition;
    asmsh_value instruction_size;
    unsigned char nop[NOP_BYTES];

    if ((g_section->flags & SECTION_TYPE) != SECTION_DATA &&
        (g_section->flags & SECTION_TYPE) != SECTION_STACK &&
        (g_section->flags & SECTION_TYPE) != SECTION_DUMMY) {
        old_location.high = LOCATION.high;
        old_location.low = LOCATION.low;
        decode_words(PACKET + 1, (unsigned int *)&target, 2);
        value_subtract(&target, &old_location, &bytes_needed);
        if (!bytes_needed.high && !bytes_needed.low) {
            return;
        }
        record = NULL;
        from = 0;
        nop[0] = NOP_HIGH;
        nop[1] = NOP_LOW;
        instruction_size.high = 0;
        instruction_size.low = NOP_BYTES;
        repetition = NULL;
        write = ORDER_REVERSED;
        if (!(bytes_needed.low & 1)) {
            bit_width = 16;
            data = nop;
            byte_count = NOP_BYTES;
            value_divide(&bytes_needed, &instruction_size, &repeat);
            if (bytes_needed.low < NOP_RUN_BYTES) {
                for (index = 0; index < (int)repeat.low; ++index) {
                    nop[0] = NOP_HIGH;
                    nop[1] = NOP_LOW;
                    WRITE_GAP();
                    g_statement_size.high = 0;
                    g_statement_size.low = NOP_BYTES;
                    advance_location();
                }
            } else {
                repetition = &repeat;
                WRITE_GAP();
            }
        } else {
            // An odd gap takes the NOP's low byte first.
            bit_width = 8;
            data = nop + 1;
            byte_count = 1;
            WRITE_GAP();
            g_statement_size.high = 0;
            g_statement_size.low = 1;
            advance_location();
            if (--bytes_needed.low) {
                bit_width = 16;
                data = nop;
                byte_count = NOP_BYTES;
                value_divide(&bytes_needed, &instruction_size, &repeat);
                if (bytes_needed.low < NOP_RUN_BYTES) {
                    for (index = 0; index < (int)repeat.low; ++index) {
                        nop[0] = NOP_HIGH;
                        nop[1] = NOP_LOW;
                        WRITE_GAP();
                        g_statement_size.high = 0;
                        g_statement_size.low = NOP_BYTES;
                        advance_location();
                    }
                } else {
                    repetition = &repeat;
                    WRITE_GAP();
                }
            }
        }
        LOCATION.high = target.high;
        LOCATION.low = target.low;
        g_statement_size.high = 0;
        g_statement_size.low = 0;
    } else {
        decode_words(PACKET + 1, (unsigned int *)&LOCATION, 2);
    }
}

// Make high and low the location, and queue them.
#define SET_ORIGIN(high_word, low_word)                                        \
    LOCATION.high = (high_word);                                               \
    LOCATION.low = (low_word);                                                 \
    g_row_flags = ROW_LABEL;                                                   \
    PACKET[0] = DIRECTIVE_ORG;                                                 \
    for (value_index = 0; value_index < 2; ++value_index) {                    \
        for (byte_no = 0; byte_no < 4; ++byte_no) {                            \
            byte = (unsigned char)(LOCATION_WORD(value_index) >>               \
                                   (24 - 8 * byte_no));                        \
            pos = (char)(1 + 4 * value_index + byte_no);                       \
            PACKET[(int)pos] = byte;                                           \
        }                                                                      \
    }                                                                          \
    queue_packet(TAG_DIRECTIVE, VALUE_PACKET_BYTES)

void SHC_CDECL queue_origin(void)
{
    asmsh_expression *group;
    asmsh_value new_origin, source_value;
    asmsh_section *block;
    short section_index;
    int wrong;
    int checked_word, end_status;
    short error;
    char value_index, byte_no, pos;
    unsigned char byte;

    ensure_current_section();
    g_row_flags = 0;
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    track_loop_statement(&LOCATION, TRACK_ORIGIN, 0);
    read_operand_field(1);
    if (g_field_status || !g_field_length) {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
        return;
    }
    error = (short)parse_expression(PARSE_EXPRESSION, g_field_text,
                                    g_field_length, &group, 4);
    if (!error) {
        if (group->kind == EXPR_VALUE) {
            raise_section_end();
            if (g_section->flags & SECTION_LOCATED) {
                if (group->flags & VALUE_NOT_PLAIN) {
                    report_error(ASMSH_INVALID_VALUE_IN_OPERAND, g_field_text);
                } else {
                    new_origin.high = group->value.high;
                    new_origin.low = group->value.low;
                    checked_word = normalize_word(&new_origin);
                    if (!checked_word) {
                        // Each word is compared alone, so a high word above
                        // the base's still needs a low word at least the
                        // base's.
#if SHC_VC4 && SHC_RELEASE != 5010
                        // R26's original loads each word of the address
                        // once, for its comparison and for SET_ORIGIN, and
                        // keeps a copy of SET_ORIGIN for each use. VC4.0 at
                        // /O2 compares plain words in memory, and joins the
                        // two copies.
                        unsigned int upper, lower;
                        unsigned int bound = g_section->base.high;

                        upper = *(volatile unsigned int *)&new_origin.high;
                        if ((upper > bound || upper == bound) &&
                            g_section->base.low <=
                                (lower = *(volatile unsigned int *)&new_origin
                                              .low)) {
                            SET_ORIGIN(upper, lower);
                        }
#else
                        if ((g_section->base.high < new_origin.high ||
                             g_section->base.high == new_origin.high) &&
                            g_section->base.low <= new_origin.low) {
                            SET_ORIGIN(new_origin.high, new_origin.low);
                        }
#endif
                        else {
                            report_error(ASMSH_ILLEGAL_ADDRESS_VALUE_IN_OPERAND,
                                         g_field_text);
                        }
                    } else {
                        report_error(ASMSH_ILLEGAL_ADDRESS_VALUE_IN_OPERAND,
                                     g_field_text);
                    }
                }
                end_status = check_field_end();
                (void)end_status;
            } else {
                if (group->flags & VALUE_NOT_ADDRESS) {
                    report_error(ASMSH_INVALID_VALUE_IN_OPERAND, g_field_text);
                } else {
                    wrong = 1;
                    if (!(group->flags & VALUE_NOT_PLAIN)) {
                        wrong = 0;
                    } else if ((g_section->flags & SECTION_TYPE) !=
                                   SECTION_DUMMY &&
                               !(group->place & PLACE_COMBINED)) {
                        read_operand_value(group, &source_value, &section_index,
                                           &block);
                        if ((short)g_section_id == section_index) {
                            wrong = 0;
                        }
                    }
                    if (!wrong) {
                        new_origin.high = group->value.high;
                        new_origin.low = group->value.low;
                        checked_word = normalize_word(&new_origin);
                        if (!checked_word) {
                            SET_ORIGIN(new_origin.high, new_origin.low);
                        } else {
                            report_error(ASMSH_ILLEGAL_ADDRESS_VALUE_IN_OPERAND,
                                         g_field_text);
                        }
                    } else {
                        report_error(ASMSH_INVALID_VALUE_IN_OPERAND,
                                     g_field_text);
                    }
                }
                end_status = check_field_end();
                (void)end_status;
            }
        } else {
            report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
        }
    }
}

void SHC_CDECL read_origin(void)
{
    raise_section_end();
    decode_words(PACKET + 1, (unsigned int *)&LOCATION, 2);
}

// The flags .SECTION gives a DUMMY and a COMMON section, each with a bit
// that nothing reads.
#define DUMMY_FLAGS (SECTION_DUMMY | 0x20000 | SECTION_LOW_BITS)
#define COMMON_FLAGS (SECTION_COMMON | 0x10000 | SECTION_LOW_BITS)

// The least alignment ALIGN may give a section, and what a section has
// without one.
#define SECTION_ALIGNMENT 4

void SHC_CDECL queue_section(void)
{
    int checked_word;
    asmsh_expression *group;
    short bytes;
    asmsh_symbol *label;
    asmsh_line_map *entry;
    char mismatch;
    char type;
#if defined(_MSC_VER)
    int ptr;
#endif
    asmsh_value operand_value;
    char explicit_address;
    int len;
#if defined(_MSC_VER)
    int index;
#endif
    asmsh_section request;
    int parse_result;
    asmsh_section *target_section;
    char has_alignment;
    char validity;
#if defined(_MSC_VER)
    char encoded_byte;
#endif

    release_literal_pool();
    if (g_source_node->count >= 2) {
        bytes = (short)sizeof(*entry);
        entry = malloc(bytes);
        if (!entry) {
            report_error(ASMSH_MEMORY_OVERFLOW_953, NULL);
        }
        g_source_node->map->next = entry;
        entry->line = g_source_node->map->line;
        entry->file = g_source_node->map->file;
        entry->path = g_source_node->map->path;
        entry->previous = g_source_node->map;
        g_source_node->map = entry;
        close_mapped_lines(0);
        g_source_node->map = entry->previous;
    } else {
        close_mapped_lines(0);
    }
    g_source_node->count = 0;
    g_row_flags = 0;
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
#if !defined(_MSC_VER)
    // The originals leave first_pass_end and name_offset as the frame held
    // them.
    memset(&request, 0, sizeof(request));
#endif
    request.next = NULL;
    request.name = NULL;
    request.id = (unsigned short)g_section_count;
    request.flags = SECTION_LOW_BITS;
    request.base.high = 0;
    request.base.low = 0;
    request.end.high = 0;
    request.end.low = 0;
    request.alignment.high = 0;
    request.alignment.low = SECTION_ALIGNMENT;
    request.misaligned = 0;
    request.branch_address = 0;
    request.branch_target = NULL;
    request.branch = 0;
    request.pool = 0;
    type = 0;
    explicit_address = 0;
    has_alignment = 0;
    request.loops = NULL;
    request.loop = NULL;
    read_operand_field(1);
    if (g_field_status || !g_field_length) {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
        return;
    }
    validity = read_symbol_name(g_field_text, g_field_length, &g_label);
    if (validity & NAME_BAD) {
        report_error(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_202, g_field_text);
        return;
    } else if (validity & NAME_LOCAL) {
        report_error(ASMSH_ILLEGAL_LOCAL_LABEL, NULL);
        return;
    } else if (validity & NAME_TRUNCATED) {
        report_error(ASMSH_INTERNAL_ERROR_812, g_field_text);
    }
    // R10's original jumps over a jump to bind here. VC4.0 at /Od builds
    // that pair only from a goto.
    if (g_field_separator != ',') {
        goto bind;
    }
    read_operand_field(1);
    if (g_field_status == READ_END) {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
        goto bind;
    }
    if (g_field_length == 4) {
        if (!compare_name("DATA", g_field_text, 4, 1)) {
            request.flags = SECTION_DATA | SECTION_LOW_BITS;
            type = 1;
        } else if (!compare_name("CODE", g_field_text, 4, 1)) {
            request.flags = SECTION_CODE | SECTION_LOW_BITS;
            type = 1;
        }
    } else if (g_field_length == 5) {
        if (!compare_name("DUMMY", g_field_text, 5, 1)) {
            request.flags = DUMMY_FLAGS;
            type = 1;
        } else if (!compare_name("STACK", g_field_text, 5, 1)) {
            request.flags = SECTION_STACK | SECTION_LOW_BITS;
            type = 1;
        }
    } else if (g_field_length == 6) {
        if (!compare_name("COMMON", g_field_text, 6, 1)) {
            request.flags = COMMON_FLAGS;
            type = 1;
        }
    }
    if (type != 1) {
        report_error(ASMSH_ILLEGAL_OPERAND_505, g_field_text);
    }
    if (g_field_separator == ',') {
        read_operand_field(1);
        if (g_field_status == READ_END) {
            report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
        } else if (!compare_name("LOCATE", g_field_text, 6, 1)) {
            g_field_text += 6;
            g_field_length -= 6;
            len = assignment_length(g_field_text, g_field_length);
            if (!len) {
                report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
            } else {
                g_field_text += g_field_length - len;
                g_field_length = (short)len;
                parse_result = (short)parse_expression(
                    PARSE_EXPRESSION, g_field_text, g_field_length, &group, 4);
                if (!parse_result) {
                    if (group->kind == EXPR_VALUE) {
                        if (!(group->flags & VALUE_NOT_PLAIN)) {
                            operand_value.high = group->value.high;
                            operand_value.low = group->value.low;
                            checked_word = normalize_word(&operand_value);
                            if (checked_word) {
                                report_error(
                                    ASMSH_ILLEGAL_ADDRESS_VALUE_IN_OPERAND,
                                    g_field_text);
                            } else {
#if SHC_VC4 && SHC_RELEASE != 5010
                                // R26's original loads the high word into
                                // ECX and the low into EAX. VC4.0 at /O2
                                // exchanges the two without these locals.
                                int high, low;

                                high = operand_value.high;
                                low = operand_value.low;
                                request.base.high = high;
                                request.base.low = low;
                                request.end.high = high;
                                request.end.low = low;
#else
                                request.base.high = operand_value.high;
                                request.base.low = operand_value.low;
                                request.end.high = operand_value.high;
                                request.end.low = operand_value.low;
#endif
                            }
                        } else {
                            report_error(ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502,
                                         g_field_text);
                        }
                    } else {
                        report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
                    }
                }
            }
            // R10's original loads the flags, sets the bit and stores them.
            // VC4.0 at /Od does so only for an int. It sets an unsigned
            // int's bit in memory.
            request.flags =
                (unsigned int)((int)request.flags | (int)SECTION_LOCATED);
            explicit_address = 1;
            parse_result = check_field_end();
        } else if (!compare_name("ALIGN", g_field_text, 5, 1)) {
            g_field_text += 5;
            g_field_length -= 5;
            len = assignment_length(g_field_text, g_field_length);
            if (!len) {
                report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
            } else {
                g_field_text += g_field_length - len;
                g_field_length = (short)len;
                parse_result = (short)parse_expression(
                    PARSE_EXPRESSION, g_field_text, g_field_length, &group, 4);
                if (!parse_result) {
                    if (group->kind == EXPR_VALUE) {
                        if (!(group->flags & VALUE_NOT_PLAIN)) {
                            operand_value.high = group->value.high;
                            operand_value.low = group->value.low;
                            len = normalize_word(&operand_value);
                            if (len || !operand_value.low ||
                                ((operand_value.low & 0x80000000U) &&
                                 (operand_value.low & 0x7fffffff))) {
                                report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510,
                                             g_field_text);
                            } else {
                                normalize_alignment(&operand_value.high);
                                if (operand_value.low < SECTION_ALIGNMENT) {
                                    report_error(
                                        ASMSH_ILLEGAL_BOUNDARY_VALUE_817,
                                        g_field_text);
                                }
                                request.alignment.high = operand_value.high;
                                request.alignment.low = operand_value.low;
                            }
                        } else {
                            report_error(ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502,
                                         g_field_text);
                        }
                    } else {
                        report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
                    }
                }
            }
            has_alignment = 1;
            parse_result = check_field_end();
        } else {
            report_error(ASMSH_ILLEGAL_OPERAND_505, g_field_text);
        }
    }
bind:
    parse_result = lookup_symbol(LOOKUP_DECLARE, &g_label, &label);
    if (parse_result & FOUND_REGISTER) {
        report_at(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, g_label.line, 0);
        return;
    } else if ((label->flags & SYMBOL_DEFINED) &&
               !(label->flags & SYMBOL_SECTION)) {
        label->flags |= SYMBOL_REDEFINED;
        report_at(ASMSH_MULTIPLE_SYMBOLS, g_label.line, 0);
        return;
    } else {
        begin_local_block();
        if (g_section_state == SECTIONS_LISTED) {
            raise_section_end();
        } else {
            g_section_state = SECTIONS_FIRST;
        }
        if (!(label->flags & SYMBOL_SECTION)) {
            request.name = label;
            target_section = append_section(&request);
            assign_symbol_section(label, &request.base, request.id,
                                  target_section);
            label->flags |= SYMBOL_DEFINED | SYMBOL_SECTION;
            if (g_debug_symbols <= DEBUG_SYMBOLS_ON) {
                label->flags |= SYMBOL_DEBUG;
            }
#if defined(_MSC_VER)
            ptr = (int)target_section;
#endif
        } else {
            mismatch = 0;
            if (type && (label->section->flags & SECTION_TYPE) !=
                            (request.flags & SECTION_TYPE)) {
                mismatch = 1;
            }
            if (explicit_address) {
                mismatch = 1;
            }
            if (has_alignment) {
                if (label->section->flags & SECTION_LOCATED) {
                    mismatch = 1;
                } else if (label->section->alignment.high !=
                               request.alignment.high ||
                           label->section->alignment.low !=
                               request.alignment.low) {
                    mismatch = 1;
                }
            }
            if (mismatch) {
                report_error(ASMSH_SECTION_ATTRIBUTE_MISMATCH, g_field_text);
            }
#if defined(_MSC_VER)
            ptr = (int)label->section;
#endif
            target_section = label->section;
        }
        PACKET[0] = DIRECTIVE_SECTION;
#if defined(_MSC_VER)
        for (index = 0; index < 4; ++index) {
            encoded_byte = (char)(ptr >> (24 - index * 8));
            PACKET[index + 1] = (unsigned char)encoded_byte;
        }
#else
        // The native build queues the pointer whole, at the host's width.
        copy_bytes((const unsigned char *)&target_section, PACKET + 1,
                   sizeof(target_section));
#endif
        queue_packet(TAG_DIRECTIVE, 1 + sizeof(target_section));
        activate_section(target_section);
        g_row_flags = ROW_LABEL;
        // Nothing follows, but R10's original jumps to its end from here.
        return;
    }
}

void SHC_CDECL read_section(void)
{
    asmsh_section *section;
#if defined(_MSC_VER)
    unsigned int word;

    decode_words(PACKET + 1, &word, 1);
    section = (asmsh_section *)word;
#else
    copy_bytes(PACKET + 1, (unsigned char *)&section, sizeof(section));
#endif
    raise_section_end();
    activate_section(section);
}
