// A slot filled from a target must take its first eligible instruction.
#include "shcpep_delay.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_state.h"
#if defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

shcpep_psd *SHC_CDECL find_slot_candidate_after_label(shcpep_node *block,
                                                      shcpep_psd *label)
{
    shcpep_psd *rec;
    shcpep_psd *candidate;
    unsigned char op;

    candidate = 0;
    if (label == 0 || block == 0) {
        return 0;
    }
    rec = find_next_psd_record(block, label);
    while (rec != 0 && candidate == 0) {
        op = rec->op;
        // From R26 on, the originals read rec->op again for the DUMMY
        // test. With op there, the function is two bytes shorter under
        // VC4.1, in R26 to R03, and fifteen bytes longer under VC6. In R10,
        // VC4.1 keeps SHCPEP_EXPAND_FLOAT_OPS in EBP only with op. Reading
        // rec->op tests the byte against 0x40 instead.
        if ((op == SHC_OP_ADD && rec->u1.ea1->labels == 0 &&
             SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE &&
             rec->u1.ea1->disp == 0) ||
#if (SHC_VC4 || SHC_VC6) && SHC_RELEASE >= 5026
            rec->op == SHC_OP_DUMMY
#else
            op == SHC_OP_DUMMY
#endif
            || op == SHC_OP_LINE || op == SHC_OP_CTBL || op == SHC_OP_CENT ||
            op == SHC_OP_SWBGN || op == SHC_OP_SWEND) {
            rec = find_next_psd_record(block, rec);
        } else {
            if (op == SHC_OP_JSR || op == SHC_OP_BSR || op == SHC_OP_RTE ||
                op == SHC_OP_CALL || op == SHC_OP_BSRF ||
                SHCPEP_ENDS_NODE(op) || op == SHC_OP_PREF ||
                op == SHC_OP_CASEJMP || op == SHC_OP_ENTER
#if SHC_RELEASE >= 5026
                || op == SHC_OP_EXTLD || op == SHC_OP_EXTST
#endif
            ) {
                break;
            }
            if (op == SHC_OP_MOVI) {
                // track_stack_pointer_travel uses the immediate at the
                // ADD or SUB even if the MOVI carries a label. A label
                // exempts the MOVI from both checks here.
                if (is_movi_feeding_stack_add(block, rec)) {
                    break;
                }
                // The originals test for MOVI again after the call. Without
                // the second test the function is five bytes shorter under
                // VC4.1 and four under VC6.
                if (rec->op == SHC_OP_MOVI && rec->u1.ea1->labels == 0 &&
                    find_next_psd_record(block, rec) == 0
#if defined(SHC_SF3)
                    && !shcpep_terminal_literal_exit(block, rec)
#endif
                ) {
                    break;
                }
            }
#if SHC_RELEASE == 5010
            if (SHCPEP_R10_BARRIER(rec)) {
                break;
            }
            // SHCASM expands these operations to at least 30 bytes.
            // A slot holds one instruction.
            if ((g_driver_info->extra_assembler & SHCPEP_EXPAND_FLOAT_OPS) &&
                (rec->op == SHC_OP_FADD || rec->op == SHC_OP_FSUB ||
                 rec->op == SHC_OP_FMUL || rec->op == SHC_OP_FDIV)) {
                break;
            }
#endif
            candidate = rec;
        }
    }
    return candidate;
}
