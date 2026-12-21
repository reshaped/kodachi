// Replace the two arms that materialize T's value with one MOVT.
#include "shcpep_flow.h"
#include "shcpep_records.h"

#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031

void SHC_CDECL fold_conditional_skip(shcpep_flow_block *block,
                                     shcpep_psd *branch)
{
    shcpep_node *node;
    shcpep_flow_block *fall;
    shcpep_flow_block *taken;
    shcpep_psd *test;
    // VC4.1 in R10 assigns the loop counter a different register
    // when it follows load. The source coordinates below follow
    // the order of the stores at the replacement.
#if SHC_VC4 && SHC_RELEASE == 5010
    int i;
#endif
    shcpep_psd *load;
    shcpep_psd *rec;
    short filno;
#if (SHC_VC4 && SHC_RELEASE == 5103) || SHC_VC6
    int expno;
    unsigned short linno;
#else
    unsigned short linno;
    int expno;
#endif
    signed char reg;
    shcpep_psd *join;
    unsigned char op;
#if !SHC_VC4 || SHC_RELEASE != 5010
    int i;
#endif

    reg = -1;
    fall = block->next;
    if (fall == 0 || fall->preds != 0) {
        return;
    }
    taken = fall->next;
    if (taken != block->target || taken == 0 || taken->target != 0 ||
        (fall->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0 || fall->target == 0 ||
        taken->next != fall->target || taken->preds == 0 ||
        taken->preds->block != block || taken->preds->next != 0) {
        return;
    }
    for (node = fall->code; node != 0; node = node->next) {
        rec = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            op = rec->op;
            if (SHCPEP_FLOW_IGNORED(op)) {
                continue;
            }
            if (reg == -1 && op == SHC_OP_MOVI && !is_record_volatile(rec) &&
                SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE &&
                rec->u1.ea1->labels == 0 &&
                SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG) {
                if ((branch->op == SHC_OP_JUMPT && rec->u1.ea1->disp == 0) ||
                    (branch->op == SHC_OP_JUMPF && rec->u1.ea1->disp == 1)) {
                    reg = rec->u2.ea2->base;
                }
                // Even a MOVI of an unrelated constant passes here.
                continue;
            }
            // The originals read rec->op again here. With op, the function
            // is 9 to 11 bytes shorter under VC4.1. Under VC6, 610 of its 938
            // bytes differ.
            if (reg == -1 ||
                (rec->op != SHC_OP_JUMP && rec->op != SHC_OP_RETURN)) {
                return;
            }
            goto check_taken;
        }
    }
    return;

check_taken:
    load = 0;
    for (node = taken->code; node != 0; node = node->next) {
        rec = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            op = rec->op;
            if (SHCPEP_FLOW_SKIP(op)) {
                continue;
            }
            if (op != SHC_OP_MOVI || is_record_volatile(rec) ||
                SHC_EA_MODE(rec->u1.ea1) != SHC_EA_IMMEDIATE ||
                rec->u1.ea1->labels != 0 ||
                SHC_EA_MODE(rec->u2.ea2) != SHC_EA_REG ||
                !((branch->op == SHC_OP_JUMPT && rec->u1.ea1->disp == 1) ||
                  (branch->op == SHC_OP_JUMPF && rec->u1.ea1->disp == 0)) ||
                reg != rec->u2.ea2->base) {
                return;
            }
            load = rec;
        }
    }
    if (load == 0) {
        return;
    }
    filno = branch->filno;
    linno = branch->linno;
    expno = branch->expno;
    (void)retarget_block_branch(block, branch, 0, 0);
    branch->op = SHC_OP_MOVT;
    branch->flg = SHC_SIZE_LONG;
    branch->misc = 0;
    branch->tmp = SHCPEP_NO_TMP;
    // Both VC4.1 and VC6 keep the order of the stores below.
#if SHC_VC6
    branch->sp_travel = 0;
    branch->expno = expno;
    branch->filno = filno;
    branch->linno = linno;
#elif SHC_VC4 && SHC_RELEASE == 5103
    branch->sp_travel = 0;
    branch->filno = filno;
    branch->expno = expno;
    branch->linno = linno;
#else
    branch->filno = filno;
    branch->linno = linno;
    branch->expno = expno;
    branch->sp_travel = 0;
#endif
    if (branch->u1.ea1 != 0) {
        free_ea(branch->u1.ea1);
    }
    // The destination operand now belongs to the MOVT.
    branch->u1.ea1 = load->u2.ea2;
    load->u2.ea2 = 0;
    if (branch->u2.ea2 != 0) {
        free_ea(branch->u2.ea2);
        branch->u2.ea2 = 0;
    }
    scan_flow_block_records(block, 1);
    unlink_unreferenced_flow_block(fall);
    free_flow_block(fall);
    unlink_unreferenced_flow_block(taken);
    free_flow_block(taken);

    // With no other way in, testing Rn against itself just reverses T.
    if (block->next == 0 || block->next->preds != 0) {
        return;
    }
    test = 0;
    for (node = block->next->code; node != 0; node = node->next) {
        join = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, join++) {
            op = join->op;
            if (SHCPEP_FLOW_IGNORED(op)) {
                continue;
            }
            if (test == 0 && op == SHC_OP_TST && !is_record_volatile(join) &&
                SHC_EA_MODE(join->u1.ea1) == SHC_EA_REG &&
                SHC_EA_MODE(join->u2.ea2) == SHC_EA_REG &&
                join->u1.ea1->base == reg && join->u2.ea2->base == reg) {
                test = join;
                continue;
            }
            if (test == 0) {
                return;
            }
            // The originals read join->op again here too. With op, the
            // function is 16 to 18 bytes shorter under VC4.1. Under VC6, 88 of
            // its 938 bytes differ.
            if (join->op == SHC_OP_JUMPT) {
                delete_psd_record(test);
                join->op = SHC_OP_JUMPF;
            } else if (join->op == SHC_OP_JUMPF) {
                delete_psd_record(test);
                join->op = SHC_OP_JUMPT;
            }
            return;
        }
    }
}
#endif
