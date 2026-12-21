// R10's register_scan.c places record_changes_register first.
// Its names affect which registers VC4.1 gives the two cursors
// in no_use_after_register_clobbered.
#include "shcpep_literals.h"
#include "shcpep_registers.h"

char SHC_CDECL rename_register_until_redefined(shcpep_psd *rec,
                                               signed char old_reg,
                                               signed char new_reg)
{
    char redefined;

    redefined = 0;
    if (record_changes_register(rec, old_reg)) {
        // VC4.1 in R10 to R03 tests operand one separately. A single test for
        // operand two shortens R26 by 39 bytes.
        switch (g_op_dest_operand[rec->op]) {
        case 1:
            redefined = 1;
            break;
        case 2:
            // The instruction reads operand one before replacing two.
            if (rec->u1.ea1 != 0 && operand_uses_register(rec, old_reg, 1) &&
                rec->u1.ea1->base == old_reg) {
                rec->u1.ea1->base = new_reg;
            }
            redefined = 1;
            break;
        default:
            redefined = 1;
            break;
        }
    } else {
        if (rec->u1.ea1 != 0 && operand_uses_register(rec, old_reg, 1) &&
            rec->u1.ea1->base == old_reg) {
            rec->u1.ea1->base = new_reg;
        }
        if (rec->u2.ea2 != 0 && operand_uses_register(rec, old_reg, 2) &&
            rec->u2.ea2->base == old_reg) {
            rec->u2.ea2->base = new_reg;
        }
    }
    return redefined;
}

char SHC_CDECL no_use_after_register_clobbered(shcpep_node *node,
                                               shcpep_psd *rec,
                                               signed char copy_reg,
                                               signed char source_reg)
{
    shcpep_psd *later;
    int referenced;
    char safe;

    referenced = 0;
    safe = 0;
    while (rec != 0) {
#if SHC_RELEASE == 5010
        if (SHCPEP_R10_BARRIER(rec)) {
            return 0;
        }
#endif
        if (record_changes_register(rec, source_reg) ||
            call_register_effect(rec, source_reg, 0)) {
            later = find_next_psd_record(node, rec);
            while (later != 0) {
#if SHC_RELEASE == 5010
                // R10 repeats the test of rec here. Only the outer
                // loop advances the barrier check.
                if (SHCPEP_R10_BARRIER(rec)) {
                    return 0;
                }
#endif
                if ((later->u1.ea1 != 0 &&
                     operand_uses_register(later, copy_reg, 1)) ||
                    (later->u2.ea2 != 0 &&
                     operand_uses_register(later, copy_reg, 2))) {
                    referenced = 1;
                    break;
                }
                later = find_next_psd_record(node, later);
            }
        }
        if (referenced == 1) {
            break;
        }
        rec = find_next_psd_record(node, rec);
    }
    if (!referenced) {
        safe = 1;
    }
    return safe;
}
