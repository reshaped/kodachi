// The inliner's maps, groups, new symbols and labels, and its warning for a
// call left in place.
#include "shcmdl_driver.h"

inline_map_entry *SHC_CDECL find_inline_map_entry(int kind, short key)
{
    inline_map_entry *ent;

    switch (kind) {
    case INLINE_SYMBOL_MAP:
        ent = g_inline_symbol_map[key % INLINE_MAP_BUCKETS];
        break;
    case INLINE_BLOCK_MAP:
        ent = g_inline_block_map[key % INLINE_MAP_BUCKETS];
        break;
    default:
        // fatal_error ends the run and does not return. The native build
        // returns here, since its compiler would otherwise see ent read
        // unset.
        fatal_error(SHCMDL_MSG_UNKNOWN_KIND);
#if !defined(_MSC_VER)
        return 0;
#else
        break;
#endif
    }
    while (ent != 0) {
        if (ent->key == key) {
            break;
        }
        ent = ent->next;
    }
    return ent;
}

void SHC_CDECL free_inline_calls(inline_call *calls)
{
    inline_call *nxt;

    while (calls != 0) {
        nxt = calls->next;
        pool_free(calls, sizeof(inline_call));
        calls = nxt;
    }
}

void SHC_CDECL clear_inline_maps(void)
{
    inline_map_entry *cur;
    inline_map_entry *nxt;
    int i;
    int block_index;

    for (i = 0; i < INLINE_MAP_BUCKETS; i++) {
        cur = g_inline_symbol_map[i];
        while (cur != 0) {
            nxt = cur->next;
            pool_free(cur, sizeof(inline_map_entry));
            cur = nxt;
        }
        g_inline_symbol_map[i] = 0;
    }
    for (block_index = 0; block_index < INLINE_MAP_BUCKETS; block_index++) {
        cur = g_inline_block_map[block_index];
        while (cur != 0) {
            nxt = cur->next;
            pool_free(cur, sizeof(inline_map_entry));
            cur = nxt;
        }
        g_inline_block_map[block_index] = 0;
    }
}

short SHC_CDECL new_symbol_number(void)
{
    if (g_cmn_info->symbol_count < g_symbol_limit) {
        g_inline_new_symbols++;
        g_cmn_info->symbol_count++;
        return (short)g_cmn_info->symbol_count;
    }
    abort_function_optimization();
#if !defined(_MSC_VER)
    return 0;
#endif
}

short SHC_CDECL new_label_number(void)
{
    if (g_cmn_info->label_count < SHCMDL_LABEL_LIMIT) {
        g_inline_new_labels++;
        g_cmn_info->label_count++;
        return (short)g_cmn_info->label_count;
    }
    abort_function_optimization();
#if !defined(_MSC_VER)
    return 0;
#endif
}

