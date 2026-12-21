// Allocate upward symbol numbers, open lexical block scope frames, and link
// macros, keywords, local/global C symbols, and statement labels onto the
// unified 1024-bucket hash table in priority order.
#include "shcfrt/trace.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

#define BLOCK_CHILD_LAST (SHCFRT_BLOCK_CHILD_SLOTS - 1)

void SHC_CDECL alloc_sym_id(void)
{
    g_cmn_info->symbol_count++;
    if (g_cmn_info->symbol_count >= g_neg_sym_id) {
        fatal_macro_error(SHCFRT_MSG_TOO_MANY_SYMBOLS);
    }
}

void *SHC_CDECL insert_sym(int hash_idx, int idcode, char *name_ptr,
                           int name_len, char namec)
{
    shcfrt_symbol_bucket *prev_name SHCFRT_NATIVE_INIT(0);
    shcfrt_binding *cur;
    shcfrt_binding *prev;

    if (idcode == SHCFRT_BIND_BLOCK) {
        alloc_sym_id();
        g_block_cur->scope_id = (short)g_cmn_info->symbol_count;
        g_block_cur->child_cnt = 0;
        g_block_cur->child_ids = 0;
        g_block_cur->sym_list = 0;
        g_block_cur->last_loc = 0;
        g_block_cur->func_sym = 0;
        g_found_sym = (shcfrt_binding *)g_block_cur;
        if (g_block_level > 1) {
            g_block_cur--;
            if (g_block_cur->child_cnt == 0) {
                g_block_cur->child_ids = g_scope_saved_ptr;
            }
            g_block_cur->child_cnt++;
            g_block_cur++;
            if (g_scope_saved_ptr > &g_block_child_pool[BLOCK_CHILD_LAST]) {
                fatal_macro_error(SHCFRT_MSG_TOO_MANY_BLOCKS);
            }
            *g_scope_saved_ptr = g_block_cur->scope_id;
            g_scope_saved_ptr++;
        } else {
            // The outermost block of a function adopts the formal parameters
            // bound before its opening brace together with g_cur_func_sym.
            g_block_cur->sym_list =
                (g_local_sym_head == g_local_sym_free) ? 0 : g_local_sym_head;
            g_block_cur->last_loc = g_local_tail;
            g_block_cur->func_sym = g_cur_func_sym;
        }
        g_block_cur++;
    } else {
        // A newly created bucket takes ownership of name_ptr; when the
        // spelling is already interned, name_ptr remains the caller's.
        if (g_sym_hash_tbl[hash_idx] == 0) {
            g_cur_bucket = g_bucket_free_list;
            if (g_cur_bucket == 0) {
                alloc_bucket_pool();
                if (g_bucket_free_list == 0) {
                    fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
                }
                g_cur_bucket = g_bucket_free_list;
            }
            g_bucket_free_list = g_bucket_free_list->next;
            g_sym_hash_tbl[hash_idx] = g_cur_bucket;
            zero_dwords(g_cur_bucket, (int)(sizeof(shcfrt_symbol_bucket) / 4));
            g_cur_bucket->next = 0;
            g_cur_bucket->prev_or_slot = &g_sym_hash_tbl[hash_idx];
            g_cur_bucket->flag_08 = 0;
            g_cur_bucket->is_head = 1;
            g_cur_bucket->name_len = (short)name_len;
            g_cur_bucket->name_ptr = name_ptr;
        } else {
            g_cur_bucket = g_sym_hash_tbl[hash_idx];
            while (g_cur_bucket != 0) {
                if (compare_sized_strings(name_len, g_cur_bucket->name_len,
                                          name_ptr,
                                          g_cur_bucket->name_ptr) == 0) {
                    break;
                }
                prev_name = g_cur_bucket;
                g_cur_bucket = g_cur_bucket->next;
            }
            if (g_cur_bucket == 0) {
                g_cur_bucket = g_bucket_free_list;
                if (g_cur_bucket == 0) {
                    alloc_bucket_pool();
                    if (g_bucket_free_list == 0) {
                        fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
                    }
                    g_cur_bucket = g_bucket_free_list;
                }
                g_bucket_free_list = g_bucket_free_list->next;
                prev_name->next = g_cur_bucket;
                zero_dwords(g_cur_bucket,
                            (int)(sizeof(shcfrt_symbol_bucket) / 4));
                g_cur_bucket->next = 0;
                g_cur_bucket->prev_or_slot = &prev_name->next;
                g_cur_bucket->flag_08 = 0;
                g_cur_bucket->is_head = 0;
                g_cur_bucket->name_len = (short)name_len;
                g_cur_bucket->name_ptr = name_ptr;
            }
        }

        switch (idcode) {
        case SHCFRT_BIND_MACRO:
            g_found_sym = (shcfrt_binding *)g_macro_free;
            if (g_found_sym == 0) {
                alloc_sym_link_pool();
                if (g_macro_free == 0) {
                    fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
                }
                g_found_sym = (shcfrt_binding *)g_macro_free;
            }
            g_macro_free = g_macro_free->next;
            zero_dwords(g_found_sym, (int)(sizeof(shcfrt_macro) / 4));
            g_found_sym->macro.kind = SHCFRT_BIND_MACRO;
            if ((g_debug_flags & SHCFRT_DBG_SYMBOLS) != 0) {
                stock_printf(TRACE_NEW_MACRO_ENTRY_PTR, g_found_sym);
                stock_printf(TRACE_SYMBOL_TABLE_NO, g_cmn_info->symbol_count);
            }
            break;
        case SHCFRT_BIND_KEYWORD:
            g_found_sym = (shcfrt_binding *)g_kw_pool_cur;
            g_kw_pool_cur++;
            zero_dwords(g_found_sym, (int)(sizeof(shcfrt_keyword) / 4));
            g_found_sym->keyword.kind = SHCFRT_BIND_KEYWORD;
            break;
        case SHCFRT_BIND_LOCAL:
            alloc_local_sym_slot();
            g_found_sym = (shcfrt_binding *)g_local_sym_free;
            g_local_sym_free = g_local_sym_free->blk_next;
            if (g_block_level > 0) {
                g_local_tail = g_block_cur[-1].last_loc;
                g_block_cur[-1].last_loc = (shcfrt_sym *)g_found_sym;
                if (g_block_cur[-1].sym_list == 0) {
                    g_block_cur[-1].sym_list = (shcfrt_sym *)g_found_sym;
                }
            }
            if (g_local_tail != 0) {
                g_local_tail->blk_next = (shcfrt_sym *)g_found_sym;
            }
            g_local_tail = (shcfrt_sym *)g_found_sym;
            g_found_sym->object.blk_next = 0;
            zero_dwords(g_found_sym, (int)(sizeof(shcfrt_sym) / 4));
            g_found_sym->object.vtidcode = SHCFRT_BIND_LOCAL;
            g_found_sym->object.vtblokl = (signed char)g_block_level;
            g_found_sym->object.vtnamec = (signed char)namec;
            g_found_sym->object.vtnamsp = g_cur_bucket;
            if (namec == SHCFRT_NAME_OBJECT ||
                namec == SHCFRT_NAME_UNDEFINED_FUNCTION) {
                alloc_sym_id();
                g_found_sym->object.vrsymtno = (short)g_cmn_info->symbol_count;
            } else {
                alloc_neg_sym_id();
                if (namec == SHCFRT_NAME_TAG) {
                    g_found_sym->object.vrsymtno = (short)g_neg_sym_id;
                } else if (namec == SHCFRT_NAME_ENUMERATOR) {
                    g_found_sym->object.vrsymtno = (short)g_neg_sym_id;
                } else if (namec == SHCFRT_NAME_TYPEDEF) {
                    g_found_sym->object.vrsymtno = (short)g_neg_sym_id;
                }
            }
            g_found_sym->object.vtdoutf |= VT_OUTPUT;
            if ((g_debug_flags & SHCFRT_DBG_SYMBOLS) != 0) {
                stock_printf(TRACE_NEW_LOCAL_ENTRY_PTR, g_found_sym);
                stock_printf(TRACE_SYMBOL_TABLE_NO, g_cmn_info->symbol_count);
                stock_printf(TRACE_INSERT_VTIDCODE,
                             g_found_sym->object.vtidcode);
                stock_printf(TRACE_INSERT_VTBLOKL, g_found_sym->object.vtblokl);
                stock_printf(TRACE_INSERT_VTNAMEC, g_found_sym->object.vtnamec);
            }
            break;
        case SHCFRT_BIND_GLOBAL:
            // Inside a block, writes into g_block_cur->func_sym (the next
            // unused scope frame slot, overwritten whenever a nested block
            // opens).
            alloc_global_sym_slot();
            // VC6, R04 to R13, builds insert_sym only with g_global_free read
            // through free_slot. From the plain read, insert_sym is 2,272
            // bytes, not 2,276. VC4.1 builds R10 to R03 only from the plain
            // read.
#if SHC_VC6
            {
                shcfrt_sym **free_slot = &g_global_free;
                g_found_sym = (shcfrt_binding *)*free_slot;
            }
            if (g_block_level >= 1 && g_block_cur->func_sym == 0) {
                g_block_cur->func_sym = (shcfrt_sym *)g_found_sym;
            }
#else
            g_found_sym = (shcfrt_binding *)g_global_free;
            if (g_block_level >= 1) {
                if (g_block_cur->func_sym == 0) {
                    g_block_cur->func_sym = g_global_free;
                }
            }
#endif
            if (g_global_tail != 0) {
                g_global_tail->blk_next = g_global_free;
            }
            g_global_tail = g_global_free;
            g_global_free = g_global_free->blk_next;
            zero_dwords(g_found_sym, (int)(sizeof(shcfrt_sym) / 4));
            g_found_sym->object.vtidcode = SHCFRT_BIND_GLOBAL;
            g_found_sym->object.vtblokl = (signed char)g_block_level;
            g_found_sym->object.vtnamec = (signed char)namec;
            g_found_sym->object.vtnamsp = g_cur_bucket;
            if (namec == SHCFRT_NAME_OBJECT ||
                namec == SHCFRT_NAME_UNDEFINED_FUNCTION) {
                alloc_sym_id();
                g_found_sym->object.vrsymtno = (short)g_cmn_info->symbol_count;
            } else {
                alloc_neg_sym_id();
                if (namec == SHCFRT_NAME_TAG) {
                    g_found_sym->object.vrsymtno = (short)g_neg_sym_id;
                } else if (namec == SHCFRT_NAME_ENUMERATOR) {
                    g_found_sym->object.vrsymtno = (short)g_neg_sym_id;
                } else if (namec == SHCFRT_NAME_TYPEDEF) {
                    g_found_sym->object.vrsymtno = (short)g_neg_sym_id;
                }
            }
            g_found_sym->object.vtdoutf |= VT_OUTPUT;
            if ((g_debug_flags & SHCFRT_DBG_SYMBOLS) != 0) {
                stock_printf(TRACE_NEW_GLOBAL_ENTRY_PTR, g_found_sym);
                stock_printf(TRACE_SYMBOL_TABLE_NO, g_cmn_info->symbol_count);
                stock_printf(TRACE_INSERT_VTIDCODE,
                             g_found_sym->object.vtidcode);
                stock_printf(TRACE_INSERT_VTBLOKL, g_found_sym->object.vtblokl);
                stock_printf(TRACE_INSERT_VTNAMEC, g_found_sym->object.vtnamec);
            }
            break;
        case SHCFRT_BIND_LABEL:
            if (g_label_free == 0) {
                if (g_label_cnt >= SHCFRT_MAX_FUNC_LABELS) {
                    fatal_macro_error(SHCFRT_MSG_TOO_MANY_FUNC_LABELS);
                }
                g_label_free = (shcfrt_label_sym *)stock_malloc(
                    (unsigned int)sizeof(shcfrt_label_sym));
                if (g_label_free == 0) {
                    fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
                }
                g_label_free->list_next = 0;
                g_label_cnt++;
            }
            g_found_sym = (shcfrt_binding *)g_label_free;
            g_label_free = g_label_free->list_next;
            zero_dwords(g_found_sym, (int)(sizeof(shcfrt_label_sym) / 4));
            g_found_sym->label.list_next = g_label_list;
            g_label_list = (shcfrt_label_sym *)g_found_sym;
            g_found_sym->label.ltidcode = SHCFRT_BIND_LABEL;
            alloc_sym_id();
            g_found_sym->label.ltsymtno = (short)g_cmn_info->symbol_count;
            g_found_sym->label.ltnamsp = g_cur_bucket;
            if ((g_debug_flags & SHCFRT_DBG_SYMBOLS) != 0) {
                stock_printf(TRACE_NEW_LABEL_ENTRY_PTR, g_found_sym);
                stock_printf(TRACE_SYMBOL_TABLE_NO, g_cmn_info->symbol_count);
            }
            break;
        default:
            report_cmn_message(g_cur_file_ctx->file_rec->name,
                               g_cur_file_ctx->line_no,
                               SHCFRT_MSG_UNKNOWN_BINDING_KIND, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            break;
        }

        // Maintain ascending kind order along the bucket chain and insert
        // ahead of equal kinds so inner lexical bindings shadow outer ones.
        cur = (shcfrt_binding *)g_cur_bucket->sym_list;
        prev = 0;
        while (cur != 0 && cur->link.kind < idcode) {
            prev = cur;
            cur = cur->link.next;
        }
        if (prev == 0) {
            g_found_sym->link.next = (shcfrt_binding *)g_cur_bucket->sym_list;
            g_cur_bucket->sym_list = (shcfrt_macro *)g_found_sym;
            g_found_sym->link.back.bucket = g_cur_bucket;
            g_found_sym->link.is_head = 1;
            if (g_found_sym->link.next != 0) {
                g_found_sym->link.next->link.back.prev = g_found_sym;
                g_found_sym->link.next->link.is_head = 0;
            }
        } else if (prev == (shcfrt_binding *)g_cur_bucket->sym_list &&
                   g_cur_bucket->sym_list->kind >= idcode) {
            g_found_sym->link.next = (shcfrt_binding *)g_cur_bucket->sym_list;
            g_cur_bucket->sym_list = (shcfrt_macro *)g_found_sym;
            g_found_sym->link.back.bucket = g_cur_bucket;
            if (g_found_sym->link.next != 0) {
                g_found_sym->link.next->link.back.prev = g_found_sym;
                g_found_sym->link.next->link.is_head = 0;
            } else {
                g_found_sym->link.is_head = 1;
            }
        } else {
            g_found_sym->link.next = prev->link.next;
            g_found_sym->link.back.prev = prev;
            prev->link.next = g_found_sym;
            if (g_found_sym->link.next != 0) {
                g_found_sym->link.next->link.back.prev = g_found_sym;
            }
        }
    }
    return g_found_sym;
}
