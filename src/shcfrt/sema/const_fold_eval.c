// Relational, equality, bitwise, conditional, and logical constant-expression
// folders together with the 256-slot postorder operand stack.
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

void SHC_CDECL fold_rel_op(shcfrt_expr *node)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;

    rhs = const_stack_pop();
    lhs = const_stack_pop();

    if (SHCFRT_IS_DBL(lhs->tbtype)) {
        if (node->op == AST_LT) {
            fold_double_lt(lhs->data.value.words, rhs->data.value.words,
                           &node->data.value.integer);
        } else if (node->op == AST_GT) {
            fold_double_gt(lhs->data.value.words, rhs->data.value.words,
                           &node->data.value.integer);
        } else if (node->op == AST_LE) {
            fold_double_le(lhs->data.value.words, rhs->data.value.words,
                           &node->data.value.integer);
        } else if (node->op == AST_GE) {
            fold_double_ge(lhs->data.value.words, rhs->data.value.words,
                           &node->data.value.integer);
        }
    } else if (SHCFRT_IS_LDBL(lhs->tbtype)) {
        if (node->op == AST_LT) {
            fold_double_lt(lhs->data.value.words, rhs->data.value.words,
                           &node->data.value.integer);
        } else if (node->op == AST_GT) {
            fold_double_gt(lhs->data.value.words, rhs->data.value.words,
                           &node->data.value.integer);
        } else if (node->op == AST_LE) {
            fold_double_le(lhs->data.value.words, rhs->data.value.words,
                           &node->data.value.integer);
        } else if (node->op == AST_GE) {
            fold_double_ge(lhs->data.value.words, rhs->data.value.words,
                           &node->data.value.integer);
        }
    } else if (SHCFRT_IS_FLT(lhs->tbtype)) {
        if (node->op == AST_LT) {
            fold_float_lt(lhs->data.value.words, rhs->data.value.words,
                          &node->data.value.integer);
        } else if (node->op == AST_GT) {
            fold_float_gt(lhs->data.value.words, rhs->data.value.words,
                          &node->data.value.integer);
        } else if (node->op == AST_LE) {
            fold_float_le(lhs->data.value.words, rhs->data.value.words,
                          &node->data.value.integer);
        } else if (node->op == AST_GE) {
            fold_float_ge(lhs->data.value.words, rhs->data.value.words,
                          &node->data.value.integer);
        }
    } else if (TB_IS_INTEGER(lhs->tbtype)) {
        unsigned char op = (unsigned char)node->op;

        if (op == AST_LT) {
            if ((lhs->tbtype & TB_UNSIGNED) != 0) {
                fold_lt_unsigned(lhs->data.value.words, rhs->data.value.words,
                                 &node->data.value.integer);
            } else {
                fold_int_lt(&lhs->data.value.integer, &rhs->data.value.integer,
                            &node->data.value.integer);
            }
        } else if (op == AST_GT) {
            if ((lhs->tbtype & TB_UNSIGNED) != 0) {
                fold_gt_unsigned(lhs->data.value.words, rhs->data.value.words,
                                 &node->data.value.integer);
            } else {
                fold_int_gt(&lhs->data.value.integer, &rhs->data.value.integer,
                            &node->data.value.integer);
            }
        } else if (op == AST_LE) {
            if ((lhs->tbtype & TB_UNSIGNED) != 0) {
                fold_le_unsigned(lhs->data.value.words, rhs->data.value.words,
                                 &node->data.value.integer);
            } else {
                fold_int_le(&lhs->data.value.integer, &rhs->data.value.integer,
                            &node->data.value.integer);
            }
        } else if (op == AST_GE) {
            if ((lhs->tbtype & TB_UNSIGNED) != 0) {
                fold_ge_unsigned(lhs->data.value.words, rhs->data.value.words,
                                 &node->data.value.integer);
            } else {
                fold_int_ge(&lhs->data.value.integer, &rhs->data.value.integer,
                            &node->data.value.integer);
            }
        }
    } else if (TB_BASE(lhs->tbtype) == TB_POINTER) {
        fold_int_eq(&lhs->data.value.ref.high.base,
                    &rhs->data.value.ref.high.base, &node->data.value.integer);
        if (node->data.value.integer != 0) {
            if (node->op == AST_LT) {
                fold_lt_unsigned(lhs->data.value.words, rhs->data.value.words,
                                 &node->data.value.integer);
            } else if (node->op == AST_GT) {
                fold_gt_unsigned(lhs->data.value.words, rhs->data.value.words,
                                 &node->data.value.integer);
            } else if (node->op == AST_LE) {
                fold_le_unsigned(lhs->data.value.words, rhs->data.value.words,
                                 &node->data.value.integer);
            } else if (node->op == AST_GE) {
                fold_ge_unsigned(lhs->data.value.words, rhs->data.value.words,
                                 &node->data.value.integer);
            }
        } else {
            emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                 SHCFRT_MSG_ADDRESS_COMPARE, 0);
        }
    }

    node->op = AST_CONSTANT;
    const_stack_push(node);
}

