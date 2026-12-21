// Parse the logical and bitwise binary operators and build their nodes.
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

shcfrt_expr *SHC_CDECL parse_logical_or_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;

    lhs = parse_logical_and_expr();
    while (g_cur_tok->logic_op == SHCFRT_LOGICAL_OR) {
        next_parser_tok();
        rhs = parse_logical_and_expr();
        if (rhs != 0) {
            lhs = build_logical_or_expr(lhs, rhs);
        } else {
            free_expr_tree(0, lhs);
            lhs = 0;
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_logical_or_expr(shcfrt_expr *lhs, shcfrt_expr *rhs)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_LOGICAL_OR;
    node->tbtype = TB_INT;
    if ((TB_BASE(lhs->tbtype) > TB_FUNCTION && !TB_IS_ARRAY(lhs->tbtype)) ||
        (TB_BASE(rhs->tbtype) > TB_FUNCTION && !TB_IS_ARRAY(rhs->tbtype))) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_LOGICAL_SCALAR, "||");
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

// build_logical_and_expr precedes its parser, against the image's order. With
// the parser first, VC4.1 swaps ESI and EDI through build_logical_and_expr in
// every release through R03.
shcfrt_expr *SHC_CDECL build_logical_and_expr(shcfrt_expr *lhs,
                                              shcfrt_expr *rhs)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_LOGICAL_AND;
    node->tbtype = TB_INT;
    if ((TB_BASE(lhs->tbtype) > TB_FUNCTION && !TB_IS_ARRAY(lhs->tbtype)) ||
        (TB_BASE(rhs->tbtype) > TB_FUNCTION && !TB_IS_ARRAY(rhs->tbtype))) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_LOGICAL_SCALAR, "&&");
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL parse_logical_and_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;

    lhs = parse_bit_or_expr();
    while (g_cur_tok->logic_op == SHCFRT_LOGICAL_AND) {
        next_parser_tok();
        rhs = parse_bit_or_expr();
        if (rhs != 0) {
            lhs = build_logical_and_expr(lhs, rhs);
        } else {
            free_expr_tree(0, lhs);
            lhs = 0;
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL parse_bit_or_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;

    lhs = parse_bit_xor_expr();
    while (g_cur_tok->logic_op == SHCFRT_BIT_OR) {
        next_parser_tok();
        rhs = parse_bit_xor_expr();
        if (rhs != 0) {
            lhs = build_bit_or_expr(lhs, rhs);
        } else {
            free_expr_tree(0, lhs);
            lhs = 0;
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_bit_or_expr(shcfrt_expr *lhs, shcfrt_expr *rhs)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_BIT_OR;
    if (TB_IS_INTEGER(lhs->tbtype) && TB_IS_INTEGER(rhs->tbtype)) {
        node->tbtype = (signed char)usual_arith_conv(&lhs, &rhs);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BINARY_INTEGER, "|");
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL parse_bit_xor_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;

    lhs = parse_bit_and_expr();
    while (g_cur_tok->logic_op == SHCFRT_BIT_XOR) {
        next_parser_tok();
        rhs = parse_bit_and_expr();
        if (rhs != 0) {
            lhs = build_bit_xor_expr(lhs, rhs);
        } else {
            free_expr_tree(0, lhs);
            lhs = 0;
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_bit_xor_expr(shcfrt_expr *lhs, shcfrt_expr *rhs)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_BIT_XOR;
    if (TB_IS_INTEGER(lhs->tbtype) && TB_IS_INTEGER(rhs->tbtype)) {
        node->tbtype = (signed char)usual_arith_conv(&lhs, &rhs);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BINARY_INTEGER, "^");
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}

shcfrt_expr *SHC_CDECL parse_bit_and_expr(void)
{
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;

    lhs = parse_equality_expr();
    while (g_cur_tok->logic_op == SHCFRT_BIT_AND) {
        next_parser_tok();
        rhs = parse_equality_expr();
        if (rhs != 0) {
            lhs = build_bit_and_expr(lhs, rhs);
        } else {
            free_expr_tree(0, lhs);
            lhs = 0;
        }
    }
    return lhs;
}

shcfrt_expr *SHC_CDECL build_bit_and_expr(shcfrt_expr *lhs, shcfrt_expr *rhs)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_BIT_AND;
    if (TB_IS_INTEGER(lhs->tbtype) && TB_IS_INTEGER(rhs->tbtype)) {
        node->tbtype = (signed char)usual_arith_conv(&lhs, &rhs);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BINARY_INTEGER, "&");
        node->tbtype = TB_INT;
    }
    link_ast_children(2, node, lhs, rhs, 0);
    return node;
}
