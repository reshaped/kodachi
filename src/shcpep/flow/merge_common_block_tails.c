// Replace a common tail of two paths with one shared copy.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_state.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

void SHC_CDECL merge_common_block_tails(shcpep_psd *rec)
{
    shcpep_sym_ref_edge *head;
    shcpep_sym_ref_edge *edge;
    shcpep_node *block_a;
    shcpep_node *block_b;
    shcpep_node *destination;
    shcpep_node *shared;
    shcpep_node *redirected;
    shcpep_sym_ref_edge *prev;
    shcpep_sym_ref_edge *tail;
    shcpep_sym_ref_edge *added;
    shcpep_psd *common_a;
    shcpep_psd *common_b;
    short mode;
    short labno;
    int sp;

#if !defined(_MSC_VER)
    // Only two values of mode reach the switch below. Each of its two cases
    // sets these locals. Without these stores GCC warns that the locals may
    // be read unset. The originals omit these initial stores.
    labno = 0;
    sp = 0;
    redirected = 0;
#endif
    head = 0;
    edge = 0;
    block_a = 0;
    block_b = 0;
    destination = 0;
    prev = 0;
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_str_d_comcd_start);
        dump_node_list_debug(g_current_node_list);
    }
    if (rec->op != SHC_OP_LABEL && rec->op != SHC_OP_JUMP &&
        rec->op != SHC_OP_RETURN) {
        return;
    }
    mode = find_block_with_common_tail(&block_a, &block_b, &destination, rec);
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if (mode != 0 && shcpep_xjump_reject(rec->op, mode, g_common_tail_count)) {
        mode = 0;
    }
#endif
    if (mode == 0) {
        return;
    }
    // VC6 in R04 to R13 takes both starts into locals. Passing the globals
    // directly changes its registers throughout the merge.
    common_a = g_common_tail_a;
    common_b = g_common_tail_b;
    shared = make_common_code_block(block_a, block_b, common_a, common_b, mode);
    if (shared == 0) {
        return;
    }
    switch (mode) {
    case SHCPEP_TAIL_FALLS_IN:
        if (rec->op == SHC_OP_LABEL) {
            g_last_block = shared;
            shared->next_block = block_b->next_block;
            block_b->next_block = shared;
            while (g_last_block->next_block != 0) {
                g_last_block = g_last_block->next_block;
            }
        } else if (rec->op == SHC_OP_JUMP || rec->op == SHC_OP_RETURN) {
            shared->next_block = destination;
            block_b->next_block = shared;
        }
        sp = destination->recs[0].sp_travel;
        labno = destination->labno;
        redirected = block_a;
        break;
    case SHCPEP_TAIL_JUMPS_IN:
        g_last_block->next_block = block_a;
        g_last_block = block_a;
        g_active_block = shared;
        shared->next_block = block_a->next_block;
        if (g_branch_rewrite_pass == 1) {
            block_a->next_block = shared;
        }
        redirected = block_b;
        labno = shared->target_labno;
        sp = g_sp_travel;
        break;
    }
    // sp describes the end of the tail. Its opening label needs the
    // stack travel before those instructions.
    shared->recs[0].sp_travel = compute_block_sptravel_delta(shared, sp);
    g_current_symbol = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
    while (g_current_symbol->labno != labno) {
        g_current_symbol = g_current_symbol->hash_next;
    }
    // The walk has read through g_current_symbol, so it can't be null.
    // Without the originals' test, VC4.1's function is nine bytes shorter.
    // Under VC6, 194 or 195 of its 623 bytes differ.
    if (g_current_symbol != 0 && g_current_symbol->ref_edges != 0) {
        head = g_current_symbol->ref_edges;
        edge = head->next;
    }
    if (head != 0 && head->block != 0 && head->block == redirected) {
        head->block = 0;
    }
    while (edge != 0) {
        // The loop already tests edge. Without the originals' second
        // test VC4.1's function is four bytes shorter, in R10 to R03. VC6
        // builds either.
        if (edge != 0 && edge->block != 0 && edge->block == redirected) {
            edge->block = 0;
            if (prev == 0) {
                prev = head;
            }
            if (edge->next == 0) {
                prev->next = 0;
                tail = prev;
            } else {
                prev->next = edge->next;
                tail = prev->next;
            }
            pool_free(edge, sizeof(*edge));
            break;
        }
        prev = edge;
        edge = edge->next;
    }
    if (mode == SHCPEP_TAIL_JUMPS_IN) {
        // The if repeats the loop's first test, as in the originals.
        // Without it VC4.1's function is a byte shorter, in R10 to R03.
        if (tail->next != 0) {
            while (tail->next != 0) {
                tail = tail->next;
            }
        }
        added = alloc_zeroed_flushing_blocks(sizeof(*added));
        added->next = 0;
        added->block = shared;
        tail->next = added;
    }
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_str_d_comcd_end);
        dump_node_list_debug(g_current_node_list);
    }
}
