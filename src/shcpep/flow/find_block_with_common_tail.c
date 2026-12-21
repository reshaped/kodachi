// A newly encountered LABEL or a jump to it can complete a pair of
// paths ending in the same instructions.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_state.h"

short SHC_CDECL find_block_with_common_tail(shcpep_node **block_a,
                                            shcpep_node **block_b,
                                            shcpep_node **label_block,
                                            shcpep_psd *rec)
{
    shcpep_node *before;
    shcpep_node *dest;
    shcpep_node *active;
    shcpep_node *scan;
    shcpep_node *candidate;
    shcpep_sym_ref_edge *edge;
    shcpep_sym_ref_edge *prev;
    short labno;

#if !defined(_MSC_VER)
    // Without this store GCC warns that prev may be read unset below. The
    // originals leave it unset.
    prev = 0;
#endif
    before = 0;
    edge = 0;
    if (rec->op == SHC_OP_JUMP || rec->op == SHC_OP_RETURN) {
        active = g_active_block;
        labno = rec->u1.ea1->labels->lab0;
        g_current_symbol = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
        while (g_current_symbol->labno != labno) {
            g_current_symbol = g_current_symbol->hash_next;
        }
        if (g_current_symbol != 0) {
            if (g_current_symbol->def_record != 0) {
                dest = (shcpep_node *)((char *)g_current_symbol->def_record -
                                       SHC_OFFSETOF(shcpep_node, recs));
                scan = g_current_node_list;
                while (scan != 0 && scan != dest) {
                    before = scan;
                    scan = scan->next_block;
                }
                if (before != 0 && active != 0 && dest->labno != 0 &&
                    dest != active && before != active &&
                    dest->labno == active->target_labno &&
                    before->target_labno == 0) {
                    g_common_tail_count = count_common_tail_records(
                        active, before, &g_common_tail_a, &g_common_tail_b,
                        SHCPEP_TAIL_FALLS_IN);
                    if (g_common_tail_count != 0) {
                        *block_b = before;
                        *label_block = dest;
                        *block_a = active;
                        if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
                            stock_printf(g_str_dc_lbchk_end_eq2,
                                         SHCPEP_TAIL_FALLS_IN);
                        }
                        return SHCPEP_TAIL_FALLS_IN;
                    }
                }
            }
            // Nothing above can clear g_current_symbol. Without the
            // originals' second test, VC4.1's function is 13 bytes shorter.
            // Under VC6, 391 of its 892 bytes differ.
            if (g_current_symbol != 0) {
#if SHC_VC4
                // VC4.1 in R10 to R03 reads def_record again to recover a block
                // it never uses. Without the null test VC4.1 emits a byte test
                // in place of the pointer load. Unsigned subtraction covers a
                // null definition.
                const volatile shcpep_symbol *entry = g_current_symbol;
                scan = (shcpep_node *)((unsigned long)entry->def_record -
                                       SHC_OFFSETOF(shcpep_node, recs));
                if ((unsigned long)scan + SHC_OFFSETOF(shcpep_node, recs) ==
                    0) {
                    scan = 0;
                }
#endif
                if (g_current_symbol->ref_edges != 0) {
                    prev = g_current_symbol->ref_edges;
                    edge = prev->next;
                }
                if (active->target_labno != 0) {
                    short result;
                    // Skip the reserved head. Meeting active again
                    // ends the walk with no new entry.
                    if (edge != 0) {
                        result = 0;
                        while (edge != 0) {
                            candidate = edge->block;
                            if (active->target_labno ==
                                    candidate->target_labno &&
                                active != candidate) {
                                g_common_tail_count = count_common_tail_records(
                                    active, candidate, &g_common_tail_a,
                                    &g_common_tail_b, SHCPEP_TAIL_JUMPS_IN);
                                if (g_common_tail_count != 0) {
                                    result = SHCPEP_TAIL_JUMPS_IN;
                                    *block_b = candidate;
                                    *block_a = active;
                                    if (g_stage_flags &
                                        SHCPEP_TRACE_REGISTERS) {
                                        stock_printf(g_str_dc_lbchk_end_eq2,
                                                     result);
                                    }
                                    return result;
                                }
                            } else if (active == candidate) {
                                if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
                                    stock_printf(g_str_dc_lbchk_end_eq2,
                                                 result);
                                }
                                return result;
                            }
                            prev = edge;
                            edge = edge->next;
                        }
                        goto append;
                    }
                    // Only an empty list of candidates reaches this
                    // test. With an else here, VC4.1 in R10 to R03 moves one
                    // return out of its original position.
                    if (edge == 0) {
                        goto first;
                    }
                append:
                    edge = alloc_zeroed_flushing_blocks(sizeof(*edge));
                    edge->next = 0;
                    edge->block = active;
                    if (g_stage_flags & SHCPEP_TRACE_BLOCKS) {
                        stock_printf(g_str_make_listtbl_blkptr, active);
                    }
                    if (prev != 0) {
                        prev->next = edge;
                    }
                    goto done;
                }
            first:
                // A zero target_labno also reaches this path, even
                // with candidates present. The new entry replaces
                // the entire chain past the head.
                edge = alloc_zeroed_flushing_blocks(sizeof(*edge));
                edge->next = 0;
                edge->block = active;
                if (g_stage_flags & SHCPEP_TRACE_BLOCKS) {
                    stock_printf(g_str_make_listtbl_blkptr, active);
                }
                // A flush above can leave the test looking at
                // another label's list.
                if (g_current_symbol->ref_edges == 0) {
                    prev = alloc_zeroed_flushing_blocks(sizeof(*prev));
                    prev->block = 0;
                    g_current_symbol->ref_edges = prev;
                }
                prev->next = edge;
            done:;
            }
        }
    } else if (rec->op == SHC_OP_LABEL) {
        labno = rec->u1.labno;
        g_current_symbol = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
        while (g_current_symbol->labno != labno) {
            g_current_symbol = g_current_symbol->hash_next;
        }
        g_current_symbol->def_record = rec;
        dest = (shcpep_node *)((char *)g_current_symbol->def_record -
                               SHC_OFFSETOF(shcpep_node, recs));
        scan = g_current_node_list;
        while (scan != 0 && scan != dest) {
            before = scan;
            scan = scan->next_block;
        }
        if (g_current_symbol->ref_edges != 0) {
            edge = g_current_symbol->ref_edges->next;
        }
        while (edge != 0) {
            candidate = edge->block;
            if (dest != 0 && candidate != 0 && before != 0 &&
                dest->labno != 0 && dest != candidate && before != candidate &&
                dest->labno == candidate->target_labno &&
                before->target_labno == 0) {
                g_common_tail_count = count_common_tail_records(
                    candidate, before, &g_common_tail_a, &g_common_tail_b,
                    SHCPEP_TAIL_FALLS_IN);
                if (g_common_tail_count != 0) {
                    *block_a = candidate;
                    *block_b = before;
                    *label_block = dest;
                    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
                        stock_printf(g_str_dc_lbchk_end_eq2,
                                     SHCPEP_TAIL_FALLS_IN);
                    }
                    return SHCPEP_TAIL_FALLS_IN;
                }
            }
            edge = edge->next;
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_str_dc_lbchk_end_eq, 0);
    }
    return 0;
}
