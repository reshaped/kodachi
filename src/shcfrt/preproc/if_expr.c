// Operator-precedence parser, value/operator stack, and 32-bit signed integer
// evaluator for #if and #elif constant expressions.
#include "shcfrt_io.h"
#include "shcfrt_macro.h"

#if !defined(_MSC_VER)
#include <limits.h>
#define IF_WORD(x) ((unsigned int)(x))
#define IF_REVERSE_SHIFT(x) ((0U - (unsigned int)(x)) & 31U)
#else
#define IF_WORD(x) (x)
#define IF_REVERSE_SHIFT(x) (-(x))
#endif

#define IF_WORD_BITS 32
#define IF_SIGN_BIT 0x80000000U

short SHC_CDECL eval_if_expr_line(void)
{
    unsigned char have_operand;
    int need_defined_rparen;
    shcfrt_token tok;
    int result SHCFRT_NATIVE_INIT(0);
    shcfrt_token lookahead;
    int paren_depth;
    int token_count;
    int reduced;
    int incoming_op;
    char *after_name;

    g_if_expr_sp = g_if_expr_stack;
    g_if_expr_err = 0;
    need_defined_rparen = 0;
    have_operand = 0;
    g_if_expr_ovf = 0;
    token_count = 0;
    paren_depth = 0;
    g_if_expr_top_op = SHCFRT_IF_VALUE;
    do {
        g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        while (tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
        }
        if (g_in_macro_expansion != 0) {
            copy_dwords(&tok, g_macro_tok, SHCFRT_TOKEN_WORDS);
            if (expand_macro_token(1) == 0) {
                copy_dwords(g_macro_tok, &tok, SHCFRT_TOKEN_WORDS);
            } else {
                g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                }
            }
        }
        while (tok.kind == SHCFRT_MACRO_NAME) {
            copy_dwords(&tok, g_macro_tok, SHCFRT_TOKEN_WORDS);
            if (expand_macro_token(1) == 0) {
                copy_dwords(g_macro_tok, &tok, SHCFRT_TOKEN_WORDS);
            } else {
                g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                }
            }
        }
        // Before an operand, '+' and '-' dispatch on arith_op as unary
        // operators; after an operand, mrec supplies binary addition or
        // subtraction.
        if (have_operand == 0 &&
            (tok.lit_kind == SHCFRT_INTEGER || tok.lit_kind == SHCFRT_CHAR)) {
            have_operand = 1;
            push_if_expr_entry(SHCFRT_IF_VALUE, tok.int_val);
            token_count++;
        } else if (have_operand == 0 && tok.arith_op == SHCFRT_PLUS) {
            push_if_expr_entry(SHCFRT_IF_POS, 0);
            token_count++;
        } else if (have_operand == 0 && tok.arith_op == SHCFRT_MINUS) {
            push_if_expr_entry(SHCFRT_IF_NEG, 0);
            token_count++;
        } else if (have_operand == 0 && (tok.mrec == SHCFRT_IF_COMPLEMENT ||
                                         tok.mrec == SHCFRT_IF_NOT)) {
            push_if_expr_entry((int)tok.mrec, 0);
            token_count++;
        } else if (have_operand == 0 && tok.delim_kind == SHCFRT_LPAREN) {
            push_if_expr_entry(SHCFRT_IF_LPAREN, 0);
            token_count++;
            paren_depth++;
        } else if (have_operand == 1 && tok.delim_kind == SHCFRT_RPAREN) {
            if (paren_depth == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_SYNTAX, 0);
                g_if_expr_err = 1;
                break;
            }
            reduced = reduce_if_expr_top();
            push_if_expr_entry(SHCFRT_IF_VALUE, reduced);
            while (g_if_expr_sp > &g_if_expr_stack[1] && g_if_expr_err == 0 &&
                   (g_if_expr_sp - 2)->op != SHCFRT_IF_LPAREN) {
                reduced = reduce_if_expr_top();
                push_if_expr_entry(SHCFRT_IF_VALUE, reduced);
            }
            pop_if_expr_entry();
            pop_if_expr_entry();
            push_if_expr_entry(SHCFRT_IF_VALUE, reduced);
            paren_depth--;
        } else if (have_operand == 1 && tok.tok_class == SHCFRT_NEWLINE) {
            if (paren_depth > 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_SYNTAX, 0);
                g_if_expr_err = 1;
                break;
            }
            while (g_if_expr_sp > &g_if_expr_stack[1] && g_if_expr_err == 0) {
                reduced = reduce_if_expr_top();
                push_if_expr_entry(SHCFRT_IF_VALUE, reduced);
            }
            if (g_if_expr_err == 0) {
                result = pop_if_expr_entry() != 0 ? 1 : 0;
            }
        } else if (have_operand == 1 && tok.mrec > SHCFRT_IF_RPAREN) {
            // Unary '!' (5) and '~' (6) also have mrec > SHCFRT_IF_RPAREN, so
            // in binary position (such as "#if 1 ! 2") they enter this branch
            // and later cause reduce_if_expr_top to pop the preceding operand
            // value as an operator code.
            have_operand = 0;
            incoming_op = (int)tok.mrec;
            token_count++;
            while (g_if_expr_err == 0) {
                if (incoming_op == SHCFRT_IF_QUESTION &&
                    g_if_op_prec[incoming_op] ==
                        g_if_op_prec[g_if_expr_top_op]) {
                    break;
                }
                if ((incoming_op != SHCFRT_IF_COLON &&
                     g_if_op_prec[incoming_op] <=
                         g_if_op_prec[g_if_expr_top_op]) ||
                    (incoming_op == SHCFRT_IF_COLON &&
                     g_if_op_prec[incoming_op] <
                         g_if_op_prec[g_if_expr_top_op]) ||
                    (incoming_op == SHCFRT_IF_COLON &&
                     g_if_expr_top_op == incoming_op)) {
                    reduced = reduce_if_expr_top();
                    push_if_expr_entry(SHCFRT_IF_VALUE, reduced);
                } else {
                    break;
                }
            }
            push_if_expr_entry(incoming_op, 0);
        } else if (have_operand == 0 && tok.op_sub == SHCFRT_DEFINED) {
            have_operand = 1;
            token_count++;
            g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
            while (tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
            }
            if (tok.delim_kind == SHCFRT_LPAREN) {
                g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                }
                need_defined_rparen = 1;
            }
            if (tok.kind == SHCFRT_MACRO_NAME &&
                tok.sym.macro->subkind == SHCFRT_MACRO_UNDEFINED) {
                push_if_expr_entry(SHCFRT_IF_VALUE, 0);
                token_count++;
            } else if (tok.kind == SHCFRT_MACRO_NAME) {
                push_if_expr_entry(SHCFRT_IF_VALUE, 1);
                token_count++;
            } else if (tok.kind == SHCFRT_NAME || SHCFRT_IS_KEYWORD(tok)) {
                push_if_expr_entry(SHCFRT_IF_VALUE, 0);
                token_count++;
            } else {
                emit_diag_by_file_id((int)tok.file_no, (int)tok.line_no,
                                     SHCFRT_MSG_SYNTAX, 0);
                g_if_expr_err = 1;
            }
            // Missing ')' after defined(NAME reports 2003 without setting
            // g_if_expr_err and rewinds so the outer expression consumes the
            // following token.
            if (need_defined_rparen == 1 && g_if_expr_err == 0) {
                need_defined_rparen = 0;
                after_name = g_line_ptr;
                g_line_ptr = scan_token(g_line_ptr, &lookahead, 0, 1);
                while (lookahead.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &lookahead, 0, 1);
                }
                if (lookahead.delim_kind != SHCFRT_RPAREN) {
                    emit_diag_by_file_id((int)lookahead.file_no,
                                         (int)lookahead.line_no,
                                         SHCFRT_MSG_EXPECTED_RPAREN, 0);
                    g_line_ptr = after_name;
                }
            }
        } else {
            // Unlike C89, an unexpanded identifier outside defined reports
            // syntax error 2001 and forces the condition to 0.
            emit_diag_by_file_id((int)tok.file_no, (int)tok.line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            g_if_expr_err = 1;
        }
        if (token_count > SHCFRT_IF_LIMIT && g_if_expr_ovf == 0) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_IF_EXPR_TOO_LONG, 0);
            g_if_expr_err = 1;
        }
    } while (tok.tok_class != SHCFRT_NEWLINE && g_if_expr_err == 0);

    // Drain any in-progress macro expansion before returning 0 on error.
    if (g_if_expr_err == 1) {
        result = 0;
        while (g_in_macro_expansion != 0) {
            g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
            while (tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
            }
            copy_dwords(&tok, g_macro_tok, SHCFRT_TOKEN_WORDS);
            if (expand_macro_token(1) == 0) {
                copy_dwords(g_macro_tok, &tok, SHCFRT_TOKEN_WORDS);
            } else {
                g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
                }
            }
        }
    }
    return (short)result;
}

