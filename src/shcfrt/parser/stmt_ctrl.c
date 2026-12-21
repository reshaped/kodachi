// Parse compound, expression, if and switch statements.
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

void SHC_CDECL parse_compound_stmt(shcfrt_expr *parent, shcfrt_type *fn_type)
{
    shcfrt_scope_frame *scope_sym;
    shcfrt_expr *blk_node;
    shcfrt_expr *end_node;

    if (g_cur_tok->delim_kind == SHCFRT_LBRACE) {
        if (g_block_level >= SHCFRT_MAX_BLOCK_LEVEL) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_SCOPE_DEPTH, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
            // fatal_exit never returns, but its declaration doesn't say so,
            // so a return follows it here and below.
            return;
        }
        if (parent->op == AST_BLOCK &&
            parent->data.extra.flags.unreachable != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_UNREACHABLE_CODE, 0);
        }
        g_block_level++;
        g_scope_sym_heads[g_block_level] = 0;
        scope_sym = (shcfrt_scope_frame *)insert_sym(
            g_cur_tok->hash, SHCFRT_BIND_BLOCK, g_cur_tok->text, g_cur_tok->len,
            0);
        blk_node = alloc_expr_node();
        link_ast_children(1, parent, blk_node, 0, 0);
        blk_node->op = AST_BLOCK;
        blk_node->data.value.integer = scope_sym->scope_id;
        emit_dbg_scope_record(SHCFRT_DB1_SCOPE_BLOCK);
        emit_ast_expr_stmt(blk_node);
        if (g_cur_inlasm != 0) {
            g_inlasm_capturing = 1;
            g_asmb_size_pos = 0;
            g_asmb_body_len = 0;
            buf_flush(g_asm_out_buf);
            g_cur_inlasm->body_offset = stock_ftell(g_asm_out_buf->fp);
            capture_inlasm_body();
            emit_builtin_asm_call();
        }
        next_parser_tok();
        if (g_cur_tok->storage_class != 0 || g_cur_tok->type_spec != 0) {
            dnls(0);
        }
        if (g_cur_tok->delim_kind != SHCFRT_RBRACE) {
            parse_stmt_list(blk_node);
        }
        if (g_cur_tok->delim_kind == SHCFRT_RBRACE) {
            if (g_asmb_head != 0) {
                flush_pending_inlasm_stmts();
            }
            end_node = alloc_expr_node();
            end_node->op = AST_END_BLOCK;
            emit_dbg_scope_record(SHCFRT_DB1_SCOPE_BLOCK_END);
            emit_ast_expr_stmt(end_node);
            free_expr_tree(0, end_node);
        } else {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            while (g_cur_tok->delim_kind != SHCFRT_RBRACE &&
                   g_cur_tok->eof_flag != -1) {
                next_parser_tok();
            }
        }
        if (parent->op == AST_FUNCTION && fn_type != 0) {
            fn_type->info_08.fn.tbfunflg |= g_leaf_func_flag;
            fn_type->info_08.fn.tbfunflg |= g_cur_func_flags;
        }
        pop_scope();
        free_expr_tree(0, blk_node);
        g_block_level--;
        next_parser_tok();
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_COMPOUND_STMT, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
}

void SHC_CDECL parse_expr_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *expr;

    if (parent->op == AST_BLOCK && parent->data.extra.flags.unreachable != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_UNREACHABLE_CODE, 0);
    }
    if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
        expr = alloc_expr_node();
        expr->op = AST_EMPTY_STMT;
    } else if ((g_cur_tok->expr_flags & SHCFRT_EXPR_START) != 0) {
        expr = parse_expr();
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_EXPR_STMT, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        // The native build returns rather than read expr unset.
#if !defined(_MSC_VER) || defined(__clang__)
        return;
#endif
    }
    if (expr != 0) {
        emit_ast_expr_stmt(expr);
        free_expr_tree(0, expr);
    }
    if (g_cur_tok->delim_kind != SHCFRT_SEMICOLON) {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        SHCFRT_SKIP_STMT(return);
    } else {
        next_parser_tok();
    }
}

