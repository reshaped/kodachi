// Parse a statement, emit the queued #pragma asm blocks as calls, and parse
// labels.
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

void SHC_CDECL parse_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *synth_blk;
    shcfrt_scope_frame *scope_sym;
    shcfrt_expr *end_node;

    synth_blk = 0;
    if (g_asmb_head != 0) {
        // When a queued #pragma asm precedes the single-statement body of a
        // switch, if, or loop, wrap both the _builtin_asm calls and the body
        // in a synthetic lexical block.
        if (parent->op >= AST_SWITCH && parent->op <= AST_DO) {
            if (g_block_level >= SHCFRT_MAX_BLOCK_LEVEL) {
                emit_diag_by_file_id(g_asmb_head->file_no, g_asmb_head->line_no,
                                     SHCFRT_MSG_SCOPE_DEPTH, 0);
            } else {
                g_block_level++;
                g_scope_sym_heads[g_block_level] = 0;
                scope_sym = (shcfrt_scope_frame *)insert_sym(
                    g_cur_tok->hash, SHCFRT_BIND_BLOCK, g_cur_tok->text,
                    g_cur_tok->len, 0);
                synth_blk = alloc_expr_node();
                link_ast_children(1, parent, synth_blk, 0, 0);
                synth_blk->op = AST_BLOCK;
                synth_blk->data.value.integer = scope_sym->scope_id;
                emit_dbg_scope_record(SHCFRT_DB1_SCOPE_BLOCK);
                emit_ast_expr_stmt(synth_blk);
                parent = synth_blk;
            }
        }
        flush_pending_inlasm_stmts();
    }
    if (g_cur_tok->kind != 0) {
        next_parser_tok();
        if (g_cur_tok->delim_kind == SHCFRT_COLON) {
            unget_parser_tok();
            parse_labeled_stmt(parent);
        } else {
            unget_parser_tok();
            parse_expr_stmt(parent);
        }
    } else if ((g_cur_tok->expr_flags & SHCFRT_EXPR_LABEL_STMT) != 0) {
        parse_labeled_stmt(parent);
    } else if ((g_cur_tok->expr_flags & SHCFRT_EXPR_COMPOUND_STMT) != 0) {
        parse_compound_stmt(parent, 0);
    } else if ((g_cur_tok->expr_flags &
                (SHCFRT_EXPR_START | SHCFRT_EXPR_EMPTY_STMT)) == 0) {
        if ((g_cur_tok->expr_flags & SHCFRT_EXPR_SELECT_STMT) != 0) {
            parse_select_stmt(parent);
        } else if ((g_cur_tok->expr_flags & SHCFRT_EXPR_ITER_STMT) != 0) {
            parse_iter_stmt(parent);
        } else if ((g_cur_tok->expr_flags & SHCFRT_EXPR_JUMP_STMT) != 0) {
            parse_jump_stmt(parent);
        } else {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            SHCFRT_SKIP_STMT(break);
        }
    } else {
        parse_expr_stmt(parent);
    }
    if (synth_blk != 0) {
        // Step back by one token so AST_END_BLOCK records the last token of
        // the wrapped statement rather than the lookahead token after it.
        unget_parser_tok();
        end_node = alloc_expr_node();
        end_node->op = AST_END_BLOCK;
        emit_dbg_scope_record(SHCFRT_DB1_SCOPE_BLOCK_END);
        emit_ast_expr_stmt(end_node);
        free_expr_tree(0, end_node);
        next_parser_tok();
        pop_scope();
        free_expr_tree(0, synth_blk);
        g_block_level--;
    }
}