void SHC_CDECL fold_eq_op(shcfrt_expr *node)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;

    rhs = const_stack_pop();
    lhs = const_stack_pop();

    if (lhs->tbtype == rhs->tbtype) {
        if (node->op == AST_EQ) {
            if (SHCFRT_IS_DBL(lhs->tbtype)) {
                fold_double_eq(lhs->data.value.words, rhs->data.value.words,
                               &node->data.value.integer);
            } else if (SHCFRT_IS_LDBL(lhs->tbtype)) {
                fold_double_eq(lhs->data.value.words, rhs->data.value.words,
                               &node->data.value.integer);
            } else if (SHCFRT_IS_FLT(lhs->tbtype)) {
                fold_float_eq(lhs->data.value.words, rhs->data.value.words,
                              &node->data.value.integer);
            } else if (TB_IS_INTEGER(lhs->tbtype)) {
                if ((lhs->tbtype & TB_UNSIGNED) != 0) {
                    fold_eq_unsigned(lhs->data.value.words,
                                     rhs->data.value.words,
                                     &node->data.value.integer);
                } else {
                    fold_int_eq(&lhs->data.value.integer,
                                &rhs->data.value.integer,
                                &node->data.value.integer);
                }
            } else if (TB_BASE(lhs->tbtype) == TB_POINTER) {
                fold_int_eq(&lhs->data.value.ref.high.base,
                            &rhs->data.value.ref.high.base,
                            &node->data.value.integer);
                if (node->data.value.integer != 0) {
                    fold_eq_unsigned(lhs->data.value.words,
                                     rhs->data.value.words,
                                     &node->data.value.integer);
                }
            }
        } else if (node->op == AST_NE) {
            if (SHCFRT_IS_DBL(lhs->tbtype)) {
                fold_double_ne(lhs->data.value.words, rhs->data.value.words,
                               &node->data.value.integer);
            } else if (SHCFRT_IS_LDBL(lhs->tbtype)) {
                fold_double_ne(lhs->data.value.words, rhs->data.value.words,
                               &node->data.value.integer);
            } else if (SHCFRT_IS_FLT(lhs->tbtype)) {
                fold_float_ne(lhs->data.value.words, rhs->data.value.words,
                              &node->data.value.integer);
            } else if (TB_IS_INTEGER(lhs->tbtype)) {
                if ((lhs->tbtype & TB_UNSIGNED) != 0) {
                    fold_ne_unsigned(lhs->data.value.words,
                                     rhs->data.value.words,
                                     &node->data.value.integer);
                } else {
                    fold_int_ne(&lhs->data.value.integer,
                                &rhs->data.value.integer,
                                &node->data.value.integer);
                }
            } else if (TB_BASE(lhs->tbtype) == TB_POINTER) {
                fold_int_ne(&lhs->data.value.ref.high.base,
                            &rhs->data.value.ref.high.base,
                            &node->data.value.integer);
                if (node->data.value.integer == 0) {
                    fold_ne_unsigned(lhs->data.value.words,
                                     rhs->data.value.words,
                                     &node->data.value.integer);
                }
            }
        }
    } else {
        if (node->op == AST_EQ) {
            node->data.value.integer = 0;
        } else if (node->op == AST_NE) {
            node->data.value.integer = 1;
        }
    }

    node->op = AST_CONSTANT;
    const_stack_push(node);
}

// In the original each of these three names is its fold's own code. In the
// native build each calls its fold. VC4.1's eval_const_tree reaches the folds
// by these names, which are all that the maps of R10 to R03 know.
void SHC_CDECL eval_const_rel(shcfrt_expr *node)
{
    fold_rel_op(node);
}

void SHC_CDECL eval_const_eq(shcfrt_expr *node)
{
    fold_eq_op(node);
}

void SHC_CDECL eval_const_logic(shcfrt_expr *node)
{
    fold_logical_and_or(node);
}

