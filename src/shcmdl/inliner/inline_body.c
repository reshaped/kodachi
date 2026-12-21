// The copy of a body to inline, with its symbols, labels and switches
// renumbered.
#include "shcmdl_driver.h"

#if SHC_RELEASE >= 5104
void SHC_CDECL append_callee_labels(int caller_id, int callee_id)
{
    short caller_symx = (short)caller_id;
    short callee_symx = (short)callee_id;
#else
void SHC_CDECL append_callee_labels(short caller_symx, short callee_symx)
{
#endif
    func_info *callee_fi;
    symbol_info *pending;
    short old_nlabels;
    short *new_labels;
    short *dst;
    int caller;
    int i;
    int j;

    callee_fi = &g_symtab[callee_symx].info->function;
    if (callee_fi->nlabels <= 0) {
        return;
    }
    // VC4.1 and VC4.2 build the originals of R10 to R03 only with
    // caller_symx widened into caller. From caller_symx, 7 of 253 bytes
    // differ.
    caller = caller_symx;
    pending = g_symtab[caller].new_info;
    if (pending == 0) {
        pending = copy_symbol_info(caller);
        g_symtab[caller].new_info = pending;
    }
    g_inline_scopes_changed = 1;
    old_nlabels = pending->function.nlabels;
    pending->function.nlabels = (short)(old_nlabels + callee_fi->nlabels);
    new_labels = (short *)calloc(1, (size_t)(pending->function.nlabels * 2));
    if (new_labels == 0) {
        abort_function_optimization();
    }
    // VC4.1 and VC4.2 build those originals only with the old labels copied
    // through dst. Through new_labels, 7 of 253 bytes differ.
    dst = new_labels;
    for (j = 0; j < old_nlabels; j++) {
        dst[j] = pending->function.labels[j];
    }
    for (i = 0; i < callee_fi->nlabels; i++) {
        new_labels[j++] = callee_fi->labels[i];
    }
    if (pending->function.labels != 0) {
        free(pending->function.labels);
    }
    pending->function.labels = new_labels;
}

switch_case *SHC_CDECL find_switch_case(switch_table *tbl, short label)
{
    int i;
    switch_case *sc;

    for (i = 0, sc = tbl->cases; i < tbl->case_count; i++, sc++) {
        if (sc->label == label) {
            break;
        }
    }
    return sc;
}

il_node *SHC_CDECL instantiate_inline_body(inline_call *call)
{
    func_info *fi;
    il_node *func_copy;
    il_node *body_block;
    il_node *first_stmt;
    il_node *arg;
    il_node *arg_copy;
    il_node *param_id;
    il_node *cast_nd;
    inline_map_entry *mapping;
    short old_scope;
    int idx;
    unsigned char param_ty;
    unsigned char arg_ty;

    fi = &g_symtab[call->callee_symx].info->function;
    if ((fi->ret_type & TY_BASE_MASK) != TY_VOID) {
        call->ret_symx = new_symbol(0, SYM_AUTO);
        g_symtab[call->ret_symx].type = fi->ret_type;
        g_symtab[call->ret_symx].size = fi->ret_size;
    }
    func_copy =
        copy_tree(COPY_SUBTREE, g_symtab[call->callee_symx].inline_body->root);
    body_block = func_copy->child;
    old_scope = body_block->symx;
    body_block->symx = new_symbol(old_scope, 0);
    add_inline_map_entry(INLINE_BLOCK_MAP, body_block->symx, old_scope);
    renumber_inline_body(body_block, call);
    free_node(body_block->parent);
    first_stmt = body_block->child;
    arg = call->call_node->child->next->child;
    idx = 0;
    while (arg->op != IL_E_ARG) {
        mapping = find_inline_map_entry(
            INLINE_SYMBOL_MAP,
            g_symtab[call->callee_symx].inline_body->param_order[idx]);
        if (mapping != 0) {
            arg_copy = copy_tree(COPY_SUBTREE, arg);
            param_id = alloc_node();
            param_id->op = IL_ID;
            param_id->symx = mapping->value;
            param_id->type = g_symtab[param_id->symx].type;
            insert_before(first_stmt,
                          make_node(IL_ASSIGN,
                                    param_id->type & TY_UNQUALIFIED_MASK,
                                    param_id, arg_copy, 0));
            // VC6 builds R04's to R13's originals only with param_ty read
            // first: from arg_ty first, 4 of 530 bytes differ. VC4.1 builds
            // R10's to R03's only with arg_ty first: from param_ty first, 2
            // of 584 bytes differ.
#if SHC_VC6
            param_ty = param_id->type;
            arg_ty = arg_copy->type;
#else
            arg_ty = arg_copy->type;
            param_ty = param_id->type;
#endif
            if (!SAME_VALUE_TYPE(param_ty, arg_ty)) {
                cast_nd = alloc_node();
                cast_nd->op = IL_CAST;
                cast_nd->type =
                    (unsigned char)(param_id->type & TY_UNQUALIFIED_MASK);
                insert_parent(arg_copy, cast_nd);
            }
            add_member_to_scope(body_block->symx, param_id->symx);
        } else {
            arg_copy = copy_tree(COPY_SUBTREE, arg);
            clear_line_info(arg_copy);
            insert_before(first_stmt, arg_copy);
        }
        idx++;
        arg = arg->next;
    }
    clear_inline_maps();
    return body_block;
}

void SHC_CDECL renumber_inline_body(il_node *node, inline_call *call)
{
    il_node *child;
    il_node *next_child;
    il_node *goto_nd;
    il_node *ret_id;
    il_node *assign_nd;
    il_node *ret_val;
    switch_table *sw;
    switch_case *sc;
    inline_map_entry *entry;
    short old_sym;
    short new_sym;
    short old_label_number;
    int i;
    func_info *caller_fi;

    for (child = node->child; child != 0; child = next_child) {
        next_child = child->next;
        if (child->op == IL_BLOCK) {
            old_sym = child->symx;
            child->symx = new_symbol(old_sym, 0);
            add_inline_map_entry(INLINE_BLOCK_MAP, child->symx, old_sym);
        }
        if (child->op == IL_SWITCH) {
            g_switch_depth++;
            g_switch_number_stack[g_switch_depth - 1] = child->symx;
            read_switch_table(child->symx);
        }
        renumber_inline_body(child, call);
    }
    // VC6 lays a switch's cases out in source order. It builds R04's to R13's
    // originals only with IL_ID first and IL_SWITCH last: from IL_BLOCK first,
    // it has 1136 bytes, not 1145. VC4.0 and VC4.1 build theirs from either
    // order.
    switch (node->op) {
    case IL_ID:
        if (g_symtab[node->symx].sclass == SYM_AUTO ||
            g_symtab[node->symx].sclass == SYM_REGISTER ||
            g_symtab[node->symx].sclass == SYM_PARAM ||
            g_symtab[node->symx].sclass == SYM_REG_PARAM) {
            old_sym = node->symx;
            entry = find_inline_map_entry(INLINE_SYMBOL_MAP, old_sym);
            if (entry == 0) {
                node->symx = new_symbol(old_sym, 0);
                add_inline_map_entry(INLINE_SYMBOL_MAP, old_sym, node->symx);
                if (g_symtab[node->symx].sclass != SYM_REGISTER) {
                    g_symtab[node->symx].sclass = SYM_AUTO;
                }
            } else {
                node->symx = entry->value;
            }
        }
        break;
    case IL_RETURN:
        if (call->end_label == 0) {
            call->end_label = new_symbol(0, SYM_LABEL);
        }
        goto_nd = alloc_node();
        goto_nd->op = IL_GOTO;
        goto_nd->symx = call->end_label;
        if (node->child->op != IL_NULL) {
            if (node->parent->op != IL_BLOCK) {
                wrap_stmt_in_scope(node);
            }
            ret_id = new_node(IL_ID, (char)g_symtab[call->ret_symx].type);
            ret_id->symx = call->ret_symx;
            ret_val = copy_tree(COPY_SUBTREE, node->child);
            assign_nd = make_node(IL_ASSIGN, ret_id->type & TY_UNQUALIFIED_MASK,
                                  ret_id, ret_val, 0);
            replace_and_free_node(node, assign_nd);
            insert_after(assign_nd, goto_nd);
        } else {
            replace_and_free_node(node, goto_nd);
        }
        break;
    case IL_GLABEL:
        old_sym = node->symx;
        entry = find_inline_map_entry(INLINE_SYMBOL_MAP, old_sym);
        if (entry == 0) {
            old_label_number = g_symtab[old_sym].internal_number;
            node->symx = new_symbol(old_sym, 0);
            add_inline_map_entry(INLINE_SYMBOL_MAP, old_sym, node->symx);
            if (g_symtab[call->callee_symx].info->function.nlabels > 0) {
                caller_fi = &g_symtab[g_func_node->symx].new_info->function;
                for (i = 0; i < caller_fi->nlabels; i++) {
                    if (old_label_number == caller_fi->labels[i]) {
                        caller_fi->labels[i] =
                            g_symtab[node->symx].internal_number;
                    }
                }
            }
        } else {
            node->symx = entry->value;
        }
        break;
    case IL_GOTO:
        old_sym = node->symx;
        entry = find_inline_map_entry(INLINE_SYMBOL_MAP, old_sym);
        if (entry == 0) {
            node->symx = new_symbol(old_sym, 0);
            add_inline_map_entry(INLINE_SYMBOL_MAP, old_sym, node->symx);
        } else {
            node->symx = entry->value;
        }
        break;
    case IL_BLOCK:
        remap_inlined_scope_members(node->symx);
        if (node->parent->op != IL_FUNC) {
            add_scope_to_enclosing_block(node);
        }
        // fall through
    case IL_E_BLOCK:
        // The original ORs the flag into val's low byte alone. From
        // node->val |=, VC4.0 and VC4.1 differ in 1 byte and VC6 has 1149
        // bytes, not 1145. The cast reaches that byte only on a little-endian
        // host.
        *(unsigned char *)&node->val |= IL_BLOCK_OMITS_MARKERS;
        break;
    case IL_CLABEL:
        sw = find_switch_table(g_switch_number_stack[g_switch_depth - 1]);
        sc = find_switch_case(sw, node->symx);
        new_sym = new_label_number();
        node->symx = new_sym;
        sc->label = new_sym;
        break;
    case IL_DLABEL:
        sw = find_switch_table(g_switch_number_stack[g_switch_depth - 1]);
        new_sym = new_label_number();
        node->symx = new_sym;
        sw->default_label = new_sym;
        break;
    case IL_SWITCH:
        g_switch_number_stack[g_switch_depth - 1] = 0;
        g_switch_depth--;
        sw = find_switch_table(node->symx);
        node->symx = g_cmn_info->next_switch_table;
        g_cmn_info->next_switch_table++;
        sw->switch_no = node->symx;
        break;
    }
    if (node->op == IL_CALL &&
        g_inline_pass != (signed char)g_cmn_info->nestinline) {
        node->filn = call->call_node->filn;
        node->line = call->call_node->line;
        node->listno = call->call_node->listno;
    } else {
        node->filn = 0;
        node->line = 0;
        node->listno = 0;
    }
}
