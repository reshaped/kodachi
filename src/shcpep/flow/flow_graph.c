// Simplify the graph while keeping its node list in step.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_driver.h"
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_records.h"
#include "shcpep_state.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

void SHC_CDECL optimize_flow_graph(void)
{
    shcpep_flow_block *block;
    shcpep_flow_block *next;

    if (g_current_node_list == 0 && g_flushed_flag != 0) {
        return;
    }
    if (!build_flow_blocks()) {
        free_flow_block(0);
        return;
    }
    if (!link_flow_block_targets_and_preds()) {
        free_flow_block(0);
        return;
    }
    for (block = g_flow_blocks; block != 0; block = next) {
        char removed;
        removed = simplify_flow_block(block);
        next = block->next;
        if (removed) {
            free_flow_block(block);
        }
    }
    // build_flow_blocks only set flags. Compute live_in and defs for
    // the blocks that survived the first simplification.
    for (block = g_flow_blocks; block != 0; block = block->next) {
        scan_flow_block_records(block, 1);
    }
    for (block = g_flow_blocks; block != 0; block = next) {
        if (block->preds != 0) {
            remove_target_prefix_executed_by_preds(block);
        }
        if (simplify_flow_block(block)) {
            next = block->next;
            free_flow_block(block);
        } else {
            if (SHCPEP_HAS_R0(block->defs)) {
                delete_repeated_r0_constant_loads(block);
            }
            // The Windows targets from R31 to R03 use R10's recipe for this
            // function. Only R26 and R28 omit the pass.
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
            scan_conditional_skips(block);
#endif
            next = block->next;
        }
    }
    free_flow_block(0);
}

char SHC_CDECL simplify_flow_block(shcpep_flow_block *block)
{
    shcpep_flow_block *prev;
    shcpep_flow_block *target;
    shcpep_flow_edge *edge;
    shcpep_psd *branch;
    shcpep_psd *first;
    shcpep_node *code;
    short labno;
    char removed;

    removed = 0;
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if ((shcpep_no_thread() & 2) != 0) {
        return 0;
    }
#endif
    if (block == 0 || block->code == 0 || block->prev == 0) {
        return 0;
    }
    code = block->code;
    if (code->labno != 0) {
        prev = prev_flow_block_dropping_empty(block);
        while (prev != 0 && prev->target == block) {
            for (edge = block->preds; edge != 0; edge = edge->next) {
                if (edge->block == prev) {
                    break;
                }
            }
            if (edge == 0
#if defined(SHC_SATURN) || defined(SHC_SF3)
                || shcpep_keep_jump_to_next(block)
#endif
            ) {
                break;
            }
            if (!retarget_block_branch(block->prev, 0, 0, 0)) {
                break;
            }
            prev = prev_flow_block_dropping_empty(block);
            pool_free(edge, sizeof(*edge));
        }
        // A conditional branch may skip one jump. Its inverse takes
        // the jump's destination on the former fall-through path.
        if (prev != 0 && prev->prev != 0 && prev->prev->target == block &&
            (prev->prev->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0 &&
            (prev->flags & SHCPEP_FLOW_NO_FALLTHROUGH) != 0
#if defined(SHC_SATURN) || defined(SHC_SF3)
            && !shcpep_keep_branch_over_jump()
#endif
        ) {
            branch = find_block_final_record(prev->code);
            if (branch != 0 &&
                find_previous_psd_record(prev->code, branch) == 0) {
                branch = find_block_final_record(prev->prev->code);
                if (branch != 0 &&
                    retarget_block_branch(prev->prev, branch,
                                          prev->code->target_labno,
                                          prev->target)) {
                    if (branch->op == SHC_OP_JUMPT) {
                        branch->op = SHC_OP_JUMPF;
                    } else if (branch->op == SHC_OP_JUMPF) {
                        branch->op = SHC_OP_JUMPT;
                    }
                    for (edge = prev->target->preds; edge != 0;
                         edge = edge->next) {
                        if (edge->block == prev) {
                            break;
                        }
                    }
                    if (edge != 0) {
                        edge->block = prev->prev;
                    }
                    prev->target = 0;
                    if (unlink_unreferenced_flow_block(prev)) {
                        free_flow_block(prev);
                    }
                }
            }
        }
    }
    edge = block->preds;
    if (edge == 0) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (shcpep_exit_kept(block)) {
            return 0;
        }
#endif
        if (block->prev->flags & SHCPEP_FLOW_NO_FALLTHROUGH) {
            removed = unlink_unreferenced_flow_block(block);
        } else if (block->flags & SHCPEP_FLOW_LABEL_ONLY) {
            removed = unlink_unreferenced_flow_block(block);
        } else if (code->labno != 0) {
            delete_psd_record(code->recs);
            code->labno = 0;
        }
    } else if (edge->block != 0) {
        target = 0;
        first = 0;
        if (block->flags & SHCPEP_FLOW_LABEL_ONLY) {
            target = block->next;
        } else {
            first = code->recs;
            if (first != 0) {
                first = find_next_psd_record(code, first);
                if (first != 0 && first->op == SHC_OP_JUMP) {
                    target = block->target;
                }
            }
        }
        if (target != 0) {
            labno = target->code->labno;
            if (labno != 0 && labno != code->labno &&
#if defined(SHC_SATURN) || defined(SHC_SF3)
                !shcpep_no_thread_here(block, target) &&
#endif
                append_pred_edges(target, edge)) {
                // Transfer the whole chain before changing its branches.
                block->preds = 0;
                for (; edge != 0; edge = edge->next) {
                    if (retarget_block_branch(edge->block, 0, labno, target)) {
                        increment_label_ref_count(labno);
                    }
                }
                if (first != 0) {
                    if (simplify_flow_block(target)) {
                        free_flow_block(target);
                    }
                } else {
                    removed = unlink_unreferenced_flow_block(block);
                }
            }
        }
    }
    return removed;
}

