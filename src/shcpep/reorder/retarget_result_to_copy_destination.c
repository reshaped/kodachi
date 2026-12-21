// Eliminate the temporary between a result and its first use.
#include "shcpep_literals.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"

// R10 keeps copy in EDI. A local node gives it ESI with VC4.1,
// as in the later VC4.1 releases.
#if SHC_VC4 && SHC_RELEASE == 5010
void SHC_CDECL retarget_result_to_copy_destination(shcpep_node *node)
#else
void SHC_CDECL retarget_result_to_copy_destination(shcpep_node *first)
#endif
{
    shcpep_psd *producer;
    signed char temp;
    shcpep_psd *copy;
    shcpep_psd *overwrite;
    int index;
    signed char dest;
#if !SHC_VC4 || SHC_RELEASE != 5010
    shcpep_node *node;

    node = first;
#endif
    while (node != 0) {
        producer = node->recs;
        for (index = 0; index < SHCPEP_NODE_CAPACITY; index++, producer++) {
            if ((producer->op != SHC_OP_MOV_LOC &&
                 producer->op != SHC_OP_MOVI && producer->op != SHC_OP_MOV &&
                 producer->op != SHC_OP_FMOV && producer->op != SHC_OP_EXTS &&
                 producer->op != SHC_OP_EXTU) ||
                SHC_EA_MODE(producer->u2.ea2) != SHC_EA_REG) {
                continue;
            }
            temp = producer->u2.ea2->base;
            if (producer->op == SHC_OP_MOV && temp == SHC_REG_R0 &&
                SHCPEP_MOV_FIXES_R0(producer)) {
                continue;
            }
            copy = find_next_psd_record(node, producer);
            overwrite = find_register_overwrite(node, copy, temp, 0, 0);
            if (overwrite == 0 || copy == overwrite) {
                continue;
            }
            while (copy != overwrite) {
#if SHC_RELEASE == 5010
                if (SHCPEP_R10_BARRIER(copy)) {
                    break;
                }
#endif
                if ((copy->op == SHC_OP_MOV || copy->op == SHC_OP_FMOV ||
                     ((copy->flg & SHC_SIZE_MASK) ==
                          (producer->flg & SHC_SIZE_MASK) &&
                      ((copy->op == SHC_OP_EXTS &&
                        producer->op != SHC_OP_EXTU) ||
                       (copy->op == SHC_OP_EXTU &&
                        producer->op == SHC_OP_EXTU)))) &&
                    SHC_EA_MODE(copy->u1.ea1) == SHC_EA_REG &&
                    SHC_EA_MODE(copy->u2.ea2) == SHC_EA_REG &&
                    copy->u1.ea1->base == temp) {
                    dest = copy->u2.ea2->base;
                    // Both intervals include the source of the last
                    // instruction, which it reads before the write.
                    if (!register_referenced_between(node, producer, copy,
                                                     dest) &&
                        !register_referenced_between(node, copy, overwrite,
                                                     temp)) {
                        if (producer->op == SHC_OP_MOV &&
                            SHC_EA_MODE(producer->u1.ea1) == SHC_EA_REG &&
                            producer->u1.ea1->base == dest) {
                            delete_psd_record(producer);
                        } else {
                            producer->u2.ea2->base = dest;
                        }
                        delete_psd_record(copy);
                    }
                    break;
                }
                if (operand_uses_register(copy, temp, 1) ||
                    operand_uses_register(copy, temp, 2) ||
                    record_changes_register(copy, temp) ||
                    SHCPEP_MOVE_CALL(copy->op)) {
                    break;
                }
                copy = find_next_psd_record(node, copy);
            }
        }
        node = node->next;
    }
}
