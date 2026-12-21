// Close lexical block scopes (emitting .sym records for scopes, functions,
// labels, and locals), allocate downward symbol numbers, and replenish the
// global, local, and macro free-list pools.
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

// The records one allocation adds to each pool, and the links that chain
// them.
#define GLOBAL_POOL_BINDINGS 0x405
#define GLOBAL_POOL_LINKS 0x404
#define LOCAL_POOL_BINDINGS 0x400
#define LOCAL_POOL_LINKS 0x3ff
#define MACRO_POOL_RECORDS 0x400
#define MACRO_POOL_LINKS 0x3ff

void SHC_CDECL pop_scope(void)
{
    shcfrt_label_sym *lbl;
    shcfrt_label_sym *next_lbl;
    shcfrt_sym *next_sym;

    g_block_cur--;
    if (g_block_cur < g_scope_pool) {
        fatal_macro_error(SHCFRT_MSG_NO_OPEN_BLOCK);
    }
    emit_sym_record(g_block_cur);
    if (g_block_cur->child_cnt != 0) {
        g_scope_saved_ptr = g_block_cur->child_ids;
    }
    // Closing a function's outer block also writes the function's .sym
    // record and its labels'. A label that a goto names and nothing defines
    // reports SHCFRT_MSG_UNDEFINED_LABEL.
    if (g_block_level == 1) {
        g_cur_sym = (shcfrt_binding *)g_block_cur->func_sym;
        if (g_cur_sym->object.vtnamec == SHCFRT_NAME_OBJECT &&
            (g_cur_sym->object.vrflag2 & VR2_NO_RECORD) == 0 &&
            TB_BASE(g_cur_sym->object.vttypep->tbtype) == TB_FUNCTION &&
            (g_cur_sym->object.vrmode == VRMODE_GLOBAL ||
             g_cur_sym->object.vrmode == VRMODE_FILE_STATIC)) {
            emit_sym_record(g_cur_sym);
            g_cur_sym->object.vrflag2 |= VR2_NO_RECORD;
        }
        lbl = g_label_list;
        while (lbl != 0) {
            emit_sym_record(lbl);
            if (lbl->ltrefflg != 0 && lbl->ltdefflg == 0) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_UNDEFINED_LABEL, 0);
            }
            if (lbl->ltidflg == 1) {
                unlink_sym_bucket(lbl->ltnamsp);
            } else {
                g_cur_sym = (shcfrt_binding *)lbl->prev_04;
                g_cur_sym->link.next = (shcfrt_binding *)lbl->next_00;
            }
            next_lbl = lbl->list_next;
            lbl->list_next = g_label_free;
            g_label_free = lbl;
            lbl = next_lbl;
        }
        g_label_list = 0;
    }
    g_cur_sym = (shcfrt_binding *)g_block_cur->sym_list;
    while (g_cur_sym != 0) {
        if ((g_cur_sym->object.vtnamec == SHCFRT_NAME_OBJECT ||
             g_cur_sym->object.vtnamec == SHCFRT_NAME_UNDEFINED_FUNCTION) &&
            (g_cur_sym->object.vrflag2 & VR2_NO_RECORD) == 0 &&
            g_cur_sym->object.vrmode != VRMODE_EXTERN) {
            emit_sym_record(g_cur_sym);
        }
        if (g_cur_sym->link.is_head == 1 && g_cur_sym->link.next == 0) {
            unlink_sym_bucket(g_cur_sym->object.vtnamsp);
        } else if (g_cur_sym->link.is_head == 1 && g_cur_sym->link.next != 0) {
            g_cur_sym->object.vtnamsp->sym_list =
                (shcfrt_macro *)g_cur_sym->link.next;
            g_cur_sym->link.next->link.back = g_cur_sym->link.back;
            g_cur_sym->link.next->link.is_head = 1;
        } else {
            g_cur_sym->link.back.prev->link.next = g_cur_sym->link.next;
            if (g_cur_sym->link.next != 0) {
                g_cur_sym->link.next->link.back = g_cur_sym->link.back;
            }
        }
        if (g_cur_sym->object.vttypep != 0) {
            free_type_node(g_cur_sym->object.vttypep);
        }
        next_sym = g_cur_sym->object.blk_next;
        g_cur_sym->object.blk_next = g_local_sym_free;
        g_local_sym_free = (shcfrt_sym *)g_cur_sym;
        g_cur_sym = (shcfrt_binding *)next_sym;
    }
    if (g_block_level == 1) {
        g_local_tail = 0;
        g_local_sym_head = g_local_sym_free;
    }
}

