// The parse of an operand's text: the scanner, the readers of its atoms,
// the grammar, and the term pool.
#include "asmsh_diagnostic.h"
#include "asmsh_expression.h"
#include "asmsh_number.h"
#include "asmsh_operand.h"
#include "asmsh_symbol.h"

// The status bits that stop a parse.
#define STATUS_STOPS_PARSE (STATUS_FAILED | STATUS_NO_MEMORY | STATUS_REGISTER)

#if SHC_VC4 && SHC_RELEASE == 5010
// R10's parse_expression widens the parse's flags as a signed byte, and
// R26's as an unsigned one.
#define PARSE_FLAGS (*(signed char *)&g_parse_flags)
#else
#define PARSE_FLAGS g_parse_flags
#endif

unsigned short SHC_CDECL parse_expression(int mode, const char *text,
                                          int length, asmsh_expression **out,
                                          int width)
{
    char operand_mode, number_kind;
    const char *current_char;
    short status;
    const char *limit;

    g_number_parse = 0;
    operand_mode = 0;
    number_kind = 0;
    switch (mode) {
    case PARSE_EXPRESSION:
        break;
    case PARSE_OPERAND:
        operand_mode = 1;
        break;
    case PARSE_NUMBER:
        g_number_parse = NUMBER_PARSE;
        mode = PARSE_EXPRESSION;
        break;
    case PARSE_FIELD:
        operand_mode = 1;
        mode = PARSE_EXPRESSION;
        break;
    case PARSE_FIXED:
        number_kind = OVERRIDE_FIXED;
        operand_mode = 1;
        mode = PARSE_EXPRESSION;
        break;
    case PARSE_FLOAT:
        number_kind = OVERRIDE_FLOAT;
        operand_mode = 1;
        mode = PARSE_EXPRESSION;
        break;
    }
    status = 0;
    g_operand_parse = mode;
    if (!length) {
        return status;
    }
    if (!mode) {
        g_first_operand = g_operand_pool;
        g_operand_context = g_operand_pool;
        g_operand_base = g_operand_pool;
        PARSE_FLAGS |= PARSE_START;
    }
    // Once the operand has ended, an operand's parse opens no expression,
    // and finishes the one at *out.
    if (mode == PARSE_OPERAND && g_operand_end == 1) {
        PARSE_FLAGS |= PARSE_START;
    } else {
        g_expression_text = text;
        g_expression_end = text + length;
        status = open_expression(out);
        if (status) {
            (*out)->status |= status;
            goto finish;
        }
        (*out)->numeric_override = number_kind;
        current_char = text;
        limit = text + length;
        while (current_char <= limit) {
            if (scan_atom(mode, &current_char, limit)) {
                status = (short)STATUS_FAILED;
                (*out)->status |= status;
                goto finish;
            }
            g_expression_cursor = current_char;
            status = process_scan(*out, width);
            if (status & (short)STATUS_STOPS_PARSE) {
                goto finish;
            }
            if (PARSE_FLAGS & PARSE_OPEN) {
                break;
            }
        }
        if (!mode) {
            PARSE_FLAGS |= PARSE_OPEN;
        }
    }
    if (PARSE_FLAGS & PARSE_OPEN) {
        (*out)->width = operand_mode;
        status = finish_expression(*out);
    }
finish:
    if (!mode) {
        if (!((*out)->status & (short)(STATUS_FAILED | STATUS_NO_MEMORY)) &&
            advance_grammar(GRAMMAR_TOKEN, TOKEN_END,
                            &PARSE_STATE(grammar_state),
                            &PARSE_STATE(grammar_path),
                            &PARSE_STATE(prefix_position)) == 1) {
            report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, NULL);
            (*out)->status |= (short)STATUS_FAILED;
        }
        PARSE_FLAGS |= PARSE_FINISHED;
        g_paren_depth = 0;
        g_operator_depth = 0;
        g_term_top = NULL;
    }
    return (*out)->status & (short)STATUS_RETURNED;
}

#if SHC_VC4 && SHC_RELEASE != 5010
// R26's original tests and clears each flag in memory, as VC4.0 at /O2 does
// only for a volatile object. With a plain store to g_expression_mode, VC4.0
// swaps the registers of the status and of the zero it stores.
#define OPEN_FLAGS (*(volatile unsigned char *)&g_parse_flags)
#define OPEN_MODE (*(volatile int *)&g_expression_mode)
#else
#define OPEN_FLAGS PARSE_FLAGS
#define OPEN_MODE g_expression_mode
#endif

short SHC_CDECL open_expression(asmsh_expression **out)
{
    short status;

    status = 0;
    if (OPEN_FLAGS & PARSE_RECYCLE) {
        reset_expressions();
    }
    if (OPEN_FLAGS & PARSE_OPEN) {
        g_operator_depth = 0;
        g_term_top = NULL;
        OPEN_FLAGS &= ~PARSE_OPEN;
        status = allocate_expression(out);
        OPEN_MODE = EXPRESSION_PLAIN;
        g_restored_terms = 0;
        g_atom_mode = 0;
        g_dispatched_token = 0;
        g_operand_flags = 0;
        g_operand_state = 0;
        g_restricted_atom = 0;
        g_operand_pending = 0;
        g_pending_token = TOKEN_NONE;
        g_saved_token = TOKEN_NONE;
    }
    if (OPEN_FLAGS & PARSE_RESET) {
        OPEN_FLAGS &= ~PARSE_RESET;
        g_operand_lead = 0;
        g_at_depth = 0;
        g_paren_depth = 0;
        g_outer_depth = 0;
        g_inner_depth = 0;
        g_prior_at_depth = 0;
        g_nested_depth = 0;
        g_atom_flags = 0;
        g_operand_flags = 0;
        g_operand_state = 0;
        g_restricted_atom = 0;
        g_prefix_position = 0;
        g_grammar_state = 0;
        g_grammar_path = NULL;
        g_unary_minus = 0;
    }
    return status;
}

// The expressions the first allocation makes, and the bytes the originals
// allocate for each. The list links them sizeof(asmsh_expression) apart,
// so the end of a block goes unused.
#define FIRST_EXPRESSIONS 25
#define EXPRESSION_BYTES 176

short SHC_CDECL allocate_expression(asmsh_expression **out)
{
    asmsh_expression *block, *allocated_node;
    int count;
    int i;

    count = 0;
    if (g_expression_count == g_expression_capacity) {
        count = g_expression_count == 0 ? FIRST_EXPRESSIONS : 1;
        block = (asmsh_expression *)malloc(count * EXPRESSION_BYTES);
        if (!block) {
            report_error(ASMSH_MEMORY_OVERFLOW_407, g_expression_text);
            return STATUS_NO_MEMORY;
        }
        if (count == FIRST_EXPRESSIONS) {
            g_expressions = block;
        } else {
            g_expression_tail->next = block;
        }
        g_expression_capacity += count;
        allocated_node = block;
        for (i = 0; count - 1 > i; i++) {
            allocated_node->next = allocated_node + 1;
            allocated_node++;
        }
        allocated_node->next = NULL;
        g_expression_tail = allocated_node;
    }
    g_expression_count++;
    if (count == FIRST_EXPRESSIONS) {
        g_current_expression = block;
    } else if (g_expression_count == 1) {
        g_current_expression = g_expressions;
    } else {
        g_current_expression = g_current_expression->next;
    }
    g_current_expression->first = NULL;
    g_current_expression->count = 0;
    for (i = 0; i <= SIGNATURE_CLASSES - 1; i++) {
#if SHC_VC4 && SHC_RELEASE == 5010
        // R10's original adds i to the array's address as an unsigned
        // int.
        *(signed char *)((unsigned int)g_current_expression->signature +
                         (unsigned int)i) = -1;
#else
        g_current_expression->signature[i] = -1;
#endif
    }
    g_current_expression->kind = -1;
    g_current_expression->flags = 0;
    g_current_expression->value.high = 0;
    g_current_expression->value.low = 0;
    g_current_expression->field_34 = -1;
    g_current_expression->place = 0;
    g_current_expression->field_38 = 0;
    g_current_expression->field_3c = -1;
    g_current_expression->field_3d = 0;
    g_current_expression->field_40 = 0;
    g_current_expression->status = 0;
    g_current_expression->indirection = 0;
    g_current_expression->field_47 = 0;
    g_current_expression->width = 0;
    *out = g_current_expression;
    return 0;
}

