// The tokens of an expression: the grammar's check of each, its handler,
// and the operators they bring to the operator stack.
#include "asmsh_diagnostic.h"
#include "asmsh_expression.h"

// A kind that reduce_operator takes for a register, past
// LAST_REGISTER_KIND. Nothing makes a term of it.
#define STRAY_REGISTER_KIND 30

// The grammar's classes of '#' and '@'.
#define CLASS_OF_IMMEDIATE 1
#define CLASS_OF_INDIRECT 12

unsigned short SHC_CDECL dispatch_token(asmsh_expression *out, int token)
{
    unsigned short status;

    if (token > TOKEN_BLANK) {
        g_previous_state = PARSE_STATE(grammar_state);
        if (advance_grammar(GRAMMAR_TOKEN, token, &PARSE_STATE(grammar_state),
                            &PARSE_STATE(grammar_path),
                            &PARSE_STATE(prefix_position)) == 1) {
            report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                         g_expression_text);
            return out->status |= (short)STATUS_FAILED;
        }
    }
    if (PARSE_STATE(restricted_atom) && token != TOKEN_BLANK &&
        token != TOKEN_CLOSE && token != TOKEN_COMMA && token != TOKEN_COLON) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                     g_expression_text);
        return out->status |= (short)STATUS_FAILED;
    }
    if ((token >= TOKEN_BLANK && token <= TOKEN_OR) ||
        token == TOKEN_SHIFT_RIGHT || token == TOKEN_SHIFT_LEFT) {
        status = g_token_handlers[token](out, token);
    } else {
        status = 0;
    }
    if (token != TOKEN_BLANK && token != TOKEN_MINUS) {
        g_unary_minus = 0;
    }
    if (token != TOKEN_BLANK) {
        g_dispatched_token = token;
    }
    return status;
}

unsigned short SHC_CDECL token_blank(asmsh_expression *out, int token)
{
    (void)out;
    (void)token;
    return 0;
}

unsigned short SHC_CDECL token_immediate(asmsh_expression *out, int token)
{
    unsigned short status;

    status = 0;
    (void)token;
    if (g_paren_depth >= 1) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                     g_expression_text);
        out->status |= STATUS_FAILED;
        status = STATUS_FAILED;
    }
    g_expression_mode = EXPRESSION_IMMEDIATE;
    return status;
}

// The handlers that only push, this one and the eight like it, return their
// operator's status through a local. R10's original stores it, and VC4.0 at
// /Od builds the store only while it is written.
unsigned short SHC_CDECL token_and(asmsh_expression *out, int token)
{
    unsigned short status;

    status = push_operator(out, token);
    return status;
}

#if SHC_VC4 && SHC_RELEASE != 5010
// R26's token_open_paren reads these from memory at each use, as VC4.0 at
// /O2 does only for volatile objects.
#define PREVIOUS_STATE (*(volatile int *)&g_previous_state)
#define LOOKAHEAD_TOKEN (*(volatile int *)&g_saved_token)
#define SCAN_MODE (*(volatile int *)&g_operand_parse)
#else
#define PREVIOUS_STATE g_previous_state
#define LOOKAHEAD_TOKEN g_saved_token
#define SCAN_MODE g_operand_parse
#endif

