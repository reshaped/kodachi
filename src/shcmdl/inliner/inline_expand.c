// Loading the bodies to inline, the walk that expands their calls, and the
// undoing of a function's expansion.
#include "shcmdl_driver.h"

// The most il_nodes whose bytes fit the pool's signed 32-bit size. A request
// for more inline nodes is cut to it.
#define INLINE_NODE_LIMIT (0x7fffffffU / sizeof(il_node))

void SHC_CDECL load_inline_bodies(void)
{
    int loaded;
    shc_cmn_inline *rec;
    il_node *root;
    inline_body *body;
    int nparams;
    short *order;

    g_alloc_node_fn = alloc_inline_node;
#if SHC_RELEASE == 5010
    if ((g_cmn_info->extra_assembler & SHCMDL_R10_FULL_INLINE_POOL) != 0) {
        allocate_il_node_block(SHCMDL_INITIAL_NODES);
    } else {
        allocate_il_node_block(SHCMDL_R10_SMALL_INLINE_POOL);
    }
#else
    if (g_cmn_info->total_inline_nodes <= INLINE_NODE_LIMIT) {
        allocate_il_node_block((int)g_cmn_info->total_inline_nodes);
    } else {
        allocate_il_node_block((int)INLINE_NODE_LIMIT);
    }
#endif
    loaded = 0;
    for (rec = g_cmn_info->inline_list; rec != 0; rec = rec->next) {
        stock_fseek(g_tree_in_file, rec->body_offset, 0);
        root = read_il_node();
        if (root != 0) {
            root = read_il_operands(root);
            if (root == 0) {
                if ((rec->automatic & INLINE_AUTOMATIC) == 0) {
                    g_symtab[rec->sym_id].inline_load_failed = 1;
                }
                continue;
            }
            body = stock_calloc(1, sizeof(inline_body));
            g_symtab[root->symx].inline_body = body;
            if (g_symtab[root->symx].inline_body == 0) {
                if ((rec->automatic & INLINE_AUTOMATIC) == 0) {
                    g_symtab[rec->sym_id].inline_load_failed = 1;
                }
                break;
            }
            g_symtab[root->symx].inline_body->root = root;
            g_symtab[root->symx].inline_flags = rec->automatic;
            nparams = g_symtab[root->symx].info->function.nparams;
            if (nparams > 0) {
                order = stock_calloc(1, (unsigned int)(nparams + 1) *
                                            sizeof(*order));
                if (order == 0) {
                    stock_free(g_symtab[root->symx].inline_body);
                    g_symtab[root->symx].inline_body = 0;
                    if ((rec->automatic & INLINE_AUTOMATIC) == 0) {
                        g_symtab[rec->sym_id].inline_load_failed = 1;
                    }
                    break;
                }
                order_params_stack_then_register(root->symx, order);
                g_symtab[root->symx].inline_body->param_order = order;
            }
            loaded++;
        } else if ((rec->automatic & INLINE_AUTOMATIC) == 0) {
            g_symtab[rec->sym_id].inline_load_failed = 1;
        }
    }
    if (loaded == 0) {
        g_inline_flags.bits.enabled = 0;
    }
    stock_fseek(g_tree_in_file, 0, 0);
}

void SHC_CDECL expand_inline_calls(il_node *root)
{
    g_inline_groups = 0;
    g_inline_flags.bits.active = 1;
    expand_inline_calls_in_stmt(root);
    g_inline_flags.bits.active = 0;
}