// Byte c's token and its split flags.
#define TOKEN_OF(c) ((signed char)g_token_table[BYTE_INDEX(c)][0])
#define SPLITS_OF(c) ((signed char)g_token_table[BYTE_INDEX(c)][1])

// Make the blanks before probe the token, start the next scan at probe, and
// break out of the look ahead.
#define BREAK_AT_BLANK()                                                       \
    {                                                                          \
        g_saved_token = TOKEN_OF(' ');                                         \
        here_ptr = probe;                                                      \
        next_pos = probe;                                                      \
        if (probe > end) {                                                     \
            g_saved_token = TOKEN_NONE;                                        \
        }                                                                      \
        break;                                                                 \
    }

// Break at the blanks for a lone '<' or '>' at probe, the first byte past
// them, and move probe to the second byte of a "<<" or a ">>".
#define BREAK_UNLESS_SHIFT()                                                   \
    if (*probe == '<') {                                                       \
        if (probe + 1 <= end && probe[1] == '<') {                             \
            probe++;                                                           \
        } else {                                                               \
            BREAK_AT_BLANK()                                                   \
        }                                                                      \
    }                                                                          \
    if (*probe == '>') {                                                       \
        if (probe + 1 <= end && probe[1] == '>') {                             \
            probe++;                                                           \
        } else {                                                               \
            BREAK_AT_BLANK()                                                   \
        }                                                                      \
    }

// Whether the byte at probe splits in this mode.
#define SPLITS_HERE()                                                          \
    ((!mode && (SPLITS_OF(*probe) & SPLITS_EXPRESSION)) ||                     \
     (mode && (SPLITS_OF(*probe) & (signed char)SPLITS_OPERAND)))

// Make the byte at probe the token, start the next scan past it, and break
// out of the look ahead.
#define BREAK_AT_SPLIT()                                                       \
    {                                                                          \
        g_saved_token = TOKEN_OF(*probe);                                      \
        here_ptr = probe;                                                      \
        next_pos = probe + 1;                                                  \
        if (!(signed char)g_operand_lead && *probe != ';' && *probe > ' ') {   \
            g_operand_lead = *probe;                                           \
            g_operand_context->detail = probe;                                 \
        }                                                                      \
        break;                                                                 \
    }

short SHC_CDECL scan_atom(int mode, const char **cursor, const char *end)
{
    char input_char;
    const char *next_pos, *saved_first;
    int radix_seen, right_run, saved_has_atom, left_run, reading_real;
    const char *here_ptr;
    int is_escaped;
    const char *probe;
    char quoted, unused_slot;
    int input_split, response;

#if !defined(_MSC_VER)
    saved_has_atom = 0;
#endif
    g_atom_length = 0;
    g_has_atom = 0;
    next_pos = *cursor;
    saved_first = *cursor;
    probe = *cursor;
    g_pending_token = g_saved_token;
    // Nothing reads unused_slot, or response below. R10's original stores
    // both, and VC4.0 at /Od builds the stores only while they are
    // written.
    unused_slot = 0;
    (void)unused_slot;
    input_split = 0;
    quoted = 0;
    reading_real = 0;
    radix_seen = 0;
    is_escaped = 0;
    left_run = 0;
    right_run = 0;
#if !defined(_MSC_VER)
    // The originals test next_pos - 1 <= end, and on the first pass that
    // points before the text. Both tests agree while *cursor is no further
    // than end.
    while (next_pos <= end) {
#else
    while (next_pos - 1 <= end) {
#endif
        input_char = *next_pos;
        here_ptr = next_pos;
        next_pos++;
        if (input_char != ' ' &&
            !CTYPE_IS(BYTE_INDEX(input_char), CTYPE_CONTROL)) {
            g_atom_flags = 1;
        }
        if (!quoted) {
            switch (FOLD(input_char)) {
            case 'b':
            case 'd':
            case 'h':
            case 'q':
                if (next_pos <= end && *next_pos == '\'') {
                    radix_seen = 1;
                }
            }
        }
        if (quoted) {
            if (input_char == quoted) {
                if (!is_escaped && next_pos <= end && *next_pos == quoted) {
                    is_escaped = 1;
                } else if (is_escaped && probe < next_pos - 2 &&
                           next_pos[-2] == quoted) {
                    is_escaped = 0;
                } else {
                    quoted = 0;
                }
            }
        } else if (!radix_seen && !reading_real && input_char == '"') {
            quoted = input_char;
        }
        if (!quoted) {
            if (!reading_real) {
                if (FOLD(input_char) == 'f' && next_pos <= end &&
                    *next_pos == '\'') {
                    reading_real = 1;
                }
            } else {
                if (input_char != '\'' &&
                    !CTYPE_IS(BYTE_INDEX(input_char), CTYPE_DIGIT) &&
                    input_char != '.' && FOLD(input_char) != 's' &&
                    FOLD(input_char) != 'd' && FOLD(input_char) != 'x' &&
                    input_char != '+' && input_char != '-') {
                    reading_real = 0;
                }
                if (g_atom_length > 1 &&
                    (input_char == '+' || input_char == '-')) {
                    if (FOLD(next_pos[-2]) == 's' ||
                        FOLD(next_pos[-2]) == 'd' ||
                        FOLD(next_pos[-2]) == 'x' || next_pos[-2] == '\'') {
                        // A sign right after the quote or an S, D or X
                        // exponent marker stays in the literal. R10's original
                        // jumps past this empty arm. Without the arm, VC4.0
                        // at /Od omits that 5-byte jump.
                    } else {
                        reading_real = 0;
                    }
                }
            }
        }
        // left_run and right_run count the '<' and the '>' in a row, to 2.
        // A lone one stays in the atom. A second takes the first back out,
        // and the two split as a shift.
        if (!quoted) {
            if (input_char == '<') {
                if (!left_run) {
                    left_run = 1;
                    saved_has_atom = g_has_atom;
                } else {
                    left_run = 2;
                    g_has_atom = saved_has_atom;
                    g_atom_length--;
                }
                right_run = 0;
            } else if (input_char == '>') {
                if (!right_run) {
                    right_run = 1;
                    saved_has_atom = g_has_atom;
                } else {
                    right_run = 2;
                    g_has_atom = saved_has_atom;
                    g_atom_length--;
                }
                left_run = 0;
            } else {
                right_run = 0;
                left_run = 0;
            }
        }
        input_split = 1;
        if (!mode) {
            if (!(SPLITS_OF(input_char) & SPLITS_EXPRESSION)) {
                input_split = 0;
            }
        } else if (!(SPLITS_OF(input_char) & (signed char)SPLITS_OPERAND)) {
            input_split = 0;
        }
        if (quoted || reading_real) {
            input_split = 0;
        }
        if (left_run == 1) {
            input_split = 0;
        }
        if (right_run == 1) {
            input_split = 0;
        }
        if (next_pos > end) {
            g_saved_token = TOKEN_NONE;
            break;
        } else if (input_split) {
            if (input_char == ' ') {
                probe = here_ptr + 1;
                while (probe <= end) {
                    if (*probe != ' ') {
                        if (*saved_first != ' ') {
                            BREAK_UNLESS_SHIFT()
                            if (SPLITS_HERE()) {
                                BREAK_AT_SPLIT()
                            } else {
                                BREAK_AT_BLANK()
                            }
                        } else {
                            BREAK_UNLESS_SHIFT()
                            if (SPLITS_HERE()) {
                                BREAK_AT_SPLIT()
                            } else {
                                response = scan_atom(mode, &probe, end);
                                (void)response;
                                next_pos = probe;
                                break;
                            }
                        }
                    }
                    probe++;
                }
            } else {
                g_saved_token = TOKEN_OF(input_char);
                if (!(signed char)g_operand_lead && *probe != ';' &&
                    input_char > ' ') {
                    g_operand_lead = input_char;
                    g_operand_context->detail = next_pos - 1;
                }
            }
            if (!g_atom_length) {
                g_atom_text = here_ptr;
            }
            break;
        } else {
            if (!g_atom_length) {
                g_has_atom = 1;
                g_atom_text = here_ptr;
                if (!(signed char)g_operand_lead && *here_ptr > ' ') {
                    g_operand_lead = *here_ptr;
                    g_operand_context->detail = here_ptr;
                }
            }
            g_atom_length++;
        }
    }
    *cursor = next_pos;
    return 0;
}

// The status bits that end process_scan, with two that no status sets.
#define STATUS_STOPS_SCAN                                                      \
    (STATUS_FAILED | STATUS_NO_MEMORY | STATUS_REGISTER | STATUS_BAD_SIZE | 0xa)

unsigned short SHC_CDECL process_scan(asmsh_expression *out, int width)
{
    short status;
    int token;

    status = 0;
    token = g_pending_token;
    // As in finish_expression, both originals test status before each mask
    // of it. Without the tests, R10's code is 24 bytes shorter and R26's
    // 8.
    if (token != TOKEN_NONE) {
        status = dispatch_token(out, token);
        if (status && (status & (short)STATUS_STOPS_SCAN)) {
            return status;
        }
    }
    if (g_has_atom) {
        status = process_atom(out, width);
        if (status && (status & (short)STATUS_STOPS_SCAN)) {
            return status;
        }
    }
    return status;
}

unsigned short SHC_CDECL process_atom(asmsh_expression *out, int width)
{
    unsigned short status;
    char first, tail;

    first = g_atom_text[0];
    tail = g_atom_text[1];
    if (first == '-' || (first >= '0' && first <= '9') || first == '"' ||
        (g_atom_length >= 2 && tail == '\'')) {
        status = process_number(out, width);
        out->indirection = (unsigned char)g_at_depth;
        if (g_restricted_atom) {
            report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                         g_expression_text);
            return out->status |= (short)STATUS_FAILED;
        }
    } else if (first == '.') {
        status = apply_size_suffix(out, 0);
    } else {
        status = process_name(out);
        out->indirection = (unsigned char)g_at_depth;
        if (g_restricted_atom) {
            report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                         g_expression_text);
            return out->status |= (short)STATUS_FAILED;
        }
    }
    g_unary_minus = 0;
    g_atom_mode = 0;
    return status;
}

