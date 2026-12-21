// Parse expressions at the top, comma, assignment and conditional levels,
// and build their nodes.
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

shcfrt_expr *SHC_CDECL parse_expr(void)
{
    shcfrt_expr *expr;

    g_expr_err_flags &= (unsigned char)~SHCFRT_EXPR_ERROR_RECORDED;
    expr = parse_comma_expr();
    if ((g_debug_flags & SHCFRT_DBG_EXPR_TREE) != 0 && expr != 0) {
        dump_expr_tree(expr);
    }
    if ((g_expr_err_flags & SHCFRT_EXPR_ERROR_RECORDED) != 0) {
        free_expr_tree(0, expr);
        expr = 0;
    }
    return expr;
}

shcfrt_expr *SHC_CDECL parse_assign_expr_top(void)
{
    shcfrt_expr *expr;

    g_expr_err_flags &= (unsigned char)~SHCFRT_EXPR_ERROR_RECORDED;
    expr = parse_assign_expr();
    if ((g_expr_err_flags & SHCFRT_EXPR_ERROR_RECORDED) != 0) {
        free_expr_tree(0, expr);
        expr = 0;
    }
    return expr;
}

shcfrt_expr *SHC_CDECL parse_const_expr_top(void)
{
    shcfrt_expr *expr;

    g_expr_err_flags &= (unsigned char)~SHCFRT_EXPR_ERROR_RECORDED;
    expr = parse_cond_expr();
    if ((g_expr_err_flags & SHCFRT_EXPR_ERROR_RECORDED) != 0) {
        free_expr_tree(0, expr);
        expr = 0;
    }
    return expr;
}