void SHC_CDECL alloc_neg_sym_id(void)
{
    g_neg_sym_id--;
    if (g_neg_sym_id <= g_cmn_info->symbol_count) {
        fatal_macro_error(SHCFRT_MSG_TOO_MANY_SYMBOLS);
    }
}

// VC4.1 builds the three allocators below only from their orders of
// declarations, which differ by release. R28 builds the first two with R32's
// recipe, and R01 and R03 build the third with it.
void SHC_CDECL alloc_global_sym_slot(void)
{
#if SHC_RELEASE == 5031 || SHC_RELEASE == 5032
    int i;
    shcfrt_sym *p;
    shcfrt_sym *prev;
#else
    shcfrt_sym *p;
    shcfrt_sym *prev;
    int i;
#endif

    if (g_global_free == 0) {
        if (g_gbl_sym_pool == 0) {
            g_gbl_sym_pool = (shcfrt_sym *)stock_calloc(GLOBAL_POOL_BINDINGS,
                                                        sizeof(shcfrt_sym));
            p = g_gbl_sym_pool;
            if (g_gbl_sym_pool != 0) {
                for (i = GLOBAL_POOL_LINKS; i != 0; i--) {
                    prev = p;
                    p++;
                    prev->blk_next = p;
                }
                p->blk_next = 0;
            }
            if (g_gbl_sym_pool == 0) {
                fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
            }
        }
        g_global_free = g_gbl_sym_pool;
        g_gbl_sym_pool = g_gbl_sym_pool->blk_next;
        g_global_free->blk_next = 0;
        if (g_gbl_sym_head == 0) {
            g_gbl_sym_head = g_global_free;
        }
    }
}

void SHC_CDECL alloc_local_sym_slot(void)
{
#if SHC_RELEASE == 5031 || SHC_RELEASE == 5032
    shcfrt_sym *p;
    shcfrt_sym *prev;
    int i;
#else
    int i;
    shcfrt_sym *p;
    shcfrt_sym *prev;
#endif

    if (g_local_sym_free == 0) {
        if (g_local_sym_pool == 0) {
            g_local_sym_pool = (shcfrt_sym *)stock_calloc(LOCAL_POOL_BINDINGS,
                                                          sizeof(shcfrt_sym));
            p = g_local_sym_pool;
            if (g_local_sym_pool != 0) {
                for (i = LOCAL_POOL_LINKS; i != 0; i--) {
                    prev = p;
                    p++;
                    prev->blk_next = p;
                }
                p->blk_next = 0;
            }
            if (g_local_sym_pool == 0) {
                fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
            }
        }
        g_local_sym_free = g_local_sym_pool;
        g_local_sym_pool = g_local_sym_pool->blk_next;
        g_local_sym_free->blk_next = 0;
        if (g_local_sym_head == 0) {
            g_local_sym_head = g_local_sym_free;
        }
    }
}

void SHC_CDECL alloc_sym_link_pool(void)
{
#if SHC_RELEASE >= 5031
    shcfrt_macro *p;
    shcfrt_macro *prev;
    int i;
#else
    int i;
    shcfrt_macro *p;
    shcfrt_macro *prev;
#endif

    p = (shcfrt_macro *)stock_calloc(MACRO_POOL_RECORDS, sizeof(shcfrt_macro));
    g_macro_free = p;
    if (p != 0) {
        for (i = MACRO_POOL_LINKS; i != 0; i--) {
            prev = p;
            p++;
            prev->next = p;
        }
        p->next = 0;
    }
}