char SHC_CDECL build_flow_blocks(void)
{
    // With node last VC4.1 walks the dead block in EBP. The R10 and
    // R03 recipes walk it in EDI.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5103)
    shcpep_node *node;
#endif
    shcpep_flow_block *tail;
    shcpep_flow_block *block;
    shcpep_flow_edge *entry;
    shcpep_node *code;
    shcpep_node *dead;
    shcpep_psd *rec;
    int i;
#if !SHC_VC4 || (SHC_RELEASE != 5010 && SHC_RELEASE != 5103)
    shcpep_node *node;
#endif

    tail = try_alloc_zeroed(sizeof(*tail));
    if (tail == 0) {
        return 0;
    }
    g_flow_blocks = tail;
    tail->code = g_current_node_list;
    if (g_current_node_list->recs[0].op == SHC_OP_FLABEL) {
        entry = try_alloc_zeroed(sizeof(*entry));
        if (entry == 0) {
            return 0;
        }
        g_flow_blocks->preds = entry;
    }
    scan_flow_block_records(tail, 0);
    code = g_current_node_list->next_block;
    while (code != 0) {
        if (tail->code->target_labno != 0 &&
            (tail->flags & SHCPEP_FLOW_NO_FALLTHROUGH)) {
            dead = code;
            while (dead != 0 && dead->labno == 0) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
                shcpep_gap_note(tail->code->target_labno, dead);
#endif
                // Inline assembly can supply an entry the graph cannot
                // see. Earlier deletions in the same block stand.
                for (node = dead; node != 0; node = node->next) {
                    rec = node->recs;
                    for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
                        if (rec->op == SHC_OP_ASM) {
                            break;
                        }
                        delete_psd_record(rec);
                    }
                    if (i < SHCPEP_NODE_CAPACITY) {
                        break;
                    }
                }
                if (node != 0) {
                    break;
                }
                if (dead->target_labno != 0
#if defined(SHC_SATURN) || defined(SHC_SF3)
                    && !shcpep_dead_ref_kept(dead->target_labno)
#endif
                ) {
                    decrement_label_ref_count(dead->target_labno);
                }
                code = dead->next_block;
                free_node_list(dead);
                dead = code;
            }
            tail->code->next_block = code;
            if (code == 0) {
                break;
            }
        }
        block = try_alloc_zeroed(sizeof(*block));
        if (block == 0) {
            return 0;
        }
        rec = code->recs;
        if (rec->op == SHC_OP_CLABEL || rec->op == SHC_OP_FLABEL) {
            entry = try_alloc_zeroed(sizeof(*entry));
            if (entry == 0) {
                free_flow_block(block);
                return 0;
            }
            block->preds = entry;
        }
        block->code = code;
        block->prev = tail;
        scan_flow_block_records(block, 0);
        tail->next = block;
        tail = block;
        code = code->next_block;
    }
    return 1;
}