// The grammar's class of '-', which is the state after one.
#define CLASS_OF_MINUS 8

// A literal of three words, which classify_number never makes, and whose
// paths process_number holds all the same.
#define NUMBER_TRIPLE 8

// Report the number as no literal, and return out's status.
#define RETURN_INVALID_NUMBER()                                                \
    do {                                                                       \
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, g_atom_text); \
        return out->status |= (short)STATUS_FAILED;                            \
    } while (0)

unsigned short SHC_CDECL process_number(asmsh_expression *out, int width)
{
    asmsh_term constant;
    asmsh_value narrowed;
    int atom_kind, literal_index, quoted, saw_dot, minus_applies;
    short rc;
    unsigned int *wide_words, *result_ptr;
    const char *current_char, *dot_tail;
    int decimal_index;
    int size;

#if !defined(_MSC_VER)
    literal_index = 0;
    wide_words = NULL;
#endif
    constant.type = 0;
    constant.subtype = 0;
    constant.flags = 0;
    constant.kind = 0;
    constant.mode = 0;
    constant.width = 0;
    constant.value.high = 0;
    constant.value.low = 0;
    // R10's original clears mode twice, and VC4.0 at /Od stores both.
    constant.mode = 0;
    if (!g_has_atom) {
        return 0;
    }
    atom_kind = classify_number(out, g_atom_text, PARSE_STATE(atom_length));
    if (atom_kind == NUMBER_TRIPLE) {
        wide_words = (unsigned int *)malloc(12);
        if (!wide_words) {
            report_error(ASMSH_MEMORY_OVERFLOW_407, g_atom_text);
            out->status |= STATUS_NO_MEMORY;
            return STATUS_NO_MEMORY;
        }
    }
    // Nothing reads the place of the '.' that decimal_index takes here.
    // R10's original stores it, and VC4.0 at /Od builds the stores only
    // while they are written.
    decimal_index = PARSE_STATE(atom_length);
    current_char = g_atom_text;
    if (*g_atom_text != 'f' && *g_atom_text != 'F' &&
        PARSE_STATE(atom_length) > 2) {
        quoted = 0;
        for (literal_index = 0; PARSE_STATE(atom_length) > literal_index;
             literal_index++) {
            if (*current_char == '.' && !quoted) {
                decimal_index = literal_index;
                break;
            } else if (*current_char == '"') {
                quoted = !quoted;
            }
            current_char++;
        }
    }
    if (PARSE_STATE(atom_length) >= 3 && *g_atom_text == FOLD(*current_char) &&
        g_atom_text[1] == '.') {
        // dot_tail never moves, so a '.' there reports once for each byte
        // left.
        dot_tail = current_char + 1;
        for (; PARSE_STATE(atom_length) > literal_index; literal_index++) {
            if (*dot_tail == '.') {
                report_error(ASMSH_ILLEGAL_CONSTANT_SIZE_808, g_atom_text);
            }
        }
    }
    // A fixed-point fraction is digits and at most one '.', not the
    // last.
    if (atom_kind == NUMBER_FIXED) {
        decimal_index = 1;
        current_char = g_atom_text;
        saw_dot = 0;
        while (PARSE_STATE(atom_length) >= decimal_index) {
            if (*current_char == '.') {
                if (PARSE_STATE(atom_length) == decimal_index || saw_dot == 1) {
                    RETURN_INVALID_NUMBER();
                }
                saw_dot = 1;
            } else if (!CTYPE_IS((int)*current_char, CTYPE_DIGIT)) {
                RETURN_INVALID_NUMBER();
            }
            current_char++;
            decimal_index++;
        }
    }
    if (atom_kind == NUMBER_DOUBLE) {
        result_ptr = &constant.value.high;
        constant.width = 8;
    } else if (atom_kind == NUMBER_TRIPLE) {
        result_ptr = wide_words;
        constant.width = 12;
    } else {
        result_ptr = &constant.value.low;
        constant.width = 4;
    }
    if (!atom_kind) {
        RETURN_INVALID_NUMBER();
    }
    size = PARSE_STATE(atom_length);
    rc = (short)convert_literal(g_atom_text, size, &atom_kind, result_ptr);
    if (rc == LITERAL_INVALID || rc == LITERAL_EMPTY) {
        RETURN_INVALID_NUMBER();
    } else if (rc == LITERAL_RANGE) {
        report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, g_atom_text);
        out->status |= STATUS_OUT_OF_RANGE;
    } else if (rc == LITERAL_UNDERFLOW) {
        report_error(ASMSH_OPERAND_UNDERFLOW, g_atom_text);
        out->status |= STATUS_FLOAT_RANGE;
    } else if (rc == LITERAL_DENORMAL) {
        report_error(ASMSH_OPERAND_DENORMALIZED, g_atom_text);
        out->status |= STATUS_FLOAT_RANGE;
    } else if (rc == LITERAL_STRING_TOO_LONG) {
        report_error(ASMSH_CHARACTER_CONSTANT_TOO_LONG, g_atom_text);
        out->status |= STATUS_STRING_TOO_LONG;
    } else if (rc == LITERAL_FIXED_OVERFLOW) {
        report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, g_atom_text);
        out->status |= STATUS_FAILED;
    } else if (rc == LITERAL_FLOAT_OVERFLOW) {
        report_error(ASMSH_OPERAND_OVERFLOW, g_atom_text);
        out->status |= STATUS_FLOAT_RANGE;
    }
    if (width != 4 &&
        ((atom_kind >= NUMBER_BINARY && atom_kind <= NUMBER_HEX) ||
         atom_kind == NUMBER_STRING)) {
        value_sign_extend(&constant.value, 4);
        if (atom_kind == NUMBER_DECIMAL) {
            // Right after a minus, a decimal 128 in a byte and 32768 in a
            // word keep 4 bytes, for the minus to negate.
            if (width == 1 && g_dispatched_token == TOKEN_MINUS &&
                constant.value.low == 128) {
                goto ready;
            } else if (width == 2 && g_dispatched_token == TOKEN_MINUS &&
                       constant.value.low == 32768) {
                goto ready;
            } else if (narrow_signed(&constant.value, &narrowed, width)) {
                report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, g_atom_text);
                out->status |= STATUS_OUT_OF_RANGE;
            }
        } else if (narrow_unsigned(&constant.value, &narrowed, width)) {
            report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, g_atom_text);
            out->status |= STATUS_OUT_OF_RANGE;
        }
        constant.width = (unsigned char)width;
    }
