// MOV Rm,Rn followed by NEG Rn,Rn takes one instruction as NEG Rm,Rn.
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_reorder.h"

void SHC_CDECL fold_register_move_into_unary_op(shcpep_node *node)
{
    shcpep_psd *move;
    shcpep_psd *op;
    signed char reg;

    move = node->recs;
    for (op = find_next_psd_record(node, move); op != 0;
         op = find_next_psd_record(node, move)) {
#if SHC_RELEASE == 5010
        if (SHCPEP_R10_BARRIER(op)) {
            break;
        }
#endif
        if ((op->op == SHC_OP_EXTU || op->op == SHC_OP_EXTS ||
             op->op == SHC_OP_NOT || op->op == SHC_OP_NEG) &&
            SHC_EA_MODE(op->u1.ea1) == SHC_EA_REG &&
            SHC_EA_MODE(op->u2.ea2) == SHC_EA_REG) {
            reg = op->u1.ea1->base;
            if (reg == op->u2.ea2->base && move->op == SHC_OP_MOV &&
                SHC_EA_MODE(move->u1.ea1) == SHC_EA_REG &&
                SHC_EA_MODE(move->u2.ea2) == SHC_EA_REG &&
                move->u2.ea2->base == reg) {
                op->u1.ea1->base = move->u1.ea1->base;
                delete_psd_record(move);
            }
        }
        move = op;
    }
}
