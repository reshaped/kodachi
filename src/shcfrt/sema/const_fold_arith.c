// Postorder AST constant-expression walker and member-offset, unary, cast,
// multiplicative, additive, and shift constant folders.
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

void SHC_CDECL eval_const_expr(shcfrt_expr *node)
{
    const_stack_reset();
    eval_const_tree(node);
    if (is_pointer_or_array_type((signed char)node->tbtype) != 0 &&
        node->data.value.ref.high.base == 0) {
        node->tbtype = TB_ULONG;
    }
    free_expr_tree(1, node);
}

void SHC_CDECL eval_const_tree(shcfrt_expr *node)
{
    while (node != 0) {
        if (TB_BASE(node->tbtype) == TB_FUNCTION || TB_IS_ARRAY(node->tbtype) ||
            TB_IS_RECORD(node->tbtype)) {
            node->tbtype = TB_POINTER;
        }
        eval_const_tree(node->first_child);
        switch (node->op) {
#if !SHC_VC6
        case AST_CAST:
            eval_const_cast(node);
            break;
        case AST_UNARY_PLUS:
        case AST_UNARY_MINUS:
        case AST_DEREF:
        case AST_ADDRESS:
        case AST_LOGICAL_NOT:
        case AST_BIT_NOT:
            eval_const_unary(node);
            break;
        case AST_MEMBER:
            eval_const_member_offset(node);
            break;
        case AST_ADD:
        case AST_SUB:
            eval_const_add_sub(node);
            break;
        case AST_MUL:
        case AST_DIV:
        case AST_MOD:
            eval_const_mul_div(node);
            break;
        case AST_SHL:
        case AST_SHR:
            eval_const_shift(node);
            break;
        case AST_BIT_AND:
        case AST_BIT_XOR:
        case AST_BIT_OR:
            eval_const_bit(node);
            break;
        case AST_EQ:
        case AST_NE:
            eval_const_eq(node);
            break;
        case AST_LT:
        case AST_LE:
        case AST_GT:
        case AST_GE:
            eval_const_rel(node);
            break;
        case AST_LOGICAL_AND:
        case AST_LOGICAL_OR:
            eval_const_logic(node);
            break;
#endif
        case AST_SYMBOL:
            node->op = AST_CONSTANT;
            if ((node->flags_01 & EXPR_STRING) != 0) {
                node->data.value.ref.high.base =
                    put_stre(node->data.extra.string.length,
                             node->data.value.ref.high.text);
            } else {
                node->data.value.ref.high.base = node->data.value.integer;
            }
            node->data.value.ref.offset = 0;
            const_stack_push(node);
            break;
        case AST_CONSTANT:
            const_stack_push(node);
            break;
#if SHC_VC6
        // R04 to R13 have the case bodies in this order, and VC6 lays them
        // out in source order. The maps of R04 to R13 know the three folds
        // by their own names, and those of R10 to R03 only as eval_const_rel,
        // eval_const_eq and eval_const_logic.
        case AST_MEMBER:
            eval_const_member_offset(node);
            break;
        case AST_UNARY_PLUS:
        case AST_UNARY_MINUS:
        case AST_DEREF:
        case AST_ADDRESS:
        case AST_LOGICAL_NOT:
        case AST_BIT_NOT:
            eval_const_unary(node);
            break;
        case AST_CAST:
            eval_const_cast(node);
            break;
        case AST_MUL:
        case AST_DIV:
        case AST_MOD:
            eval_const_mul_div(node);
            break;
        case AST_ADD:
        case AST_SUB:
            eval_const_add_sub(node);
            break;
        case AST_SHL:
        case AST_SHR:
            eval_const_shift(node);
            break;
        case AST_LT:
        case AST_LE:
        case AST_GT:
        case AST_GE:
            fold_rel_op(node);
            break;
        case AST_EQ:
        case AST_NE:
            fold_eq_op(node);
            break;
        case AST_BIT_AND:
        case AST_BIT_XOR:
        case AST_BIT_OR:
            eval_const_bit(node);
            break;
        case AST_LOGICAL_AND:
        case AST_LOGICAL_OR:
            fold_logical_and_or(node);
            break;
#endif
        case AST_CONDITIONAL:
            eval_const_cond(node);
            break;
        default: {
            shcfrt_token *tok;

            // VC4.1 builds eval_const_tree in R10 to R03 only with this copy
            // of g_cur_tok. Without it, it reads the token through ECX, where
            // the original has EAX.
            tok = g_cur_tok;
            emit_diag_by_file_id(tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_UNKNOWN_CONST_OP, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
        }
        node = node->next_sib;
    }
}

void SHC_CDECL eval_const_member_offset(shcfrt_expr *node)
{
    shcfrt_expr *base;

    base = const_stack_pop();
    node->op = AST_CONSTANT;
    // member.offset aliases ref.high in value's second slot, so add the byte
    // offset before writing the base symbol into ref.high.base.
    fold_int_add(&base->data.value.ref.offset,
                 &node->data.value.member.offset.bytes,
                 &node->data.value.ref.offset);
    node->data.value.ref.high.base = base->data.value.ref.high.base;
    const_stack_push(node);
}

void SHC_CDECL eval_const_unary(shcfrt_expr *node)
{
    shcfrt_expr *opnd;

    opnd = const_stack_pop();
    if (node->op == AST_ADDRESS || node->op == AST_DEREF) {
        node->data.value.ref.high.base = opnd->data.value.ref.high.base;
        node->data.value.ref.offset = opnd->data.value.ref.offset;
    } else if (node->op == AST_UNARY_PLUS) {
        if (SHCFRT_IS_DBL(opnd->tbtype)) {
            c_memmove(&node->data, &opnd->data, 8);
        } else if (SHCFRT_IS_LDBL(opnd->tbtype)) {
            c_memmove(&node->data, &opnd->data, 12);
        } else if (SHCFRT_IS_FLT(opnd->tbtype)) {
            c_memmove(&node->data, &opnd->data, 4);
        } else if (TB_IS_INTEGER(opnd->tbtype)) {
            node->data.value.integer = opnd->data.value.integer;
        }
    } else if (node->op == AST_UNARY_MINUS) {
        if (SHCFRT_IS_DBL(opnd->tbtype)) {
            fold_neg_double(opnd->data.value.words, node->data.value.words);
        } else if (SHCFRT_IS_LDBL(opnd->tbtype)) {
            fold_neg_double(opnd->data.value.words, node->data.value.words);
        } else if (SHCFRT_IS_FLT(opnd->tbtype)) {
            fold_neg_float(opnd->data.value.words, node->data.value.words);
        } else if (TB_IS_INTEGER(opnd->tbtype)) {
            if ((opnd->tbtype & TB_UNSIGNED) != 0) {
                fold_neg_unsigned(opnd->data.value.words,
                                  node->data.value.words);
            } else {
                fold_int_neg(&opnd->data.value.integer,
                             &node->data.value.integer);
            }
        }
    } else if (node->op == AST_LOGICAL_NOT) {
        if (SHCFRT_IS_DBL(opnd->tbtype)) {
            fold_lnot_double(opnd->data.value.words, &node->data.value.integer);
        } else if (SHCFRT_IS_LDBL(opnd->tbtype)) {
            fold_lnot_double(opnd->data.value.words, &node->data.value.integer);
        } else if (SHCFRT_IS_FLT(opnd->tbtype)) {
            fold_lnot_float(opnd->data.value.words, &node->data.value.integer);
        } else if (TB_IS_INTEGER(opnd->tbtype)) {
            if ((opnd->tbtype & TB_UNSIGNED) != 0) {
                fold_lnot_unsigned(opnd->data.value.words,
                                   node->data.value.words);
            } else {
                fold_int_not(&opnd->data.value.integer,
                             &node->data.value.integer);
            }
        } else if (TB_BASE(opnd->tbtype) == TB_POINTER) {
            node->data.value.integer = 0;
        }
    } else if (node->op == AST_BIT_NOT) {
        if ((opnd->tbtype & TB_UNSIGNED) != 0) {
            fold_bnot_unsigned(opnd->data.value.words, node->data.value.words);
        } else {
            fold_int_cmpl(&opnd->data.value.integer, &node->data.value.integer);
        }
    }
    node->op = AST_CONSTANT;
    const_stack_push(node);
}

void SHC_CDECL eval_const_cast(shcfrt_expr *node)
{
    shcfrt_expr *opnd;

    opnd = const_stack_pop();
    if (SHCFRT_IS_DBL(node->tbtype)) {
        if (TB_IS_INTEGER(opnd->tbtype)) {
            if ((opnd->tbtype & TB_UNSIGNED) != 0) {
                convert_uint_to_double(opnd->data.value.words,
                                       node->data.value.words);
            } else {
                convert_int_to_double(&opnd->data.value.integer,
                                      node->data.value.words);
            }
        } else if (SHCFRT_IS_FLT(opnd->tbtype)) {
            convert_float_to_double(opnd->data.value.words,
                                    node->data.value.words);
        } else if (SHCFRT_DBL_AFTER_FLT(opnd->tbtype)) {
            c_memmove(&node->data, &opnd->data, 8);
        } else if (SHCFRT_IS_LDBL(opnd->tbtype)) {
            copy_double_const(opnd->data.value.words, node->data.value.words);
        } else {
            emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                 SHCFRT_MSG_BAD_FLOAT_CAST, 0);
            node->data.value.ref.high.base = opnd->data.value.ref.high.base;
            node->data.value.ref.offset = opnd->data.value.ref.offset;
            node->tbtype = opnd->tbtype;
        }
    } else if (SHCFRT_IS_LDBL(node->tbtype)) {
        if (TB_IS_INTEGER(opnd->tbtype)) {
            if ((opnd->tbtype & TB_UNSIGNED) != 0) {
                convert_uint_to_double(opnd->data.value.words,
                                       node->data.value.words);
            } else {
                convert_int_to_double(&opnd->data.value.integer,
                                      node->data.value.words);
            }
        } else if (SHCFRT_IS_FLT(opnd->tbtype)) {
            convert_float_to_double(opnd->data.value.words,
                                    node->data.value.words);
        } else if (SHCFRT_IS_LDBL(opnd->tbtype)) {
            c_memmove(&node->data, &opnd->data, 12);
        } else if (SHCFRT_DBL_AFTER_FLT(opnd->tbtype)) {
            copy_double_const(opnd->data.value.words, node->data.value.words);
        } else {
            emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                 SHCFRT_MSG_BAD_FLOAT_CAST, 0);
            node->data.value.ref.high.base = opnd->data.value.ref.high.base;
            node->data.value.ref.offset = opnd->data.value.ref.offset;
            node->tbtype = opnd->tbtype;
        }
    } else if (SHCFRT_IS_FLT(node->tbtype)) {
        if (TB_IS_INTEGER(opnd->tbtype)) {
            if ((opnd->tbtype & TB_UNSIGNED) != 0) {
                convert_uint_to_float(opnd->data.value.words,
                                      node->data.value.words);
            } else {
                convert_int_to_float(&opnd->data.value.integer,
                                     node->data.value.words);
            }
        } else if (SHCFRT_IS_DBL(opnd->tbtype)) {
            convert_double_to_float(opnd->data.value.words,
                                    node->data.value.words);
        } else if (SHCFRT_IS_LDBL(opnd->tbtype)) {
            convert_double_to_float(opnd->data.value.words,
                                    node->data.value.words);
        } else if (SHCFRT_IS_FLT(opnd->tbtype)) {
            c_memmove(&node->data, &opnd->data, 4);
        } else {
            emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                 SHCFRT_MSG_BAD_FLOAT_CAST, 0);
            node->data.value.ref.high.base = opnd->data.value.ref.high.base;
            node->data.value.ref.offset = opnd->data.value.ref.offset;
            node->tbtype = opnd->tbtype;
        }
    } else if (TB_IS_INTEGER(node->tbtype)) {
        if ((node->tbtype & TB_UNSIGNED) != 0) {
            if (SHCFRT_IS_DBL(opnd->tbtype)) {
                convert_double_to_uint(opnd->data.value.words,
                                       &node->data.value.integer);
            } else if (SHCFRT_IS_LDBL(opnd->tbtype)) {
                convert_double_to_uint(opnd->data.value.words,
                                       &node->data.value.integer);
            } else if (SHCFRT_IS_FLT(opnd->tbtype)) {
                convert_float_to_uint(opnd->data.value.words,
                                      &node->data.value.integer);
            } else if (TB_IS_INTEGER(opnd->tbtype)) {
                node->data.value.integer = opnd->data.value.integer;
            } else {
                if ((signed char)(node->tbtype & 0x18) < TB_INT) {
                    emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                         SHCFRT_MSG_BAD_CONST_CAST, 0);
                }
                if (node->parent != 0) {
                    emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                         SHCFRT_MSG_BAD_CONST_EXPR, 0);
                }
                node->data.value.ref.high.base = opnd->data.value.ref.high.base;
                node->data.value.ref.offset = opnd->data.value.ref.offset;
                node->tbtype = opnd->tbtype;
            }
            if (TB_IS_INTEGER(node->tbtype)) {
                if ((node->tbtype & 0x18) == TB_SHORT) {
                    node->data.value.integer &= 0xffff;
                } else if ((node->tbtype & 0x18) == TB_CHAR) {
                    node->data.value.integer &= 0xff;
                }
            }
        } else {
            if (SHCFRT_IS_DBL(opnd->tbtype)) {
                convert_double_to_int(opnd->data.value.words,
                                      &node->data.value.integer);
            } else if (SHCFRT_IS_LDBL(opnd->tbtype)) {
                convert_double_to_int(opnd->data.value.words,
                                      &node->data.value.integer);
            } else if (SHCFRT_IS_FLT(opnd->tbtype)) {
                convert_float_to_int(opnd->data.value.words,
                                     &node->data.value.integer);
            } else if (TB_IS_INTEGER(opnd->tbtype)) {
                node->data.value.integer = opnd->data.value.integer;
            } else {
                if ((signed char)(node->tbtype & 0x18) < TB_INT) {
                    emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                         SHCFRT_MSG_BAD_CONST_CAST, 0);
                }
                if (node->parent != 0) {
                    emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                         SHCFRT_MSG_BAD_CONST_EXPR, 0);
                }
                node->data.value.ref.high.base = opnd->data.value.ref.high.base;
                node->data.value.ref.offset = opnd->data.value.ref.offset;
                node->tbtype = opnd->tbtype;
            }
            if (TB_IS_INTEGER(node->tbtype)) {
                if ((node->tbtype & 0x18) == TB_SHORT) {
                    node->data.value.integer = (short)node->data.value.integer;
                } else if ((node->tbtype & 0x18) == TB_CHAR) {
                    node->data.value.integer =
                        (signed char)node->data.value.integer;
                }
            }
        }
    } else if (TB_BASE(node->tbtype) == TB_POINTER) {
        if (TB_BASE(opnd->tbtype) == TB_POINTER) {
            node->data.value.ref.high.base = opnd->data.value.ref.high.base;
            node->data.value.ref.offset = opnd->data.value.ref.offset;
        } else if (TB_IS_INTEGER(opnd->tbtype)) {
            node->tbtype = TB_UINT;
            node->data.value.integer = opnd->data.value.integer;
        } else {
            node->tbtype = TB_ULONG;
            if (SHCFRT_IS_FLT(opnd->tbtype)) {
                convert_float_to_uint(opnd->data.value.words,
                                      &node->data.value.integer);
            } else if (SHCFRT_DBL_AFTER_FLT(opnd->tbtype)) {
                convert_double_to_uint(opnd->data.value.words,
                                       &node->data.value.integer);
            } else if (SHCFRT_IS_LDBL(opnd->tbtype)) {
                convert_double_to_uint(opnd->data.value.words,
                                       &node->data.value.integer);
            }
        }
    }
    node->op = AST_CONSTANT;
    const_stack_push(node);
}