ready:
    if (atom_kind == NUMBER_TRIPLE) {
        constant.flags = 1;
#if defined(_MSC_VER)
        constant.value.low = (unsigned int)wide_words;
#else
        memcpy(&constant.value, &wide_words, sizeof(wide_words));
#endif
    } else {
        constant.flags = 0;
    }
    constant.type = TERM_VALUE;
    constant.subtype = (signed char)g_expression_mode;
    // A term's ATOM_ kind is its NUMBER_ kind less 1. A literal without a
    // prefix takes its radix's, and a fixed-point fraction a decimal's.
    if (atom_kind == NUMBER_PLAIN) {
        atom_kind = g_default_radix + 1;
    }
    constant.kind = (unsigned char)(atom_kind - 1);
    if (atom_kind == NUMBER_FIXED) {
        constant.kind = ATOM_DECIMAL;
    }
    constant.mode = 0;
    constant.tail.status = out->status;
    if (PARSE_STATE(prefix_position) == 1 &&
        PARSE_STATE(grammar_state) == CLASS_OF_MINUS) {
        minus_applies = 1;
    } else {
        minus_applies = 0;
    }
    if (advance_grammar(GRAMMAR_ATOM, (signed char)constant.kind,
                        &PARSE_STATE(grammar_state), &PARSE_STATE(grammar_path),
                        &PARSE_STATE(prefix_position)) == 1) {
        RETURN_INVALID_NUMBER();
    }
    if (append_term(&constant)) {
        out->status |= STATUS_NO_MEMORY;
    }
    if (!out->count) {
        out->first = g_current_term;
    }
    g_restored_terms++;
    out->count++;
    if (atom_kind != NUMBER_SINGLE && atom_kind != NUMBER_DOUBLE &&
        atom_kind != NUMBER_TRIPLE && atom_kind != NUMBER_FIXED &&
        *current_char == '.') {
        // Nothing reads rc from here on. R10's original stores it, and
        // VC4.0 at /Od builds the store only while it is written.
        rc = apply_size_suffix(out, minus_applies);
    }
    return out->status;
}

// Take a floating literal's precision from the statement's size: D's, or
// a single's for any other.
#define KIND_OF_SIZE()                                                         \
    switch (size_suffix) {                                                     \
    case 'S':                                                                  \
        kind = NUMBER_SINGLE;                                                  \
        break;                                                                 \
    case 'D':                                                                  \
        kind = NUMBER_DOUBLE;                                                  \
        break;                                                                 \
    default:                                                                   \
        kind = NUMBER_SINGLE;                                                  \
    }

int SHC_CDECL classify_number(asmsh_expression *out, const char *text,
                              int length)
{
    const char *src;
    int i, kind;
    char size_suffix, c;

    (void)length;
#if !defined(_MSC_VER)
    // The originals leave size_suffix unset without a statement size, and
    // the tests at the end read it.
    size_suffix = 0;
#endif
    if (g_suffix) {
        size_suffix = g_suffix->letter;
    }
    c = PARSE_STATE(atom_text)[1];
    kind = 0;
    if ((signed char)out->numeric_override == OVERRIDE_FIXED) {
        kind = NUMBER_FIXED;
        return kind;
    }
    switch (*PARSE_STATE(atom_text)) {
    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9':
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || c == '.' ||
            (c >= 'a' && c <= 'f') || g_atom_length == 1) {
            kind = NUMBER_PLAIN;
        }
        break;
    case 'B':
    case 'b':
        if (g_atom_length >= 2 && c == '\'') {
            kind = NUMBER_BINARY;
        }
        break;
    case 'Q':
    case 'q':
        if (g_atom_length >= 2 && c == '\'') {
            kind = NUMBER_OCTAL;
        }
        break;
    case 'D':
    case 'd':
        if (g_atom_length >= 2 && c == '\'') {
            kind = NUMBER_DECIMAL;
        }
        break;
    case 'H':
    case 'h':
        if (g_atom_length >= 2 && c == '\'') {
            if (!g_operand_parse && g_hex_float == 1) {
                // A '.' other than one before the last byte cuts the atom
                // there.
                src = text;
                for (i = 0; g_atom_length > i; i++) {
                    if (*src == '.') {
                        if (g_atom_length - i != 2) {
                            report_error(ASMSH_ILLEGAL_PRECISION, NULL);
                            g_atom_length = i;
                            break;
                        }
                        switch (src[1]) {
                        case 'S':
                        case 's':
                            kind = NUMBER_SINGLE;
                            break;
                        case 'D':
                        case 'd':
                            kind = NUMBER_DOUBLE;
                            break;
                        default:
                            report_error(ASMSH_ILLEGAL_PRECISION, NULL);
                            g_atom_length = i;
                            kind = 0;
                        }
                        break;
                    }
                    src++;
                }
                if (!kind && g_suffix) {
                    KIND_OF_SIZE();
                }
            } else {
                kind = NUMBER_HEX;
            }
        }
        break;
    case 'F':
    case 'f':
        if (c == '\'' && g_atom_length > 2) {
            // The scan for the S or D reads one byte past the atom.
            for (i = 3; g_atom_length >= i; i++) {
                switch (PARSE_STATE(atom_text)[i]) {
                case 'S':
                case 's':
                    kind = NUMBER_SINGLE;
                    break;
                case 'D':
                case 'd':
                    kind = NUMBER_DOUBLE;
                    break;
                }
                if (kind) {
                    break;
                }
            }
            if (g_atom_length < i && g_suffix) {
                KIND_OF_SIZE();
            }
        }
        break;
    case '"':
        if (g_atom_length >= 2) {
            kind = NUMBER_STRING;
        }
        break;
    default:
        kind = 0;
    }
    if (kind == NUMBER_SINGLE && size_suffix == 'D') {
        report_error(ASMSH_ILLEGAL_PRECISION, NULL);
        kind = NUMBER_DOUBLE;
    } else if (kind == NUMBER_DOUBLE && size_suffix == 'S') {
        report_error(ASMSH_ILLEGAL_PRECISION, NULL);
        kind = NUMBER_SINGLE;
    }
    return kind;
}

