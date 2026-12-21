// Parse loops, jumps and a block's statement list.
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

void SHC_CDECL parse_iter_stmt(shcfrt_expr *parent)
{
    if (g_ctrl_nest_depth >= SHCFRT_MAX_CTRL_NEST) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_STATEMENT_NEST, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
        // fatal_exit never returns, but its declaration doesn't say so, so a
        // return follows it here and below.
        return;
    }
    g_break_nest_depth++;
    g_continue_nest_depth++;
    g_ctrl_nest_depth++;
    if (parent->op == AST_BLOCK && parent->data.extra.flags.unreachable != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_UNREACHABLE_CODE, 0);
    }
    if (g_cur_tok->stmt_kw == SHCFRT_STMT_FOR) {
        parse_for_stmt(parent);
    } else if (g_cur_tok->stmt_kw == SHCFRT_STMT_WHILE) {
        parse_while_stmt(parent);
    } else if (g_cur_tok->stmt_kw == SHCFRT_STMT_DO) {
        parse_do_stmt(parent);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_ITERATION_STMT, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
    g_ctrl_nest_depth--;
    g_break_nest_depth--;
    g_continue_nest_depth--;
}

void SHC_CDECL parse_for_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *for_node;
    shcfrt_expr *expr;
    shcfrt_expr *step_expr;

    if (g_for_nest_depth >= SHCFRT_MAX_FOR_NEST) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_FOR_NEST, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
        return;
    }
    g_for_nest_depth++;
    for_node = alloc_expr_node();
    link_ast_children(1, parent, for_node, 0, 0);
    for_node->op = AST_FOR;
    emit_ast_expr_stmt(for_node);
    next_parser_tok();
    if (g_cur_tok->delim_kind != SHCFRT_LPAREN) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_MISSING_LPAREN, 0);
        unget_parser_tok();
    }
    next_parser_tok();
    if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
        expr = alloc_expr_node();
        expr->op = AST_EMPTY_EXPR;
    } else {
        expr = parse_expr();
    }
    if (expr != 0) {
        emit_ast_expr_stmt(expr);
        free_expr_tree(0, expr);
    }
    if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
        next_parser_tok();
        if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
            expr = alloc_expr_node();
            expr->op = AST_EMPTY_EXPR;
        } else {
            // VC4.1, R10 to R03, builds the originals only with the condition
            // parsed into expr: from its own local, it has 784 bytes for 792.
            // VC6, R04 to R13, builds the original only from the local: from
            // expr, 391 of its 746 bytes differ.
#if SHC_VC6
            shcfrt_expr *condition = parse_expr();
            if (condition != 0 && TB_BASE(condition->tbtype) > TB_FUNCTION &&
                !TB_IS_ARRAY(condition->tbtype)) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_LOOP_CONDITION_SCALAR, 0);
            }
            expr = condition;
#else
            expr = parse_expr();
            if (expr != 0 && TB_BASE(expr->tbtype) > TB_FUNCTION &&
                !TB_IS_ARRAY(expr->tbtype)) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_LOOP_CONDITION_SCALAR, 0);
            }
#endif
        }
        if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
            next_parser_tok();
            if (g_cur_tok->delim_kind == SHCFRT_RPAREN) {
                step_expr = alloc_expr_node();
                step_expr->op = AST_EMPTY_EXPR;
            } else {
                step_expr = parse_expr();
            }
            // Emit children to .ila in backend order: init (above), body,
            // step, and condition.
            if (g_cur_tok->delim_kind == SHCFRT_RPAREN) {
                next_parser_tok();
                parse_stmt(for_node);
                if (step_expr != 0) {
                    emit_ast_expr_stmt(step_expr);
                }
                if (expr != 0) {
                    emit_ast_expr_stmt(expr);
                }
            } else {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                SHCFRT_SKIP_STMT(break);
            }
            if (step_expr != 0) {
                free_expr_tree(0, step_expr);
            }
        } else {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            SHCFRT_SKIP_STMT(break);
        }
        if (expr != 0) {
            free_expr_tree(0, expr);
        }
    } else {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        SHCFRT_SKIP_STMT(break);
    }
    free_expr_tree(0, for_node);
    g_for_nest_depth--;
}