shcfrt_expr *SHC_CDECL parse_comma_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;

    lhs = parse_assign_expr();
    while (g_cur_tok->punct_op == SHCFRT_PUNCT_COMMA) {
        next_parser_tok();
        rhs = parse_assign_expr();
        if (rhs != 0) {
            lhs = build_comma_expr(lhs, rhs);
        } else {
            free_expr_tree(0, lhs);
            lhs = 0;
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_comma_expr(shcfrt_expr *lhs, shcfrt_expr *rhs)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_COMMA;
    node->tbtype = rhs->tbtype;
    node->typep = rhs->typep;
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL parse_assign_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;
    signed char op_kind;

    lhs = parse_cond_expr();
    while (g_cur_tok->assign_op != 0) {
        op_kind = (signed char)g_cur_tok->assign_op;
        if (op_kind == SHCFRT_ASSIGN) {
            next_parser_tok();
            rhs = parse_assign_expr();
            if (rhs != 0) {
                lhs = build_simple_assign_expr(lhs, rhs);
            } else {
                free_expr_tree(0, lhs);
                lhs = 0;
            }
        } else if (op_kind == SHCFRT_ADD_ASSIGN ||
                   op_kind == SHCFRT_SUB_ASSIGN) {
            next_parser_tok();
            rhs = parse_assign_expr();
            if (rhs != 0) {
                lhs = build_add_sub_assign_expr(op_kind, lhs, rhs);
            } else {
                free_expr_tree(0, lhs);
                lhs = 0;
            }
        } else if (op_kind == SHCFRT_MUL_ASSIGN ||
                   op_kind == SHCFRT_DIV_ASSIGN) {
            next_parser_tok();
            rhs = parse_assign_expr();
            if (rhs != 0) {
                lhs = build_mul_div_assign_expr(op_kind, lhs, rhs);
            } else {
                free_expr_tree(0, lhs);
                lhs = 0;
            }
        } else {
            next_parser_tok();
            rhs = parse_assign_expr();
            if (rhs != 0) {
                lhs = build_bit_shift_assign_expr(op_kind, lhs, rhs);
            } else {
                free_expr_tree(0, lhs);
                lhs = 0;
            }
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_simple_assign_expr(shcfrt_expr *lhs,
                                                shcfrt_expr *rhs)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_ASSIGN;
    node->tbtype = lhs->tbtype;
    node->typep = lhs->typep;
    if ((lhs->flags_01 & EXPR_MODIFIABLE) == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ASSIGN_LVALUE, "=");
    }
    if (TB_IS_ARITHMETIC(lhs->tbtype) && TB_IS_ARITHMETIC(rhs->tbtype)) {
        if ((lhs->tbtype & TB_UNQUALIFIED) != (rhs->tbtype & TB_UNQUALIFIED)) {
            if (check_usual_conv_loss(lhs, rhs) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_PRECISION_LOST, 0);
            }
            rhs = insert_cast_expr((signed char)lhs->tbtype, rhs);
        }
    } else if (is_pointer_or_array_type((signed char)lhs->tbtype) != 0) {
        if (is_pointer_or_array_type((signed char)rhs->tbtype) != 0) {
            if (types_compatible_init(lhs->typep, rhs->typep) == 0 &&
                is_void_ptr_expr(lhs) == 0 && is_void_ptr_expr(rhs) == 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_INCOMPATIBLE_POINTER, 0);
            }
        } else if (is_int_zero_const_expr(rhs) == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_ASSIGN_MISMATCH, 0);
            node->tbtype = TB_INT;
        }
    } else if (!TB_IS_RECORD(lhs->tbtype) || !TB_IS_RECORD(rhs->tbtype) ||
               same_struct_type(lhs->typep, rhs->typep) == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ASSIGN_MISMATCH, 0);
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL build_add_sub_assign_expr(int op_kind, shcfrt_expr *lhs,
                                                 shcfrt_expr *rhs)
{
    shcfrt_expr *node;
    shcfrt_expr *mul_node;
    shcfrt_expr *size_node;
    const char *op_str;
    unsigned char conv;

    node = alloc_expr_node();
    if ((signed char)op_kind == SHCFRT_ADD_ASSIGN) {
        node->op = AST_ADD_ASSIGN;
        op_str = "+=";
    } else {
        node->op = AST_SUB_ASSIGN;
        op_str = "-=";
    }
    node->tbtype = lhs->tbtype;
    node->typep = lhs->typep;
    if ((lhs->flags_01 & EXPR_MODIFIABLE) == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ASSIGN_LVALUE, op_str);
    }
    if (TB_IS_ARITHMETIC(lhs->tbtype) && TB_IS_ARITHMETIC(rhs->tbtype)) {
        conv = compound_assign_conv_type((signed char)lhs->tbtype,
                                         (signed char)rhs->tbtype);
        if (conv != SHCFRT_NO_CONVERSION) {
            rhs = insert_cast_expr((signed char)conv, rhs);
        }
    } else if (is_indexable_expr(lhs) != 0 && TB_IS_INTEGER(rhs->tbtype)) {
        mul_node = alloc_expr_node();
        mul_node->op = AST_MUL;
        size_node = make_pointee_size_const(lhs);
        mul_node->tbtype = (signed char)usual_arith_conv(&rhs, &size_node);
        link_ast_children(2, mul_node, rhs, size_node, 0);
        rhs = mul_node;
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_ASSIGN_TYPE, 0);
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL build_mul_div_assign_expr(int op_kind, shcfrt_expr *lhs,
                                                 shcfrt_expr *rhs)
{
    shcfrt_expr *node;
    const char *op_str;
    unsigned char conv;

    node = alloc_expr_node();
    if ((signed char)op_kind == SHCFRT_MUL_ASSIGN) {
        node->op = AST_MUL_ASSIGN;
        op_str = "*=";
    } else {
        node->op = AST_DIV_ASSIGN;
        op_str = "/=";
    }
    node->tbtype = lhs->tbtype;
    if ((lhs->flags_01 & EXPR_MODIFIABLE) == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ASSIGN_LVALUE, op_str);
    }
    if (TB_IS_ARITHMETIC(lhs->tbtype) && TB_IS_ARITHMETIC(rhs->tbtype)) {
        conv = compound_assign_conv_type((signed char)lhs->tbtype,
                                         (signed char)rhs->tbtype);
        if (conv != SHCFRT_NO_CONVERSION) {
            rhs = insert_cast_expr((signed char)conv, rhs);
        }
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BINARY_ARITHMETIC, op_str);
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL build_bit_shift_assign_expr(signed char op_kind,
                                                   shcfrt_expr *lhs,
                                                   shcfrt_expr *rhs)
{
#if SHC_RELEASE >= 5031
    shcfrt_expr *node;
    const char *op_str SHCFRT_NATIVE_INIT(0);
    int op;
#else
    int op;
    shcfrt_expr *node;
    const char *op_str SHCFRT_NATIVE_INIT(0);
#endif
    unsigned char conv;
    unsigned char lhs_prom;

    node = alloc_expr_node();
    op = (signed char)op_kind;
    switch (op) {
    case 4:
        node->op = AST_MOD_ASSIGN;
        op_str = "%=";
        break;
    case 7:
        node->op = AST_SHL_ASSIGN;
        op_str = "<<=";
        break;
    case 8:
        node->op = AST_SHR_ASSIGN;
        op_str = ">>=";
        break;
    case 9:
        node->op = AST_AND_ASSIGN;
        op_str = "&=";
        break;
    case 10:
        node->op = AST_XOR_ASSIGN;
        op_str = "^=";
        break;
    case 11:
        node->op = AST_OR_ASSIGN;
        op_str = "|=";
        break;
    default:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_ASSIGN_OP, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        break;
    }
    node->tbtype = lhs->tbtype;
    if ((lhs->flags_01 & EXPR_MODIFIABLE) == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ASSIGN_LVALUE, op_str);
    }
    if (TB_IS_INTEGER(lhs->tbtype) && TB_IS_INTEGER(rhs->tbtype)) {
        switch (op) {
        case 4:
        case 9:
        case 10:
        case 11:
            conv = compound_assign_conv_type((signed char)lhs->tbtype,
                                             (signed char)rhs->tbtype);
            if (conv != SHCFRT_NO_CONVERSION) {
                rhs = insert_cast_expr((signed char)conv, rhs);
            }
            // VC6 builds the originals of R04 and later only from this jump.
            // With a break, it emits 472 bytes instead of 468. VC4.1 builds
            // either.
            goto attach;
        case 7:
        case 8:
            if ((rhs->tbtype & TB_UNQUALIFIED) != TB_INT) {
                rhs = insert_cast_expr(TB_INT, rhs);
            }
            lhs_prom = (unsigned char)(lhs->tbtype & TB_UNQUALIFIED);
            if ((signed char)lhs_prom < TB_INT) {
                lhs_prom = TB_INT;
            }
            if (lhs_prom != ((unsigned char)rhs->tbtype & TB_UNQUALIFIED)) {
                rhs = insert_cast_expr((signed char)lhs_prom, rhs);
            }
            break;
        default:
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_COMPOUND_ASSIGN_OP, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BINARY_INTEGER, op_str);
        node->tbtype = TB_INT;
    }