void SHC_CDECL eval_const_bit(shcfrt_expr *node)
{
    shcfrt_expr *rhs;
    shcfrt_expr *lhs;

    rhs = const_stack_pop();
    lhs = const_stack_pop();
    if (node->op == AST_BIT_AND) {
        if ((node->tbtype & TB_UNSIGNED) != 0) {
            fold_and_unsigned(lhs->data.value.words, rhs->data.value.words,
                              node->data.value.words);
        } else {
            fold_and_signed(&lhs->data.value.integer, &rhs->data.value.integer,
                            &node->data.value.integer);
        }
    } else if (node->op == AST_BIT_XOR) {
        if ((node->tbtype & TB_UNSIGNED) != 0) {
            fold_xor_unsigned(lhs->data.value.words, rhs->data.value.words,
                              node->data.value.words);
        } else {
            fold_xor_signed(&lhs->data.value.integer, &rhs->data.value.integer,
                            &node->data.value.integer);
        }
    } else if (node->op == AST_BIT_OR) {
        if ((node->tbtype & TB_UNSIGNED) != 0) {
            fold_or_unsigned(lhs->data.value.words, rhs->data.value.words,
                             node->data.value.words);
        } else {
            fold_or_signed(&lhs->data.value.integer, &rhs->data.value.integer,
                           &node->data.value.integer);
        }
    }
    node->op = AST_CONSTANT;
    const_stack_push(node);
}

void SHC_CDECL eval_const_cond(shcfrt_expr *node)
{
    shcfrt_expr *cond_v;
    shcfrt_expr *then_v;
    shcfrt_expr *else_v;

    else_v = const_stack_pop();
    then_v = const_stack_pop();
    cond_v = const_stack_pop();
    if (SHCFRT_IS_DBL(cond_v->tbtype)) {
        fold_lnot_double(cond_v->data.value.words, &node->data.value.integer);
        fold_int_not(&node->data.value.integer, &node->data.value.integer);
    } else if (SHCFRT_IS_LDBL(cond_v->tbtype)) {
        fold_lnot_double(cond_v->data.value.words, &node->data.value.integer);
        fold_int_not(&node->data.value.integer, &node->data.value.integer);
    } else if (SHCFRT_IS_FLT(cond_v->tbtype)) {
        fold_lnot_float(cond_v->data.value.words, &node->data.value.integer);
        fold_int_not(&node->data.value.integer, &node->data.value.integer);
    } else if (TB_IS_INTEGER(cond_v->tbtype)) {
        fold_int_not(&cond_v->data.value.integer, &node->data.value.integer);
        fold_int_not(&node->data.value.integer, &node->data.value.integer);
    } else if (TB_BASE(cond_v->tbtype) == TB_POINTER) {
        node->data.value.integer = 1;
    }
    if (node->data.value.integer != 0) {
        if (TB_IS_ARITHMETIC(node->tbtype)) {
            if (SHCFRT_IS_DBL(then_v->tbtype)) {
                c_memmove(&node->data, &then_v->data, 8);
            } else if (SHCFRT_IS_LDBL(then_v->tbtype)) {
                c_memmove(&node->data, &then_v->data, 12);
            } else if (SHCFRT_IS_FLT(then_v->tbtype)) {
                c_memmove(&node->data, &then_v->data, 4);
            } else if (TB_IS_INTEGER(then_v->tbtype)) {
                node->data.value.integer = then_v->data.value.integer;
            }
        } else if (TB_BASE(node->tbtype) == TB_POINTER) {
            if (TB_BASE(then_v->tbtype) == TB_POINTER) {
                node->data.value.ref.high.base =
                    then_v->data.value.ref.high.base;
                node->data.value.ref.offset = then_v->data.value.ref.offset;
            } else if (TB_IS_INTEGER(then_v->tbtype)) {
                node->data.value.integer = then_v->data.value.integer;
                node->tbtype = TB_UINT;
            }
        }
    } else {
        if (TB_IS_ARITHMETIC(node->tbtype)) {
            if (SHCFRT_IS_DBL(else_v->tbtype)) {
                c_memmove(&node->data, &else_v->data, 8);
            } else if (SHCFRT_IS_LDBL(else_v->tbtype)) {
                c_memmove(&node->data, &else_v->data, 12);
            } else if (SHCFRT_IS_FLT(else_v->tbtype)) {
                c_memmove(&node->data, &else_v->data, 4);
            } else if (TB_IS_INTEGER(else_v->tbtype)) {
                node->data.value.integer = else_v->data.value.integer;
            }
        } else if (TB_BASE(node->tbtype) == TB_POINTER) {
            if (TB_BASE(else_v->tbtype) == TB_POINTER) {
                node->data.value.ref.high.base =
                    else_v->data.value.ref.high.base;
                node->data.value.ref.offset = else_v->data.value.ref.offset;
            } else if (TB_IS_INTEGER(else_v->tbtype)) {
                node->data.value.integer = else_v->data.value.integer;
                node->tbtype = TB_UINT;
            }
        }
    }
    node->op = AST_CONSTANT;
    const_stack_push(node);
}