void SHC_CDECL eval_const_mul_div(shcfrt_expr *node)
{
    shcfrt_expr *rhs;
    shcfrt_expr *lhs;
    short err;

    err = 0;
    rhs = const_stack_pop();
    lhs = const_stack_pop();
    if (node->op == AST_MUL) {
        if (SHCFRT_IS_DBL(node->tbtype)) {
            err = fold_mul_double(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
        } else if (SHCFRT_IS_LDBL(node->tbtype)) {
            err = fold_mul_double(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
        } else if (SHCFRT_IS_FLT(node->tbtype)) {
            err = fold_mul_float(lhs->data.value.words, rhs->data.value.words,
                                 node->data.value.words);
        } else if (TB_IS_INTEGER(node->tbtype)) {
            if ((node->tbtype & TB_UNSIGNED) != 0) {
                fold_mul_unsigned(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
            } else {
                fold_int_mul(&lhs->data.value.integer, &rhs->data.value.integer,
                             &node->data.value.integer);
            }
        }
    } else if (node->op == AST_DIV) {
        if (SHCFRT_IS_DBL(node->tbtype)) {
            err = fold_div_double(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
        } else if (SHCFRT_IS_LDBL(node->tbtype)) {
            err = fold_div_double(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
        } else if (SHCFRT_IS_FLT(node->tbtype)) {
            err = fold_div_float(lhs->data.value.words, rhs->data.value.words,
                                 node->data.value.words);
        } else if (TB_IS_INTEGER(node->tbtype)) {
            if ((node->tbtype & TB_UNSIGNED) != 0) {
                err = fold_div_unsigned(lhs->data.value.words,
                                        rhs->data.value.words,
                                        node->data.value.words);
            } else {
                err = fold_int_div(&lhs->data.value.integer,
                                   &rhs->data.value.integer,
                                   &node->data.value.integer);
            }
        }
    } else if (node->op == AST_MOD) {
        if ((node->tbtype & TB_UNSIGNED) != 0) {
            err =
                fold_mod_unsigned(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
        } else {
            err =
                fold_int_mod(&lhs->data.value.integer, &rhs->data.value.integer,
                             &node->data.value.integer);
        }
    }
    if (err == SHCFRT_FP_STATUS_INVALID) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_FLOAT_INEFFECTIVE, 0);
    } else if (err == SHCFRT_FP_STATUS_DIV_ZERO) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_FLOAT_DIVIDE_BY_ZERO, 0);
    } else if (err == SHCFRT_FP_STATUS_INT_DIV_ZERO) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ZERO_DIVISOR, 0);
    }
    node->op = AST_CONSTANT;
    const_stack_push(node);
}

