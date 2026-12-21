// The first write decides whether the old value can be discarded.
// R10 builds this scan after its queries in r10/overwrite_scan.c.
// VC4.1 sees the names in reg_liveness.c as well.
#include "shcpep_literals.h"
#include "shcpep_registers.h"

shcpep_psd *SHC_CDECL find_register_overwrite(shcpep_node *node,
                                              shcpep_psd *rec, signed char reg,
                                              signed char check_call_write,
                                              char *stopped)
{
    char effect;

    if (stopped != 0) {
        *stopped = 1;
    }
    while (rec != 0) {
#if SHC_RELEASE == 5010
        if (SHCPEP_R10_BARRIER(rec)) {
            rec = 0;
            break;
        }
#endif
        if (rec->op == SHC_OP_TRAPA) {
            rec = 0;
            break;
        }
        if (record_changes_register(rec, reg)) {
            if (psd_overwrites_register(rec, reg)) {
                break;
            }
            rec = 0;
            break;
        }
        if (rec->op == SHC_OP_CALL || rec->op == SHC_OP_JSR ||
            rec->op == SHC_OP_BSR || rec->op == SHC_OP_BSRF) {
            if (!psd_overwrites_register(rec, reg)) {
                rec = 0;
                break;
            }

            effect = call_register_effect(rec, reg, check_call_write);
            if (effect == 1) {
                break;
            }
            if (effect == -1) {
                rec = 0;
                break;
            }
        }
        rec = find_next_psd_record(node, rec);
        if (rec == 0 && stopped != 0) {
            *stopped = 0;
        }
    }
    return rec;
}
