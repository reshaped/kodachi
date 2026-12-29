// Match near the end of the incoming path. A match can span three
// blocks on either side of the branch.
#include "shcpep_crt.h"
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_records.h"

#include "shcpep_registers.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

void SHC_CDECL remove_target_prefix_executed_by_preds(shcpep_flow_block *block)
{
#if SHC_VC4 && SHC_RELEASE == 5026
    // In R26, putting third after pred_code makes VC4.1 reverse
    // the comparison of third->target and pred->target.
    shcpep_flow_block *third;
#endif
    shcpep_node *code;
    shcpep_node *pred_code;
#if !SHC_VC4 || SHC_RELEASE != 5026
    shcpep_flow_block *third;
#endif
    shcpep_psd *start;
    shcpep_flow_block *second;
    shcpep_flow_edge *edge;
    shcpep_flow_edge *next;
    shcpep_flow_block *before;
    shcpep_psd *ends[2];
#if SHC_VC6
    shcpep_psd **last;
#endif
    // Each successful match replaces both global masks. Save all
    // reads before a write from the preceding parts.
    unsigned int reads[2];
    char match;

    if (block == 0) {
        return;
    }
    code = block->code;
    if (code == 0) {
        return;
    }
    if (!SHCPEP_FLOW_TARGET_LABEL(code->recs[0].op)) {
        return;
    }
    start = find_next_psd_record(code, code->recs);
    if (start == 0) {
        return;
    }
    second = next_flow_block_dropping_empty(block);
    third = next_flow_block_dropping_empty(second);
    edge = block->preds;
    while (edge != 0) {
        shcpep_flow_block *pred;

        pred = edge->block;
        if (pred == 0) {
            edge = edge->next;
            continue;
        }
        if (pred == block) {
            return;
        }
        pred_code = pred->code;
        if (pred_code == 0) {
            return;
        }
        ends[1] = 0;
        ends[0] = 0;
        if (pred->target != block->target) {
            match = match_leading_records(code, start, pred_code, ends);
            if (match == SHCPEP_PREFIX_DEPENDENCE) {
                return;
            }
            // If pred alone enters block, try again with the shorter
            // block after deleting the match.
            if (match == SHCPEP_PREFIX_MATCHED && edge == block->preds &&
                edge->next == 0 &&
#if defined(SHC_SATURN) || defined(SHC_SF3)
                !shcpep_keep_target_head(pred, start) &&
#endif
                block->prev != 0 &&
                ((block->prev->flags & SHCPEP_FLOW_NO_FALLTHROUGH) != 0 ||
                 block->prev == pred) &&
                delete_matched_target_prefix(code, pred_code, ends)) {
                scan_flow_block_records(block, 1);
                if (start->op == SHC_OP_DUMMY) {
                    start = find_next_psd_record(code, start);
                    if (start == 0) {
                        return;
                    }
                }
                continue;
            }
            if (match == SHCPEP_PREFIX_TO_BRANCH &&
#if defined(SHC_SATURN) || defined(SHC_SF3)
                (shcpep_no_thread() & 4) == 0 &&
#endif
                retarget_block_branch(pred, ends[1], code->target_labno,
                                      block->target)) {
                next = edge->next;
                edge->next = 0;
                append_pred_edges(block->target, edge);
                increment_label_ref_count(code->target_labno);
                edge = next;
                continue;
            }
        }

        // A longer match needs an unbroken fall-through into pred
        // and out of block.
        if (
#if defined(SHC_SATURN) || defined(SHC_SF3)
            (shcpep_no_thread() & 4) == 0 &&
#endif
            pred->preds == 0 && (before = pred->prev) != 0 &&
            (before->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0 &&
            (block->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0 && second != 0) {
            shcpep_flow_block *earlier;

            // before matches block and pred matches second up to
            // their branches. Skip second by jumping to its target.
            if (second->target != pred->target) {
                pred_code = before->code;
                ends[1] = 0;
                ends[0] = 0;
                match = match_leading_records(code, start, pred_code, ends);
                if (match == SHCPEP_PREFIX_DEPENDENCE) {
                    return;
                }
                if (match == SHCPEP_PREFIX_TO_BRANCH ||
                    (match == SHCPEP_PREFIX_MATCHED && ends[0] == 0 &&
                     ends[1] == 0)) {
                    SHCPEP_SAVE_MASK(reads, g_common_use_mask);
                    pred_code = pred->code;
                    ends[1] = 0;
                    ends[0] = 0;
                    if (match_common_record_run(second->code, 0, pred_code, 0,
                                                ends) ==
                        SHCPEP_BRANCHES_DIFFER) {
                        // A write may not destroy an incoming value
                        // of this part or any part before it.
                        if (REG_MASK_INTERSECT(g_common_use_mask,
                                               g_common_def_mask) ||
                            REG_MASK_INTERSECT(g_common_def_mask, reads)) {
                            edge = edge->next;
                            continue;
                        }
                        if (retarget_block_branch(pred, ends[1],
                                                  second->code->target_labno,
                                                  second->target)) {
                            next = edge->next;
                            edge->next = 0;
                            append_pred_edges(second->target, edge);
                            increment_label_ref_count(
                                second->code->target_labno);
                            edge = next;
                            continue;
                        }
                    }
                }
            }
            // Now match earlier and before against block and second.
            // If pred then matches third up to the branches, it can
            // take third's target directly.
            before = pred->prev;
            if (before->preds == 0 && (earlier = before->prev) != 0 &&
                (earlier->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0 &&
                (second->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0 &&
                third != 0 && third->target != pred->target) {
                pred_code = earlier->code;
                ends[1] = 0;
                ends[0] = 0;
                match = match_leading_records(code, start, pred_code, ends);
                if (match == SHCPEP_PREFIX_DEPENDENCE) {
                    return;
                }
                if (match == SHCPEP_PREFIX_TO_BRANCH ||
                    (match == SHCPEP_PREFIX_MATCHED && ends[0] == 0 &&
                     ends[1] == 0)) {
                    SHCPEP_SAVE_MASK(reads, g_common_use_mask);
                    pred_code = second->code;
                    code = before->code;
#if SHC_VC6
                    // VC6 in R04 to R13 passes these two null starts from
                    // memory. Passing constants changes the call by three
                    // bytes.
                    last = &ends[1];
                    memset(last, 0, sizeof(*last));
                    ends[0] = 0;
                    match = match_common_record_run(pred_code, ends[0], code,
                                                    *last, ends);
#else
                    ends[1] = 0;
                    ends[0] = 0;
                    match =
                        match_common_record_run(pred_code, 0, code, 0, ends);
#endif
                    if (match == SHCPEP_BRANCHES_DIFFER ||
                        (match == SHCPEP_RECORDS_DIFFER && ends[0] == 0 &&
                         ends[1] == 0)) {
                        if (!REG_MASK_INTERSECT(g_common_use_mask,
                                                g_common_def_mask) &&
                            !REG_MASK_INTERSECT(g_common_def_mask, reads)) {
                            reads[0] |= g_common_use_mask[0];
                            reads[1] |= g_common_use_mask[1];
                            code = third->code;
                            if (code != 0) {
                                pred_code = pred->code;
                                ends[1] = 0;
                                ends[0] = 0;
                                if (match_common_record_run(code, 0, pred_code,
                                                            0, ends) ==
                                        SHCPEP_BRANCHES_DIFFER &&
                                    !REG_MASK_INTERSECT(g_common_use_mask,
                                                        g_common_def_mask) &&
                                    !REG_MASK_INTERSECT(g_common_def_mask,
                                                        reads) &&
                                    retarget_block_branch(pred, ends[1],
                                                          code->target_labno,
                                                          third->target)) {
                                    next = edge->next;
                                    edge->next = 0;
                                    append_pred_edges(third->target, edge);
                                    increment_label_ref_count(
                                        code->target_labno);
                                    edge = next;
                                    code = block->code;
                                    continue;
                                }
                            }
                        }
                    }
                    code = block->code;
                }
            }
        }
        edge = edge->next;
    }
}
