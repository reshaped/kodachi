// The inliner's edits to scope and function records. Each edit goes to a
// symbol's new_info, a copy of its info, until commit_updated_symbol_info
// makes the copies current.
#include "shcmdl_crt.h"
#include "shcmdl_dataflow.h"
#include "shcmdl_driver.h"
#include "shcmdl_inline.h"
#include "shcmdl_io.h"

// The size of a symbol number in a record's arrays.
#define SYMX_SIZE ((int)sizeof(short))

void SHC_CDECL collect_nested_block_scopes(il_node *node, scope_info *info)
{
    il_node *cur;

    for (cur = node->child; cur != 0; cur = cur->next) {
        if (cur->op == IL_BLOCK) {
            info->nchildren++;
            if (info->nchildren == 1) {
                info->children = (short *)stock_calloc(
                    1, (unsigned int)(info->nchildren * SYMX_SIZE));
            } else {
                info->children = (short *)stock_realloc(
                    info->children,
                    (unsigned int)(info->nchildren * SYMX_SIZE));
            }
            if (info->children == 0) {
                abort_function_optimization();
            }
            info->children[info->nchildren - 1] = cur->symx;
            g_inline_scopes_changed = 1;
        } else {
            collect_nested_block_scopes(cur, info);
        }
    }
}

void SHC_CDECL remap_inlined_scope_members(int scope_symx_arg)
{
    short scope_symx = (short)scope_symx_arg;
    inline_map_entry *entry;
    scope_info *src_info;
    symbol_info *dst_info;
    short new_count;
    int i;
#if SHC_VC6
    short member;
#endif

    entry = find_inline_map_entry(INLINE_BLOCK_MAP, scope_symx);
    if (entry == 0) {
        fatal_error(SHCMDL_MSG_UNKNOWN_KIND);
    }
    src_info = &g_symtab[entry->value].info->scope;
    if (src_info->nmembers <= 0) {
        return;
    }
    dst_info = g_symtab[scope_symx].new_info;
    if (dst_info == 0) {
        dst_info = copy_symbol_info(scope_symx);
        g_symtab[scope_symx].new_info = dst_info;
    }
    g_inline_scopes_changed = 1;
    dst_info->scope.nmembers = src_info->nmembers;
    dst_info->scope.members = (short *)stock_calloc(
        1, (unsigned int)(dst_info->scope.nmembers * SYMX_SIZE));
    if (dst_info->scope.members == 0) {
        abort_function_optimization();
    }
    new_count = 0;
    for (i = 0; i < src_info->nmembers; i++) {
        // VC6 builds R04 to R13 only with the member copied to a local first.
        // Without it i and new_count swap EBX and EBP.
#if SHC_VC6
        member = src_info->members[i];
        entry = find_inline_map_entry(INLINE_SYMBOL_MAP, member);
#else
        entry = find_inline_map_entry(INLINE_SYMBOL_MAP, src_info->members[i]);
#endif
        if (entry != 0) {
            dst_info->scope.members[new_count++] = entry->value;
        }
    }
    if (new_count == 0) {
        stock_free(dst_info->scope.members);
        dst_info->scope.members = 0;
        dst_info->scope.nmembers = 0;
        return;
    }
    if (new_count != dst_info->scope.nmembers) {
        dst_info->scope.nmembers = new_count;
        dst_info->scope.members = (short *)stock_realloc(
            dst_info->scope.members,
            (unsigned int)(dst_info->scope.nmembers * SYMX_SIZE));
        if (dst_info->scope.members == 0) {
            abort_function_optimization();
        }
    }
}

void SHC_CDECL add_member_to_scope(short scope_symx, short member_symx)
{
    symbol_info *info;
    short *new_members;
    int i;

    info = g_symtab[scope_symx].new_info;
    if (info == 0) {
        info = copy_symbol_info(scope_symx);
        g_symtab[scope_symx].new_info = info;
    }
    g_inline_scopes_changed = 1;
    info->scope.nmembers++;
    new_members = (short *)stock_calloc(
        1, (unsigned int)(info->scope.nmembers * SYMX_SIZE));
    if (new_members == 0) {
        abort_function_optimization();
    }
    for (i = 0; i < info->scope.nmembers - 1; i++) {
        new_members[i] = info->scope.members[i];
    }
    new_members[i] = member_symx;
    if (info->scope.members != 0) {
        stock_free(info->scope.members);
    }
    info->scope.members = new_members;
}

void SHC_CDECL commit_updated_symbol_info(void)
{
    int i;
    symbol_info *old_info;

    for (i = 1; i <= g_cmn_info->symbol_count; i++) {
        if (g_symtab[i].new_info == 0) {
            continue;
        }
        old_info = g_symtab[i].info;
        if (old_info != 0) {
            if (g_symtab[i].sclass == SYM_SCOPE) {
                scope_info *si;

                si = &old_info->scope;
                if (si->children != 0) {
                    stock_free(si->children);
                }
                if (si->members != 0) {
                    stock_free(si->members);
                }
            } else {
                func_info *fi;

                fi = &old_info->function;
                if (fi->params != 0) {
                    stock_free(fi->params);
                }
                if (fi->labels != 0) {
                    stock_free(fi->labels);
                }
            }
            stock_free(old_info);
        }
        g_symtab[i].info = g_symtab[i].new_info;
        g_symtab[i].new_info = 0;
    }
}