int SHC_CDECL convert_literal(const char *text, int n, int *kind,
                              unsigned int *out)
{
    int text_length, token_type, status;
    const char *digits;
    int index;
    const char *read;
    int quoted;

    token_type = *kind;
    digits = text;
    text_length = n;
    // A fixed-point fraction is read whole, and so is a literal of 2 bytes
    // or fewer or one that starts with F.
    if (n > 2 && *text != 'f' && *text != 'F' && token_type != NUMBER_FIXED) {
        read = text;
        quoted = 0;
        for (index = 0; index < n; index++) {
            if (*read == '.' && !quoted) {
                text_length = index;
                break;
            } else if (*read == '"') {
                if (!quoted) {
                    quoted = 1;
                } else {
                    quoted = 0;
                }
            }
            read++;
        }
    }
    if (token_type == NUMBER_BINARY || token_type == NUMBER_OCTAL ||
        token_type == NUMBER_DECIMAL || token_type == NUMBER_HEX) {
        digits += 2;
        text_length -= 2;
    }
    if (token_type == NUMBER_PLAIN) {
        switch (g_default_radix) {
        case RADIX_BINARY:
            token_type = NUMBER_BINARY;
            break;
        case RADIX_OCTAL:
            token_type = NUMBER_OCTAL;
            break;
        case RADIX_DECIMAL:
            token_type = NUMBER_DECIMAL;
            break;
        case RADIX_HEX:
            token_type = NUMBER_HEX;
            break;
        default: {
            // R10's original jumps to this empty block, which VC4.0 at /Od
            // builds only while it is written.
        }
        }
    }
    switch (token_type) {
    case NUMBER_BINARY:
        status = parse_binary(digits, text_length, out);
        break;
    case NUMBER_OCTAL:
        status = parse_octal(digits, text_length, out);
        break;
    case NUMBER_DECIMAL:
        status = parse_decimal(digits, text_length, out, g_unary_minus);
        break;
    case NUMBER_HEX:
        status = parse_hex(digits, text_length, out);
        break;
    case NUMBER_SINGLE:
        if (*text == 'H' || *text == 'h') {
            digits += 2;
            text_length -= 2;
            status = parse_hex(digits, text_length, out);
        } else {
            status = parse_single(digits, text_length, (int *)out);
        }
        break;
    case NUMBER_DOUBLE:
        if (*text == 'H' || *text == 'h') {
            digits += 2;
            text_length -= 2;
            status = parse_hex_double(digits, text_length, out);
        } else {
            status = parse_double(digits, text_length, (int *)out);
        }
        break;
    case NUMBER_STRING:
        status = pack_quoted(digits, text_length, out);
        break;
    case NUMBER_FIXED:
        status = parse_fixed(digits, text_length, out, g_unary_minus);
        break;
    default:
        status = -1;
    }
    *kind = token_type;
    return status;
}

// The size suffixes as the originals hold them, the count just before the
// suffixes, which R10 reaches as the count's address plus 4.
#if defined(_MSC_VER)
typedef struct asmsh_suffix_table {
    int count;
    asmsh_size_suffix entries[6];
} asmsh_suffix_table;
extern asmsh_suffix_table g_suffix_table;
#define SUFFIX_COUNT g_suffix_table.count
#define SUFFIXES g_suffix_table.entries
#else
#define SUFFIX_COUNT g_size_suffix_count
#define SUFFIXES g_size_suffixes
#endif

// The codes lookup_symbol gives the names of the operators.
#define NAME_HIGH 0xf1
#define NAME_LOW 0xf2
#define NAME_HWORD 0xf3
#define NAME_LWORD 0xf4
#define NAME_EVEN 0xf6
#define NAME_ODD 0xf7
#define NAME_EVEN2 0xf8
#define NAME_ODD2 0xf9
#define NAME_STARTOF 0xfa
#define NAME_SIZEOF 0xfe

// A .REG or a .FREG name: its flags under these.
#define REG_NAME (SYMBOL_REGISTER | SYMBOL_ALIAS)
#define FREG_NAME (SYMBOL_FLOAT_REGISTER | SYMBOL_ALIAS)

// The registers a .FREG mask holds: FR0 to FR15, DR0 to DR14 and XD0 to
// XD14 by their numbers halved, and FV0 to FV12 in the high word.
#define FIRST_DOUBLE_BIT 16
#define FIRST_PAIR_BIT 24
#define FLOAT_REGISTER_BITS 32

// The bits tried for a .REG name's register, which is one of the first
// REGISTER_BITS.
#define REGISTER_BITS_TRIED 24

// A macro with RETURN in its name returns from process_name.

// Report code at the atom, and return out's status.
#define RETURN_ERROR(code)                                                     \
    do {                                                                       \
        report_error((code), g_atom_text);                                     \
        return out->status |= (short)STATUS_FAILED;                            \
    } while (0)

// Step the grammar with token, and return after a report if it refuses.
#define RETURN_IF_REFUSED(row, token)                                          \
    do {                                                                       \
        if (advance_grammar((row), (token), &PARSE_STATE(grammar_state),       \
                            &PARSE_STATE(grammar_path),                        \
                            &PARSE_STATE(prefix_position)) == 1) {             \
            RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101);          \
        }                                                                      \
    } while (0)

// Return for an operator's name: the grammar takes it as grammar_token, and
// push_operator puts operator on the stack. A '.' after the name is
// refused.
#define RETURN_OPERATOR(grammar_token, operator)                               \
    RETURN_IF_REFUSED(GRAMMAR_TOKEN, grammar_token);                           \
    if (*field == '.') {                                                       \
        RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101);              \
    }                                                                          \
    error = (signed char)push_operator(out, (operator));                       \
    return error

// A register after a unary minus takes the minus off the operator stack,
// and an OP_SUBTRACT term goes before the register's. Return
// STATUS_NO_MEMORY if that term can't be appended.
#define NEGATE_OR_RETURN()                                                     \
    do {                                                                       \
        pop_byte();                                                            \
        if (append_term(&negative)) {                                          \
            out->status |= STATUS_NO_MEMORY;                                   \
            return STATUS_NO_MEMORY;                                           \
        } else {                                                               \
            if (!out->count) {                                                 \
                out->first = g_current_term;                                   \
            }                                                                  \
            out->count++;                                                      \
        }                                                                      \
    } while (0)

