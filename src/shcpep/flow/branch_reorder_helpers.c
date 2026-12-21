// Block and label operations shared by the loader and branch passes.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_reorder.h"
#include "shcpep_state.h"

int SHC_CDECL make_new_label_number(void)
{
    int labno;

    if (g_stage_flags & SHCPEP_TRACE_LABELS) {
        stock_printf(g_fmt_makelab_start, (int)g_max_label_no);
    }
    if ((int)g_max_label_no + 1 <= SHCPEP_LAST_LABEL_NO &&
        g_label_limit_hit != 1) {
        g_max_label_no++;
        labno = g_max_label_no;
    } else {
        labno = 0;
    }
    if (g_stage_flags & SHCPEP_TRACE_LABELS) {
        stock_printf(g_fmt_makelab_end, labno);
    }
    return labno;
}

shcpep_ea *SHC_CDECL copy_ea(shcpep_ea *src)
{
    shcpep_ea *dst;

    if (g_stage_flags & SHCPEP_TRACE_OPERANDS) {
        stock_printf(g_fmt_copyea_start, src);
        dump_memory_hex(src, g_fmt_copyea_src, SHCPEP_EA_TRACE_BYTES);
    }
    if (src == 0) {
        return 0;
    }
    dst = alloc_zeroed_flushing_blocks(sizeof(*dst));
    dst->mode = src->mode;
    dst->base = src->base;
    dst->index = src->index;
    dst->misc = src->misc;
    dst->disp = src->disp;
    if (src->labels != 0) {
        dst->labels = copy_label_ref_list(src->labels);
    }
    if (g_stage_flags & SHCPEP_TRACE_OPERANDS) {
        dump_memory_hex(dst, g_fmt_copyea_dst, SHCPEP_EA_TRACE_BYTES);
        stock_printf(g_fmt_copyea_end, dst);
    }
    return dst;
}

shcpep_psd *SHC_CDECL find_block_final_record(shcpep_node *block)
{
    shcpep_psd *last;
    shcpep_psd *rec;
    short i;
    unsigned char op;

    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_endrec_start, block);
    }
    last = 0;
    while (block != 0) {
        rec = block->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            op = rec->op;
            if (op == SHC_OP_DUMMY || op == SHC_OP_BBGN || op == SHC_OP_BEND ||
                op == SHC_OP_LINE) {
                continue;
            }
            last = rec;
            if (SHCPEP_ENDS_NODE(op)) {
                break;
            }
        }
        block = block->next;
    }
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_endrec_end, block, last);
    }
    return last;
}

short SHC_CDECL check_label_movable(short labno)
{
    short ok;
    unsigned char kind;

    ok = 0;
    g_current_symbol = g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
    while (g_current_symbol->labno != labno) {
        g_current_symbol = g_current_symbol->hash_next;
    }
    if (g_stage_flags & SHCPEP_TRACE_LABELS) {
        stock_printf(g_fmt_chklab_no, (int)labno);
        stock_printf(g_fmt_chklab_kind, (int)g_current_symbol->kind);
    }
    kind = g_current_symbol->kind & SHC_AS_TAG_MASK;
    // No label is both a case and a default. Even those two kinds
    // pass the original test, so neither caller can reject a move here.
#if defined(_MSC_VER)
    if (kind != SHC_AS_CASE_LABEL || kind != SHC_AS_DEFAULT_LABEL) {
        ok = 1;
    }
#else
    (void)kind;
    ok = 1;
#endif
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_chklab_end, (int)ok);
    }
    return ok;
}

shcpep_psd *SHC_CDECL find_block_label_jump(shcpep_node *block)
{
    shcpep_psd *rec;
    short i;
    unsigned char op;

    g_switch_marker_dir = 0;
    // The while loop alone makes VC6 branch back with JNE. The
    // original takes JE to the final trace and JMP back to the loop.
#if SHC_VC6
    if (block == 0) {
        goto done;
    }
    do {
#else
    while (block != 0) {
#endif
        rec = block->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY && rec != 0; i++, rec++) {
            op = rec->op;
            if (op == SHC_OP_DUMMY) {
                continue;
            }
            if (op == SHC_OP_SWBGN) {
                g_switch_marker_dir = 1;
                if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                    stock_printf(g_fmt_findjmp_null);
                }
                return 0;
            }
            if (op == SHC_OP_SWEND) {
                g_switch_marker_dir = -1;
                if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                    stock_printf(g_fmt_findjmp_null);
                }
                return 0;
            }
            if (rec->op == SHC_OP_JUMP && rec->u1.ea1->labels != 0) {
                if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                    stock_printf(g_fmt_findjmp_hit, rec);
                }
                return rec;
            }
            if (SHCPEP_ENDS_NODE(op)) {
                return 0;
            }
        }
        block = block->next;
#if SHC_VC6
    } while (block != 0);
done:
#else
    }
#endif
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_findjmp_null);
    }
    return 0;
}