int SHC_CDECL reduce_if_expr_top(void)
{
    int res SHCFRT_NATIVE_INIT(0);
    int rhs;
    int lhs;
    int cond;
    int op;

    cond = 0;
    lhs = 0;
    rhs = pop_if_expr_entry();
    if (g_if_expr_sp <= g_if_expr_stack) {
        res = rhs;
    } else {
        op = pop_if_expr_entry();
        if (op == SHCFRT_IF_COLON) {
            lhs = pop_if_expr_entry();
            op = pop_if_expr_entry();
            if (op != SHCFRT_IF_QUESTION) {
                if (g_if_expr_err == 0) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_SYNTAX, 0);
                    g_if_expr_err = 1;
                }
            } else {
                cond = pop_if_expr_entry();
            }
        } else if (op == SHCFRT_IF_QUESTION) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            g_if_expr_err = 1;
            res = 0;
        } else if (op == SHCFRT_IF_LPAREN) {
            res = rhs;
            push_if_expr_entry(SHCFRT_IF_LPAREN, 0);
        } else if (op > SHCFRT_IF_COMPLEMENT) {
            lhs = pop_if_expr_entry();
        }
        if (g_if_expr_err == 0) {
            if (op != SHCFRT_IF_LPAREN) {
                res = eval_if_op(op, rhs, lhs, cond);
            }
            if (g_if_expr_sp == g_if_expr_stack) {
                g_if_expr_top_op = g_if_expr_sp->op;
            } else {
                g_if_expr_top_op = (g_if_expr_sp - 1)->op;
            }
        }
    }
    return res;
}

