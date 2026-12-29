// Build the block that holds one copy of a common tail.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_copy.h"
#include "shcpep_crt.h"
#include "shcpep_io.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_state.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

#define ROOM_AFTER_LABEL (SHCPEP_NODE_CAPACITY - 1)

shcpep_node *SHC_CDECL make_common_code_block(shcpep_node *block_a,
                                              shcpep_node *block_b,
                                              shcpep_psd *common_a,
                                              shcpep_psd *common_b, short mode)
{
    shcpep_psd *dst;
    short node_count;
    short i;
#if SHC_VC4 && SHC_RELEASE == 5010
    // With limit last in R10, VC4.1 reverses the copy loop's
    // comparison and jumps on greater instead of less.
    short limit;
    short remaining;
    short j;
#else
    short j;
    short remaining;
    short limit;
#endif
#if !SHC_VC4 || SHC_RELEASE != 5103
    shcpep_node *scan;
    short found;
#endif
    shcpep_node *head;
    shcpep_node *node;
    shcpep_node *prev;
#if !SHC_VC6
    shcpep_node *next;
#endif
    shcpep_symbol *sym;
    shcpep_psd *branch;
#if SHC_VC4 && SHC_RELEASE == 5103
    // In R03 VC4.1 compares scan with each block in the reverse
    // order when scan and found precede head.
    shcpep_node *scan;
    short found;
#endif

    i = 0;
    // mode also counts the extra records, one label and possibly
    // one final branch.
    remaining =
        (short)((mode + g_common_tail_count - 1) / SHCPEP_NODE_CAPACITY + 1);
    node_count = remaining;
    if (g_stage_flags & SHCPEP_TRACE_COMMON_CODE) {
        stock_printf(g_str_make_node_num, remaining);
    }
    prev = 0;
    while (remaining-- != 0) {
        node = alloc_zeroed_flushing_blocks(sizeof(*node));
        node->next = prev;
        prev = node;
    }
    found = 0;
    for (scan = g_current_node_list; scan != 0; scan = scan->next_block) {
        if (scan == block_a) {
            found++;
        }
        if (scan == block_b) {
            found++;
        }
    }
    if (found < 1) {
#if SHC_VC6
        // VC6 in R04 to R13 advances node before freeing scan. With a separate
        // next pointer the loop uses EAX for scan instead of ECX.
        scan = node;
        while (scan != 0) {
            node = node->next;
            pool_free(scan, sizeof(*scan));
            scan = node;
        }
#else
        for (scan = node; scan != 0; scan = next) {
            next = scan->next;
            pool_free(scan, sizeof(*scan));
        }
#endif
        return 0;
    }
    head = node;
    node->labno = make_new_label_number();
#if defined(SHC_SATURN) || defined(SHC_SF3)
    shcpep_xj_label_mark(node->labno);
#endif
    if (node->labno == 0) {
        report_fatal_message(0, 0, SHCPEP_MSG_NO_LABEL_NUMBER);
    }
    sym =
        create_symbol_record(SHC_AS_LABEL, SHCPEP_SYM_REF_COUNTED, node->labno);
    sym->section_id = g_cur_section->kind;
    dst = node->recs;
    dst->op = SHC_OP_LABEL;
    dst->u1.labno = node->labno;
    dst->tmp = SHCPEP_NO_TMP;
    dst->sp_travel = g_sp_travel;
    sym->def_record = dst;
    dst++;
    while (node_count > i) {
        if (node_count == 1) {
            limit = ROOM_AFTER_LABEL;
        } else if (node_count > 1) {
            if (i != 0) {
                limit = SHCPEP_NODE_CAPACITY;
                node = node->next;
                dst = node->recs;
            } else {
                limit = ROOM_AFTER_LABEL;
            }
        }
        if (g_stage_flags & SHCPEP_TRACE_COMMON_CODE) {
            stock_printf(g_str_node_num, node_count);
            stock_printf(g_str_code_counter, limit);
        }
        for (j = 0; j < limit && common_a != 0; j++, dst++) {
            if ((common_a->op == SHC_OP_JUMP ||
                 common_a->op == SHC_OP_RETURN) &&
                common_a->u1.ea1->labels != 0) {
                if (mode == SHCPEP_TAIL_JUMPS_IN) {
                    copy_psd_record(common_a, dst);
                    common_a = 0;
                    break;
                }
            } else {
                if (common_a->op != SHC_OP_SWBGN &&
                    common_a->op != SHC_OP_SWEND) {
                    copy_psd_record(common_a, dst);
                }
                // load_next_code_node counted references from both
                // copies. One shared record needs only one count.
                if (dst->op == SHC_OP_CALL || dst->op == SHC_OP_MOVI ||
                    dst->op == SHC_OP_MOVA_PC || dst->op == SHC_OP_MOVA_FC) {
                    release_label_refs_of_record(dst, SHCPEP_RELEASE_ANY);
                }
                delete_psd_record(common_a);
                delete_psd_record(common_b);
            }
            common_a = find_next_psd_record(block_a, common_a);
            common_b = find_next_psd_record(block_b, common_b);
        }
        i++;
    }
    if (mode == SHCPEP_TAIL_FALLS_IN) {
        branch = find_block_final_record(block_a);
        release_label_refs_of_record(branch, SHCPEP_RELEASE_JUMP);
        branch->u1.ea1->labels->lab0 = head->labno;
        if (branch->op == SHC_OP_RETURN) {
            branch->op = SHC_OP_JUMP;
        }
        block_a->target_labno = head->labno;
        increment_label_ref_count(head->labno);
    }
    if (mode == SHCPEP_TAIL_JUMPS_IN) {
        head->target_labno = block_a->target_labno;
        branch = find_block_final_record(block_a);
        release_label_refs_of_record(branch, SHCPEP_RELEASE_JUMP);
        delete_psd_record(branch);
        block_a->target_labno = 0;
        branch = find_block_final_record(block_b);
        branch->u1.ea1->labels->lab0 = head->labno;
        if (branch->op == SHC_OP_RETURN) {
            branch->op = SHC_OP_JUMP;
        }
        head->target_labno = block_b->target_labno;
        block_b->target_labno = head->labno;
        increment_label_ref_count(head->labno);
    }
    return head;
}