// Copying the parameter gives VC6 the initial load into EAX and
// the walk in EBX. Otherwise it loads the argument straight into EBX.
#if SHC_VC6
void SHC_CDECL delete_switch_markers_in_block(shcpep_node *head)
{
    shcpep_node *block;
#else
void SHC_CDECL delete_switch_markers_in_block(shcpep_node *block)
{
#endif
    shcpep_psd *rec;
    short i;
    unsigned char op;

#if SHC_VC6
    block = head;
#endif
    while (block != 0) {
        rec = block->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            op = rec->op;
            if (op == SHC_OP_SWBGN || op == SHC_OP_SWEND) {
                track_switch_marker(rec);
                if (rec->op == SHC_OP_SWEND) {
                    g_seen_switch_end = 1;
                }
            }
            // The originals compare the opcode as a signed byte, with JL
            // and JG where an unsigned compare gives JB and JA. Opcodes
            // from 0x80 up fall outside the labels either way.
            if (g_seen_switch_end == 1 &&
                (signed char)rec->op >= SHC_OP_LABEL &&
                (signed char)rec->op <= SHC_OP_FLABEL) {
                track_switch_marker(rec);
            }
            // The originals read rec->op again after the calls above. Reusing
            // op makes the function 13 bytes longer under VC4.1 and VC6.
            op = rec->op;
            if (SHCPEP_ENDS_NODE(op)) {
                break;
            }
        }
        block = block->next;
    }
}

void SHC_CDECL track_switch_marker(shcpep_psd *rec)
{
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_delsw_start);
    }
    switch (rec->op) {
    case SHC_OP_CASEJMP:
        break;
    case SHC_OP_SWBGN:
        if (g_in_switch_clean != 0) {
            g_switch_markers[g_switch_marker_count].start = 0;
            g_switch_marker_count++;
        } else {
            g_switch_markers[g_switch_marker_count].start = rec;
            g_switch_marker_count++;
        }
        break;
    case SHC_OP_SWEND:
        g_switch_markers[g_switch_marker_count].start = 0;
        g_switch_markers[g_switch_marker_count].end = 0;
        if (g_in_switch_clean != 0) {
            g_switch_marker_count--;
            g_switch_markers[g_switch_marker_count].end = 0;
        } else {
            g_switch_marker_count--;
            g_switch_markers[g_switch_marker_count].end = rec;
        }
        break;
    default:
        if (g_switch_markers[g_switch_marker_count].start != 0 &&
            g_switch_markers[g_switch_marker_count].end != 0 &&
            g_switch_markers[g_switch_marker_count].start->op != SHC_OP_DUMMY &&
            g_switch_markers[g_switch_marker_count].end->op != SHC_OP_DUMMY) {
            g_switch_markers[g_switch_marker_count].start->op = SHC_OP_DUMMY;
            g_switch_markers[g_switch_marker_count].end->op = SHC_OP_DUMMY;
            if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                stock_printf(g_fmt_delsw_del);
            }
        }
        break;
    }
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_delsw_end);
    }
}

char SHC_CDECL block_has_non_marker_records(shcpep_node *block)
{
    int i;
    shcpep_psd *rec;
    unsigned char op;

    while (block != 0) {
        rec = block->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY && rec != 0; i++, rec++) {
            op = rec->op;
            if (op != SHC_OP_DUMMY && op != SHC_OP_LINE && op != SHC_OP_SWBGN &&
                op != SHC_OP_SWEND) {
                return 1;
            }
        }
        block = block->next;
    }
    return 0;
}

char SHC_CDECL block_has_code_records(shcpep_node *block)
{
    int i;
    shcpep_psd *rec;
    unsigned char op;

    while (block != 0) {
        rec = block->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY && rec != 0; i++, rec++) {
            op = rec->op;
            if (op != SHC_OP_DUMMY && op != SHC_OP_SWBGN &&
                op != SHC_OP_SWEND && op != SHC_OP_LINE && op != SHC_OP_LABEL &&
                op != SHC_OP_CLABEL && op != SHC_OP_DLABEL) {
                return 1;
            }
        }
        block = block->next;
    }
    return 0;
}

void SHC_CDECL rewrite_branch_targets_for_node_list(void)
{
    shcpep_node *block;
    shcpep_node *prev;
    shcpep_psd *rec;
    unsigned char op;

    prev = 0;
    for (block = g_current_node_list; block != 0;
         prev = block, block = block->next_block) {
        if (block->target_labno != 0) {
            rec = find_block_final_record(block);
            if (rec != 0) {
                op = rec->op;
                if (op == SHC_OP_JUMP || op == SHC_OP_JUMPT ||
                    op == SHC_OP_RETURN || op == SHC_OP_JUMPF) {
                    g_active_block = block;
                    g_last_block = prev;
                    g_branch_rewrite_pass = 1;
                    rewrite_branch_target_chains(rec);
                }
            }
        }
    }
}