void SHC_CDECL flush_pending_inlasm_stmts(void)
{
    shcfrt_asm_block *cur;
    shcfrt_sym *fn_sym;
    shcfrt_expr *fn_node;
    shcfrt_expr *args_node;
    shcfrt_expr *arg1;
    shcfrt_expr *arg2;
    shcfrt_expr *call_node;
    shcfrt_expr *end_arg;

    while (g_asmb_head != 0) {
        cur = g_asmb_head;
        fn_sym = (shcfrt_sym *)lookup_sym(hash_ident_name("_builtin_asm", 0x0c),
                                          SHCFRT_FIND_GLOBAL, "_builtin_asm",
                                          0x0c, 1);
        fn_node = alloc_expr_node();
        fn_node->op = AST_SYMBOL;
        fn_node->data.file_no = cur->file_no;
        fn_node->data.line_no = cur->line_no;
        fn_node->list_no = cur->list_no;
        fn_node->typep = fn_sym->vttypep;
#if SHC_RELEASE >= 5031
        fn_node->tbtype = effective_type(fn_node->typep);
#else
        fn_node->tbtype = (signed char)fn_node->typep->tbtype;
#endif
        fn_node->data.value.variable.number = fn_sym->vrsymtno;
        fn_node->data.extra.flags.variable_mode = fn_sym->vrmode;
        fn_node->data.value.variable.symbol = fn_sym;
        fn_node->flags_01 |= EXPR_FUNCTION;

        args_node = alloc_expr_node();
        args_node->op = AST_ARGUMENTS;
        args_node->data.file_no = cur->file_no;
        args_node->data.line_no = cur->line_no;
        args_node->list_no = cur->list_no;
        args_node->data.value.arguments.prototype =
            fn_node->typep->info_0c.proto_args;
        args_node->data.value.arguments.function_type = fn_node->typep;

        arg1 = alloc_expr_node();
        arg1->op = AST_CONSTANT;
        arg1->data.file_no = cur->file_no;
        arg1->data.line_no = cur->line_no;
        arg1->list_no = cur->list_no;
        arg1->data.value.integer = cur->file_off;
        arg1->tbtype = TB_ULONG;

        arg2 = alloc_expr_node();
        arg2->op = AST_CONSTANT;
        arg2->data.file_no = cur->file_no;
        arg2->data.line_no = cur->line_no;
        arg2->list_no = cur->list_no;
        arg2->data.value.integer = cur->declared_size;
        arg2->tbtype = TB_ULONG;

        call_node = alloc_expr_node();
        call_node->op = AST_CALL;
        call_node->data.file_no = cur->file_no;
        call_node->data.line_no = cur->line_no;
        call_node->list_no = cur->list_no;
        call_node->typep = fn_node->typep->link.next_type;
#if SHC_RELEASE >= 5031
        call_node->tbtype = effective_type(call_node->typep);
#else
        call_node->tbtype = (signed char)call_node->typep->tbtype;
#endif
        call_node->data.value.call.flags = 0;
        call_node->data.value.call.count =
            (unsigned char)fn_node->typep->info_08.fn.tbargno;

        end_arg = alloc_expr_node();
        end_arg->op = AST_END_ARGUMENTS;
        end_arg->data.file_no = cur->file_no;
        end_arg->data.line_no = cur->line_no;
        end_arg->list_no = cur->list_no;

        link_ast_children(3, args_node, arg1, arg2, end_arg);
        link_ast_children(2, call_node, fn_node, args_node, 0);
        emit_ast_expr_stmt(call_node);
        free_expr_tree(0, call_node);
        g_asmb_head = g_asmb_head->next;
        stock_free(cur);
    }
}

void SHC_CDECL parse_labeled_stmt(shcfrt_expr *parent)
{
    if (parent->op == AST_BLOCK) {
        parent->data.extra.flags.unreachable = 0;
    }
    if (g_cur_tok->stmt_kw == SHCFRT_STMT_CASE) {
        parse_case_label_stmt(parent);
    } else if (g_cur_tok->stmt_kw == SHCFRT_STMT_DEFAULT) {
        parse_default_label_stmt(parent);
    } else if (g_cur_tok->kind != 0) {
        parse_ident_label_stmt(parent);
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_LABEL_STMT, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
}

void SHC_CDECL parse_ident_label_stmt(shcfrt_expr *parent)
{
    shcfrt_label_sym *lbl;
    shcfrt_expr *node;

    lbl = (shcfrt_label_sym *)lookup_sym(g_cur_tok->hash, SHCFRT_FIND_LABEL,
                                         g_cur_tok->text, g_cur_tok->len, 0);
    if (lbl == 0) {
        lbl =
            (shcfrt_label_sym *)insert_sym(g_cur_tok->hash, SHCFRT_BIND_LABEL,
                                           g_cur_tok->text, g_cur_tok->len, 0);
    }
    lbl->ltfileno = g_cur_tok->file_no;
    lbl->ltlineno = g_cur_tok->line_no;
    lbl->ltlistno = (short)g_cur_tok->list_no;
    node = alloc_expr_node();
    next_parser_tok();
    next_parser_tok();
    if (lbl->ltdefflg == 0) {
        lbl->ltdefflg = 1;
        g_cmn_info->label_count++;
        if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_TOO_MANY_LABELS, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        lbl->ltintrno = (short)g_cmn_info->label_count;
        link_ast_children(1, parent, node, 0, 0);
        node->op = AST_LABEL;
        node->data.value.integer = lbl->ltsymtno;
        emit_dbg_label_record(lbl);
        emit_ast_expr_stmt(node);
        parse_stmt(node);
    } else {
        emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                             SHCFRT_MSG_DUPLICATE_LABEL, 0);
    }
    free_expr_tree(0, node);
}