void SHC_CDECL add_scope_to_enclosing_block(il_node *block)
{
    il_node *cur;
    symbol_info *parent_info;
    symbol_info *child_info;
    short *new_children;
    short kept;
    int i;
    int j;
    int blk_idx;

    for (cur = block->parent; cur != 0; cur = cur->parent) {
        if (cur->op == IL_BLOCK) {
            break;
        }
    }
    if (cur != 0) {
        blk_idx = cur->symx;
        parent_info = g_symtab[blk_idx].new_info;
        if (parent_info == 0) {
            parent_info = copy_symbol_info(blk_idx);
            // The original reads cur->symx again here. With blk_idx, VC4.1
            // has 454 bytes, not 467. VC6 has 416, not 419.
            g_symtab[cur->symx].new_info = parent_info;
        }
        g_inline_scopes_changed = 1;
        parent_info->scope.nchildren++;
        if (parent_info->scope.nchildren == 1) {
            parent_info->scope.children = (short *)stock_calloc(
                1, (unsigned int)(parent_info->scope.nchildren * SYMX_SIZE));
            if (parent_info->scope.children == 0) {
                abort_function_optimization();
            }
            parent_info->scope.children[0] = block->symx;
            return;
        }
        child_info = g_symtab[block->symx].new_info;
        if (child_info == 0) {
            child_info = g_symtab[block->symx].info;
        }
        new_children = (short *)stock_calloc(
            1, (unsigned int)(parent_info->scope.nchildren * SYMX_SIZE));
        if (new_children == 0) {
            abort_function_optimization();
        }
        kept = 0;
        for (i = 0; i < parent_info->scope.nchildren - 1; i++) {
            for (j = 0; j < child_info->scope.nchildren; j++) {
                if (parent_info->scope.children[i] ==
                    child_info->scope.children[j]) {
                    break;
                }
            }
            if (j >= child_info->scope.nchildren) {
                new_children[kept++] = parent_info->scope.children[i];
            }
        }
        new_children[kept++] = block->symx;
        stock_free(parent_info->scope.children);
        parent_info->scope.children = new_children;
        if (kept != parent_info->scope.nchildren) {
            parent_info->scope.nchildren = kept;
            parent_info->scope.children = (short *)stock_realloc(
                parent_info->scope.children, (unsigned int)(kept * SYMX_SIZE));
            if (parent_info->scope.children == 0) {
                abort_function_optimization();
            }
        }
    } else {
        fatal_error(SHCMDL_MSG_UNKNOWN_KIND);
    }
}

symbol_info *SHC_CDECL copy_symbol_info(int symx_arg)
{
    symbol_info *src;
    symbol_info *dst;
    scope_info *s_src;
    scope_info *s_dst;
    func_info *f_src;
    func_info *f_dst;
    int j;
    int i;

    dst = calloc(1, sizeof(symbol_info));
    if (dst == 0) {
        abort_function_optimization();
    }
    src = g_symtab[(short)symx_arg].info;
    if (g_symtab[(short)symx_arg].sclass == SYM_SCOPE) {
        s_dst = &dst->scope;
        s_src = &src->scope;
        s_dst->nchildren = s_src->nchildren;
        s_dst->nmembers = s_src->nmembers;
        if (s_dst->nchildren > 0) {
            s_dst->children =
                (short *)calloc(1, (size_t)(s_dst->nchildren * SYMX_SIZE));
            if (s_dst->children == 0) {
                free(s_dst);
                abort_function_optimization();
            }
            for (j = 0; j < s_dst->nchildren; j++) {
                s_dst->children[j] = s_src->children[j];
            }
        }
        if (s_dst->nmembers > 0) {
            s_dst->members =
                (short *)calloc(1, (size_t)(s_dst->nmembers * SYMX_SIZE));
            if (s_dst->members == 0) {
                if (s_dst->children != 0) {
                    free(s_dst->children);
                }
                free(s_dst);
                abort_function_optimization();
            }
            for (i = 0; i < s_dst->nmembers; i++) {
                s_dst->members[i] = s_src->members[i];
            }
        }
    } else {
        f_dst = &dst->function;
        f_src = &src->function;
        f_dst->ret_size = f_src->ret_size;
        f_dst->ret_type = f_src->ret_type;
        f_dst->prototype_count = f_src->prototype_count;
        f_dst->nparams = f_src->nparams;
        f_dst->nlabels = f_src->nlabels;
        if (f_dst->nparams > 0) {
            f_dst->params =
                (short *)calloc(1, (size_t)(f_dst->nparams * SYMX_SIZE));
            if (f_dst->params == 0) {
                free(f_dst);
                abort_function_optimization();
            }
            for (i = 0; i < f_dst->nparams; i++) {
                f_dst->params[i] = f_src->params[i];
            }
        }
        if (f_dst->nlabels > 0) {
            f_dst->labels =
                (short *)calloc(1, (size_t)(f_dst->nlabels * SYMX_SIZE));
            if (f_dst->labels == 0) {
                if (f_dst->params != 0) {
                    free(f_dst->params);
                }
                free(f_dst);
                abort_function_optimization();
            }
            for (i = 0; i < f_dst->nlabels; i++) {
                f_dst->labels[i] = f_src->labels[i];
            }
        }
    }
    return dst;
}