void SHC_CDECL clean_records_and_merge_common_code(void)
{
    shcpep_node *block;
    shcpep_node *node;
    // Declaring rec first puts it in ESI instead of EBP in VC4.1's
    // R10 build.
#if SHC_VC4 && SHC_RELEASE == 5010
    int i;
    shcpep_psd dummy;
    short labno;
    shcpep_psd *rec;
#else
    shcpep_psd *rec;
    shcpep_psd dummy;
    int i;
    short labno;
#endif
    unsigned char op;

    dummy = g_zero_psd;
    delete_switch_markers_from_cursor();
    for (block = g_current_node_list; block != 0; block = block->next_block) {
        for (node = block; node != 0; node = node->next) {
            rec = node->recs;
            for (i = 0; i < SHCPEP_NODE_CAPACITY && rec != 0; i++, rec++) {
                if (rec->op == SHC_OP_DUMMY) {
                    continue;
                }
                labno = get_record_source_labno(rec);
                delete_unreachable_record(rec);
                if (labno != 0 && rec->op == SHC_OP_DUMMY) {
                    decrement_label_ref_count(labno);
                    if (labno == block->target_labno) {
                        unlink_block_from_target_label_refs(block);
                        clear_block_flags_and_labels(block);
                    }
                }
                if (rec->op == SHC_OP_LABEL) {
                    merge_common_block_tails(rec);
                    delete_branch_to_next_label(rec);
                }
                op = rec->op;
                if (SHCPEP_ENDS_NODE(op)) {
                    break;
                }
            }
        }
    }
    dummy.op = SHC_OP_LABEL;
    delete_unreachable_record(&dummy);
}

void SHC_CDECL delete_switch_markers_from_cursor(void)
{
    shcpep_node *block;

    if (g_switch_clean_cursor != 0) {
        g_switch_clean_cursor = g_switch_clean_cursor->next_block;
    } else {
        g_switch_clean_cursor = g_current_node_list;
    }
    if (g_in_switch_clean != 0) {
        delete_switch_markers_in_block(g_switch_clean_cursor);
        return;
    }
    for (block = g_switch_clean_cursor; block != 0; block = block->next_block) {
        delete_switch_markers_in_block(block);
        g_switch_clean_cursor = block;
    }
}

void SHC_CDECL delete_branch_to_next_label(shcpep_psd *label)
{
    shcpep_sym_ref_edge *head;
    shcpep_node *block;
    shcpep_node *prev;
    shcpep_psd *last;
    shcpep_symbol *sym;
    shcpep_sym_ref_edge *edge;
    shcpep_sym_ref_edge *prior;
    int mode;
    int labno;
    short target;
    unsigned char op;

    mode = SHCPEP_RELEASE_BRANCHES;
    prev = 0;
    last = 0;
    prior = 0;
    if (label->op != SHC_OP_LABEL) {
        return;
    }
    if (g_stage_flags & SHCPEP_TRACE_LABELS) {
        stock_printf(g_fmt_delbr_start, label);
    }
    block = (shcpep_node *)((char *)label - SHC_OFFSETOF(shcpep_node, recs));
    while (block != 0 && block_has_code_records(prev) == 0) {
        prev = find_preceding_nonempty_block(block);
        block = prev;
    }
    if (prev != 0) {
        last = find_block_final_record(prev);
    }
    if (last != 0) {
        op = last->op;
        if (op == SHC_OP_JUMP || op == SHC_OP_JUMPT || op == SHC_OP_JUMPF ||
            op == SHC_OP_RETURN) {
            if (last->op == SHC_OP_RETURN) {
                mode = SHCPEP_RELEASE_ANY;
            }
            target = last->u1.ea1->labels->lab0;
            if (label->u1.labno == target) {
                // find_block_with_common_tail also records RETURNs.
                // Their edges survive even after target_labno is clear.
                if (op == SHC_OP_JUMP) {
                    // The originals widen the label to an int for the division
                    // and the comparisons. With target itself, the function is
                    // two bytes shorter under VC4.1 and three under VC6.
                    labno = target;
                    sym = g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
                    while (sym->labno != labno) {
                        sym = sym->hash_next;
                    }
                    head = sym->ref_edges;
                    if (head != 0) {
                        if (head->block == prev) {
                            head->block = 0;
                        }
                        edge = head->next;
                        while (edge != 0) {
                            // prev is never null here. Without the originals'
                            // test the function is six bytes shorter under
                            // VC4.1 and three under VC6.
                            if (edge->block != 0 && edge->block == prev) {
                                edge->block = 0;
                                if (prior == 0) {
                                    prior = head;
                                }
                                prior->next = edge->next;
                                pool_free(edge, sizeof(*edge));
                                break;
                            }
                            prior = edge;
                            edge = edge->next;
                        }
                    }
                }
                release_label_refs_of_record(last, mode);
                delete_psd_record(last);
                prev->target_labno = 0;
                if (g_stage_flags & SHCPEP_TRACE_LABELS) {
                    stock_printf(g_fmt_delbr_del, last, 0);
                }
            }
        }
    }
    if (prev != 0) {
        delete_trailing_branches_to_label(prev, label);
    }
}