short SHC_CDECL new_symbol(short src_symx, char sclass)
{
    short symx;
    symbol_info *sinfo;

    symx = new_symbol_number();
    if (src_symx > 0) {
        g_symtab[symx].sclass = g_symtab[src_symx].sclass;
        g_symtab[symx].type = g_symtab[src_symx].type;
        g_symtab[symx].address_taken = g_symtab[src_symx].address_taken;
        g_symtab[symx].internal_number = g_symtab[src_symx].internal_number;
        g_symtab[symx].has_initializer = g_symtab[src_symx].has_initializer;
        g_symtab[symx].function_flags = g_symtab[src_symx].function_flags;
#if SHC_RELEASE >= 5101
        g_symtab[symx].attr = g_symtab[src_symx].attr;
        g_symtab[symx].extra_flags = g_symtab[src_symx].extra_flags;
#endif
        g_symtab[symx].size = g_symtab[src_symx].size;
        g_symtab[symx].ms_leaf = g_symtab[src_symx].ms_leaf;
        g_symtab[symx].section_id = g_symtab[g_func_node->symx].section_id;
        g_symtab[symx].string_length = g_symtab[src_symx].string_length;
        g_symtab[symx].interrupt_options = g_symtab[src_symx].interrupt_options;
        g_symtab[symx].interrupt_stack = g_symtab[src_symx].interrupt_stack;
        g_symtab[symx].trap_number = g_symtab[src_symx].trap_number;
        g_symtab[symx].inline_flags = 0;
        g_symtab[symx].inline_load_failed = 0;
        g_symtab[symx].inline_symbols = 0;
        g_symtab[symx].inline_labels = 0;
        g_symtab[symx].name_len = 0;
        g_symtab[symx].name = 0;
        g_symtab[symx].info = 0;
        g_symtab[symx].inline_body = 0;
        g_symtab[symx].new_info = 0;
    } else {
        clear_symbol(symx);
        g_symtab[symx].sclass = sclass;
        g_symtab[symx].section_id = g_symtab[g_func_node->symx].section_id;
    }
    switch (g_symtab[symx].sclass) {
    case SYM_AUTO:
    case SYM_REGISTER:
    case SYM_PARAM:
    case SYM_REG_PARAM:
        break;
    case SYM_LABEL:
        g_symtab[symx].internal_number = new_label_number();
        break;
    case SYM_SCOPE:
        sinfo = (symbol_info *)stock_calloc(1, sizeof(symbol_info));
        if (sinfo == 0) {
            abort_function_optimization();
        }
        g_symtab[symx].info = sinfo;
        g_symtab[symx].info->scope.nchildren = 0;
        g_symtab[symx].info->scope.nmembers = 0;
        g_symtab[symx].info->scope.children = 0;
        g_symtab[symx].info->scope.members = 0;
        break;
    default:
        fatal_error(SHCMDL_MSG_UNKNOWN_KIND);
        break;
    }
    return symx;
}

il_node *SHC_CDECL find_enclosing_stmt(il_node *node)
{
    while (node != 0 && node->parent->op >= IL_CAST) {
        node = node->parent;
    }
    if (node->parent->op != IL_BLOCK) {
        wrap_stmt_in_scope(node);
    }
    return node;
}

inline_group *SHC_CDECL new_inline_group(inline_call *calls)
{
    inline_group *grp;

    grp = (inline_group *)pool_alloc(sizeof(inline_group));
    if (grp == 0) {
        abort_function_optimization();
    }
    grp->calls = calls;
    grp->next = g_inline_groups;
    grp->prev = 0;
    g_inline_groups = grp;
    return grp;
}

il_node *SHC_CDECL new_glabel_stmt(short label_symx)
{
    il_node *lbl;
    il_node *empty;

    lbl = alloc_node();
    lbl->op = IL_GLABEL;
    lbl->symx = label_symx;
    empty = alloc_node();
    empty->op = IL_EMPTY;
    lbl->child = empty;
    empty->parent = lbl;
    return lbl;
}

void SHC_CDECL clear_symbol(short symx)
{
    g_symtab[symx].sclass = 0;
    g_symtab[symx].type = 0;
    g_symtab[symx].name_len = 0;
    g_symtab[symx].address_taken = 0;
    g_symtab[symx].internal_number = 0;
    g_symtab[symx].has_initializer = 0;
    g_symtab[symx].function_flags = 0;
#if SHC_RELEASE >= 5101
    g_symtab[symx].attr = 0;
    g_symtab[symx].extra_flags = 0;
#endif
    g_symtab[symx].size = 0;
    g_symtab[symx].name = 0;
    g_symtab[symx].info = 0;
    g_symtab[symx].ms_leaf = 0;
    g_symtab[symx].section_id = 0;
    g_symtab[symx].string_length = 0;
    g_symtab[symx].inline_symbols = 0;
    g_symtab[symx].inline_labels = 0;
    g_symtab[symx].inline_flags = 0;
    g_symtab[symx].interrupt_options = 0;
    g_symtab[symx].inline_load_failed = 0;
    g_symtab[symx].interrupt_stack = 0;
    g_symtab[symx].trap_number = 0;
    g_symtab[symx].inline_body = 0;
    g_symtab[symx].new_info = 0;
}

