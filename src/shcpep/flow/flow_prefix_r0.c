// A prefix already executed on the incoming path can leave both
// register values and an immediate in R0 available to the target.
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_records.h"

#include "shcpep_registers.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

char SHC_CDECL match_leading_records(shcpep_node *target_code,
                                     shcpep_psd *target_start,
                                     shcpep_node *pred_code,
                                     shcpep_psd **out_ends)
{
    shcpep_psd *rec;
    int i;
    char match;
    unsigned char op;

    match = SHCPEP_NO_PREFIX;
    while (pred_code != 0) {
        rec = pred_code->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            op = rec->op;
            if (op == SHC_OP_DUMMY || op == SHC_OP_BBGN || op == SHC_OP_BEND ||
                op == SHC_OP_LINE) {
                continue;
            }
            match = match_common_record_run(target_code, target_start,
                                            pred_code, rec, out_ends);
            if (match != SHCPEP_NO_PREFIX) {
                if (REG_MASK_INTERSECT(g_common_use_mask, g_common_def_mask)) {
                    return SHCPEP_PREFIX_DEPENDENCE;
                }
                break;
            }
        }
        if (i < SHCPEP_NODE_CAPACITY) {
            break;
        }
        pred_code = pred_code->next;
    }
    return match;
}

// Each walk starts with a single constant. A visited block need not
// be entered again. A different write of R0 blocks the path, as does
// an R10 barrier in any block the walk scans.
#define R0_VISITED 1
#define R0_BLOCKED 2
// A predecessor cleaned at a join still needs a visit to its successors.
#define R0_PRED_CLEANED 4
#define R0_PRED_LIMIT 10

#define FINAL_UNLABELED_LOAD(node, rec)                                        \
    ((rec)->op == SHC_OP_MOVI && (rec)->u1.ea1->labels == 0 &&                 \
     find_next_psd_record(node, rec) == 0)

void SHC_CDECL delete_repeated_r0_constant_loads(shcpep_flow_block *block)
{
    int i;
    shcpep_node *node;
    shcpep_psd *rec;
    shcpep_psd *load;
    shcpep_flow_block *walk;
    unsigned int defs[2];
    unsigned int uses[2];
    unsigned char op;
    char changed;

    changed = 0;
    if (block == 0) {
        return;
    }
    load = 0;
    node = block->code;
    while (node != 0) {
        rec = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            op = rec->op;
            if (SHCPEP_FLOW_SKIP(op)) {
                continue;
            }
            if (load != 0) {
#if SHC_RELEASE == 5010
                if (SHCPEP_R10_BARRIER(rec)) {
                    load = 0;
                }
#endif
                if (op == SHC_OP_MOVI && rec->u2.ea2->base == SHC_REG_R0) {
#if SHC_RELEASE == 5010 && !defined(_MSC_VER)
                    // A MOVI of width code 3 is itself a barrier.
                    // R10 then reads load->u1 through a null pointer.
                    if (load == 0) {
                        continue;
                    }
#endif
                    if (operands_equal(rec->u1.ea1, load->u1.ea1) &&
                        !is_movi_feeding_stack_add(node, rec) &&
                        !FINAL_UNLABELED_LOAD(node, rec) &&
                        !is_record_volatile(rec)) {
                        delete_psd_record(rec);
                        changed = 1;
                    } else {
                        load = rec;
                    }
                } else {
                    compute_record_register_use_def(rec, uses, defs);
                    if (SHCPEP_HAS_R0(defs)) {
                        load = 0;
                    }
                }
            } else if (op == SHC_OP_MOVI && rec->u2.ea2->base == SHC_REG_R0) {
                load = rec;
            }
        }
        node = node->next;
    }
    if (load != 0) {
        if (changed == 1) {
            scan_flow_block_records(block, 1);
        }
        block->visit_flags |= R0_VISITED;
        propagate_r0_constant_to_successors(block, block, load);
        for (walk = g_flow_blocks; walk != 0; walk = walk->next) {
            // VC4.1 in R10 to R03 clears the three flags in three stores, as
            // the originals do. One mask makes the function 17 bytes
            // shorter. VC6 builds either.
            walk->visit_flags &= ~R0_VISITED;
            walk->visit_flags &= ~R0_BLOCKED;
            walk->visit_flags &= ~R0_PRED_CLEANED;
        }
    }
}