void SHC_CDECL expand_inline_calls_in_stmt(il_node *stmt)
{
    il_node *cur;
    il_node *next;

    switch (stmt->op) {
    case IL_GLABEL:
    case IL_CLABEL:
    case IL_DLABEL:
        expand_inline_calls_in_stmt(stmt->child);
        break;
    case IL_BREAK:
        break;
    case IL_GOTO:
        break;
    case IL_EMPTY:
        break;
    case IL_IF:
        inline_calls_in_if(stmt);
        break;
    case IL_WHILE:
        inline_calls_in_while(stmt);
        break;
    case IL_DO:
        inline_calls_in_do(stmt);
        break;
    case IL_FOR:
        inline_calls_in_for(stmt);
        break;
    case IL_SWITCH:
        inline_calls_in_switch(stmt);
        break;
    case IL_BLOCK:
        for (cur = stmt->child; cur != 0 && cur->op != IL_E_BLOCK; cur = next) {
            next = cur->next;
            expand_inline_calls_in_stmt(cur);
        }
        break;
    case IL_CONTINUE:
        inline_redirect_continue(stmt);
        break;
    case IL_RETURN:
        expand_inline_calls_in_expr(stmt->child, stmt);
        break;
    default:
        expand_inline_calls_in_expr(stmt, stmt);
        break;
    }
}

void SHC_CDECL expand_inline_calls_in_expr(il_node *expr, il_node *stmt)
{
    il_node *enclosing;
    inline_call *call;

    g_inline_call_list = 0;
    g_inline_cond_depth = 0;
    find_inline_calls(expr);
    if (g_inline_call_list != 0) {
        enclosing = find_enclosing_stmt(stmt);
        for (call = g_inline_call_list->calls; call != 0; call = call->next) {
            g_inline_new_symbols = 0;
            g_inline_new_labels = 0;
            expand_inline_call(call, enclosing);
            g_symtab[call->callee_symx].inline_symbols = g_inline_new_symbols;
            g_symtab[call->callee_symx].inline_labels = g_inline_new_labels;
        }
        free_inline_group(g_inline_call_list);
    }
}

void SHC_CDECL clear_line_info(il_node *node)
{
    il_node *ch;

    for (ch = node->child; ch != 0; ch = ch->next) {
        clear_line_info(ch);
    }
    node->filn = 0;
    node->line = 0;
    node->listno = 0;
}

void SHC_CDECL inline_calls_in_if(il_node *stmt)
{
    expand_inline_calls_in_expr(stmt->child, stmt);
    expand_inline_calls_in_stmt(stmt->child->next);
    expand_inline_calls_in_stmt(stmt->child->next->next);
}

void SHC_CDECL inline_calls_in_switch(il_node *stmt)
{
    expand_inline_calls_in_expr(stmt->child, stmt);
    expand_inline_calls_in_stmt(stmt->child->next);
}

void SHC_CDECL reset_inline_state(void)
{
    int i;
    inline_group *grp;
    inline_group *next;
    symbol_info *info;

    if ((g_inline_flags.mask & INLINE_EXPANDING) == INLINE_EXPANDING) {
        clear_inline_maps();
        grp = g_inline_groups;
        while (grp != 0) {
            next = grp->next;
            free_inline_calls(grp->calls);
            pool_free(grp, sizeof(inline_group));
            grp = next;
        }
        g_inline_groups = 0;
        g_inline_flags.bits.active = 0;
    }
    if (g_inline_scopes_changed == 1) {
        for (i = 1; i <= g_initial_symbol_count; i++) {
            info = g_symtab[i].new_info;
            if (info != 0) {
                if (g_symtab[i].sclass == SYM_SCOPE) {
                    if (info->scope.children != 0) {
                        stock_free(info->scope.children);
                    }
                    if (info->scope.members != 0) {
                        stock_free(info->scope.members);
                    }
                } else {
                    if (info->function.params != 0) {
                        stock_free(info->function.params);
                    }
                    if (info->function.labels != 0) {
                        stock_free(info->function.labels);
                    }
                }
                stock_free(info);
                g_symtab[i].new_info = 0;
            }
        }
        g_inline_scopes_changed = 0;
    }
    free_switch_tables();
    for (i = 0; i < INLINE_SWITCH_STACK_SIZE; i++) {
        g_switch_number_stack[i] = 0;
    }
    g_switch_depth = 0;
    free_symbols(g_saved_symbol_count + 1, g_cmn_info->symbol_count);
    g_cmn_info->symbol_count = g_saved_symbol_count;
    g_cmn_info->label_count = g_saved_label_count;
    g_cmn_info->next_switch_table = g_saved_switch_count;
}

