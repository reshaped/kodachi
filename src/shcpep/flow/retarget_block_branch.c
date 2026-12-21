// Point a block's branch at another label, or delete it.
#include "shcpep_branches.h"
#include "shcpep_flow.h"
#include "shcpep_records.h"

char SHC_CDECL retarget_block_branch(shcpep_flow_block *block,
                                     shcpep_psd *branch_rec, short new_labno,
                                     shcpep_flow_block *new_target)
{
    unsigned char op;
    shcpep_node *code;

    if (block == 0 || (code = block->code) == 0 || code->target_labno == 0) {
        return 0;
    }
    {
        // Using the parameter directly moves code from EDI to EBX
        // under VC4.1 in R10 to R03, and branch_rec from EAX to EBX under VC6
        // in R04 to R13.
        shcpep_psd *branch = branch_rec;
        if (branch == 0) {
            branch = find_block_final_record(code);
        }
        branch_rec = branch;
    }
    op = branch_rec->op;
    if (op != SHC_OP_JUMP && op != SHC_OP_JUMPT && op != SHC_OP_JUMPF &&
        op != SHC_OP_RETURN && op != SHC_OP_BF && op != SHC_OP_BT &&
        op != SHC_OP_BRA && op != SHC_OP_BSR && op != SHC_OP_BT_S &&
        op != SHC_OP_BF_S) {
        return 0;
    }
    if (new_target != 0) {
        if (new_labno != new_target->code->labno) {
            return 0;
        }
    } else if (new_labno != 0) {
        return 0;
    }
    if (unlink_from_target_preds(block) != 0) {
        decrement_label_ref_count(branch_rec->u1.ea1->labels->lab0);
    }
    if (new_labno != 0) {
        branch_rec->u1.ea1->labels->lab0 = new_labno;
    } else {
        delete_psd_record(branch_rec);
        block->flags &= ~SHCPEP_FLOW_NO_FALLTHROUGH;
    }
    code->target_labno = new_labno;
    block->target = new_target;
    return 1;
}
