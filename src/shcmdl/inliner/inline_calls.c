// Expanding one inline call, finding the calls to expand, and turning a self
// tail call into a jump.
#include "shcmdl_driver.h"

// VC6 builds R04's to R13's originals of the four functions below only from
// their SHC_VC6 spellings, and VC4.1 builds R10's to R03's only from the
// others. From the other compiler's spellings, convert_self_tail_call_to_jump
// has 775 bytes, not 774, by VC6 and 852, not 853, by VC4.1.
// expand_inline_call differs in 118 of VC6's 320 bytes, and is 1 byte short
// by VC4.1. find_inline_calls has 672 bytes, not 648, by VC6, and differs in
// about 460 of VC4.1's 668. check_inline_call_args has 232 bytes, not 228, by
// VC6, and is 2 to 7 bytes short by VC4.1.
void SHC_CDECL convert_self_tail_call_to_jump(bblock *blk, node_list *stmt_cell,
                                              node_list **stmt_pp)
{
    short ordered_params[SHCMDL_PARAM_ORDER_SIZE];
    short param_idx;
    short filn;
    unsigned short line;
    short listno;
    il_node *arg_node;
    il_node *tmp_id;
    int param_count;
    short nparams_s;
    il_node *insert_pos;
    il_node *arg_copy;
    il_node *param_id;
    il_node *cast_nd;
    il_node *asgn;
    node_list *nl;
    il_node *goto_nd;

    if (stmt_cell->node->parent->op == IL_RETURN) {
        arg_copy = copy_tree(COPY_SUBTREE, stmt_cell->node);
        replace_and_free_node(stmt_cell->node->parent, arg_copy);
        stmt_cell->node = arg_copy;
    }
    nparams_s = g_symtab[g_func_node->symx].info->function.nparams;
    *stmt_pp = 0;
    insert_pos = stmt_cell->node;
    filn = insert_pos->filn;
    line = insert_pos->line;
    listno = insert_pos->listno;
    if (insert_pos->parent->op != IL_BLOCK && nparams_s != 0) {
        wrap_in_block_pair(insert_pos);
    }
    order_params_stack_then_register(g_func_node->symx, ordered_params);
    arg_node = insert_pos->child->next->child;
    param_idx = 0;
#if SHC_VC6
    param_count = nparams_s;
    if (param_count > 0) {
#else
    if (nparams_s > 0) {
        param_count = nparams_s;
#endif
        do {
            unsigned char arg_type;
            unsigned char param_type;

            arg_copy = copy_tree(COPY_SUBTREE, arg_node);
            insert_before(insert_pos, arg_copy);
            param_id = alloc_node();
            param_id->op = IL_ID;
            param_id->symx = ordered_params[param_idx];
            param_id->type = g_symtab[param_id->symx].type;
            param_id->nleaf = g_symtab[param_id->symx].ms_leaf;
            param_type = param_id->type;
            arg_type = arg_copy->type;
            if (!SAME_VALUE_TYPE(param_type, arg_type)) {
                cast_nd = alloc_node();
                cast_nd->op = IL_CAST;
                cast_nd->type =
                    (unsigned char)(param_id->type & TY_UNQUALIFIED_MASK);
                insert_parent(arg_copy, cast_nd);
                arg_copy = cast_nd;
                if (cast_nd->child->op == IL_CONST) {
                    arg_copy = fold_constants(cast_nd);
                }
            }
            if (param_count - param_idx > 1) {
                asgn =
                    new_node(IL_ASSIGN, param_id->type & TY_UNQUALIFIED_MASK);
                asgn->filn = filn;
                asgn->line = line;
                asgn->listno = listno;
                tmp_id = new_temp_id(param_id->type & TY_UNQUALIFIED_MASK);
                insert_parent(arg_copy, asgn);
                insert_before(arg_copy, tmp_id);
                nl = (node_list *)pool_alloc(sizeof(node_list));
                if (nl == 0) {
                    abort_function_optimization();
                }
                nl->node = asgn;
                nl->next = *stmt_pp;
                *stmt_pp = nl;
                stmt_pp = &nl->next;
                arg_copy = copy_tree(COPY_NODE, tmp_id);
                insert_before(insert_pos, arg_copy);
            }
            asgn = new_node(IL_ASSIGN, (char)param_id->type);
            asgn->filn = filn;
            asgn->line = line;
            asgn->listno = listno;
            insert_parent(arg_copy, asgn);
            insert_before(arg_copy, param_id);
            nl = (node_list *)pool_alloc(sizeof(node_list));
            if (nl == 0) {
                abort_function_optimization();
            }
            nl->node = asgn;
            nl->next = *stmt_pp;
            *stmt_pp = nl;
            insert_pos = asgn;
            arg_node = arg_node->next;
            param_idx++;
        } while (param_count - param_idx > 0);
    }
    goto_nd = make_goto_entry_label();
    goto_nd->filn = filn;
    goto_nd->line = line;
    goto_nd->listno = listno;
    replace_and_free_node(stmt_cell->node, goto_nd);
    pool_free(stmt_cell, sizeof(*stmt_cell));
    redirect_block_to_function_entry(blk);
}

void SHC_CDECL expand_inline_call(inline_call *site, il_node *stmt)
{
    il_node *callee_body;
    il_node *cur;
    il_node *comma_lhs;
    il_node *null_nd;
#if SHC_VC6
    il_node **parent;
    il_node *walk;
#endif
    // VC4.1 builds the originals of R10 to R03 only with the two symbols
    // widened to these ints first. With the symbols passed to the call
    // directly, 9 bytes differ.
    int callee = site->callee_symx;
    int caller = g_func_node->symx;

    append_callee_labels((short)caller, (short)callee);
    callee_body = instantiate_inline_body(site);
    insert_before(stmt, callee_body);
    add_scope_to_enclosing_block(callee_body);
    if (site->end_label > 0) {
        insert_before(stmt, new_glabel_stmt(site->end_label));
    }
    if (site->ret_symx > 0) {
        cur = new_node(IL_ID, (char)g_symtab[site->ret_symx].type);
        cur->symx = site->ret_symx;
        replace_and_free_node(site->call_node, cur);
        add_member_to_scope(g_func_node->child->symx, cur->symx);
    } else {
        cur = alloc_node();
        cur->op = IL_NULL;
        replace_and_free_node(site->call_node, cur);
    }
#if SHC_VC6
    walk = cur;
    while (walk->parent->op >= IL_CAST) {
        parent = &walk->parent;
        if ((*parent)->op == IL_COMMA && operand_index(walk) == 2) {
            comma_lhs = copy_tree(COPY_SUBTREE, (*parent)->child);
#else
    while (cur->parent->op >= IL_CAST) {
        if (cur->parent->op == IL_COMMA && operand_index(cur) == 2) {
            comma_lhs = copy_tree(COPY_SUBTREE, cur->parent->child);
#endif
            insert_before(callee_body, comma_lhs);
            callee_body = comma_lhs;
            null_nd = alloc_node();
            null_nd->op = IL_NULL;
#if SHC_VC6
            replace_and_free_node((*parent)->child, null_nd);
        }
        walk = *parent;
#else
            replace_and_free_node(cur->parent->child, null_nd);
        }
        cur = cur->parent;
#endif
    }
#if SHC_RELEASE >= 5103
    g_symtab[g_func_node->symx].extra_flags |= SYM_INLINE_EXPANDED;
#endif
}

void SHC_CDECL find_inline_calls(il_node *root_nd)
{
#if !SHC_VC6
    inline_call *call;
#endif
    il_node *child;
    short symx;
    inline_body *callee_info;
    int status;
#if SHC_VC6
    inline_call *call;
#endif

    for (child = root_nd->child; child != 0; child = child->next) {
        if ((root_nd->op == IL_COND || root_nd->op == IL_AND ||
             root_nd->op == IL_OR) &&
            operand_index(child) == 2) {
            g_inline_cond_depth++;
        }
        find_inline_calls(child);
    }
    switch (root_nd->op) {
    case IL_CALL:
#if SHC_VC6
        child = root_nd->child;
        if (g_symtab[child->symx].inline_load_failed != 0 &&
            (root_nd->flag2 & INLINE_WARNED) == 0) {
            root_nd->flag2 |= INLINE_WARNED;
            report_message(SHCMDL_MSG_NOT_INLINED, root_nd,
                           g_symtab[child->symx].name);
            break;
        }
#else
        symx = root_nd->child->symx;
        if (g_symtab[symx].inline_load_failed != 0 &&
            (root_nd->flag2 & INLINE_WARNED) == 0) {
            root_nd->flag2 |= INLINE_WARNED;
            report_message(SHCMDL_MSG_NOT_INLINED, root_nd,
                           g_symtab[root_nd->child->symx].name);
            return;
        }
#endif
        if (g_inline_cond_depth == 0) {
#if SHC_VC6
            symx = child->symx;
#endif
            callee_info = g_symtab[symx].inline_body;
            if (g_cmn_info->symbol_count + g_symtab[symx].inline_symbols <=
                    g_symbol_limit &&
                g_cmn_info->label_count + g_symtab[symx].inline_labels <=
                    SHCMDL_LABEL_LIMIT) {
                status = 0;
                if (callee_info != 0 && (status = check_inline_call_args(
                                             root_nd)) == INLINE_ARGS_MATCH) {
                    call = (inline_call *)pool_alloc(sizeof(inline_call));
                    if (call == 0) {
                        abort_function_optimization();
                    }
                    call->call_node = root_nd;
                    call->callee_symx = root_nd->child->symx;
                    call->ret_symx = 0;
                    call->end_label = 0;
                    call->next = 0;
                    if (g_inline_call_list == 0) {
                        g_inline_call_list = new_inline_group(call);
                        g_inline_candidates_tail = call;
                    } else {
                        g_inline_candidates_tail->next = call;
                        g_inline_candidates_tail = call;
                    }
                } else if ((status == INLINE_WRONG_COUNT ||
                            status == INLINE_WRONG_TYPE) &&
                           (g_symtab[symx].inline_flags & INLINE_AUTOMATIC) ==
                               0 &&
                           (root_nd->flag2 & INLINE_WARNED) == 0) {
                    root_nd->flag2 |= INLINE_WARNED;
                    report_message(SHCMDL_MSG_NOT_INLINED, root_nd,
                                   g_symtab[symx].name);
                }
            } else if ((g_symtab[symx].inline_flags & INLINE_AUTOMATIC) == 0 &&
                       (root_nd->flag2 & INLINE_WARNED) == 0) {
                root_nd->flag2 |= INLINE_WARNED;
                report_message(SHCMDL_MSG_NOT_INLINED, root_nd,
                               g_symtab[symx].name);
            }
#if SHC_VC6
        } else if (g_symtab[child->symx].inline_body != 0 &&
                   (g_symtab[child->symx].inline_flags & INLINE_AUTOMATIC) ==
                       0 &&
                   (root_nd->flag2 & INLINE_WARNED) == 0) {
            root_nd->flag2 |= INLINE_WARNED;
            report_message(SHCMDL_MSG_NOT_INLINED, root_nd,
                           g_symtab[child->symx].name);
#else
        } else if (g_symtab[symx].inline_body != 0 &&
                   (g_symtab[symx].inline_flags & INLINE_AUTOMATIC) == 0 &&
                   (root_nd->flag2 & INLINE_WARNED) == 0) {
            root_nd->flag2 |= INLINE_WARNED;
            report_message(SHCMDL_MSG_NOT_INLINED, root_nd,
                           g_symtab[root_nd->child->symx].name);
#endif
        }
        break;
    case IL_AND:
    case IL_OR:
    case IL_COND:
        g_inline_cond_depth--;
        break;
    }
}

int SHC_CDECL check_inline_call_args(il_node *call_node)
{
    symbol_rec *sym;
    il_node *arg;
    // VC4.1 builds R01's original only with nparams declared ahead of p: with
    // p first, 5 of its 232 bytes differ. It builds the others only with p
    // first: otherwise, 5 of their 227 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5101
    int nparams;
    il_node *p;
#else
    il_node *p;
    int nparams;
#endif
    int nargs;
    short *params;
    signed char param_ty;
    signed char arg_ty;
    func_info *info;
    inline_body *body;
    short index;
#if SHC_VC6
    il_node *first;
    unsigned char op;

    nargs = 0;
    sym = &g_symtab[call_node->child->symx];
    first = call_node->child->next->child;
    info = &sym->info->function;
    nparams = info->nparams;
    p = first;
    op = (unsigned char)call_node->child->next->child->op;
    if (op != IL_E_ARG) {
        do {
            p = p->next;
            nargs++;
        } while (p->op != IL_E_ARG);
    }
    if (nparams != nargs) {
        return INLINE_WRONG_COUNT;
    }
    arg = call_node->child->next->child;
    if (op != IL_E_ARG) {
#else
    sym = &g_symtab[call_node->child->symx];
    arg = call_node->child->next->child;
    info = &sym->info->function;
    nparams = info->nparams;
    nargs = 0;
    for (p = arg; p->op != IL_E_ARG; p = p->next) {
        nargs++;
    }
    if (nargs != nparams) {
        return INLINE_WRONG_COUNT;
    }
    if (arg->op != IL_E_ARG) {
#endif
        body = sym->inline_body;
        params = body->param_order;
#if SHC_VC6
        while (op != IL_E_ARG) {
#else
        while (arg->op != IL_E_ARG) {
#endif
            index = *params;
            param_ty = (signed char)g_symtab[index].type;
            arg_ty = (signed char)arg->type;
            if ((param_ty & TY_KIND_MASK) == TY_INTEGER ||
                (param_ty & TY_KIND_MASK) == TY_FLOATING ||
                (param_ty & TY_BASE_MASK) == TY_POINTER) {
                // VC4.1 builds R10's original only with the kind worked out at
                // each test: from a local, 8 of its 227 bytes differ. It
                // builds R01's only with it in a local: otherwise, the
                // function has 230 bytes, not 232.
#if SHC_VC4 && SHC_RELEASE == 5010
#define arg_kind (arg_ty & TY_KIND_MASK)
#else
                unsigned char arg_kind = (unsigned char)(arg_ty & TY_KIND_MASK);
#endif
                if (arg_kind == TY_INTEGER || arg_kind == TY_FLOATING ||
                    (arg_ty & TY_BASE_MASK) == TY_POINTER ||
                    arg_kind == TY_ARRAY ||
                    (arg_ty & TY_BASE_MASK) == TY_FUNCTION) {
#if SHC_VC6
                    goto matched;
#else
                    arg = arg->next;
                    params++;
                    continue;
#endif
                }
            }
#undef arg_kind
            if ((param_ty & TY_KIND_MASK) == TY_STRUCT &&
                (arg_ty & TY_KIND_MASK) == TY_STRUCT &&
                ((param_ty ^ arg_ty) & TY_UNQUALIFIED_MASK) == 0) {
#if SHC_VC6
                goto matched;
#else
                arg = arg->next;
                params++;
                continue;
#endif
            }
            return INLINE_WRONG_TYPE;
#if SHC_VC6
        matched:
            arg = arg->next;
            params++;
            op = (unsigned char)arg->op;
#endif
        }
    }
    return INLINE_ARGS_MATCH;
}

void SHC_CDECL free_inline_group(inline_group *grp)
{
    free_inline_calls(grp->calls);
    if (grp->prev != 0) {
        grp->prev->next = grp->next;
    }
    if (grp->next != 0) {
        grp->next->prev = grp->prev;
    }
    if (g_inline_groups == grp) {
        g_inline_groups = grp->next;
    }
    pool_free(grp, sizeof(*grp));
}