void SHC_CDECL warn_uninlined_calls(il_node *node)
{
    il_node *ch;
    il_node *callee;

    for (ch = node->child; ch != 0; ch = ch->next) {
        warn_uninlined_calls(ch);
    }
    if (node->op == IL_CALL) {
        callee = node->child;
        if (callee->op == IL_ID &&
            g_symtab[callee->symx].inline_load_failed != 0 &&
            (node->flag2 & INLINE_WARNED) == 0) {
            node->flag2 |= INLINE_WARNED;
            report_message(SHCMDL_MSG_NOT_INLINED, node,
                           g_symtab[callee->symx].name);
        }
    }
}

void SHC_CDECL add_inline_map_entry(int kind, short key, short value)
{
    inline_map_entry *entry;
    inline_map_entry **bucket;

    entry = (inline_map_entry *)pool_alloc(sizeof(inline_map_entry));
    if (entry == 0) {
        abort_function_optimization();
    }
    entry->key = key;
    entry->value = value;
    entry->next = 0;
    switch (kind) {
    case INLINE_SYMBOL_MAP:
        bucket = &g_inline_symbol_map[key % INLINE_MAP_BUCKETS];
        break;
    case INLINE_BLOCK_MAP:
        bucket = &g_inline_block_map[key % INLINE_MAP_BUCKETS];
        break;
    default:
        // fatal_error ends the run and does not return. The native build
        // returns here, since its compiler would otherwise see bucket read
        // unset.
        fatal_error(SHCMDL_MSG_UNKNOWN_KIND);
#if !defined(_MSC_VER)
        return;
#else
        break;
#endif
    }
    if (*bucket != 0) {
        for (; (*bucket)->next != 0; bucket = &(*bucket)->next) {
        }
        (*bucket)->next = entry;
    } else {
        *bucket = entry;
    }
}

void SHC_CDECL free_symbols(int first_arg, int last_arg)
{
    short first = (short)first_arg;
    short last = (short)last_arg;
    // VC6 builds R04's to R13's originals only with last as the loop's bound:
    // from a copy in end, 4 of 171 bytes differ. VC4.1 builds R10's to R03's
    // only from the copy: without it, 4 to 7 of 175 bytes differ.
#if SHC_VC6
    int i;
#elif SHC_RELEASE >= 5101
    int end;
    int i;
#else
    int i;
    int end;
#endif
    symbol_info *info;

#if SHC_VC6
    for (i = first; i <= last; i++) {
#else
    end = last;
    for (i = first; i <= end; i++) {
#endif
        if (g_symtab[i].sclass == SYM_SCOPE) {
            info = g_symtab[i].info;
            if (info != 0) {
                if (info->scope.children != 0) {
                    free(info->scope.children);
                }
                if (info->scope.members != 0) {
                    free(info->scope.members);
                }
                free(info);
            }
            info = g_symtab[i].new_info;
            if (info != 0) {
                if (info->scope.children != 0) {
                    free(info->scope.children);
                }
                if (info->scope.members != 0) {
                    free(info->scope.members);
                }
                free(info);
            }
        }
        clear_symbol(i);
    }
}

void SHC_CDECL wrap_stmt_in_scope(il_node *stmt)
{
    // R28 to R03 take R10's original. VC4.1 builds it only with blk declared
    // first. With info first, 9 of 108 bytes differ.
#if SHC_RELEASE == 5010
    il_node *blk;
    symbol_info *info;
#else
    symbol_info *info;
    il_node *blk;
#endif

    wrap_in_block_pair(stmt);
    blk = stmt->parent;
    blk->symx = new_symbol(0, SYM_SCOPE);
    info = calloc(1, sizeof(*info));
    if (info == 0) {
        abort_function_optimization();
    }
    g_symtab[blk->symx].new_info = info;
    g_inline_scopes_changed = 1;
    collect_nested_block_scopes(blk, &info->scope);
    add_scope_to_enclosing_block(blk);
}