void SHC_CDECL const_stack_push(shcfrt_expr *node)
{
    if (g_const_eval_sp >= SHCFRT_CONST_STACK_DEPTH) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_CONST_STACK_FULL, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    } else {
        g_const_eval_stack[g_const_eval_sp++] = node;
    }
}

shcfrt_expr *SHC_CDECL const_stack_pop(void)
{
    if (g_const_eval_sp > 0) {
        g_const_eval_sp--;
        return g_const_eval_stack[g_const_eval_sp];
    }
    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                         SHCFRT_MSG_CONST_STACK_EMPTY, 0);
    fatal_exit(SHC_STAGE_STATUS_INTERNAL);
#if !defined(_MSC_VER) || defined(__clang__)
    return 0;
#endif
}

void SHC_CDECL const_stack_reset(void)
{
    g_const_eval_sp = 0;
}

void SHC_CDECL fold_logical_and_or(shcfrt_expr *node)
{
    shcfrt_expr *rhs;
    shcfrt_expr *lhs;

    rhs = const_stack_pop();
    lhs = const_stack_pop();

    if (SHCFRT_IS_DBL(lhs->tbtype)) {
        fold_lnot_double(lhs->data.value.words, &node->data.value.integer);
        fold_int_not(&node->data.value.integer, &node->data.value.integer);
    } else if (SHCFRT_IS_LDBL(lhs->tbtype)) {
        fold_lnot_double(lhs->data.value.words, &node->data.value.integer);
        fold_int_not(&node->data.value.integer, &node->data.value.integer);
    } else if (SHCFRT_IS_FLT(lhs->tbtype)) {
        fold_lnot_float(lhs->data.value.words, &node->data.value.integer);
        fold_int_not(&node->data.value.integer, &node->data.value.integer);
    } else if (TB_IS_INTEGER(lhs->tbtype)) {
        fold_int_not(&lhs->data.value.integer, &node->data.value.integer);
        fold_int_not(&node->data.value.integer, &node->data.value.integer);
    } else if (TB_BASE(lhs->tbtype) == TB_POINTER) {
        node->data.value.integer = 1;
    }

    if (node->op == AST_LOGICAL_AND) {
        if (node->data.value.integer != 0) {
            if (SHCFRT_IS_DBL(rhs->tbtype)) {
                fold_lnot_double(rhs->data.value.words,
                                 &node->data.value.integer);
                fold_int_not(&node->data.value.integer,
                             &node->data.value.integer);
            } else if (SHCFRT_IS_LDBL(rhs->tbtype)) {
                fold_lnot_double(rhs->data.value.words,
                                 &node->data.value.integer);
                fold_int_not(&node->data.value.integer,
                             &node->data.value.integer);
            } else if (SHCFRT_IS_FLT(rhs->tbtype)) {
                fold_lnot_float(rhs->data.value.words,
                                &node->data.value.integer);
                fold_int_not(&node->data.value.integer,
                             &node->data.value.integer);
            } else if (TB_IS_INTEGER(rhs->tbtype)) {
                fold_int_not(&rhs->data.value.integer,
                             &node->data.value.integer);
                fold_int_not(&node->data.value.integer,
                             &node->data.value.integer);
            } else if (TB_BASE(rhs->tbtype) == TB_POINTER) {
                node->data.value.integer = 1;
            }
        }
    } else if (node->op == AST_LOGICAL_OR) {
        if (node->data.value.integer == 0) {
            if (SHCFRT_IS_DBL(rhs->tbtype)) {
                fold_lnot_double(rhs->data.value.words,
                                 &node->data.value.integer);
                fold_int_not(&node->data.value.integer,
                             &node->data.value.integer);
            } else if (SHCFRT_IS_LDBL(rhs->tbtype)) {
                fold_lnot_double(rhs->data.value.words,
                                 &node->data.value.integer);
                fold_int_not(&node->data.value.integer,
                             &node->data.value.integer);
            } else if (SHCFRT_IS_FLT(rhs->tbtype)) {
                fold_lnot_float(rhs->data.value.words,
                                &node->data.value.integer);
                fold_int_not(&node->data.value.integer,
                             &node->data.value.integer);
            } else if (TB_IS_INTEGER(rhs->tbtype)) {
                fold_int_not(&rhs->data.value.integer,
                             &node->data.value.integer);
                fold_int_not(&node->data.value.integer,
                             &node->data.value.integer);
            } else if (TB_BASE(rhs->tbtype) == TB_POINTER) {
                node->data.value.integer = 1;
            }
        }
    }

    node->op = AST_CONSTANT;
    const_stack_push(node);
}