void SHC_CDECL inline_calls_in_for(il_node *stmt)
{
    short saved_label;
    il_node *saved_loop;
    inline_group *cond_grp;
    inline_group *step_grp;
    inline_call *call;
    il_node *end_pos;
    il_node *init_copy;
    il_node *null_nd;
    il_node *goto_nd;
    il_node *step_copy;

    cond_grp = 0;
    step_grp = 0;
    saved_label = g_inline_continue_label;
    saved_loop = g_inline_loop;
    g_inline_continue_label = 0;
    g_inline_loop = 0;
    expand_inline_calls_in_expr(stmt->child, stmt);
    g_inline_call_list = 0;
    g_inline_cond_depth = 0;
    find_inline_calls(stmt->child->next->next->next);
    if (g_inline_call_list != 0) {
        cond_grp = g_inline_call_list;
        g_inline_loop = stmt;
    }
    g_inline_call_list = 0;
    g_inline_cond_depth = 0;
    find_inline_calls(stmt->child->next->next);
    if (g_inline_call_list != 0) {
        step_grp = g_inline_call_list;
        g_inline_loop = stmt;
    }
    expand_inline_calls_in_stmt(stmt->child->next);
    if (step_grp != 0) {
        if (stmt->child->next->op != IL_BLOCK) {
            wrap_stmt_in_scope(stmt->child->next);
        }
        end_pos = last_operand(stmt->child->next);
        for (call = step_grp->calls; call != 0; call = call->next) {
            expand_inline_call(call, end_pos);
        }
        free_inline_group(step_grp);
    }
    if (cond_grp != 0) {
        if (stmt->parent->op != IL_BLOCK) {
            wrap_stmt_in_scope(stmt);
        }
        if (stmt->child->op != IL_NULL) {
            init_copy = copy_tree(COPY_SUBTREE, stmt->child);
            insert_operands(stmt->parent, init_copy, operand_index(stmt));
            null_nd = alloc_node();
            null_nd->op = IL_NULL;
            replace_operand(stmt, null_nd, 1);
        }
        goto_nd = alloc_node();
        goto_nd->op = IL_GOTO;
        goto_nd->symx = new_symbol(0, SYM_LABEL);
        insert_before(stmt, goto_nd);
        if (stmt->child->next->next->op != IL_NULL) {
            if (stmt->child->next->op != IL_BLOCK) {
                wrap_stmt_in_scope(stmt->child->next);
            }
            end_pos = last_operand(stmt->child->next);
            step_copy = copy_tree(COPY_SUBTREE, stmt->child->next->next);
            step_copy->filn = 0;
            step_copy->line = 0;
            step_copy->listno = 0;
            insert_before(end_pos, step_copy);
            null_nd = alloc_node();
            null_nd->op = IL_NULL;
            replace_operand(stmt, null_nd, 3);
        }
        if (stmt->child->next->op != IL_BLOCK) {
            wrap_stmt_in_scope(stmt->child->next);
        }
        insert_before(last_operand(stmt->child->next),
                      new_glabel_stmt(goto_nd->symx));
        end_pos = last_operand(stmt->child->next);
        for (call = cond_grp->calls; call != 0; call = call->next) {
            expand_inline_call(call, end_pos);
        }
        free_inline_group(cond_grp);
    }
    g_inline_continue_label = saved_label;
    g_inline_loop = saved_loop;
}