attach:
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

unsigned char SHC_CDECL compound_assign_conv_type(int lhs_tbtype,
                                                  int rhs_tbtype)
{
    unsigned char res;
    int l;
    int r;

    l = lhs_tbtype & TB_UNQUALIFIED;
    r = rhs_tbtype & TB_UNQUALIFIED;
    res = (unsigned char)l;
    // l and r lie in 0 to 0xfc, so both arms take the larger code. Through
    // R03, the original compares their low bytes unsigned, CMP DL,AL and JB.
    // From R04 on, it compares the ints, CMP EAX,ECX and JG. VC4.1 and VC6
    // each build their releases' compare only from their own arm.
#if SHC_VC6
    if (l <= r) {
#else
    if ((unsigned char)r >= (unsigned char)l) {
#endif
        res = (unsigned char)r;
    }
    if ((signed char)res < TB_INT) {
        res = TB_INT;
    }
    if (r == (int)(signed char)res) {
        res = SHCFRT_NO_CONVERSION;
    }
    return res;
}

shcfrt_expr *SHC_CDECL parse_cond_expr(void)
{
    shcfrt_expr *cond;
    shcfrt_expr *then_expr;
    shcfrt_expr *else_expr;

    cond = parse_logical_or_expr();
    while (g_cur_tok->punct_op == SHCFRT_PUNCT_QUESTION) {
        next_parser_tok();
        then_expr = parse_comma_expr();
        if (g_cur_tok->punct_op == SHCFRT_PUNCT_COLON) {
            next_parser_tok();
            else_expr = parse_cond_expr();
            if (else_expr != 0) {
                cond = build_cond_expr(cond, then_expr, else_expr);
            } else {
                free_expr_tree(0, cond);
                free_expr_tree(0, then_expr);
                cond = 0;
            }
        } else {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            free_expr_tree(0, cond);
            SHCFRT_SKIP_EXPR();
            cond = 0;
        }
    }
    return cond;
}

// Opposite a void * arm, a pointer to an object keeps its own non-void pointer
// type rather than converting to C89's void *.
shcfrt_expr *SHC_CDECL build_cond_expr(shcfrt_expr *cond,
                                       shcfrt_expr *then_expr,
                                       shcfrt_expr *else_expr)
{
    signed char cond_type;
    unsigned char then_type;
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_CONDITIONAL;
    cond_type = cond->tbtype;
    if (TB_BASE(cond_type) > TB_FUNCTION && !TB_IS_ARRAY(cond_type)) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_CONDITION_SCALAR, 0);
    }
    if (TB_IS_ARITHMETIC(then_expr->tbtype) &&
        TB_IS_ARITHMETIC(else_expr->tbtype)) {
        node->tbtype = (signed char)usual_arith_conv(&then_expr, &else_expr);
    } else if (is_pointer_or_array_type((signed char)then_expr->tbtype) != 0 &&
               is_pointer_or_array_type((signed char)else_expr->tbtype) != 0) {
        if (types_compatible_init(then_expr->typep, else_expr->typep) == 0) {
            if (((is_indexable_expr(then_expr) != 0 ||
                  (TB_BASE(then_expr->tbtype) == TB_POINTER &&
                   ((TB_IS_RECORD(then_expr->typep->link.next_type->tbtype) &&
                     get_struct_members(then_expr->typep->link.next_type) ==
                         0) ||
                    (TB_IS_ARRAY(then_expr->typep->link.next_type->tbtype) &&
                     then_expr->typep->link.next_type->info_08.tbeleno ==
                         0)))) &&
                 is_void_ptr_expr(else_expr) != 0) ||
                is_void_ptr_null_const(else_expr) != 0) {
                node->tbtype = then_expr->tbtype;
                node->typep = then_expr->typep;
            } else if (((is_indexable_expr(else_expr) != 0 ||
                         (TB_BASE(else_expr->tbtype) == TB_POINTER &&
                          ((TB_IS_RECORD(
                                else_expr->typep->link.next_type->tbtype) &&
                            get_struct_members(
                                else_expr->typep->link.next_type) == 0) ||
                           (TB_IS_ARRAY(
                                else_expr->typep->link.next_type->tbtype) &&
                            else_expr->typep->link.next_type->info_08.tbeleno ==
                                0)))) &&
                        is_void_ptr_expr(then_expr) != 0) ||
                       is_void_ptr_null_const(then_expr) != 0) {
                node->tbtype = else_expr->tbtype;
                node->typep = else_expr->typep;
            } else {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_CONDITIONAL_MISMATCH, 0);
                node->tbtype = TB_INT;
            }
        } else {
            node->tbtype = then_expr->tbtype;
            node->typep = then_expr->typep;
        }
    } else {
        then_type = (unsigned char)then_expr->tbtype;
        if (TB_BASE(then_type) == TB_VOID &&
            TB_BASE(else_expr->tbtype) == TB_VOID) {
            node->tbtype = TB_VOID;
        } else if (TB_IS_RECORD(then_type) && TB_IS_RECORD(else_expr->tbtype)) {
            if (same_struct_type(then_expr->typep, else_expr->typep) != 0) {
                node->tbtype = then_expr->tbtype;
                node->typep = then_expr->typep;
            } else {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_CONDITIONAL_MISMATCH, 0);
                node->tbtype = TB_INT;
            }
        } else if (is_pointer_or_array_type((signed char)then_expr->tbtype) !=
                       0 &&
                   is_int_zero_const_expr(else_expr) != 0) {
            node->tbtype = then_expr->tbtype;
            node->typep = then_expr->typep;
        } else if (is_pointer_or_array_type((signed char)else_expr->tbtype) !=
                       0 &&
                   is_int_zero_const_expr(then_expr) != 0) {
            node->tbtype = else_expr->tbtype;
            node->typep = else_expr->typep;
        } else {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_CONDITIONAL_MISMATCH, 0);
            node->tbtype = TB_INT;
        }
    }
    if (TB_BASE(node->tbtype) == TB_FUNCTION) {
        node->tbtype = TB_POINTER;
#if !defined(_MSC_VER)
        node->typep = alloc_expression_pointer(node->typep);
#else
        node->typep = alloc_type_node(TB_POINTER, node->typep);
#endif
    }
    link_ast_children(3, node, cond, then_expr, else_expr);
    return node;
}
