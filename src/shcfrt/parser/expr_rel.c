// Parse the equality, relational and shift operators and build their nodes,
// and dump a tree under SHCFRT_DBG_EXPR_TREE.
#include "shcfrt/trace.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

#define NODE_DUMP_BYTES 0x28

void SHC_CDECL dump_expr_tree(shcfrt_expr *node)
{
    int i;

    g_expr_dump_depth = 1;
    for (i = 0; i < SHCFRT_EXPR_DUMP_DEPTHS; i++) {
        g_expr_dump_sibling[i] = 1;
    }
    dump_expr_tree_rec(node);
}

void SHC_CDECL dump_expr_tree_rec(shcfrt_expr *node)
{
    stock_printf(TRACE_EXPR_DEPTH, g_expr_dump_depth,
                 g_expr_dump_sibling[g_expr_dump_depth]);
    dump_buf_write_debug(node, NODE_DUMP_BYTES);
    if (node->first_child != 0) {
        // Unchecked depth increment: trees deeper than 10 levels overrun
        // 11-entry g_expr_dump_sibling.
        g_expr_dump_depth++;
        g_expr_dump_sibling[g_expr_dump_depth] = 1;
        dump_expr_tree_rec(node->first_child);
    }
    if (node->next_sib != 0) {
        g_expr_dump_sibling[g_expr_dump_depth]++;
        dump_expr_tree_rec(node->next_sib);
    }
    if (--g_expr_dump_sibling[g_expr_dump_depth] <= 0) {
        g_expr_dump_depth--;
    }
}