void SHC_CDECL inline_redirect_continue(il_node *cont_stmt)
{
    il_node *goto_nd;
    il_node *body;
    il_node *glabel;

    if (g_inline_loop == 0) {
        return;
    }
    goto_nd = alloc_node();
    goto_nd->op = IL_GOTO;
    replace_and_free_node(cont_stmt, goto_nd);
    if (g_inline_continue_label == 0) {
        g_inline_continue_label = new_symbol(0, SYM_LABEL);
        goto_nd->symx = g_inline_continue_label;
        if (g_inline_loop->op == IL_FOR) {
            if (g_inline_loop->child->next->op != IL_BLOCK) {
                wrap_stmt_in_scope(g_inline_loop->child->next);
            }
            body = g_inline_loop->child->next;
        } else {
            // The originals test a while loop and a do loop separately,
            // with the same body. Without the test, VC4.1 has 202 bytes,
            // not 214. VC6 has 192, not 200.
            if (g_inline_loop->op == IL_WHILE) {
                if (g_inline_loop->child->op != IL_BLOCK) {
                    wrap_stmt_in_scope(g_inline_loop->child);
                }
            } else {
                if (g_inline_loop->child->op != IL_BLOCK) {
                    wrap_stmt_in_scope(g_inline_loop->child);
                }
            }
            body = g_inline_loop->child;
        }
        glabel = new_glabel_stmt(g_inline_continue_label);
        body = last_operand(body);
        insert_before(body, glabel);
    } else {
        goto_nd->symx = g_inline_continue_label;
    }
}

void SHC_CDECL inline_calls_in_while(il_node *stmt)
{
    il_node *saved_loop;
    short saved_label;
    inline_group *grp;
    il_node *goto_nd;
    inline_call *call;
    il_node *end_pos;

    grp = 0;
    saved_label = g_inline_continue_label;
    saved_loop = g_inline_loop;
    g_inline_continue_label = 0;
    g_inline_loop = 0;
    g_inline_call_list = 0;
    g_inline_cond_depth = 0;
    find_inline_calls(stmt->child->next);
    if (g_inline_call_list != 0) {
        grp = g_inline_call_list;
        g_inline_loop = stmt;
    }
    expand_inline_calls_in_stmt(stmt->child);
    if (grp != 0) {
        if (stmt->parent->op != IL_BLOCK) {
            wrap_stmt_in_scope(stmt);
        }
        goto_nd = alloc_node();
        goto_nd->op = IL_GOTO;
        goto_nd->symx = new_symbol(0, SYM_LABEL);
        insert_before(stmt, goto_nd);
        if (stmt->child->op != IL_BLOCK) {
            wrap_stmt_in_scope(stmt->child);
        }
        insert_before(last_operand(stmt->child),
                      new_glabel_stmt(goto_nd->symx));
        end_pos = last_operand(stmt->child);
        for (call = grp->calls; call != 0; call = call->next) {
            expand_inline_call(call, end_pos);
        }
        free_inline_group(grp);
    }
    g_inline_continue_label = saved_label;
    g_inline_loop = saved_loop;
}

void SHC_CDECL inline_calls_in_do(il_node *stmt)
{
    il_node *saved_loop;
    short saved_label;
    inline_group *grp;
    inline_call *call;
    il_node *end_pos;

    grp = 0;
    saved_label = g_inline_continue_label;
    saved_loop = g_inline_loop;
    g_inline_continue_label = 0;
    g_inline_loop = 0;
    g_inline_call_list = 0;
    g_inline_cond_depth = 0;
    find_inline_calls(stmt->child->next);
    if (g_inline_call_list != 0) {
        grp = g_inline_call_list;
        g_inline_loop = stmt;
    }
    expand_inline_calls_in_stmt(stmt->child);
    if (grp != 0) {
        if (stmt->child->op != IL_BLOCK) {
            wrap_stmt_in_scope(stmt->child);
        }
        end_pos = last_operand(stmt->child);
        for (call = grp->calls; call != 0; call = call->next) {
            expand_inline_call(call, end_pos);
        }
        free_inline_group(grp);
    }
    g_inline_continue_label = saved_label;
    g_inline_loop = saved_loop;
}
