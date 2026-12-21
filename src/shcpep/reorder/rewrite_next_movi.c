// Visit the last load first while its predecessor is still a MOVI.
#include "shcpep_literals.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_reorder.h"

void SHC_CDECL rewrite_next_movi_of_register(shcpep_node *node, shcpep_psd *rec)
{
    shcpep_psd *next;
    signed char reg;
    unsigned char changed;

    reg = rec->u2.ea2->base;
    changed = 0;
    for (next = find_next_psd_record(node, rec); next != 0;
         next = find_next_psd_record(node, next)) {
#if SHC_RELEASE == 5010
        if (SHCPEP_R10_BARRIER(next)) {
            return;
        }
#endif
        if (next->op == SHC_OP_MOVI && reg == next->u2.ea2->base) {
            rewrite_next_movi_of_register(node, next);
            // The recursive call only changes later records. All the
            // originals still retest the opcode after the call.
            if (!changed && !is_movi_feeding_stack_add(node, next) &&
                (next->op != SHC_OP_MOVI || next->u1.ea1->labels != 0 ||
                 find_next_psd_record(node, next) != 0)) {
                rewrite_movi_from_previous_value(rec, next);
            }
            return;
        }
        // VC4.1 in R26 to R03 keeps node in EBP and the widened register in ESI
        // or EDI. Passing reg to both calls moves node to ESI and the register
        // to EBP.
        {
            int regno = reg;
            changed |= (unsigned char)record_changes_register(next, regno);
            if (SHCPEP_MOVE_CALL(next->op)) {
                changed |= (unsigned char)call_register_effect(next, regno, 0);
            }
        }
    }
}