void SHC_CDECL parse_while_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *while_node;
    shcfrt_expr *cond_expr;

    while_node = alloc_expr_node();
    link_ast_children(1, parent, while_node, 0, 0);
    while_node->op = AST_WHILE;
    emit_ast_expr_stmt(while_node);
    next_parser_tok();
    if (g_cur_tok->delim_kind != SHCFRT_LPAREN) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_MISSING_LPAREN, 0);
        unget_parser_tok();
    }
    next_parser_tok();
    cond_expr = parse_expr();
    // Emit body before cond_expr to match .ila's (body, cond) child order.
    if (g_cur_tok->delim_kind == SHCFRT_RPAREN) {
        if (cond_expr != 0 && TB_BASE(cond_expr->tbtype) > TB_FUNCTION &&
            !TB_IS_ARRAY(cond_expr->tbtype)) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_LOOP_CONDITION_SCALAR, 0);
        }
        next_parser_tok();
        parse_stmt(while_node);
        if (cond_expr != 0) {
            emit_ast_expr_stmt(cond_expr);
        }
    } else {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        SHCFRT_SKIP_STMT(break);
    }
    if (cond_expr != 0) {
        free_expr_tree(0, cond_expr);
    }
    free_expr_tree(0, while_node);
}

void SHC_CDECL parse_do_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *do_node;
    shcfrt_expr *cond_expr;

    do_node = alloc_expr_node();
    link_ast_children(1, parent, do_node, 0, 0);
    do_node->op = AST_DO;
    emit_ast_expr_stmt(do_node);
    next_parser_tok();
    parse_stmt(do_node);
    if (g_cur_tok->stmt_kw == SHCFRT_STMT_WHILE) {
        next_parser_tok();
        if (g_cur_tok->delim_kind != SHCFRT_LPAREN) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_MISSING_LPAREN, 0);
            unget_parser_tok();
        }
        next_parser_tok();
        cond_expr = parse_expr();
        if (g_cur_tok->delim_kind == SHCFRT_RPAREN) {
            if (cond_expr != 0) {
                if (TB_BASE(cond_expr->tbtype) > TB_FUNCTION &&
                    !TB_IS_ARRAY(cond_expr->tbtype)) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_LOOP_CONDITION_SCALAR, 0);
                }
                emit_ast_expr_stmt(cond_expr);
            }
            next_parser_tok();
            if (g_cur_tok->delim_kind != SHCFRT_SEMICOLON) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_MISSING_SEMICOLON, 0);
                unget_parser_tok();
            }
            next_parser_tok();
        } else {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            SHCFRT_SKIP_STMT(break);
        }
        if (cond_expr != 0) {
            free_expr_tree(0, cond_expr);
        }
    } else {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        SHCFRT_SKIP_STMT(break);
    }
    free_expr_tree(0, do_node);
}

void SHC_CDECL parse_jump_stmt(shcfrt_expr *parent)
{
    if (parent->op == AST_BLOCK && parent->data.extra.flags.unreachable != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_UNREACHABLE_CODE, 0);
    }
    if (g_cur_tok->stmt_kw == SHCFRT_STMT_GOTO) {
        parse_goto_stmt();
    } else if (g_cur_tok->stmt_kw == SHCFRT_STMT_CONTINUE ||
               g_cur_tok->stmt_kw == SHCFRT_STMT_BREAK) {
        parse_break_cont_stmt(parent);
    } else if (g_cur_tok->stmt_kw == SHCFRT_STMT_RETURN) {
        parse_return_stmt(parent);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_JUMP_STMT, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
}

void SHC_CDECL parse_goto_stmt(void)
{
    shcfrt_label_sym *lbl;
    shcfrt_expr *node;

    next_parser_tok();
    if (g_cur_tok->kind != 0) {
        lbl =
            (shcfrt_label_sym *)lookup_sym(g_cur_tok->hash, SHCFRT_FIND_LABEL,
                                           g_cur_tok->text, g_cur_tok->len, 0);
        if (lbl == 0) {
            lbl = (shcfrt_label_sym *)insert_sym(
                g_cur_tok->hash, SHCFRT_BIND_LABEL, g_cur_tok->text,
                g_cur_tok->len, 0);
        }
        lbl->ltrefflg = 1;
        node = alloc_expr_node();
        node->op = AST_GOTO;
        node->data.value.variable.number = lbl->ltsymtno;
        emit_ast_expr_stmt(node);
        free_expr_tree(0, node);
        next_parser_tok();
        if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
            next_parser_tok();
        } else {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            SHCFRT_SKIP_STMT(return);
        }
    } else {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        SHCFRT_SKIP_STMT(return);
    }
}

