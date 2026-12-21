// Parse additive and multiplicative expressions and a pointer's qualifiers,
// and allocate, link, cast and free the nodes of a tree.
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

void SHC_CDECL parse_type_qual_list(short *qual_out)
{
    shcfrt_type *tp;
    short flag;

    tp = 0;
    *qual_out = 0;
    flag = 0;
    do {
        tp = parse_type_qualifier(tp, qual_out, &flag);
    } while (g_cur_tok->type_spec == SHCFRT_SPEC_CONST ||
             g_cur_tok->type_spec == SHCFRT_SPEC_VOLATILE);
}

shcfrt_expr *SHC_CDECL parse_additive_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;

    lhs = parse_mult_expr();
    while (g_cur_tok->arith_op == SHCFRT_PLUS ||
           g_cur_tok->arith_op == SHCFRT_MINUS) {
        if (g_cur_tok->arith_op == SHCFRT_PLUS) {
            next_parser_tok();
            rhs = parse_mult_expr();
            if (rhs != 0) {
                lhs = build_add_expr(lhs, rhs);
            } else {
                free_expr_tree(0, lhs);
                lhs = 0;
            }
        } else {
            next_parser_tok();
            rhs = parse_mult_expr();
            if (rhs != 0) {
                lhs = build_sub_expr(lhs, rhs);
            } else {
                free_expr_tree(0, lhs);
                lhs = 0;
            }
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_add_expr(shcfrt_expr *lhs, shcfrt_expr *rhs)
{
    shcfrt_expr *node;
    shcfrt_expr *scale_node;
    shcfrt_expr *mul_node;

    node = alloc_expr_node();
    node->op = AST_ADD;
    if (TB_IS_ARITHMETIC(lhs->tbtype) && TB_IS_ARITHMETIC(rhs->tbtype)) {
        node->tbtype = (signed char)usual_arith_conv(&lhs, &rhs);
    } else if (is_indexable_expr(lhs) != 0 && TB_IS_INTEGER(rhs->tbtype)) {
        scale_node = make_pointee_size_const(lhs);
        mul_node = alloc_expr_node();
        mul_node->op = AST_MUL;
        mul_node->tbtype = (signed char)usual_arith_conv(&rhs, &scale_node);
        link_ast_children(2, mul_node, rhs, scale_node, 0);
        node->tbtype = lhs->tbtype;
        node->typep = lhs->typep;
        rhs = mul_node;
    } else if (TB_IS_INTEGER(lhs->tbtype) && is_indexable_expr(rhs) != 0) {
        scale_node = make_pointee_size_const(rhs);
        mul_node = alloc_expr_node();
        mul_node->op = AST_MUL;
        mul_node->tbtype = (signed char)usual_arith_conv(&lhs, &scale_node);
        link_ast_children(2, mul_node, lhs, scale_node, 0);
        node->tbtype = rhs->tbtype;
        node->typep = rhs->typep;
        lhs = mul_node;
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_ADD_TYPE, 0);
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL build_sub_expr(shcfrt_expr *lhs, shcfrt_expr *rhs)
{
    shcfrt_expr *node;
    shcfrt_expr *tmp_node;
    shcfrt_expr *mul_node;

    node = alloc_expr_node();
    node->op = AST_SUB;
    if (TB_IS_ARITHMETIC(lhs->tbtype) && TB_IS_ARITHMETIC(rhs->tbtype)) {
        node->tbtype = (signed char)usual_arith_conv(&lhs, &rhs);
    } else if (is_indexable_expr(lhs) != 0 && TB_IS_INTEGER(rhs->tbtype)) {
        tmp_node = make_pointee_size_const(lhs);
        mul_node = alloc_expr_node();
        mul_node->op = AST_MUL;
        mul_node->tbtype = (signed char)usual_arith_conv(&rhs, &tmp_node);
        link_ast_children(2, mul_node, rhs, tmp_node, 0);
        node->tbtype = lhs->tbtype;
        node->typep = lhs->typep;
        rhs = mul_node;
    } else if (is_indexable_expr(lhs) != 0 && is_indexable_expr(rhs) != 0) {
        node->op = AST_DIV;
        node->tbtype = TB_INT;
        if (types_compatible_init(lhs->typep, rhs->typep) == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_ILLEGAL_POINTER, "-");
        }
        tmp_node = alloc_expr_node();
        tmp_node->op = AST_SUB;
        tmp_node->tbtype = TB_INT;
        link_ast_children(2, tmp_node, lhs, rhs, 0);
        rhs = make_pointee_size_const(lhs);
        lhs = tmp_node;
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_SUB_TYPE, 0);
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL parse_mult_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;
    signed char op_kind;

    lhs = parse_cast_expr();
    while (g_cur_tok->arith_op >= SHCFRT_MUL &&
           (op_kind = g_cur_tok->arith_op) <= SHCFRT_MOD) {
        if (op_kind == SHCFRT_MOD) {
            next_parser_tok();
            rhs = parse_cast_expr();
            if (rhs != 0) {
                lhs = build_mod_expr(lhs, rhs);
            } else {
                free_expr_tree(0, lhs);
                lhs = 0;
            }
        } else {
            next_parser_tok();
            rhs = parse_cast_expr();
            if (rhs != 0) {
                lhs = build_mul_div_expr(op_kind, lhs, rhs);
            } else {
                free_expr_tree(0, lhs);
                lhs = 0;
            }
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_mul_div_expr(int op_kind, shcfrt_expr *lhs,
                                          shcfrt_expr *rhs)
{
    shcfrt_expr *node;
    const char *op_str;

    node = alloc_expr_node();
    if ((signed char)op_kind == SHCFRT_MUL) {
        node->op = AST_MUL;
        op_str = "*";
    } else {
        node->op = AST_DIV;
        op_str = "/";
    }
    if (TB_IS_ARITHMETIC(lhs->tbtype) && TB_IS_ARITHMETIC(rhs->tbtype)) {
        node->tbtype = (signed char)usual_arith_conv(&lhs, &rhs);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BINARY_ARITHMETIC, op_str);
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL build_mod_expr(shcfrt_expr *lhs, shcfrt_expr *rhs)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_MOD;
    if (TB_IS_INTEGER(lhs->tbtype) && TB_IS_INTEGER(rhs->tbtype)) {
        node->tbtype = (signed char)usual_arith_conv(&lhs, &rhs);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BINARY_INTEGER, "%");
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL alloc_expr_node(void)
{
    shcfrt_expr *node;

    node = ast_pool_alloc_node(0);
    node->data.file_no = g_cur_tok->file_no;
    node->data.line_no = g_cur_tok->line_no;
    node->list_no = (short)g_cur_tok->list_no;
#if SHC_VC4 || SHC_VC6
    // The originals clear op to flags_02 in one 32-bit store, and byte_04 and
    // tbtype in one 16-bit store, which only these casts give the Windows
    // builds. The tree's links come from ast_pool_alloc_node clear.
    *(int *)&node->op = 0;
    *(short *)&node->byte_04 = 0;
#else
    node->op = 0;
    node->flags_01 = 0;
    node->flags_02 = 0;
    node->byte_04 = 0;
    node->tbtype = 0;
#endif
    node->typep = 0;
    node->data.value.arguments.prototype = 0;
    node->data.value.arguments.function_type = 0;
    // The originals clear the extra word as one 32-bit store, R01's its
    // length alone, and R03's and later its pad and length.
#if SHC_RELEASE == 5101
    node->data.extra.string.length = 0;
#elif SHC_RELEASE >= 5103
    node->data.extra.string.pad_20 = 0;
    node->data.extra.string.length = 0;
#elif SHC_VC4 || SHC_VC6
    *(int *)&node->data.extra = 0;
#else
    memset(&node->data.extra, 0, sizeof(node->data.extra));
#endif
    return node;
}

void SHC_CDECL link_ast_children(int count, shcfrt_expr *parent,
                                 shcfrt_expr *c1, shcfrt_expr *c2,
                                 shcfrt_expr *c3)
{
    ast_insert_first_child(parent, c1);
    if (count >= 2) {
        ast_insert_second_child(parent, c2);
        if (count == 3) {
            ast_insert_nth_child(parent, 3, c3);
        }
    }
}

void SHC_CDECL free_expr_tree(int children_only, shcfrt_expr *node)
{
    shcfrt_expr *child;

    if (node != 0) {
        if (children_only == 0) {
            ast_delete_subtree(node);
        } else {
            while ((child = node->first_child) != 0) {
                ast_delete_subtree(child);
            }
        }
    }
}

void SHC_CDECL attach_ast_child(int mode, shcfrt_expr *parent,
                                shcfrt_expr *child)
{
    switch (mode) {
    case SHCFRT_ATTACH_FIRST:
        ast_prepend_child(parent, child);
        break;
    case SHCFRT_ATTACH_LAST:
        ast_append_child(parent, child);
        break;
    default:
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_ATTACH_MODE, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        break;
    }
}

shcfrt_expr *SHC_CDECL insert_cast_expr(int target_tbtype, shcfrt_expr *child)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_CAST;
    node->tbtype = (signed char)target_tbtype;
    node->data.file_no = child->data.file_no;
    node->data.line_no = child->data.line_no;
    node->list_no = child->list_no;
    link_ast_children(1, node, child, 0, 0);
    return node;
}

shcfrt_expr *SHC_CDECL insert_type_cast_expr(shcfrt_type *tp,
                                             shcfrt_expr *child)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_CAST;
    node->typep = tp;
#if SHC_RELEASE >= 5031
    node->tbtype = effective_type(tp);
#else
    node->tbtype = (signed char)tp->tbtype;
#endif
    node->data.file_no = child->data.file_no;
    node->data.line_no = child->data.line_no;
    node->list_no = child->list_no;
    link_ast_children(1, node, child, 0, 0);
    return node;
}

shcfrt_expr *SHC_CDECL strip_cast_nodes(shcfrt_expr *node, int allowed_mask)
{
    shcfrt_expr *old_node;

    while (node->op == AST_CAST) {
        if ((allowed_mask & (signed char)node->flags_01) == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_CAST_STRIP, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        }
        old_node = node;
        node = node->first_child;
        if (ast_unlink_splice_node(old_node) == -1) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_SPLICE_FAILED, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        }
    }
    return node;
}
