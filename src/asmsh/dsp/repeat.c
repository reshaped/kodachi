// REPEAT's first pass, and the open loop that each label and each
// statement after it moves on.
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_number.h"
#include "asmsh_statement.h"
#include "asmsh_symbol.h"
#include "asmsh_tables.h"

// The counts a '#' operand may give.
#define COUNT_MIN 1
#define COUNT_MAX 255

// The flags of a .REG name.
#define REGISTER_ALIAS (SYMBOL_REGISTER | SYMBOL_ALIAS)

#define FAIL(code)                                                             \
    do {                                                                       \
        report_error(code, NULL);                                              \
        return 1;                                                              \
    } while (0)

short SHC_CDECL assemble_repeat(void)
{
    asmsh_repeat_loop *current;
    asmsh_symbol *start_bound, *end_bound, *reg_alias;
#if SHC_VC4
    // R26's original reads the count from its stack slot at each test.
    // VC4.0 at /O2 keeps it in EAX unless it is volatile.
    volatile unsigned int iterations;
#else
    unsigned int iterations;
#endif
    asmsh_repeat_loop *loop;
    char *count_text;
    char after, count_type;
    short count_status, named, found, number, bit_number, text_length;
    int rest;
    UNUSED_LOCAL(int idle_word);
    UNUSED_LOCAL(int free_word);

    current = g_section->loop;
    if (current && current->state) {
        FAIL(ASMSH_REPEAT_LOOP_NESTING);
    }
    if (IN_DELAY_SLOT) {
        FAIL(ASMSH_ILLEGAL_EXTENDED_INSTRUCTION_POSITION);
    }
    read_operand_field(1);
    if (g_field_status) {
        FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
    }
    if (g_field_separator == ';' || !g_field_separator) {
        FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
    }
    named = read_symbol_name(g_field_text, g_field_length, &g_label);
    if (named & NAME_BAD) {
        FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
    }
    found = lookup_symbol(LOOKUP_REFER, &g_label, &start_bound);
    if (found & FOUND_REGISTER) {
        FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
    } else if (start_bound->flags & SYMBOL_DEFINED) {
        FAIL(ASMSH_ILLEGAL_SYMBOL);
    }
    read_operand_field(1);
    after = g_field_separator;
    if (g_field_status) {
        FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
    }
    named = read_symbol_name(g_field_text, g_field_length, &g_label);
    if (named & NAME_BAD) {
        FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
    }
    found = lookup_symbol(LOOKUP_REFER, &g_label, &end_bound);
    if (found & FOUND_REGISTER) {
        FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
    } else if (start_bound->flags & SYMBOL_DEFINED) {
        // The originals test the first label again here, not the last.
        FAIL(ASMSH_ILLEGAL_SYMBOL);
    }
    count_type = REPEAT_NO_COUNT;
    if (after == ',') {
        read_operand_field(1);
        if (g_field_status) {
            FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
        } else {
            if (g_field_separator == ',') {
                FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
            }
            if (*g_field_text == '#') {
                count_type = REPEAT_IMMEDIATE;
                // R10's original copies the text to its frame, and takes 1
                // from the length there with DEC WORD PTR. VC4.0 at /Od
                // makes both only from these three statements.
                count_text = g_field_text;
                text_length = g_field_length;
                text_length--;
                count_status = read_absolute_field(count_text + 1, text_length,
                                                   (unsigned int *)&iterations);
                if (count_status) {
                    if (count_status == 1) {
                        report_error(ASMSH_SYNTAX_ERROR_IN_OPERAND_461, NULL);
                    }
                    return 1;
                }
                if ((int)iterations < COUNT_MIN ||
                    (int)iterations > COUNT_MAX) {
                    report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_835, NULL);
                }
            } else {
                count_type = REPEAT_REGISTER;
                named =
                    read_symbol_name(g_field_text, g_field_length, &g_label);
                if (named & (NAME_BAD | NAME_TRUNCATED | NAME_LOCAL)) {
                    FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
                }
                found = lookup_symbol(LOOKUP_USE, &g_label, &reg_alias);
                if (found & FOUND_REGISTER) {
                    number = found & FOUND_CODE;
                } else if ((reg_alias->flags & REGISTER_ALIAS) ==
                           REGISTER_ALIAS) {
                    // R10's original counts the alias's bits in a slot of
                    // its own, which VC4.0 at /Od keeps only for a second
                    // local.
                    rest = reg_alias->value.low;
                    for (bit_number = 1; bit_number <= REGISTER_BITS;
                         bit_number++) {
                        if (rest == 1) {
                            break;
                        }
                        rest >>= 1;
                    }
                    number = bit_number;
                } else {
                    FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
                }
                if (number > REGISTER_BITS) {
                    FAIL(ASMSH_SYNTAX_ERROR_IN_OPERAND_461);
                }
            }
        }
    }
    loop = malloc(sizeof(*loop));
    if (!loop) {
        report_error(ASMSH_MEMORY_OVERFLOW_958, NULL);
    } else {
        loop->next = NULL;
        loop->statements = 0;
        loop->range = 0;
        loop->gap = 0;
        loop->state = LOOP_OPEN;
    }
    if (!g_section->loops) {
        g_section->loops = loop;
        g_section->loop = loop;
    } else {
        g_section->loop->next = loop;
        g_section->loop = loop;
    }
    loop->first = start_bound;
    loop->last = end_bound;
    switch (count_type) {
    case REPEAT_NO_COUNT:
        loop->form = REPEAT_NO_COUNT;
        loop->count = 0;
        g_statement_size.high = 0;
        g_statement_size.low = REPEAT_BYTES;
        break;
    case REPEAT_IMMEDIATE:
        loop->form = REPEAT_IMMEDIATE;
        loop->count = (unsigned short)iterations;
        g_statement_size.high = 0;
        g_statement_size.low = COUNTED_REPEAT_BYTES;
        break;
    case REPEAT_REGISTER:
        loop->form = REPEAT_REGISTER;
        loop->count = number;
        g_statement_size.high = 0;
        g_statement_size.low = COUNTED_REPEAT_BYTES;
        break;
    }
    advance_location();
    g_statement_size.high = 0;
    g_statement_size.low = 0;
    check_instruction_alignment();
    queue_listing_record();
    g_listing_hold = 1;
    queue_repeat_record();