// In a plain expression, an operand that starts with '(' can't contain
// a register. Both arms of the depth test report the same error, as in
// both originals. With one report, R10's process_name is 122 bytes
// shorter and R26's 88.
#define RETURN_IF_NESTED()                                                     \
    do {                                                                       \
        if ((signed char)g_operand_lead == '(' &&                              \
            g_expression_mode == EXPRESSION_PLAIN) {                           \
            if (g_paren_depth > 1) {                                           \
                RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101);      \
            }                                                                  \
            RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101);          \
        }                                                                      \
    } while (0)

// An operand that starts with '@' refuses a register inside more '('
// than '@'.
#define RETURN_IF_TOO_DEEP()                                                   \
    do {                                                                       \
        if ((signed char)g_operand_lead == '@' &&                              \
            g_at_depth < g_paren_depth) {                                      \
            RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101);          \
        }                                                                      \
    } while (0)

// A name or '$' stops evaluate_macro_number's parse, without a report.
#define RETURN_NAME_REFUSED()                                                  \
    do {                                                                       \
        g_number_parse = NUMBER_REFUSED;                                       \
        return out->status |= (short)STATUS_FAILED;                            \
    } while (0)

// Set value's low word to n where word is 1 << n, for n below limit.
#define FIND_REGISTER(word, limit)                                             \
    do {                                                                       \
        for (pos = 0; pos < (limit); pos++) {                                  \
            if (expr_mask == (word)) {                                         \
                value.value.low = pos;                                         \
                break;                                                         \
            }                                                                  \
            expr_mask <<= 1;                                                   \
        }                                                                      \
    } while (0)

// The originals compare a register's number as signed. R26's loads it
// again for each test, as VC4.0 at /O2 does only for a volatile object.
#if SHC_VC4 && SHC_RELEASE != 5010
#define REGISTER_NUMBER (*(volatile int *)&value.value.low)
#else
#define REGISTER_NUMBER ((int)value.value.low)
#endif

unsigned short SHC_CDECL process_name(asmsh_expression *out)
{
    asmsh_term *cursor;
    asmsh_term value;
    short code_result;
    asmsh_term negative;
    asmsh_symbol *label_ptr;
    unsigned int attributes;
    const char *field;
    signed char error;
    int token;
    unsigned int expr_mask;
    int len;
    int pos;
    int entry_index;
    asmsh_symbol_name buffer;

#if !defined(_MSC_VER)
    memset(&buffer, 0, sizeof(buffer));
    memset(&value, 0, sizeof(value));
    memset(&negative, 0, sizeof(negative));
#endif
    value.flags = 0;
    value.kind = 0;
    value.mode = 0;
    value.width = 0;
    value.value.high = 0;
    value.value.low = 0;
    value.tail.status = 0;
    negative.type = TERM_OPERATOR;
    negative.subtype = EXPRESSION_PLAIN;
    negative.flags = 0;
    negative.kind = 0;
    negative.mode = 0;
    negative.width = 1;
    negative.value.high = 0;
    negative.value.low = OP_SUBTRACT;
    negative.tail.status = 0;
    len = 0;
    field = g_atom_text;
    for (pos = 0; pos < PARSE_STATE(atom_length); pos++) {
        if (*field == '.') {
            len = pos;
            break;
        }
        field++;
    }
    if (len <= 0) {
        len = PARSE_STATE(atom_length);
    }
    if (g_operand_state == 1) {
        for (pos = 0; pos < SUFFIX_COUNT; pos++) {
            if (!strncmp(SUFFIXES[pos].name, g_atom_text, len)) {
                g_operand_state = 2;
                return 0;
            }
        }
    }
    if (g_atom_text[0] == '$' && len == 1) {
        if ((signed char)out->numeric_override == OVERRIDE_FIXED) {
            RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE);
        }
        if (g_number_parse == NUMBER_PARSE) {
            RETURN_NAME_REFUSED();
        } else {
            ensure_current_section();
            value.type = TERM_VALUE;
            value.subtype = (signed char)g_expression_mode;
            if (!(g_section->flags & SECTION_LOCATED) &&
                (g_section->flags & SECTION_TYPE) != SECTION_DUMMY) {
                value.flags |= VALUE_LOCATION;
            }
            value.kind = ATOM_LOCATION;
            value.mode = MODE_ADDRESS;
            value.width = 4;
            value.value.high = g_location.high;
            value.value.low = g_location.low;
        }
    } else {
        error = read_symbol_name(g_atom_text, len, &buffer);
        if (error & NAME_BAD) {
            RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101);
        } else if (g_number_parse == NUMBER_PARSE) {
            RETURN_NAME_REFUSED();
        } else if (error & NAME_TRUNCATED) {
            report_error(ASMSH_SYMBOL_NAME_TOO_LONG, g_atom_text);
            out->status |= STATUS_NAME_TOO_LONG;
        }
        value.type = TERM_VALUE;
        code_result = lookup_symbol(LOOKUP_USE, &buffer, &label_ptr);
        if (code_result) {
            if (code_result & FOUND_REGISTER) {
                token = code_result & 255;
                if (token == NAME_HIGH) {
                    RETURN_OPERATOR(TOKEN_MINUS, OP_HIGH);
                } else if (token == NAME_LOW) {
                    RETURN_OPERATOR(TOKEN_MINUS, OP_LOW);
                } else if (token == NAME_HWORD) {
                    RETURN_OPERATOR(TOKEN_MINUS, OP_HWORD);
                } else if (token == NAME_LWORD) {
                    RETURN_OPERATOR(TOKEN_MINUS, OP_LWORD);
                } else if (token == NAME_EVEN) {
                    RETURN_OPERATOR(TOKEN_FUNCTION, OP_EVEN);
                } else if (token == NAME_ODD) {
                    RETURN_OPERATOR(TOKEN_FUNCTION, OP_ODD);
                } else if (token == NAME_EVEN2) {
                    RETURN_OPERATOR(TOKEN_FUNCTION, OP_EVEN2);
                } else if (token == NAME_ODD2) {
                    RETURN_OPERATOR(TOKEN_FUNCTION, OP_ODD2);
                } else if (token == NAME_SIZEOF) {
                    RETURN_OPERATOR(TOKEN_FUNCTION, OP_SIZEOF);
                } else if (token == NAME_STARTOF) {
                    RETURN_OPERATOR(TOKEN_FUNCTION, OP_STARTOF);
                }
                value.flags = 0;
                value.kind = g_register_tokens[token].operation;
                if ((signed char)value.kind == ATOM_REGISTER) {
                    RETURN_IF_NESTED();
                    RETURN_IF_TOO_DEEP();
                    if (g_expression_mode != EXPRESSION_UNUSED &&
                        peek_byte() == OP_NEGATE) {
                        NEGATE_OR_RETURN();
                    }
                }
                if (((signed char)value.kind == ATOM_FLOAT_REGISTER ||
                     (signed char)value.kind == ATOM_DOUBLE_REGISTER ||
                     (signed char)value.kind == ATOM_PAIR_REGISTER ||
                     (signed char)value.kind == ATOM_VECTOR_REGISTER) &&
                    (signed char)g_operand_lead == '(' &&
                    g_expression_mode == EXPRESSION_PLAIN) {
                    RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101);
                }
                value.subtype = (signed char)g_expression_mode;
                value.width = g_register_tokens[token].width;
                value.value.high = 0;
                value.value.low = g_register_tokens[token].number;
                value.tail.status = 0;
            }
        } else {
            if ((signed char)out->numeric_override == OVERRIDE_FIXED) {
                RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE);
            }
            attributes = label_ptr->flags;
            if ((attributes & REG_NAME) == REG_NAME) {
                value.subtype = (signed char)g_expression_mode;
                value.type = TERM_VALUE;
                value.flags = 0;
                value.mode = 0;
                value.width = 1;
                value.value.high = 0;
                expr_mask = 1;
                FIND_REGISTER(label_ptr->value.low, REGISTER_BITS_TRIED);
                value.kind = ATOM_REGISTER;
                value.tail.status = 0;
                RETURN_IF_TOO_DEEP();
                RETURN_IF_NESTED();
                if (g_expression_mode != EXPRESSION_UNUSED &&
                    peek_byte() == OP_NEGATE) {
                    NEGATE_OR_RETURN();
                }
                if (g_expression_mode < EXPRESSION_UNUSED &&
                    peek_byte() == OP_SUBTRACT) {
                    RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101);
                }
            } else if ((attributes & FREG_NAME) == FREG_NAME) {
                value.subtype = (signed char)g_expression_mode;
                value.type = TERM_VALUE;
                value.flags = 0;
                value.mode = 0;
                value.width = 1;
                value.value.high = 0;
                expr_mask = 1;
                if (label_ptr->value.low) {
                    FIND_REGISTER(label_ptr->value.low, FLOAT_REGISTER_BITS);
                    if (REGISTER_NUMBER < FIRST_DOUBLE_BIT) {
                        value.kind = ATOM_FLOAT_REGISTER;
                        value.tail.status = 0;
                    } else if (REGISTER_NUMBER > FIRST_DOUBLE_BIT - 1 &&
                               REGISTER_NUMBER < FIRST_PAIR_BIT) {
                        value.value.low -= FIRST_DOUBLE_BIT;
                        value.kind = ATOM_DOUBLE_REGISTER;
                        value.tail.status = 0;
                    } else if (REGISTER_NUMBER > FIRST_PAIR_BIT - 1 &&
                               REGISTER_NUMBER < FLOAT_REGISTER_BITS) {
                        value.value.low -= FIRST_PAIR_BIT;
                        value.kind = ATOM_PAIR_REGISTER;
                        value.tail.status = 0;
                    }
                } else {
                    FIND_REGISTER(label_ptr->value.high, FLOAT_REGISTER_BITS);
                    value.kind = ATOM_VECTOR_REGISTER;
                    value.tail.status = 0;
                }
                if ((signed char)g_operand_lead == '(' &&
                    g_expression_mode == EXPRESSION_PLAIN) {
                    RETURN_ERROR(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101);
                }
            } else {
                if ((label_ptr->flags & SYMBOL_EQU) && label_ptr->saved) {
                    restore_terms(label_ptr->saved, out);
                    cursor = out->first;
                    for (entry_index = 0; entry_index < out->count;
                         entry_index++) {
                        cursor->subtype = (signed char)g_expression_mode;
                        cursor = cursor->next;
                    }
                    RETURN_IF_REFUSED(GRAMMAR_ATOM, ATOM_SYMBOL);
                    return 0;
                }
                if (!(attributes & SYMBOL_DEFINED)) {
                    if (!(attributes & SYMBOL_IMPORT)) {
                        value.flags = VALUE_UNDEFINED;
                    } else {
                        value.flags = VALUE_EXTERNAL;
                    }
                    value.mode = MODE_SYMBOL;
                } else if (!label_ptr->section) {
                    value.flags = VALUE_ABSOLUTE;
                    value.mode = MODE_SYMBOL;
                } else {
                    if (!(label_ptr->section->flags & SECTION_LOCATED) &&
                        (label_ptr->section->flags & SECTION_TYPE) !=
                            SECTION_DUMMY) {
                        value.flags = VALUE_RELOCATABLE;
                        value.mode = MODE_ADDRESS | MODE_SYMBOL;
                    } else {
                        value.flags = VALUE_ABSOLUTE;
                        value.mode = MODE_ADDRESS | MODE_SYMBOL;
                    }
                }
                value.type = TERM_VALUE;
                value.subtype = (signed char)g_expression_mode;
                value.kind = ATOM_SYMBOL;
                value.width = 4;
                value.value.high = 0;
#if defined(_MSC_VER)
                value.value.low = (unsigned int)label_ptr;
#else
                memcpy(&value.value, &label_ptr, sizeof(label_ptr));
#endif
                value.tail.status = 0;
            }
        }
    }
    RETURN_IF_REFUSED(GRAMMAR_ATOM, (signed char)value.kind);
    if (append_term(&value)) {
        out->status |= STATUS_NO_MEMORY;
        return STATUS_NO_MEMORY;
    }
    if (!out->count) {
        out->first = g_current_term;
    }
    g_restored_terms++;
    out->count++;
    if (*field == '.') {
        // Nothing reads this error, as process_number's last rc.
        error = (signed char)apply_size_suffix(out, 0);
    }
    return out->status;
}