void SHC_CDECL parse_select_stmt(shcfrt_expr *parent)
{
    if (g_ctrl_nest_depth == SHCFRT_MAX_CTRL_NEST) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_STATEMENT_NEST, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
        return;
    }
    g_ctrl_nest_depth++;
    if (parent->op == AST_BLOCK && parent->data.extra.flags.unreachable != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_UNREACHABLE_CODE, 0);
    }
    if (g_cur_tok->stmt_kw == SHCFRT_STMT_IF) {
        parse_if_stmt(parent);
    } else if (g_cur_tok->stmt_kw == SHCFRT_STMT_SWITCH) {
        parse_switch_stmt(parent);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_SELECTION_STMT, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
    g_ctrl_nest_depth--;
}

void SHC_CDECL parse_if_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *if_node;
    shcfrt_expr *cond_expr;
    shcfrt_expr *empty_else;

    if_node = alloc_expr_node();
    link_ast_children(1, parent, if_node, 0, 0);
    if_node->op = AST_IF;
    emit_ast_expr_stmt(if_node);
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
                                     SHCFRT_MSG_IF_CONDITION_SCALAR, 0);
            } else if (is_const_cond_expr(cond_expr) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_CONSTANT_CONDITION, 0);
            }
            emit_ast_expr_stmt(cond_expr);
        }
        next_parser_tok();
        parse_stmt(if_node);
        if (g_cur_tok->stmt_kw != SHCFRT_STMT_ELSE) {
            empty_else = alloc_expr_node();
            empty_else->op = AST_EMPTY_STMT;
            emit_ast_expr_stmt(empty_else);
            free_expr_tree(0, empty_else);
        } else {
            next_parser_tok();
            parse_stmt(if_node);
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
    free_expr_tree(0, if_node);
}

void SHC_CDECL parse_switch_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *sw_node;
    shcfrt_expr *cond_expr;
    shc_cmn_switch *sw_pos;

    // g_switch_count bounds the unit's switch statements, and
    // push_switch_stack the open ones.
    if (g_switch_count == SHCFRT_MAX_SWITCHES) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_TOO_MANY_SWITCHES, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
        return;
    }
    g_switch_count++;
    g_break_nest_depth++;
    sw_node = alloc_expr_node();
    link_ast_children(1, parent, sw_node, 0, 0);
    sw_node->op = AST_SWITCH;
    sw_node->data.value.integer = push_switch_table();
    emit_ast_expr_stmt(sw_node);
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
            if (is_const_cond_expr(cond_expr) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_CONSTANT_CONDITION, 0);
            }
            if (!TB_IS_INTEGER(cond_expr->tbtype)) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_SWITCH_NOT_INTEGER, 0);
            }
            cond_expr = insert_cast_expr(TB_INT, cond_expr);
            emit_ast_expr_stmt(cond_expr);
        }
        next_parser_tok();
        parse_stmt(sw_node);
    } else {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        SHCFRT_SKIP_STMT(break);
    }
    if (cond_expr != 0) {
        free_expr_tree(0, cond_expr);
    }
    // Nested switches have already serialized their case tables to g_buf_swi.
    // Record this switch's .swi byte offset in g_cmn_info->switch_positions
    // before emitting its table.
    buf_flush(g_buf_swi);
    sw_pos =
        (shc_cmn_switch *)stock_malloc((unsigned int)sizeof(shc_cmn_switch));
    if (sw_pos == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    sw_pos->switch_id = sw_node->data.value.integer;
    sw_pos->file_offset = stock_ftell(g_buf_swi->fp);
#if !defined(_MSC_VER)
    // Downstream stages assign label_id; zero it on native builds so .cmn
    // writes do not serialize uninitialized heap bytes.
    sw_pos->label_id = 0;
#endif
    sw_pos->next = g_cmn_info->switch_positions;
    g_cmn_info->switch_positions = sw_pos;
    emit_switch_table();
    free_expr_tree(0, sw_node);
    g_break_nest_depth--;
}
