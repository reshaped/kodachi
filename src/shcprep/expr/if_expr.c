// The integer expressions of #if and #elif.
//
// Tokens go onto one stack of operands and operators, which reduces as each
// new operator shows that the one below it binds at least as tightly.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_expr.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"
#include "shcprep_token.h"
#include "shcprep_xref.h"

#include <limits.h>

#define WORD_BITS 32

int SHC_CDECL pop_if_expr_entry(shcprep_if_value *out)
{
    int result;

    result = 0;
    out->val = 0;
    out->type_flag = 0;
#if defined(_MSC_VER)
    --g_if_expr_sp;
    if (g_if_expr_sp >= g_if_expr_stack) {
#else
    // Keep the native cursor within the array even on an empty pop.
    if (g_if_expr_sp > g_if_expr_stack) {
        --g_if_expr_sp;
#endif
        result = g_if_expr_sp->op;
        if (result == SHCPREP_IF_VALUE) {
            result = g_if_expr_sp->val;
            out->val = result;
            out->type_flag = g_if_expr_sp->type_flag;
        }
        if (g_if_expr_sp > g_if_expr_stack) {
            if ((g_if_expr_sp - 1)->op != SHCPREP_IF_VALUE) {
                g_if_expr_top_op = (g_if_expr_sp - 1)->op;
            }
        } else {
            g_if_expr_top_op = 0;
        }
    } else {
        REPORT(SHCPREP_MSG_SYNTAX);
        g_if_expr_err = 1;
#if defined(_MSC_VER)
        ++g_if_expr_sp;
#endif
    }
    return result;
}

void SHC_CDECL push_if_expr_entry(int op, int val, short type_flag)
{
    if (g_if_expr_sp <= &g_if_expr_stack[SHCPREP_IF_LIMIT - 1]) {
        g_if_expr_sp->val = val;
        g_if_expr_sp->op = op;
        g_if_expr_sp->type_flag = type_flag;
        if (op == SHCPREP_IF_VALUE && g_if_expr_sp == g_if_expr_stack) {
            g_if_expr_top_op = 0;
        } else if (op != SHCPREP_IF_VALUE) {
            g_if_expr_top_op = op;
        }
        ++g_if_expr_sp;
    } else {
        REPORT(SHCPREP_MSG_IF_EXPR_TOO_LONG);
        g_if_expr_err = 1;
        g_if_expr_ovf = 1;
    }
}

// Keep the low word on overflow and mask a reversed shift as x86 does.
// A positive count goes through the explicit range test below.
#if defined(_MSC_VER)
#define WORD(x) (x)
#define REVERSE(x) (-(x))
#else
#define WORD(x) ((unsigned int)(x))
#define REVERSE(x) ((0U - (unsigned int)(x)) & (WORD_BITS - 1))
#endif

// Each arm reads only left and right, which eval_if_op loads from lhs and rhs
// before it switches on op. Several operators' arms compute the same low word.
// VC4.1 builds R26 to R03 only with both arms for each of them. VC6 builds R04
// to R13 only with both for ~. Where a compiler needs both, it still tests
// as_unsigned. For most of these operators, VC4.1 then emits the same code
// once for each arm.
//
// VC6 builds R04 to R13 only with this bare block. Inside do and while (0), it
// tests as_unsigned for unary plus too, and gives it its own return. That makes
// eval_if_op 12 bytes longer.
#define EVALUATE(unsigned_expr, signed_expr)                                   \
    {                                                                          \
        if (as_unsigned) {                                                     \
            result = (unsigned_expr);                                          \
        } else {                                                               \
            result = (signed_expr);                                            \
        }                                                                      \
    }

// A conditional takes its type from the selected arm. An operand without a type
// leaves the native result at zero. VC4.1 builds R26 to R03, and VC6 R04 to
// R13, only with a store of the type and the result for each type. With one
// test for either type, each compiler makes one store for both.
//
// VC4.1 builds R26 to R03 only with this bare block. Inside do and while (0),
// it moves a return for an arm without a type ahead of the false arm's code.
#define SELECT(arm)                                                            \
    {                                                                          \
        if ((arm)->type_flag == SHCPREP_IF_UNSIGNED) {                         \
            out->type_flag = SHCPREP_IF_UNSIGNED;                              \
            result = test ? (unsigned int)left : (unsigned int)right;          \
        } else if ((arm)->type_flag == SHCPREP_IF_SIGNED) {                    \
            out->type_flag = SHCPREP_IF_SIGNED;                                \
            result = test ? left : right;                                      \
        }                                                                      \
    }

int SHC_CDECL eval_if_op(int op, shcprep_if_value *rhs, shcprep_if_value *lhs,
                         shcprep_if_value *cond, shcprep_if_value *out)
{
    int right;
    int left;
    int test;
    int result;
    unsigned char as_unsigned;

#if !defined(_MSC_VER)
    // A failed reduction can leave the selected arm untyped.
    result = 0;
#endif
    right = rhs->val;
    left = lhs->val;
    test = cond->val;
    out->val = 0;
    out->type_flag = 0;
    as_unsigned = 0;
    if (op == SHCPREP_IF_POS || op == SHCPREP_IF_NEG ||
        op == SHCPREP_IF_COMPLEMENT) {
        if (rhs->type_flag == SHCPREP_IF_UNSIGNED) {
            as_unsigned = 1;
        }
        out->type_flag = rhs->type_flag;
    } else if (op == SHCPREP_IF_NOT) {
        out->type_flag = SHCPREP_IF_SIGNED;
    } else if (op == SHCPREP_IF_SHL || op == SHCPREP_IF_SHR) {
        if (lhs->type_flag == SHCPREP_IF_UNSIGNED) {
            as_unsigned = 1;
        }
        out->type_flag = lhs->type_flag;
    } else if (op == SHCPREP_IF_LOGICAL_AND || op == SHCPREP_IF_LOGICAL_OR ||
               op == SHCPREP_IF_LT || op == SHCPREP_IF_GT ||
               op == SHCPREP_IF_LE || op == SHCPREP_IF_GE ||
               op == SHCPREP_IF_EQ || op == SHCPREP_IF_NE) {
        if (rhs->type_flag == SHCPREP_IF_UNSIGNED ||
            lhs->type_flag == SHCPREP_IF_UNSIGNED) {
            as_unsigned = 1;
        }
        out->type_flag = SHCPREP_IF_SIGNED;
    } else if (rhs->type_flag == SHCPREP_IF_UNSIGNED ||
               lhs->type_flag == SHCPREP_IF_UNSIGNED) {
        as_unsigned = 1;
        out->type_flag = SHCPREP_IF_UNSIGNED;
    } else {
        out->type_flag = SHCPREP_IF_SIGNED;
    }
#if !defined(_MSC_VER)
    if ((op == SHCPREP_IF_DIV || op == SHCPREP_IF_MOD) && as_unsigned == 0 &&
        left == INT_MIN && right == -1) {
        right = 0;
    }
#endif
    switch (op) {
    case SHCPREP_IF_POS:
        EVALUATE((unsigned int)right, right);
        break;
    case SHCPREP_IF_NEG:
        EVALUATE(-(unsigned int)right, -WORD(right));
        break;
    case SHCPREP_IF_NOT:
        EVALUATE(!(unsigned int)right, right == 0);
        break;
    case SHCPREP_IF_COMPLEMENT:
        EVALUATE(~(unsigned int)right, ~right);
        break;
    case SHCPREP_IF_MUL:
        EVALUATE((unsigned int)left * (unsigned int)right, WORD(left) * right);
        break;
    case SHCPREP_IF_DIV:
        if (right == 0) {
            REPORT(SHCPREP_MSG_ZERO_DIVISOR);
            result = 1;
        } else if (as_unsigned) {
            result = (unsigned int)left / (unsigned int)right;
        } else {
            result = left / right;
        }
        break;
    case SHCPREP_IF_MOD:
        if (right == 0) {
            REPORT(SHCPREP_MSG_ZERO_DIVISOR);
            result = 1;
        } else if (as_unsigned) {
            result = (unsigned int)left % (unsigned int)right;
        } else {
            result = left % right;
        }
        break;
    case SHCPREP_IF_ADD:
        EVALUATE((unsigned int)left + (unsigned int)right, WORD(left) + right);
        break;
    case SHCPREP_IF_SUB:
        EVALUATE((unsigned int)left - (unsigned int)right, WORD(left) - right);
        break;
    case SHCPREP_IF_SHL:
        if (as_unsigned) {
            if (right >= WORD_BITS) {
                result = 0;
            } else {
                result = right < 0 ? (unsigned int)left >> REVERSE(right)
                                   : (unsigned int)left << right;
            }
        } else if (right >= WORD_BITS) {
            result = 0;
        } else {
            result =
                right < 0 ? left >> REVERSE(right) : (int)(WORD(left) << right);
        }
        break;
    case SHCPREP_IF_SHR:
        if (as_unsigned) {
            if (right >= WORD_BITS) {
                result = 0;
            } else {
                result = right < 0 ? (unsigned int)left << REVERSE(right)
                                   : (unsigned int)left >> right;
            }
        } else if (right >= WORD_BITS) {
            result = (left & (unsigned int)INT_MIN) != 0 ? -1 : 0;
        } else {
            result =
                right < 0 ? (int)(WORD(left) << REVERSE(right)) : left >> right;
        }
        break;
    case SHCPREP_IF_LT:
        EVALUATE((unsigned int)left < (unsigned int)right, left < right);
        break;
    case SHCPREP_IF_GT:
        EVALUATE((unsigned int)left > (unsigned int)right, left > right);
        break;
    case SHCPREP_IF_LE:
        EVALUATE((unsigned int)left <= (unsigned int)right, left <= right);
        break;
    case SHCPREP_IF_GE:
        EVALUATE((unsigned int)left >= (unsigned int)right, left >= right);
        break;
    case SHCPREP_IF_EQ:
        result = left == right;
        break;
    case SHCPREP_IF_NE:
        result = left != right;
        break;
    case SHCPREP_IF_BIT_AND:
        EVALUATE((unsigned int)left & (unsigned int)right, left & right);
        break;
    case SHCPREP_IF_BIT_XOR:
        EVALUATE((unsigned int)left ^ (unsigned int)right, left ^ right);
        break;
    case SHCPREP_IF_BIT_OR:
        EVALUATE((unsigned int)left | (unsigned int)right, left | right);
        break;
    case SHCPREP_IF_LOGICAL_AND:
        result = left && right;
        break;
    case SHCPREP_IF_LOGICAL_OR:
        result = left || right;
        break;
    case SHCPREP_IF_QUESTION:
        if (test) {
            SELECT(lhs);
        } else {
            SELECT(rhs);
        }
        break;
    default:
        REPORT(SHCPREP_MSG_BAD_IF_OPERATOR);
        finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
        break;
    }
    out->val = result;
    return result;
}

int SHC_CDECL reduce_if_expr_top(shcprep_if_value *out)
{
    shcprep_if_value right;
    shcprep_if_value left;
    shcprep_if_value condition;
    shcprep_if_value ignored;
    shcprep_if_value value;
    int first;
    int op;
    int result;

#if !defined(_MSC_VER)
    // eval_if_op fetches all three values, even for unary operators.
    // An unmatched colon can also leave the return value unset.
    result = 0;
    left.val = 0;
    condition.val = 0;
#endif
    out->val = 0;
    out->type_flag = 0;
    condition.type_flag = 0;
    left.type_flag = 0;
    right.type_flag = 0;

    first = pop_if_expr_entry(&right);
    if (g_if_expr_sp <= g_if_expr_stack) {
        out->val = right.val;
        out->type_flag = right.type_flag;
        return first;
    }
    op = pop_if_expr_entry(&ignored);
    if (op == SHCPREP_IF_COLON) {
        // A complete conditional leaves five entries. After the
        // false arm and ':' come the true arm, '?' and the test.
        pop_if_expr_entry(&left);
        op = pop_if_expr_entry(&ignored);
        if (op != SHCPREP_IF_QUESTION) {
            if (g_if_expr_err == 0) {
                REPORT(SHCPREP_MSG_SYNTAX);
                g_if_expr_err = 1;
            }
#if SHC_RELEASE >= 5104
            // From R04 on the function returns here. Before R04 it
            // reaches the last return, past the test of g_if_expr_err.
            // Either way the original returns result unset.
            return result;
#endif
        } else {
            pop_if_expr_entry(&condition);
        }
    } else if (op == SHCPREP_IF_QUESTION) {
        REPORT(SHCPREP_MSG_SYNTAX);
        g_if_expr_err = 1;
        result = 0;
        out->val = 0;
        out->type_flag = SHCPREP_IF_SIGNED;
    } else if (op == SHCPREP_IF_LPAREN) {
        out->val = right.val;
        out->type_flag = right.type_flag;
        result = first;
        push_if_expr_entry(SHCPREP_IF_LPAREN, 0, 0);
    } else if (op > SHCPREP_IF_COMPLEMENT) {
        pop_if_expr_entry(&left);
    }
    if (g_if_expr_err == 0) {
        if (op != SHCPREP_IF_LPAREN) {
            result = eval_if_op(op, &right, &left, &condition, &value);
            out->val = result;
            out->type_flag = value.type_flag;
        }
        if (g_if_expr_sp == g_if_expr_stack) {
            g_if_expr_top_op = g_if_expr_sp->op;
            return result;
        }
        g_if_expr_top_op = (g_if_expr_sp - 1)->op;
    }
    return result;
}

// The expander takes and returns a token in g_macro_tok. At the end of the
// replacement list, resume the original line. VC6 builds R04 to R13 only with
// this bare block. Inside do and while (0), VC6 copies scan_token's result to
// EDX before it stores it. VC4.1 builds either.
#define EXPAND(t)                                                              \
    {                                                                          \
        copy_dwords(&(t), g_macro_tok, SHCPREP_TOKEN_WORDS);                   \
        if (expand_macro_token(SHCPREP_EXPAND_DIRECTIVE) == 0) {               \
            copy_dwords(g_macro_tok, &(t), SHCPREP_TOKEN_WORDS);               \
        } else {                                                               \
            READ_SPELLING(t);                                                  \
        }                                                                      \
    }

// The push refreshes the pending operator even when the reduction
// emptied the stack.
#define REDUCE()                                                               \
    do {                                                                       \
        value = reduce_if_expr_top(&operand);                                  \
        push_if_expr_entry(SHCPREP_IF_VALUE, value, operand.type_flag);        \
    } while (0)

short SHC_CDECL eval_if_expr_line(void)
{
    unsigned char after_value;
    shcprep_if_value operand;
    int defined_paren;
    shcprep_token token;
    int result SHCPREP_NATIVE_INIT(0);
    shcprep_xref_node use;
    shcprep_if_value ignored;
    shcprep_token lookahead;
    int depth;
    int count;
    int value;
    int op;
    char *saved;
    short type;

    g_if_expr_sp = g_if_expr_stack;
    g_if_expr_err = 0;
#if SHC_VC6
    // Each compiler stores these in the order the source gives them. VC6
    // builds R04 to R13 only with after_value cleared right after
    // g_if_expr_err, and VC4.1 builds R26 to R03 only with it cleared after
    // defined_paren.
    after_value = 0;
    g_if_expr_ovf = 0;
    defined_paren = 0;
#else
    g_if_expr_ovf = 0;
    defined_paren = 0;
    after_value = 0;
#endif
    count = 0;
    depth = 0;
    g_if_expr_top_op = 0;
    do {
        READ_SPELLING(token);
        if (g_in_macro_expansion) {
            EXPAND(token);
        }
        while (token.varc == SHCPREP_WORD_MACRO) {
            EXPAND(token);
        }
        if (after_value == 0 &&
            ((token.conc == SHCPREP_CONST_INT && token.invalf == 0) ||
             token.conc == SHCPREP_CONST_CHAR)) {
            after_value = 1;
            if (token.codc & SHCPREP_TYPE_UNSIGNED) {
                type = SHCPREP_IF_UNSIGNED;
            } else {
                type = SHCPREP_IF_SIGNED;
            }
            push_if_expr_entry(SHCPREP_IF_VALUE, token.int_val, type);
            ++count;
        } else if (after_value == 0 && token.artc == SHCPREP_ARITH_PLUS) {
            push_if_expr_entry(SHCPREP_IF_POS, 0, 0);
            ++count;
        } else if (after_value == 0 && token.artc == SHCPREP_ARITH_MINUS) {
            push_if_expr_entry(SHCPREP_IF_NEG, 0, 0);
            ++count;
        } else if (after_value == 0 && (token.mrec == SHCPREP_IF_COMPLEMENT ||
                                        token.mrec == SHCPREP_IF_NOT)) {
            push_if_expr_entry(token.mrec, 0, 0);
            ++count;
        } else if (after_value == 0 && token.delc == SHCPREP_LPAREN) {
            push_if_expr_entry(SHCPREP_IF_LPAREN, 0, 0);
            ++count;
            ++depth;
        } else if (after_value == 1 && token.delc == SHCPREP_RPAREN) {
            if (depth == 0) {
                REPORT(SHCPREP_MSG_SYNTAX);
                g_if_expr_err = 1;
                break;
            }
            REDUCE();
            while (g_if_expr_sp > g_if_expr_stack + 1 && g_if_expr_err == 0 &&
                   (g_if_expr_sp - 2)->op != SHCPREP_IF_LPAREN) {
                REDUCE();
            }
            pop_if_expr_entry(&operand);
            pop_if_expr_entry(&ignored);
            push_if_expr_entry(SHCPREP_IF_VALUE, value, operand.type_flag);
            --depth;
        } else if (after_value == 1 && token.sidc == SHCPREP_NEWLINE) {
            if (depth > 0) {
                REPORT(SHCPREP_MSG_SYNTAX);
                g_if_expr_err = 1;
                break;
            }
            while (g_if_expr_sp > g_if_expr_stack + 1 && g_if_expr_err == 0) {
                REDUCE();
            }
            if (g_if_expr_err == 0) {
                result = pop_if_expr_entry(&operand) != 0;
            }
        } else if (after_value == 1 && token.mrec > SHCPREP_IF_RPAREN) {
            after_value = 0;
            op = token.mrec;
            ++count;
            if (op == SHCPREP_IF_COMPLEMENT || op == SHCPREP_IF_NOT) {
                if ((g_if_expr_sp - 1)->op == SHCPREP_IF_VALUE) {
                    REPORT(SHCPREP_MSG_SYNTAX);
                    g_if_expr_err = 1;
                    break;
                }
            }
            // '?' nests on the right. A colon must reduce an inner
            // conditional but leave its own question mark in place.
            while (g_if_expr_err == 0) {
                if (op == SHCPREP_IF_QUESTION &&
                    g_if_op_prec[op] == g_if_op_prec[g_if_expr_top_op]) {
                    break;
                }
                if ((op != SHCPREP_IF_COLON &&
                     g_if_op_prec[op] <= g_if_op_prec[g_if_expr_top_op]) ||
                    (op == SHCPREP_IF_COLON &&
                     g_if_op_prec[op] < g_if_op_prec[g_if_expr_top_op]) ||
                    (op == SHCPREP_IF_COLON && op == g_if_expr_top_op)) {
                    REDUCE();
                } else {
                    break;
                }
            }
            push_if_expr_entry(op, 0, 0);
        } else if (after_value == 0 && token.pcdc == SHCPREP_DEFINED) {
            after_value = 1;
            ++count;
            READ_SPELLING(token);
            if (token.delc == SHCPREP_LPAREN) {
                READ_SPELLING(token);
                defined_paren = 1;
            }
            if (token.varc == SHCPREP_WORD_MACRO &&
                token.symbol->subkind == SHCPREP_MACRO_UNDEFINED) {
                push_if_expr_entry(SHCPREP_IF_VALUE, 0, SHCPREP_IF_SIGNED);
                ++count;
            } else if (token.varc == SHCPREP_WORD_MACRO) {
                if (g_cmn_info->cpp_info->browser) {
                    init_xref_macro_node(&use, &token);
                    use.flags |= SHCPREP_XREF_KIND_USE;
                    write_xref_symbol_list(&use);
                    stock_free(use.name);
                }
                push_if_expr_entry(SHCPREP_IF_VALUE, 1, SHCPREP_IF_SIGNED);
                ++count;
            } else if (token.varc == SHCPREP_WORD_IDENT) {
                // Any name counts as 0. Identifiers and keywords have separate
                // arms here and after defined's arm. VC4.1 builds R26 to R03,
                // and VC6 builds R04 to R13, only with the arms apart. Joined
                // in both places, they leave VC4.1 31 bytes short and VC6 57
                // bytes short.
                push_if_expr_entry(SHCPREP_IF_VALUE, 0, SHCPREP_IF_SIGNED);
                ++count;
            } else if (SHCPREP_IS_KEYWORD(token) ||
                       token.varc == SHCPREP_WORD_ALT_OP) {
                push_if_expr_entry(SHCPREP_IF_VALUE, 0, SHCPREP_IF_SIGNED);
                ++count;
            } else {
                emit_diag_by_file_id(token.file_no, token.line_no,
                                     SHCPREP_MSG_SYNTAX, 0);
                g_if_expr_err = 1;
            }
            if (defined_paren == 1 && g_if_expr_err == 0) {
                defined_paren = 0;
                saved = g_line_ptr;
                READ_SPELLING(lookahead);
                if (lookahead.delc != SHCPREP_RPAREN) {
                    emit_diag_by_file_id(lookahead.file_no, lookahead.line_no,
                                         SHCPREP_MSG_EXPECTED_RPAREN, 0);
                    g_line_ptr = saved;
                }
            }
        } else if (after_value == 0 && token.varc == SHCPREP_WORD_IDENT) {
            after_value = 1;
            push_if_expr_entry(SHCPREP_IF_VALUE, 0, SHCPREP_IF_SIGNED);
            ++count;
        } else if (after_value == 0 && (SHCPREP_IS_KEYWORD(token) ||
                                        token.varc == SHCPREP_WORD_ALT_OP)) {
            after_value = 1;
            push_if_expr_entry(SHCPREP_IF_VALUE, 0, SHCPREP_IF_SIGNED);
            ++count;
        } else {
            emit_diag_by_file_id(token.file_no, token.line_no,
                                 SHCPREP_MSG_SYNTAX, 0);
            g_if_expr_err = 1;
        }
        if (count > SHCPREP_IF_LIMIT && g_if_expr_ovf == 0) {
            REPORT(SHCPREP_MSG_IF_EXPR_TOO_LONG);
            g_if_expr_err = 1;
        }
    } while (token.sidc != SHCPREP_NEWLINE && g_if_expr_err == 0);
    if (g_if_expr_err == 1) {
        result = 0;
        while (g_in_macro_expansion) {
            READ_SPELLING(token);
            EXPAND(token);
        }
    }
    return (short)result;
}