unsigned short SHC_CDECL token_open_paren(asmsh_expression *out, int token)
{
    unsigned short rc;
    int open_count;
    const char *here, *finish;
    int saved, before, atom;
    int length;
    const char *expr_text;

    rc = 0;
    g_paren_depth++;
    open_count = 1;
    if (PREVIOUS_STATE == CLASS_OF_IMMEDIATE ||
        PREVIOUS_STATE == CLASS_OF_INDIRECT) {
        here = g_expression_cursor;
        finish = g_expression_end;
        // The look ahead scans on, so the scanner's results are saved and
        // put back. R26's original saves them in another order, and tests
        // the cursor in memory before the first pass and here after each.
        // VC4.0 builds that test from a do loop under a test of the
        // volatile cursor.
#if SHC_VC4 && SHC_RELEASE != 5010
        saved = LOOKAHEAD_TOKEN;
        before = g_pending_token;
        atom = g_has_atom;
        length = g_atom_length;
        expr_text = g_atom_text;
        if (finish >= *(const char *volatile *)&g_expression_cursor) {
            do {
#else
        before = g_pending_token;
        saved = g_saved_token;
        atom = g_has_atom;
        expr_text = g_atom_text;
        length = g_atom_length;
        while (here <= finish) {
#endif
                if (LOOKAHEAD_TOKEN == TOKEN_COMMA ||
                    LOOKAHEAD_TOKEN == TOKEN_COLON) {
                    break;
                }
                if (LOOKAHEAD_TOKEN == TOKEN_CLOSE) {
                    if (!--open_count) {
                        scan_atom(SCAN_MODE, &here, finish);
                        if (LOOKAHEAD_TOKEN != TOKEN_BLANK &&
                            LOOKAHEAD_TOKEN != TOKEN_COMMA &&
                            LOOKAHEAD_TOKEN != TOKEN_COLON) {
                            rc = push_operator(out, token);
                            g_nested_depth++;
                            break;
                        }
                    }
                } else if (LOOKAHEAD_TOKEN == TOKEN_OPEN) {
                    open_count++;
                }
                scan_atom(SCAN_MODE, &here, finish);
#if SHC_VC4 && SHC_RELEASE != 5010
            } while (finish >= here);
#endif
        }
        g_pending_token = before;
        LOOKAHEAD_TOKEN = saved;
        g_has_atom = atom;
        g_atom_text = expr_text;
        g_atom_length = length;
    } else {
        rc = push_operator(out, token);
        g_nested_depth++;
    }
    return rc;
}

unsigned short SHC_CDECL token_close_paren(asmsh_expression *out, int token)
{
    unsigned short status;

    status = 0;
    if (g_nested_depth > 0) {
        g_nested_depth--;
        status = push_operator(out, token);
    } else if ((signed char)g_operand_lead == '@') {
        g_at_depth--;
    }
    if (--g_paren_depth < 0) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                     g_expression_text);
        status = out->status |= (short)STATUS_FAILED;
    }
    if (g_expression_mode >= EXPRESSION_UNUSED) {
        g_expression_mode = EXPRESSION_PLAIN;
    }
    g_operand_state = 0;
    g_operand_pending = 0;
    return status;
}

// Nothing reads the 0 in this handler and token_plus. R10's original stores
// it, and VC4.0 at /Od builds the store only while it is written.
unsigned short SHC_CDECL token_multiply(asmsh_expression *out, int token)
{
    unsigned short status;

    status = 0;
    status = push_operator(out, token);
    return status;
}

unsigned short SHC_CDECL token_plus(asmsh_expression *out, int token)
{
    unsigned short status;

    status = 0;
    status = push_operator(out, token);
    return status;
}

unsigned short SHC_CDECL token_comma(asmsh_expression *out, int token)
{
    unsigned short status;

    status = 0;
    (void)token;
    if (g_expression_mode < EXPRESSION_UNUSED) {
        if (g_nested_depth > 0) {
            report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                         g_expression_text);
            return out->status |= STATUS_FAILED;
        }
        g_parse_flags = (signed char)g_parse_flags | PARSE_OPEN;
        if (!g_paren_depth) {
            g_parse_flags = (signed char)g_parse_flags | PARSE_RESET;
        }
    } else {
        status = push_operator(out, OP_END);
    }
    return status;
}

unsigned short SHC_CDECL token_minus(asmsh_expression *out, int token)
{
    unsigned short status;

    status = push_operator(out, token);
    return status;
}

unsigned short SHC_CDECL token_divide(asmsh_expression *out, int token)
{
    unsigned short status;

    status = push_operator(out, token);
    return status;
}

unsigned short SHC_CDECL token_colon(asmsh_expression *out, int token)
{
    (void)token;
    report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, g_expression_text);
    return out->status |= (short)STATUS_FAILED;
}