int SHC_CDECL pop_if_expr_entry(void)
{
    int ret;

    ret = 0;
#if !defined(_MSC_VER)
    if (g_if_expr_sp > g_if_expr_stack) {
        g_if_expr_sp--;
#else
    g_if_expr_sp--;
    if (g_if_expr_sp >= g_if_expr_stack) {
#endif
        ret = g_if_expr_sp->op;
        if (ret == SHCFRT_IF_VALUE) {
            ret = g_if_expr_sp->val;
        }
        if (g_if_expr_sp > g_if_expr_stack) {
            if ((g_if_expr_sp - 1)->op != SHCFRT_IF_VALUE) {
                g_if_expr_top_op = (g_if_expr_sp - 1)->op;
            }
        } else {
            g_if_expr_top_op = SHCFRT_IF_VALUE;
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, SHCFRT_MSG_SYNTAX,
                             0);
        g_if_expr_err = 1;
#if defined(_MSC_VER)
        g_if_expr_sp++;
#endif
    }
    return ret;
}

void SHC_CDECL push_if_expr_entry(int op, int val)
{
    if (g_if_expr_sp <= &g_if_expr_stack[SHCFRT_IF_LIMIT - 1]) {
        g_if_expr_sp->val = val;
        g_if_expr_sp->op = op;
        if (op == SHCFRT_IF_VALUE && g_if_expr_sp == g_if_expr_stack) {
            g_if_expr_top_op = SHCFRT_IF_VALUE;
        } else if (op != SHCFRT_IF_VALUE) {
            g_if_expr_top_op = op;
        }
        g_if_expr_sp++;
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_IF_EXPR_TOO_LONG, 0);
        g_if_expr_err = 1;
        g_if_expr_ovf = 1;
    }
}

