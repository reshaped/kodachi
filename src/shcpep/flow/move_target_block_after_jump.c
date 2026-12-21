// A forward jump can disappear once its target has been read.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

void SHC_CDECL move_target_block_after_jump(shcpep_psd *rec)
{
    shcpep_node *after;
    shcpep_node *source;
    shcpep_node *tail;
    shcpep_node *last;
    shcpep_node *scan;
    shcpep_sym_ref_edge *edge, *prev;
    shcpep_sym_ref_edge *head;
    shcpep_psd *jump;
    shcpep_psd *label;
    short labno;
    shcpep_node *previous;
    shcpep_node *following;
    shcpep_node *target;
    shcpep_sym_ref_edge *prev_edge;
    shcpep_node *before;
    shcpep_node *active;

#if !defined(_MSC_VER)
    // Without this store GCC warns that previous may be read unset. The
    // originals leave it unset.
    previous = 0;
#endif
    prev_edge = 0;
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        stock_printf(g_str_str_chg_start);
        dump_node_list_debug(g_current_node_list);
    }
    active = g_active_block;
    if (rec->op == SHC_OP_LABEL) {
        labno = rec->u1.labno;
        g_current_symbol = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
        while (g_current_symbol->labno != labno) {
            g_current_symbol = g_current_symbol->hash_next;
        }
        g_current_symbol->def_record = rec;
        return;
    }
    if (rec->op == SHC_OP_JUMP || rec->op == SHC_OP_RETURN) {
        labno = rec->u1.ea1->labels->lab0;
        g_current_symbol = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
        while (g_current_symbol->labno != labno) {
            g_current_symbol = g_current_symbol->hash_next;
        }
        // The walk has read through g_current_symbol, so it can't be
        // null. Without the originals' test, VC4.1's function is nine bytes
        // shorter. Under VC6, 761 of its 967 bytes differ.
        if (g_current_symbol != 0 && g_current_symbol->def_record == 0) {
            if (g_current_symbol->ref_edges == 0) {
                edge = alloc_zeroed_flushing_blocks(sizeof(*edge));
                edge->next = 0;
                edge->block = active;
                if (g_stage_flags & SHCPEP_TRACE_BLOCKS) {
                    stock_printf(g_str_make_listtbl_node, active);
                }
                // A flush during allocation can change g_current_symbol.
                g_current_symbol->ref_edges = edge;
            } else if (g_current_symbol->ref_edges->block == 0) {
                g_current_symbol->ref_edges->block = active;
                if (g_stage_flags & SHCPEP_TRACE_BLOCKS) {
                    stock_printf(g_str_listtbl_chained_node, active);
                }
            }
        }
        scan = active;
        // Assigned before this test, label makes the function four or five
        // bytes longer under VC4.1, in R10 to R03.
        if (scan->labno != 0 && (label = scan->recs)->op == SHC_OP_LABEL) {
            labno = label->u1.labno;
            g_current_symbol = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
            while (g_current_symbol->labno != labno) {
                g_current_symbol = g_current_symbol->hash_next;
            }
#if SHC_VC6
            // VC6 in R04 to R13 exits separately for an empty list and a vacant
            // slot. The target address is ready before the link from source is
            // fetched.
            if (g_current_symbol->ref_edges == 0) {
                return;
            }
            head = g_current_symbol->ref_edges;
            if (head->block == 0) {
                return;
            }
            source = head->block;
#else
            edge = g_current_symbol->ref_edges;
            if (edge == 0 || edge->block == 0) {
                return;
            }
            head = edge;
            source = head->block;
            following = source->next_block;
#endif
            target = (shcpep_node *)((char *)label -
                                     SHC_OFFSETOF(shcpep_node, recs));

#if SHC_VC6
            following = source->next_block;
#endif
            // Test the last block with records, but save the actual
            // tail in case the list ends with markers.
            last = source;
            while (last != 0) {
                tail = last;
                last = tail->next_block;
            }
            if (tail->target_labno == 0) {
                last = tail;
                while (!block_has_non_marker_records(tail)) {
                    if (tail == g_current_node_list) {
                        return;
                    }
                    scan = g_current_node_list;
                    while (scan != 0 && scan != tail) {
                        before = scan;
                        scan = scan->next_block;
                    }
                    tail = before;
                }
            }
            delete_switch_markers_from_cursor();
            if (find_block_label_jump(source) == 0 ||
                find_block_label_jump(tail) == 0 ||
                find_block_label_jump(target) == 0) {
                head = g_current_symbol->ref_edges;
                if (head->block != 0) {
                    head->block = 0;
                    if (g_stage_flags & SHCPEP_TRACE_BLOCKS) {
                        stock_printf(g_str_clear_node_ptr, active);
                    }
                    return;
                }
            }
            if (target != 0 && tail != 0 && source != 0 &&
                check_block_move_branches(target, tail, source) != 0 &&
                check_label_movable(target->labno) != 0) {
                jump = find_block_label_jump(source);
                release_label_refs_of_record(jump, SHCPEP_RELEASE_JUMP);
                source->target_labno = 0;
                delete_psd_record(jump);
                if (last != 0) {
                    tail = last;
                }
                after = following;
                tail->next_block = target->next_block;
                target->next_block = after;
                source->next_block = target;
                // Only a LABEL in the first block past the move
                // with more than markers can absorb a branch.
                if (after != 0) {
                    // With the step on its own line in a while loop,
                    // VC4.1 in R10 to R03 moves active to another stack slot
                    // and changes registers across the function.
                    for (; !block_has_non_marker_records(after);
                         after = following = following->next_block) {
                    }
                    label = following->recs;
                    if (label->op == SHC_OP_LABEL) {
                        delete_branch_to_next_label(label);
                    }
                }
                scan = g_current_node_list;
                while (scan != tail) {
                    previous = scan;
                    scan = scan->next_block;
                }
                previous->next_block = 0;
                g_last_block = previous;
                g_active_block = tail;

                // The source may also be a candidate for sharing
                // code. Free its first entry after the head.
                if (head->block == source) {
                    head->block = 0;
                    edge = head->next;
                    while (edge != 0) {
                        if (edge->block == source) {
                            edge->block = 0;
                            prev = prev_edge;
                            if (prev != 0) {
                                prev->next = edge->next;
                            } else {
                                head->next = edge->next;
                            }
                            pool_free(edge, sizeof(*edge));
                            break;
                        }
                        prev_edge = edge;
                        edge = edge->next;
                    }
                }
            } else if (head->block == source) {
                head->block = 0;
            }
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_NODES) {
        dump_node_list_debug(g_current_node_list);
        stock_printf(g_str_str_chg_end);
    }
}