unsigned short SHC_CDECL token_end(asmsh_expression *out, int token)
{
    unsigned short status;

    status = 0;
    (void)out;
    (void)token;
    return status;
}

unsigned short SHC_CDECL token_indirect(asmsh_expression *out, int token)
{
    unsigned short status;

    status = 0;
    (void)token;
    if (g_at_depth >= 2) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                     g_expression_text);
        out->status |= STATUS_FAILED;
        status = STATUS_FAILED;
        return status;
    }
    g_at_depth++;
    return status;
}

unsigned short SHC_CDECL token_xor(asmsh_expression *out, int token)
{
    unsigned short status;

    status = push_operator(out, token);
    return status;
}

unsigned short SHC_CDECL token_or(asmsh_expression *out, int token)
{
    unsigned short status;

    status = push_operator(out, token);
    return status;
}

unsigned short SHC_CDECL token_shift_left(asmsh_expression *out, int token)
{
    unsigned short status;

    status = push_operator(out, token);
    return status;
}

unsigned short SHC_CDECL token_shift_right(asmsh_expression *out, int token)
{
    unsigned short status;

    status = push_operator(out, token);
    return status;
}

unsigned short SHC_CDECL push_operator(asmsh_expression *out, int token)
{
    if (token == TOKEN_MINUS || token == TOKEN_XOR || token == TOKEN_PLUS) {
        if (token == TOKEN_MINUS) {
            g_unary_minus = 0;
        }
        if (!out->count || (out->count > 0 && g_prefix_position)) {
            if (token == TOKEN_MINUS) {
                token = OP_NEGATE;
                g_unary_minus = 1;
            } else if (token == TOKEN_PLUS) {
                token = OP_PLUS;
            } else {
                token = OP_NOT;
            }
        }
    }
    return reduce_operator(out, token);
}

unsigned short SHC_CDECL reduce_operator(asmsh_expression *out, int token)
{
    asmsh_term entry;
    int operation, stack_top;
    short status;

    // A top of 0 is an empty stack.
    operation = token;
    stack_top = peek_byte();
    if ((signed char)g_precedence[operation][stack_top] == PRECEDENCE_PUSH) {
        if (push_byte((signed char)operation)) {
            report_error(ASMSH_MEMORY_OVERFLOW_407, g_expression_text);
            out->status |= STATUS_NO_MEMORY;
            return STATUS_NO_MEMORY;
        }
    } else if ((signed char)g_precedence[operation][stack_top] ==
               PRECEDENCE_POP) {
        pop_byte();
        if (out->count > 0 && g_current_term &&
            (((signed char)g_current_term->kind >= ATOM_REGISTER &&
              (signed char)g_current_term->kind <= LAST_REGISTER_KIND) ||
             (signed char)g_current_term->kind == STRAY_REGISTER_KIND) &&
            stack_top != OP_NEGATE && stack_top != OP_ADD) {
            report_error(ASMSH_REGISTER_IN_EXPRESSION, g_expression_text);
            return out->status |= STATUS_FAILED;
        }
        entry.type = TERM_OPERATOR;
        entry.subtype = (signed char)g_expression_mode;
        entry.flags = 0;
        entry.kind = 0;
        entry.mode = 0;
        entry.width = 1;
        entry.value.high = 0;
        entry.value.low = stack_top;
        entry.tail.status = 0;
        if (append_term(&entry)) {
            out->status |= STATUS_NO_MEMORY;
            return STATUS_NO_MEMORY;
        } else {
            if (!out->count) {
                out->first = g_current_term;
            }
            out->count++;
        }
        // The rest of the reduction marks its failures in out's status
        // alone.
        status = reduce_operator(out, token);
        (void)status;
    } else if ((signed char)g_precedence[operation][stack_top] ==
               PRECEDENCE_CLOSE) {
        pop_byte();
    } else if ((signed char)g_precedence[operation][stack_top] ==
               PRECEDENCE_EMPTY) {
        g_operator_depth = 0;
    }
    return 0;
}