#if !SHC_VC4
    // The originals end with no return, so a success returns what
    // queue_repeat_record leaves in AX.
    return 0;
#endif
}

short SHC_CDECL read_absolute_field(const char *text, short length,
                                    unsigned int *out)
{
    asmsh_value temp;
    asmsh_expression *expression;
    short code, eval_status, end_pos, checked_status;
    short begin;

    for (end_pos = 0; end_pos < length; end_pos++) {
        if (text[end_pos] != ' ' && text[end_pos] != '\t') {
            break;
        }
    }
    begin = end_pos;
    for (end_pos = length; end_pos > 0; end_pos--) {
        if (text[end_pos - 1] != ' ' && text[end_pos - 1] != '\t') {
            break;
        }
    }
    length = (short)(end_pos - begin);
#if !defined(_MSC_VER)
    // A field of blanks alone leaves begin past end_pos. The originals parse
    // it with a negative length.
    if (length < 0) {
        return 1;
    }
#endif
    if (!length) {
        return 1;
    }
    g_grammar_state = 0;
    g_prefix_position = 0;
    g_grammar_path = NULL;
    eval_status = parse_expression(PARSE_FIELD, text + begin, length,
                                   &expression, DSP_VALUE_WIDTH);
    code = 0;
    if (!eval_status) {
        if (expression->kind == EXPR_VALUE) {
            if (!(expression->flags & ~VALUE_ABSOLUTE & 0xff)) {
                checked_status = (short)narrow_signed(&expression->value, &temp,
                                                      DSP_VALUE_WIDTH);
                (void)checked_status;
                *out = temp.low;
            } else {
                code = 1;
                *out = 0;
            }
        } else {
            code = 1;
            *out = 0;
        }
    } else {
        code = 2;
        *out = 0;
    }
    return code;
}