// defs is a local array. Checking its address in the successor walk
// puts the node in EDI instead of ESI in VC4.1's R28 build.
#if SHC_VC4 && SHC_RELEASE == 5028
#define LOCAL_WRITES_R0(defs) ((defs)[0] & g_reg_mask_table[SHC_REG_R0])
#else
#define LOCAL_WRITES_R0 SHCPEP_HAS_R0
#endif

void SHC_CDECL propagate_r0_constant_to_successors(shcpep_flow_block *origin,
                                                   shcpep_flow_block *cur,
                                                   shcpep_psd *movi_rec)
{
    // With the declarations in the last arm, VC4.1 walks the first
    // node chain in ESI instead of EDI in R26. In R28 the second
    // predecessor scan takes EDI instead of ESI.
#if SHC_VC4 && SHC_RELEASE == 5026
    int i;
    shcpep_node *node;
    shcpep_psd *rec;
    shcpep_flow_block *succ;
#elif SHC_VC4 && SHC_RELEASE == 5028
    shcpep_flow_block *succ;
    shcpep_psd *rec;
    int i;
#else
    shcpep_node *node;
    shcpep_psd *rec;
    int i;
#endif
    shcpep_flow_edge *preds;
    shcpep_node *pending_node;
    shcpep_psd *pending;
    shcpep_flow_block *paths[R0_PRED_LIMIT];
    unsigned int uses[2];
    unsigned int defs[2];
#if !SHC_VC4 || (SHC_RELEASE != 5026 && SHC_RELEASE != 5028)
    shcpep_flow_block *succ;
#endif
    int index;
    int count;
    char changed;
#if SHC_VC4 && SHC_RELEASE == 5028
    shcpep_node *node;
#endif
    char blocked;

    if (origin == 0 || cur == 0 || movi_rec == 0) {
        return;
    }
#if defined(SHC_SATURN) || defined(SHC_SF3)
    if (shcpep_r0_forget() >= 2 ||
        (shcpep_r0_forget() == 1 && shcpep_block_is_conditional(cur))) {
        return;
    }
#endif
    if ((cur->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0) {
        succ = cur->next;
    } else {
        succ = cur->target;
    }
    while (succ != 0) {
        changed = 0;
        blocked = 0;
#if !defined(_MSC_VER)
        // Both pointers are set together. Only pending guards the
        // read of pending_node, which some host compilers miss.
        pending_node = 0;
#endif
        pending = 0;
        if (succ->visit_flags & R0_VISITED) {
            goto next_successor;
        }
        if (succ->visit_flags & R0_PRED_CLEANED) {
            succ->visit_flags |= R0_VISITED;
            propagate_r0_constant_to_successors(origin, succ, movi_rec);
            goto next_successor;
        }
        // An edge with no source admits a path we cannot check.
        preds = succ->preds;
        if (preds != 0 && preds->block == 0) {
            goto next_successor;
        }
        if (preds != 0 && preds->block == cur && preds->next == 0 &&
            ((succ->prev->flags & SHCPEP_FLOW_NO_FALLTHROUGH) ||
             succ->prev == cur)) {
            preds = 0;
        }

        // R10 checks for barriers inside this scan. FRCHG alone
        // between the two loads stops deletion in one block. In a
        // block of its own it writes no R0, so the walk passes it.
        //
        // At a join, defer the first equal load until every incoming
        // path is known. The deferred load makes later ones redundant
        // even if an incoming path carries a different constant.
        if (SHCPEP_HAS_R0(succ->defs)) {
            for (node = succ->code; node != 0; node = node->next) {
                rec = node->recs;
                for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
#if SHC_RELEASE == 5010
                    if (SHCPEP_R10_BARRIER(rec)) {
                        break;
                    }
#endif
                    if (SHCPEP_FLOW_SKIP(rec->op)) {
                        continue;
                    }
                    if (rec->op == SHC_OP_MOVI &&
                        rec->u2.ea2->base == SHC_REG_R0) {
                        if (!operands_equal(rec->u1.ea1, movi_rec->u1.ea1)) {
                            break;
                        }
                        if (!is_record_volatile(rec) &&
                            !is_movi_feeding_stack_add(node, rec) &&
                            !FINAL_UNLABELED_LOAD(node, rec) &&
                            (pending != 0 || preds == 0)) {
                            delete_psd_record(rec);
                            changed = 1;
                        } else {
                            pending = rec;
                            pending_node = node;
                        }
                    } else {
                        compute_record_register_use_def(rec, uses, defs);
                        if (LOCAL_WRITES_R0(defs)) {
                            break;
                        }
                    }
                }
                if (i < SHCPEP_NODE_CAPACITY) {
                    succ->visit_flags |= R0_BLOCKED;
                    break;
                }
            }
        }
        count = 0;
        if (preds != 0) {
            count = collect_pred_blocks_back_to_origin(origin, succ, paths,
                                                       R0_PRED_LIMIT);
            // Zero means no intervening block. Keep pending then too.
            // Only -1 stops the walk beyond this successor.
            if (count <= 0) {
                goto finish_successor;
            }
            for (index = 0; index < count; index++) {
                if (paths[index]->visit_flags & R0_BLOCKED) {
                    blocked = 1;
                    break;
                }
#if defined(SHC_SATURN) || defined(SHC_SF3)
                if (shcpep_r0_forget() == 1 &&
                    shcpep_block_is_conditional(paths[index])) {
                    blocked = 1;
                    break;
                }
#endif
                if ((paths[index]->visit_flags & R0_VISITED) ||
                    (paths[index]->visit_flags & R0_PRED_CLEANED)) {
                    continue;
                }
                if (!SHCPEP_HAS_R0(paths[index]->defs)) {
                    continue;
                }
                for (node = paths[index]->code; node != 0; node = node->next) {
                    rec = node->recs;
                    for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
#if SHC_RELEASE == 5010
                        if (SHCPEP_R10_BARRIER(rec)) {
                            break;
                        }
#endif
                        if (rec->op == SHC_OP_MOVI &&
                            rec->u2.ea2->base == SHC_REG_R0 &&
                            operands_equal(rec->u1.ea1, movi_rec->u1.ea1)) {
                            continue;
                        }
                        compute_record_register_use_def(rec, uses, defs);
                        if (LOCAL_WRITES_R0(defs)) {
                            break;
                        }
                    }
                    if (i < SHCPEP_NODE_CAPACITY) {
                        blocked = 1;
                        paths[index]->visit_flags |= R0_BLOCKED;
                        break;
                    }
                }
            }
            if (blocked != 0) {
                goto finish_successor;
            }
            // All the intervening writes load this same value.
            for (index = 0; index < count; index++) {
                if ((paths[index]->visit_flags & R0_VISITED) ||
                    (paths[index]->visit_flags & R0_PRED_CLEANED)) {
                    continue;
                }
                if (!SHCPEP_HAS_R0(paths[index]->defs)) {
                    continue;
                }
                for (node = paths[index]->code; node != 0; node = node->next) {
                    rec = node->recs;
                    for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
                        if (rec->op == SHC_OP_MOVI &&
                            rec->u2.ea2->base == SHC_REG_R0 &&
                            operands_equal(rec->u1.ea1, movi_rec->u1.ea1) &&
                            !is_movi_feeding_stack_add(node, rec) &&
                            !FINAL_UNLABELED_LOAD(node, rec) &&
                            !is_record_volatile(rec)) {
                            delete_psd_record(rec);
                        }
                    }
                }
                scan_flow_block_records(paths[index], 1);
                paths[index]->visit_flags |= R0_PRED_CLEANED;
            }
            if (pending != 0 && !is_record_volatile(pending) &&
                !is_movi_feeding_stack_add(pending_node, pending) &&
                !FINAL_UNLABELED_LOAD(pending_node, pending)) {
                delete_psd_record(pending);
                changed = 1;
            }
        }
    finish_successor:
        if (changed == 1) {
            scan_flow_block_records(succ, 1);
        }
        succ->visit_flags |= R0_VISITED;
        if ((succ->visit_flags & R0_BLOCKED) == 0 && count != -1 &&
            blocked == 0) {
            propagate_r0_constant_to_successors(origin, succ, movi_rec);
        }
    next_successor:
        if (succ == cur->target) {
            break;
        }
        succ = cur->target;
    }
}