int SHC_CDECL eval_if_op(int op, int rhs, int lhs, int cond)
{
    int res SHCFRT_NATIVE_INIT(0);

#if !defined(_MSC_VER)
    // On x86 signed 32-bit IDIV traps on INT_MIN / -1; handle it without host
    // undefined behavior on native builds.
    if ((op == SHCFRT_IF_DIV || op == SHCFRT_IF_MOD) && lhs == INT_MIN &&
        rhs == -1) {
        rhs = 0;
    }
#endif
    switch (op) {
    case SHCFRT_IF_POS:
        res = rhs;
        break;
    case SHCFRT_IF_NEG:
        res = (int)(-IF_WORD(rhs));
        break;
    case SHCFRT_IF_NOT:
        res = !rhs;
        break;
    case SHCFRT_IF_COMPLEMENT:
        res = ~rhs;
        break;
    case SHCFRT_IF_MUL:
        res = (int)(IF_WORD(lhs) * rhs);
        break;
    case SHCFRT_IF_DIV:
        // Division by zero reports 2501 and yields 1 without setting
        // g_if_expr_err so outer operators continue evaluating.
        if (rhs == 0) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_ZERO_DIVISOR, 0);
            res = 1;
        } else {
            res = lhs / rhs;
        }
        break;
    case SHCFRT_IF_MOD:
        if (rhs == 0) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_ZERO_DIVISOR, 0);
            res = 1;
        } else {
            res = lhs % rhs;
        }
        break;
    case SHCFRT_IF_ADD:
        res = (int)(IF_WORD(lhs) + rhs);
        break;
    case SHCFRT_IF_SUB:
        res = (int)(IF_WORD(lhs) - rhs);
        break;
    case SHCFRT_IF_SHL:
        // The originals of R04 and later test a negative count before a
        // positive one, here and in SHCFRT_IF_SHR. VC6 builds them only in
        // that order: with either case's tests swapped, it has 576 bytes for
        // 568. VC4.1 builds its originals only with the positive count first,
        // falling into the shift and taking JL to the reversed one: swapped,
        // either case puts 15 of 784 bytes out.
        if (rhs >= IF_WORD_BITS) {
            res = 0;
#if SHC_VC4
        } else if (rhs >= 0) {
            res = (int)(IF_WORD(lhs) << rhs);
        } else {
            res = lhs >> IF_REVERSE_SHIFT(rhs);
#else
        } else if (rhs < 0) {
            res = lhs >> IF_REVERSE_SHIFT(rhs);
        } else {
            res = (int)(IF_WORD(lhs) << rhs);
#endif
        }
        break;
    case SHCFRT_IF_SHR:
        if (rhs >= IF_WORD_BITS) {
            res = ((lhs & IF_SIGN_BIT) != 0) ? -1 : 0;
#if SHC_VC4
        } else if (rhs >= 0) {
            res = lhs >> rhs;
        } else {
            res = (int)(IF_WORD(lhs) << IF_REVERSE_SHIFT(rhs));
#else
        } else if (rhs < 0) {
            res = (int)(IF_WORD(lhs) << IF_REVERSE_SHIFT(rhs));
        } else {
            res = lhs >> rhs;
#endif
        }
        break;
    case SHCFRT_IF_LT:
        res = lhs < rhs;
        break;
    case SHCFRT_IF_GT:
        res = lhs > rhs;
        break;
    case SHCFRT_IF_LE:
        res = lhs <= rhs;
        break;
    case SHCFRT_IF_GE:
        res = lhs >= rhs;
        break;
    case SHCFRT_IF_EQ:
        res = lhs == rhs;
        break;
    case SHCFRT_IF_NE:
        res = lhs != rhs;
        break;
    case SHCFRT_IF_BIT_AND:
        res = lhs & rhs;
        break;
    case SHCFRT_IF_BIT_XOR:
        res = lhs ^ rhs;
        break;
    case SHCFRT_IF_BIT_OR:
        res = lhs | rhs;
        break;
    case SHCFRT_IF_LOGICAL_AND:
        res = lhs && rhs;
        break;
    case SHCFRT_IF_LOGICAL_OR:
        res = lhs || rhs;
        break;
    case SHCFRT_IF_QUESTION:
        res = cond ? lhs : rhs;
        break;
    default:
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_BAD_IF_OPERATOR, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
#if !defined(_MSC_VER) || defined(__clang__)
        return 0;
#else
        break;
#endif
    }
    return res;
}