void SHC_CDECL parse_case_label_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *node;
    shcfrt_expr *expr;
    shcfrt_switch_table *sw;

    node = alloc_expr_node();
    next_parser_tok();
    expr = parse_const_expr_top();
    if (g_cur_tok->delim_kind == SHCFRT_COLON) {
        sw = get_cur_switch_table();
        if (sw == 0) {
            emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                 SHCFRT_MSG_CASE_OUTSIDE_SWITCH, 0);
            next_parser_tok();
            // A case whose value fails to parse steps past its ':' in either
            // spelling. VC4.1, R10 to R03, builds the originals only from its
            // own branch first: from the test of expr in each branch, it has
            // 476 bytes for 468. VC6, R04 to R13, builds the original only
            // from that test and a last branch: from the other spelling, it
            // has 464 bytes for 465.
#if SHC_VC6
        } else if (expr != 0 && check_int_const_expr(expr) == 0) {
#else
        } else if (expr == 0) {
            next_parser_tok();
        } else if (check_int_const_expr(expr) == 0) {
#endif
            emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                 SHCFRT_MSG_CASE_NOT_CONSTANT, 0);
            next_parser_tok();
#if SHC_VC6
        } else if (expr != 0) {
#else
        } else {
#endif
            eval_const_expr(expr);
            g_cmn_info->label_count++;
            if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_TOO_MANY_LABELS, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            if (add_switch_case(sw, expr->data.value.integer,
                                g_cmn_info->label_count) == 0) {
                emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                     SHCFRT_MSG_DUPLICATE_CASE, 0);
                next_parser_tok();
            } else {
                link_ast_children(1, parent, node, 0, 0);
                node->op = AST_CASE;
                node->data.value.integer = g_cmn_info->label_count;
                emit_ast_expr_stmt(node);
                next_parser_tok();
                parse_stmt(node);
            }
#if SHC_VC6
        } else {
            next_parser_tok();
#endif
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
    free_expr_tree(0, node);
}

void SHC_CDECL parse_default_label_stmt(shcfrt_expr *parent)
{
    shcfrt_expr *node;
    shcfrt_switch_table *sw;

    node = alloc_expr_node();
    next_parser_tok();
    if (g_cur_tok->delim_kind == SHCFRT_COLON) {
        next_parser_tok();
        sw = get_cur_switch_table();
        if (sw == 0) {
            emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                 SHCFRT_MSG_DEFAULT_OUTSIDE_SWITCH, 0);
        } else if (sw->has_default != 0) {
            emit_diag_by_file_id(node->data.file_no, node->data.line_no,
                                 SHCFRT_MSG_DUPLICATE_DEFAULT, 0);
        } else {
            g_cmn_info->label_count++;
            if (g_cmn_info->label_count > SHCFRT_MAX_LABEL_ID) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_TOO_MANY_LABELS, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            sw->has_default = 1;
            sw->default_label = (short)g_cmn_info->label_count;
            link_ast_children(1, parent, node, 0, 0);
            node->op = AST_DEFAULT;
            node->data.value.integer = g_cmn_info->label_count;
            emit_ast_expr_stmt(node);
            parse_stmt(node);
        }
    } else {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        SHCFRT_SKIP_STMT(break);
    }
    free_expr_tree(0, node);
}