void SHC_CDECL parse_break_cont_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *node;

    if (g_cur_tok->stmt_kw == SHCFRT_STMT_CONTINUE) {
        if (g_continue_nest_depth == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_CONTINUE, 0);
        } else {
            node = alloc_expr_node();
            node->op = AST_CONTINUE;
            emit_ast_expr_stmt(node);
            free_expr_tree(0, node);
        }
    } else if (g_cur_tok->stmt_kw == SHCFRT_STMT_BREAK) {
        if (g_break_nest_depth == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_BREAK, 0);
        } else {
            if (parent->op == AST_BLOCK) {
                parent->data.extra.flags.unreachable = 1;
            }
            node = alloc_expr_node();
            node->op = AST_BREAK;
            emit_ast_expr_stmt(node);
            free_expr_tree(0, node);
        }
    }
    next_parser_tok();
    if (g_cur_tok->delim_kind != SHCFRT_SEMICOLON) {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        SHCFRT_SKIP_STMT(return);
    } else {
        next_parser_tok();
    }
}

void SHC_CDECL parse_return_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *ret_node;
    shcfrt_expr *walk;
    shcfrt_expr *expr;
    shcfrt_type *ret_type;

    if (parent->op == AST_BLOCK) {
        parent->data.extra.flags.unreachable = 1;
    }
    ret_node = alloc_expr_node();
    link_ast_children(1, parent, ret_node, 0, 0);
    ret_node->op = AST_RETURN;
    walk = ret_node;
    do {
        walk = walk->parent;
        if (walk == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_RETURN_OUTSIDE_FUNCTION, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        }
    } while (walk->op != AST_FUNCTION);
    ret_type = walk->typep->link.next_type;
    walk->data.extra.flags.has_return = 1;
    next_parser_tok();
    if (TB_BASE(ret_type->tbtype) == TB_VOID) {
        ret_node->tbtype = TB_VOID;
        emit_ast_expr_stmt(ret_node);
        expr = alloc_expr_node();
        expr->op = AST_EMPTY_EXPR;
        emit_ast_expr_stmt(expr);
        free_expr_tree(0, expr);
        if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
            next_parser_tok();
        } else {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_VOID_RETURNS_VALUE, 0);
            expr = parse_expr();
            if (expr != 0) {
                free_expr_tree(0, expr);
            }
            if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
                next_parser_tok();
            } else {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                SHCFRT_SKIP_STMT(break);
            }
        }
    } else if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
        ret_node->tbtype = TB_VOID;
        emit_ast_expr_stmt(ret_node);
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_NO_RETURN_VALUE, 0);
        expr = alloc_expr_node();
        expr->op = AST_EMPTY_EXPR;
        emit_ast_expr_stmt(expr);
        free_expr_tree(0, expr);
        next_parser_tok();
    } else {
        expr = parse_expr();
        if (expr != 0) {
            if (TB_IS_ARITHMETIC(ret_type->tbtype) &&
                TB_IS_ARITHMETIC(expr->tbtype)) {
                if (ret_type->tbtype != (unsigned char)expr->tbtype) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_RETURN_CONVERTED, 0);
                    expr =
                        insert_cast_expr((signed char)ret_type->tbtype, expr);
                    expr->typep = ret_type;
                }
            } else if (is_pointer_or_array_type(
                           (signed char)ret_type->tbtype) != 0) {
                if (is_pointer_or_array_type((signed char)expr->tbtype) != 0) {
                    if (types_compatible_init(ret_type, expr->typep) == 0 &&
                        (TB_BASE(ret_type->tbtype) != TB_POINTER ||
                         TB_BASE(ret_type->link.next_type->tbtype) !=
                             TB_VOID) &&
                        is_void_ptr_expr(expr) == 0) {
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            SHCFRT_MSG_RETURN_TYPE_MISMATCH, 0);
                    }
                } else if (is_int_zero_const_expr(expr) == 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_BAD_RETURN_TYPE, 0);
                }
            } else if (!TB_IS_RECORD(ret_type->tbtype) ||
                       !TB_IS_RECORD(expr->tbtype) ||
                       same_struct_type(ret_type, expr->typep) == 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_RETURN_TYPE, 0);
            }
            ret_node->tbtype = expr->tbtype;
            ret_node->typep = expr->typep;
        } else {
            ret_node->tbtype = TB_VOID;
            expr = alloc_expr_node();
            expr->op = AST_EMPTY_EXPR;
        }
        emit_ast_expr_stmt(ret_node);
        emit_ast_expr_stmt(expr);
        free_expr_tree(0, expr);
        if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
            next_parser_tok();
        } else {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            SHCFRT_SKIP_STMT(break);
        }
    }
    free_expr_tree(0, ret_node);
}

void SHC_CDECL parse_stmt_list(shcfrt_expr *parent)
{
    if (g_cur_tok->eof_flag != -1) {
        do {
            parse_stmt(parent);
        } while (g_cur_tok->delim_kind != SHCFRT_RBRACE &&
                 g_cur_tok->eof_flag != -1);
    }
}