void SHC_CDECL eval_const_add_sub(shcfrt_expr *node)
{
    shcfrt_expr *rhs;
    shcfrt_expr *lhs;
    short err;

    err = 0;
    rhs = const_stack_pop();
    lhs = const_stack_pop();
    if (node->op == AST_ADD) {
        if (SHCFRT_IS_DBL(node->tbtype)) {
            err = fold_add_double(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
        } else if (SHCFRT_IS_LDBL(node->tbtype)) {
            err = fold_add_double(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
        } else if (SHCFRT_IS_FLT(node->tbtype)) {
            err = fold_add_float(lhs->data.value.words, rhs->data.value.words,
                                 node->data.value.words);
        } else if (TB_IS_INTEGER(node->tbtype)) {
            if ((node->tbtype & TB_UNSIGNED) != 0) {
                fold_add_unsigned(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
            } else {
                fold_int_add(&lhs->data.value.integer, &rhs->data.value.integer,
                             &node->data.value.integer);
            }
        } else if (TB_BASE(node->tbtype) == TB_POINTER) {
            if (TB_BASE(lhs->tbtype) == TB_POINTER) {
                node->data.value.ref.high.base = lhs->data.value.ref.high.base;
                fold_add_unsigned(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
            } else if (TB_BASE(rhs->tbtype) == TB_POINTER) {
                node->data.value.ref.high.base = rhs->data.value.ref.high.base;
                fold_add_unsigned(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
            } else if (TB_IS_INTEGER(lhs->tbtype) &&
                       TB_IS_INTEGER(rhs->tbtype)) {
                fold_add_unsigned(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
                node->tbtype = TB_UINT;
            }
        }
    } else if (node->op == AST_SUB) {
        if (SHCFRT_IS_DBL(node->tbtype)) {
            err = fold_sub_double(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
        } else if (SHCFRT_IS_LDBL(node->tbtype)) {
            err = fold_sub_double(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
        } else if (SHCFRT_IS_FLT(node->tbtype)) {
            err = fold_sub_float(lhs->data.value.words, rhs->data.value.words,
                                 node->data.value.words);
        } else if (TB_IS_INTEGER(node->tbtype)) {
            if (TB_IS_INTEGER(lhs->tbtype)) {
                if ((lhs->tbtype & TB_UNSIGNED) != 0) {
                    fold_sub_unsigned(lhs->data.value.words,
                                      rhs->data.value.words,
                                      node->data.value.words);
                } else {
                    fold_int_sub(&lhs->data.value.integer,
                                 &rhs->data.value.integer,
                                 &node->data.value.integer);
                }
            } else if (TB_BASE(lhs->tbtype) == TB_POINTER) {
                fold_int_eq(&lhs->data.value.ref.high.base,
                            &rhs->data.value.ref.high.base,
                            &node->data.value.integer);
                if (node->data.value.integer != 0) {
                    fold_sub_unsigned(lhs->data.value.words,
                                      rhs->data.value.words,
                                      node->data.value.words);
                } else {
                    emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                         SHCFRT_MSG_ADDRESS_DIFFERENCE, 0);
                }
            }
        } else if (TB_BASE(node->tbtype) == TB_POINTER) {
            if (TB_IS_INTEGER(lhs->tbtype) && TB_IS_INTEGER(rhs->tbtype)) {
                fold_sub_unsigned(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
                node->tbtype = TB_UINT;
            } else {
                node->data.value.ref.high.base = lhs->data.value.ref.high.base;
                fold_sub_unsigned(lhs->data.value.words, rhs->data.value.words,
                                  node->data.value.words);
            }
        }
    }
    if (err == SHCFRT_FP_STATUS_INVALID) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_FLOAT_INEFFECTIVE, 0);
    }
    node->op = AST_CONSTANT;
    const_stack_push(node);
}

void SHC_CDECL eval_const_shift(shcfrt_expr *node)
{
    shcfrt_expr *rhs;
    shcfrt_expr *lhs;

    rhs = const_stack_pop();
    lhs = const_stack_pop();
    if (node->op == AST_SHL) {
        if ((node->tbtype & TB_UNSIGNED) != 0) {
            fold_shl_unsigned(lhs->data.value.words, rhs->data.value.words,
                              node->data.value.words);
        } else {
            fold_shl_signed(&lhs->data.value.integer, &rhs->data.value.integer,
                            &node->data.value.integer);
        }
    } else if (node->op == AST_SHR) {
        if ((node->tbtype & TB_UNSIGNED) != 0) {
            fold_shr_unsigned(lhs->data.value.words, rhs->data.value.words,
                              node->data.value.words);
        } else {
            fold_shr_signed(&lhs->data.value.integer, &rhs->data.value.integer,
                            &node->data.value.integer);
        }
    }
    node->op = AST_CONSTANT;
    const_stack_push(node);
}