shcfrt_expr *SHC_CDECL parse_equality_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;
    signed char op_kind;

    lhs = parse_relational_expr();
    for (;;) {
        op_kind = g_cur_tok->rel_op;
        if (op_kind != 5 && op_kind != 6) {
            break;
        }
        next_parser_tok();
        rhs = parse_relational_expr();
        if (rhs != 0) {
            lhs = build_equality_expr(op_kind, lhs, rhs);
        } else {
            free_expr_tree(0, lhs);
            lhs = 0;
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_equality_expr(int op_kind, shcfrt_expr *lhs,
                                           shcfrt_expr *rhs)
{
    shcfrt_expr *node;
    const char *op_str;

    node = alloc_expr_node();
    if ((signed char)op_kind == SHCFRT_EQ) {
        node->op = AST_EQ;
        op_str = "==";
    } else {
        node->op = AST_NE;
        op_str = "!=";
    }
    node->tbtype = TB_INT;
    if (TB_IS_ARITHMETIC(lhs->tbtype) && TB_IS_ARITHMETIC(rhs->tbtype)) {
        usual_arith_conv(&lhs, &rhs);
    } else if (is_pointer_or_array_type((signed char)lhs->tbtype) != 0) {
        if (is_pointer_or_array_type((signed char)rhs->tbtype) != 0) {
            if (types_compatible_init(lhs->typep, rhs->typep) == 0 &&
                (is_indexable_expr(lhs) == 0 || is_void_ptr_expr(rhs) == 0) &&
                (TB_BASE(lhs->tbtype) != TB_POINTER ||
                 ((!TB_IS_RECORD(lhs->typep->link.next_type->tbtype) ||
                   get_struct_members(lhs->typep->link.next_type) != 0) &&
                  (!TB_IS_ARRAY(lhs->typep->link.next_type->tbtype) ||
                   lhs->typep->link.next_type->info_08.tbeleno != 0)) ||
                 is_void_ptr_expr(rhs) == 0) &&
                (TB_BASE(rhs->tbtype) != TB_POINTER ||
                 ((!TB_IS_RECORD(rhs->typep->link.next_type->tbtype) ||
                   get_struct_members(rhs->typep->link.next_type) != 0) &&
                  (!TB_IS_ARRAY(rhs->typep->link.next_type->tbtype) ||
                   rhs->typep->link.next_type->info_08.tbeleno != 0)) ||
                 is_void_ptr_expr(lhs) == 0) &&
                (is_indexable_expr(rhs) == 0 || is_void_ptr_expr(lhs) == 0) &&
                is_void_ptr_null_const(rhs) == 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_ILLEGAL_POINTER, op_str);
            }
        } else if (is_int_zero_const_expr(rhs) == 0) {
            if (TB_IS_INTEGER(rhs->tbtype)) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_ILLEGAL_COMPARISON, op_str);
            } else {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_EQUALITY_TYPE, 0);
            }
        }
    } else if (is_int_zero_const_expr(lhs) == 0 ||
               is_pointer_or_array_type((signed char)rhs->tbtype) == 0) {
        if (TB_IS_INTEGER(lhs->tbtype) &&
            is_pointer_or_array_type((signed char)rhs->tbtype) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_ILLEGAL_COMPARISON, op_str);
        } else {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_EQUALITY_TYPE, 0);
        }
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL parse_relational_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;
    signed char op_kind;

    lhs = parse_shift_expr();
    while (g_cur_tok->rel_op >= SHCFRT_LT && g_cur_tok->rel_op <= SHCFRT_GE) {
        op_kind = g_cur_tok->rel_op;
        next_parser_tok();
        rhs = parse_shift_expr();
        if (rhs != 0) {
            lhs = build_relational_expr(op_kind, lhs, rhs);
        } else {
            free_expr_tree(0, lhs);
            lhs = 0;
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_relational_expr(signed char op_kind,
                                             shcfrt_expr *lhs, shcfrt_expr *rhs)
{
    shcfrt_expr *node;
    const char *op_str SHCFRT_NATIVE_INIT(0);

    node = alloc_expr_node();
    switch ((signed char)op_kind) {
    case SHCFRT_LT:
        node->op = AST_LT;
        op_str = "<";
        break;
    case SHCFRT_GT:
        node->op = AST_GT;
        op_str = ">";
        break;
    case SHCFRT_LE:
        node->op = AST_LE;
        op_str = "<=";
        break;
    case SHCFRT_GE:
        node->op = AST_GE;
        op_str = ">=";
        break;
    default:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_RELATIONAL_OP, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        break;
    }
    node->tbtype = TB_INT;
    if (TB_IS_ARITHMETIC(lhs->tbtype) && TB_IS_ARITHMETIC(rhs->tbtype)) {
        usual_arith_conv(&lhs, &rhs);
    } else if ((is_indexable_expr(lhs) != 0 && is_indexable_expr(rhs) != 0) ||
               (TB_BASE(lhs->tbtype) == TB_POINTER &&
                ((TB_IS_RECORD(lhs->typep->link.next_type->tbtype) &&
                  get_struct_members(lhs->typep->link.next_type) == 0) ||
                 (TB_IS_ARRAY(lhs->typep->link.next_type->tbtype) &&
                  lhs->typep->link.next_type->info_08.tbeleno == 0)) &&
                TB_BASE(rhs->tbtype) == TB_POINTER &&
                ((TB_IS_RECORD(rhs->typep->link.next_type->tbtype) &&
                  get_struct_members(rhs->typep->link.next_type) == 0) ||
                 (TB_IS_ARRAY(rhs->typep->link.next_type->tbtype) &&
                  rhs->typep->link.next_type->info_08.tbeleno == 0))) ||
               (is_indexable_expr(lhs) != 0 &&
                TB_BASE(rhs->tbtype) == TB_POINTER &&
                ((TB_IS_RECORD(rhs->typep->link.next_type->tbtype) &&
                  get_struct_members(rhs->typep->link.next_type) == 0) ||
                 (TB_IS_ARRAY(rhs->typep->link.next_type->tbtype) &&
                  rhs->typep->link.next_type->info_08.tbeleno == 0))) ||
               (TB_BASE(lhs->tbtype) == TB_POINTER &&
                ((TB_IS_RECORD(lhs->typep->link.next_type->tbtype) &&
                  get_struct_members(lhs->typep->link.next_type) == 0) ||
                 (TB_IS_ARRAY(lhs->typep->link.next_type->tbtype) &&
                  lhs->typep->link.next_type->info_08.tbeleno == 0)) &&
                is_indexable_expr(rhs) != 0) ||
               (is_void_ptr_expr(lhs) != 0 && is_void_ptr_expr(rhs) != 0)) {
        if (types_compatible_init(lhs->typep, rhs->typep) == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_ILLEGAL_POINTER, op_str);
        }
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_COMPARISON_TYPE, 0);
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL parse_shift_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;
    signed char op_kind;

    lhs = parse_additive_expr();
    while (g_cur_tok->shift_op != 0) {
        op_kind = g_cur_tok->shift_op;
        next_parser_tok();
        rhs = parse_additive_expr();
        if (rhs != 0) {
            lhs = build_shift_expr(op_kind, lhs, rhs);
        } else {
            free_expr_tree(0, lhs);
            lhs = 0;
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_shift_expr(int op_kind, shcfrt_expr *lhs,
                                        shcfrt_expr *rhs)
{
    shcfrt_expr *node;
    const char *op_str;

    node = alloc_expr_node();
    if ((signed char)op_kind == SHCFRT_SHL) {
        node->op = AST_SHL;
        op_str = "<<";
    } else {
        node->op = AST_SHR;
        op_str = ">>";
    }
    if (TB_IS_INTEGER(lhs->tbtype) && TB_IS_INTEGER(rhs->tbtype)) {
        if ((signed char)TB_RANK(lhs->tbtype) < TB_INT) {
            lhs = insert_cast_expr(TB_INT, lhs);
        }
        if ((rhs->tbtype & TB_UNQUALIFIED) != TB_INT) {
            rhs = insert_cast_expr(TB_INT, rhs);
        }
        node->tbtype = lhs->tbtype;
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BINARY_INTEGER, op_str);
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}