void SHC_CDECL check_repeat_bound(const asmsh_symbol *symbol, char kind,
                                  char operation)
{
    asmsh_repeat_loop *loop;

    loop = g_section->loop;
    if (!loop) {
        return;
    } else if (!loop->state) {
        return;
    }
    if (loop->first == symbol) {
        if (kind == STATEMENT_DIRECTIVE) {
            switch (operation) {
            case DIRECTIVE_ASSIGN:
            case DIRECTIVE_EQU:
            case DIRECTIVE_FREG:
            case DIRECTIVE_REG:
            case DIRECTIVE_POOL:
                loop->range |= RANGE_ON_DIRECTIVE;
                loop->state = LOOP_CLOSED;
                return;
            default:
                break;
            }
        }
        switch (loop->state) {
        case LOOP_OPEN:
            report_error(ASMSH_ILLEGAL_START_ADDRESS_FOR_REPEAT_LOOP, NULL);
            loop->state = LOOP_CLOSED;
            loop->range |= RANGE_UNPRECEDED;
            return;
        case LOOP_BEFORE:
        case LOOP_BEFORE_MORE:
            loop->state = LOOP_AT_START;
            break;
        }
    }
    if (loop->last == symbol) {
        if (loop->first == symbol) {
            loop->state = LOOP_AT_END;
        } else if (kind == STATEMENT_DIRECTIVE) {
            switch (operation) {
            case DIRECTIVE_ASSIGN:
            case DIRECTIVE_EQU:
            case DIRECTIVE_FREG:
            case DIRECTIVE_REG:
            case DIRECTIVE_POOL:
                loop->range |= RANGE_ON_DIRECTIVE;
                loop->state = LOOP_CLOSED;
                return;
            default:
                break;
            }
        }
        switch (loop->state) {
        case LOOP_OPEN:
        case LOOP_BEFORE:
        case LOOP_BEFORE_MORE:
            loop->range |= RANGE_REVERSED;
            loop->state = LOOP_CLOSED;
            break;
        case LOOP_AT_START:
            loop->range |= RANGE_EMPTY;
            loop->state = LOOP_CLOSED;
            break;
        case LOOP_INSIDE:
            loop->state = LOOP_AT_END;
            break;
        }
    }
}

// Count a statement inside the loop, and move the last four statements'
// kinds and locations down a place, this one the last.
//
// Both originals hold a copy of this for each of LOOP_INSIDE and
// LOOP_AT_END, and a copy of the stores before the first label for each of
// LOOP_OPEN, LOOP_BEFORE and LOOP_BEFORE_MORE. VC4.0 builds the copies only
// from arms written apart.
#define SHIFT_LOOP_STATEMENTS()                                                \
    loop->statements++;                                                        \
    loop->kinds[2] = loop->kinds[3];                                           \
    loop->values[2].high = loop->values[3].high;                               \
    loop->values[2].low = loop->values[3].low;                                 \
    loop->kinds[3] = loop->kinds[4];                                           \
    loop->values[3].high = loop->values[4].high;                               \
    loop->values[3].low = loop->values[4].low;                                 \
    loop->kinds[4] = loop->kinds[5];                                           \
    loop->values[4].high = loop->values[5].high;                               \
    loop->values[4].low = loop->values[5].low;                                 \
    loop->kinds[5] = kind;                                                     \
    loop->values[5].high = value->high;                                        \
    loop->values[5].low = value->low

void SHC_CDECL track_loop_statement(const asmsh_value *value, signed char kind,
                                    int gap)
{
    asmsh_repeat_loop *loop = g_section->loop;

    if (!loop) {
        return;
    } else if (!loop->state) {
        return;
    }
    if ((loop->state == LOOP_OPEN || loop->state == LOOP_BEFORE ||
         loop->state == LOOP_BEFORE_MORE) &&
        kind == TRACK_ALIGNMENT) {
        loop->gap = gap;
    }
    // R10's original has an arm for 0 that does nothing. Without it,
    // R10's code is 15 bytes shorter.
    switch (g_loop_errors[(int)kind - 1][(int)loop->state]) {
    case 0:
        break;
    case 1:
        report_error(ASMSH_ILLEGAL_DIRECTIVE_IN_REPEAT_LOOP, NULL);
        break;
    }
    switch (loop->state) {
    case LOOP_OPEN:
        loop->kinds[0] = kind;
        loop->values[0].high = value->high;
        loop->values[0].low = value->low;
        break;
    case LOOP_BEFORE:
        loop->kinds[0] = kind;
        loop->values[0].high = value->high;
        loop->values[0].low = value->low;
        break;
    case LOOP_BEFORE_MORE:
        loop->kinds[0] = kind;
        loop->values[0].high = value->high;
        loop->values[0].low = value->low;
        break;
    case LOOP_AT_START:
        loop->statements++;
        loop->kinds[1] = kind;
        loop->values[1].high = value->high;
        loop->values[1].low = value->low;
        loop->kinds[5] = kind;
        loop->values[5].high = value->high;
        loop->values[5].low = value->low;
        break;
    case LOOP_INSIDE:
        SHIFT_LOOP_STATEMENTS();
        break;
    case LOOP_AT_END:
        SHIFT_LOOP_STATEMENTS();
        break;
    default:
        break;
    }
    loop->state = g_loop_transitions[(int)kind - 1][(int)loop->state];
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original jumps to this return, which VC4.0 at /Od builds only
    // when the return is written.
    return;
#endif
}