int SHC_CDECL advance_grammar(int row, int token, int *state,
                              asmsh_transition **path, int *flag)
{
    int token_class, result;
    asmsh_transition *p;

    result = 0;
    token_class = g_grammar_classes[row][token];
    if (token_class == -1) {
        return -1;
    }
    result = g_grammar_actions[token_class][*state] & ACTION_RESULT;
    // Both originals mask the result again. Without that mask, R10's code
    // is 3 bytes shorter and R26's 8.
    if (result) {
        return result & ACTION_RESULT;
    }
    if (g_grammar_actions[token_class][*state] & ACTION_PREFIX) {
        *flag = 1;
    } else {
        *flag = 0;
    }
    if (*path) {
        p = *path;
        while (p->code != -1) {
            if (p->code == token_class) {
                *path = p->target.next;
                break;
            }
            p++;
        }
        if (p->code == -1) {
            return p->target.result;
        }
    }
    if (g_grammar_actions[token_class][*state] & ACTION_WALK) {
        *path = g_grammar_lists;
    }
    *state = token_class;
    return result;
}

// Report text as no size suffix, and return out's status.
#define RETURN_BAD_SUFFIX(text)                                                \
    do {                                                                       \
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, text);        \
        return out->status |= (short)STATUS_FAILED;                            \
    } while (0)

// Report a value that doesn't fit its size.
#define RANGE_ERROR()                                                          \
    do {                                                                       \
        report_error(ASMSH_ILLEGAL_CONSTANT_SIZE_836, g_atom_text);            \
        out->status |= STATUS_OUT_OF_RANGE;                                    \
        status = STATUS_OUT_OF_RANGE;                                          \
    } while (0)

// A decimal fits from 0 to positive, or after a minus up to limit, where it
// sets boundary. The empty arms are R10's: its original jumps past each
// report, and VC4.0 at /Od builds those jumps only while the arms are
// written.
#define CHECK_DECIMAL(limit, positive)                                         \
    do {                                                                       \
        if (after_minus == 1) {                                                \
            if (!value.high && *(int *)&value.low >= 0 &&                      \
                *(int *)&value.low <= (limit)) {                               \
                if (value.low == (limit)) {                                    \
                    boundary = 1;                                              \
                }                                                              \
            } else {                                                           \
                RANGE_ERROR();                                                 \
            }                                                                  \
        } else if (!value.high && *(int *)&value.low >= 0 &&                   \
                   *(int *)&value.low <= (positive)) {                         \
        } else {                                                               \
            RANGE_ERROR();                                                     \
        }                                                                      \
    } while (0)