char SHC_CDECL link_flow_block_targets_and_preds(void)
{
    shcpep_flow_block *block;
    shcpep_flow_block *target;
    shcpep_node *node;
    shcpep_psd *rec;
    shcpep_flow_edge *edge;
    shcpep_flow_edge *added;
    int i;
    short default_label;
    short labno;

    default_label = 0;
    for (block = g_flow_blocks; block != 0;
         block = next_flow_block_dropping_empty(block)) {
        node = block->code;
        if (block->flags & SHCPEP_FLOW_CASEJMP) {
            while (node != 0) {
                rec = node->recs;
                for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
                    if (rec->op == SHC_OP_CASEJMP) {
                        default_label = (short)rec->linno;
                        break;
                    }
                }
                if (i < SHCPEP_NODE_CAPACITY) {
                    break;
                }
                node = node->next;
            }
        }
        labno = block->code->target_labno;
        if (labno != 0 || default_label != 0) {
            for (target = g_flow_blocks; target != 0; target = target->next) {
                if (default_label != 0 &&
                    target->code->labno == default_label) {
                    added = try_alloc_zeroed(sizeof(*added));
                    if (added == 0) {
                        return 0;
                    }
                    if (target->preds != 0) {
                        added->next = target->preds;
                    }
                    target->preds = added;
                    default_label = 0;
                }
                if (labno != 0 && target->code->labno == labno) {
                    block->target = target;
                    edge = target->preds;
                    if (edge == 0) {
                        added = try_alloc_zeroed(sizeof(*added));
                        if (added == 0) {
                            return 0;
                        }
                        added->block = block;
                        target->preds = added;
                    } else {
                        // The last edge never gets compared. A duplicate
                        // there survives beside the edge we append.
                        while (edge->next != 0) {
                            if (edge->block == block) {
                                break;
                            }
                            edge = edge->next;
                        }
                        if (edge->next == 0) {
                            added = try_alloc_zeroed(sizeof(*added));
                            if (added == 0) {
                                return 0;
                            }
                            added->block = block;
                            edge->next = added;
                        }
                    }
                    labno = 0;
                }
                if (default_label == 0 && labno == 0) {
                    break;
                }
            }
        }
    }
    return 1;
}

shcpep_flow_block *SHC_CDECL
next_flow_block_dropping_empty(shcpep_flow_block *block)
{
    shcpep_flow_block *next;
    shcpep_node *node;
    shcpep_psd *rec;
    int i;
    unsigned char op;

    if (block == 0) {
        return 0;
    }
    do {
        next = block->next;
        if (next == 0) {
            break;
        }
        if (next->code->labno != 0 || next->code->target_labno != 0 ||
            next->flags != 0) {
            break;
        }
        // The originals test next->code before the walk and node after each
        // pass. A for loop changes four of VC6's bytes, in R04 to R13.
        node = next->code;
        if (next->code != 0) {
            do {
                rec = node->recs;
                for (i = 0; i < SHCPEP_NODE_CAPACITY && rec != 0; i++, rec++) {
                    op = rec->op;
                    if (!SHCPEP_FLOW_IGNORED(op)) {
                        return next;
                    }
                }
                node = node->next;
            } while (node != 0);
        }
        if (!unlink_unreferenced_flow_block(next)) {
            break;
        }
        free_flow_block(next);
    } while (block->next != 0);
    return block->next;
}

shcpep_flow_block *SHC_CDECL
prev_flow_block_dropping_empty(shcpep_flow_block *block)
{
    shcpep_flow_block *prev;
    shcpep_node *node;
    shcpep_psd *rec;
    int i;
    unsigned char op;

    if (block == 0 || block->prev == 0) {
        return 0;
    }
    do {
        prev = block->prev;
        if (prev == 0) {
            break;
        }
        if (prev->code->labno != 0 || prev->code->target_labno != 0 ||
            prev->flags != 0) {
            break;
        }
        // The originals test prev->code before the walk and node after each
        // pass. As in next_flow_block_dropping_empty, VC6 in R04 to R13 needs
        // both.
        node = prev->code;
        if (prev->code != 0) {
            do {
                rec = node->recs;
                for (i = 0; i < SHCPEP_NODE_CAPACITY && rec != 0; i++, rec++) {
                    op = rec->op;
                    if (!SHCPEP_FLOW_IGNORED(op)) {
                        return prev;
                    }
                }
                node = node->next;
            } while (node != 0);
        }
        if (!unlink_unreferenced_flow_block(prev)) {
            break;
        }
        free_flow_block(prev);
    } while (block->prev != 0);
    return block->prev;
}