// Any other value fits when its bits above the size are all clear, or all
// set with the size's top bit.
#define CHECK_BITS(sign, mask)                                                 \
    do {                                                                       \
        if (value.low & (sign)) {                                              \
            if (!value.high && !(value.low & (mask))) {                        \
            } else if (value.high == 0xffffffffU &&                            \
                       (value.low & (mask)) == (mask)) {                       \
            } else {                                                           \
                RANGE_ERROR();                                                 \
            }                                                                  \
        } else if (!value.high && !(value.low & (mask))) {                     \
        } else {                                                               \
            RANGE_ERROR();                                                     \
        }                                                                      \
    } while (0)

unsigned short SHC_CDECL apply_size_suffix(asmsh_expression *out,
                                           int after_minus)
{
    const char *suffix;
    int len;
    const char *q;
    asmsh_value value;
    int pos, boundary;
    unsigned short status;
    int compare;

    status = 0;
    boundary = 0;
    suffix = g_atom_text;
    len = 0;
    for (pos = 0; pos < g_atom_length - 1; pos++) {
        if (*suffix == '.') {
            suffix++;
            len = g_atom_length - pos - 1;
            break;
        }
        suffix++;
    }
#if !defined(_MSC_VER)
    compare = 1;
#endif
    for (pos = 0; pos < SUFFIX_COUNT; pos++) {
        compare = strncmp(suffix, SUFFIXES[pos].name, 1);
        if (!compare) {
            break;
        }
    }
    if (!out->count) {
        RETURN_BAD_SUFFIX(suffix);
    }
    // A size fits a number or a character constant, but not after a ')',
    // nor while an operand is pending or the atom is restricted.
    if ((((signed char)g_current_term->kind >= ATOM_BINARY &&
          (signed char)g_current_term->kind <= ATOM_HEX) ||
         (signed char)g_current_term->kind == ATOM_STRING) &&
        g_dispatched_token != TOKEN_CLOSE && !g_operand_pending &&
        !g_restricted_atom && g_current_term->subtype != 1) {
        if (!len) {
            RETURN_BAD_SUFFIX(suffix);
        }
        if (len >= 3) {
            q = suffix;
            for (pos = 0; pos < len; pos++) {
                if (*q == '.') {
                    RETURN_BAD_SUFFIX(q);
                }
                q++;
            }
        }
        if (len != 1 || compare) {
            report_error(ASMSH_ILLEGAL_CONSTANT_SIZE_808, suffix);
            advance_grammar(
                GRAMMAR_TOKEN, TOKEN_SUFFIX, &PARSE_STATE(grammar_state),
                &PARSE_STATE(grammar_path), &PARSE_STATE(prefix_position));
            g_has_atom = 0;
            out->status |= STATUS_BAD_SIZE;
            return STATUS_BAD_SIZE;
        }
        if (g_current_term->mode & (signed char)MODE_SIZED) {
            RETURN_BAD_SUFFIX(suffix);
        }
        value.high = g_current_term->value.high;
        value.low = g_current_term->value.low;
        value_sign_extend(&value, 4);
        if ((signed char)g_current_term->kind == ATOM_DECIMAL) {
            if (SUFFIXES[pos].width == 1) {
                CHECK_DECIMAL(128, 127);
            } else if (SUFFIXES[pos].width == 2) {
                CHECK_DECIMAL(32768, 32767);
            }
        } else {
            if (SUFFIXES[pos].width == 1) {
                CHECK_BITS(0x80, 0xffffff00U);
            } else if (SUFFIXES[pos].width == 2) {
                CHECK_BITS(0x8000, 0xffff0000U);
            }
        }
        // A decimal of 128 or 32768 after a unary minus keeps its value,
        // for the minus to negate.
        if (!boundary) {
            value_sign_extend(&g_current_term->value, SUFFIXES[pos].width);
            g_atom_mode = SUFFIXES[pos].width;
            g_current_term->width = (unsigned char)SUFFIXES[pos].width;
        }
        g_current_term->mode |= (signed char)MODE_SIZED;
        g_has_atom = 0;
    }
    if (g_operand_state != 1 && out->count >= 1 &&
        !(g_current_term->mode & (signed char)MODE_SIZED)) {
        RETURN_BAD_SUFFIX(suffix);
    }
    if (g_has_atom) {
        RETURN_BAD_SUFFIX(suffix);
    }
    advance_grammar(GRAMMAR_TOKEN, TOKEN_SUFFIX, &PARSE_STATE(grammar_state),
                    &PARSE_STATE(grammar_path), &PARSE_STATE(prefix_position));
    return status;
}

// The terms the pool takes first, and then each time it is full.
#define FIRST_TERMS 100
#define MORE_TERMS 10

short SHC_CDECL append_term(const asmsh_term *entry)
{
    asmsh_term *storage;
    asmsh_term *next;
    int added;
    int n;
    asmsh_term *ptr;

    added = 0;
    if (g_term_count == g_term_capacity) {
        added = g_term_capacity == 0 ? FIRST_TERMS : MORE_TERMS;
        storage = (asmsh_term *)malloc(added * sizeof(asmsh_term));
        if (!storage) {
            report_error(ASMSH_MEMORY_OVERFLOW_407, g_expression_text);
            return STATUS_NO_MEMORY;
        }
        if (added == FIRST_TERMS) {
            g_term_head = storage;
        } else {
            g_term_tail->next = storage;
        }
        g_term_capacity += added;
        ptr = storage;
        for (n = 0; added - 1 > n; n++) {
            ptr->next = ptr + 1;
            ptr++;
        }
        ptr->next = NULL;
        g_term_tail = ptr;
    }
    g_previous_term = g_current_term;
    if (added == FIRST_TERMS) {
        g_current_term = storage;
    } else if (g_term_count == 0) {
        g_current_term = g_term_head;
    } else {
        g_current_term = g_current_term->next;
    }
    next = g_current_term->next;
    *g_current_term = *entry;
    g_current_term->next = next;
    g_term_count++;
    return 0;
}

short SHC_CDECL save_terms(const asmsh_expression *expression, asmsh_term **out)
{
    asmsh_term *entries;
    int position;
    const asmsh_term *entry;
    asmsh_term *cursor;

    if (!expression->first) {
        return 0;
    }
    entries = malloc(expression->count * sizeof(asmsh_term));
    if (!entries) {
        report_error(ASMSH_MEMORY_OVERFLOW_958, NULL);
    }
    entry = expression->first;
    cursor = entries;
    for (position = 0; position < expression->count; position++) {
        *cursor = *entry;
        cursor->next = NULL;
        cursor++;
        entry = entry->next;
    }
    (cursor - 1)->next = SAVED_END;
    *out = entries;
    return expression->count;
}

short SHC_CDECL restore_terms(const asmsh_term *entries, asmsh_expression *out)
{
    int i;
    const asmsh_term *cursor;

    i = 0;
    if (entries) {
        cursor = entries;
        do {
            if (append_term(cursor)) {
                report_error(ASMSH_MEMORY_OVERFLOW_958, NULL);
            }
            cursor++;
            i++;
            if (!out->count) {
                out->first = g_current_term;
            }
            out->count++;
            g_restored_terms++;
        } while (cursor[-1].next != SAVED_END);
    }
    return (short)i;
}
