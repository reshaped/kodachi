// Drops the PSD records that control can't reach.
#include "shcgen_addr.h"
#include "shcgen_psd.h"
#include "shcgen_request.h"

// g_op_reachability_class's classes of a PSD op. A REACH_TERMINATOR record,
// such as JUMP or RETURN, makes the records after it unreachable. A
// REACH_LABEL record ends that. REACH_KEEP records, such as LINE, BBGN and the
// case tables, stay where unreachable. A record of any other class, such as an
// instruction, becomes a DUMMY there.
#define REACH_INVALID 0
#define REACH_KEEP 1
#define REACH_LABEL 2
#define REACH_TERMINATOR 3

void SHC_CDECL delete_unreachable_record(shcgen_psd *rec)
{
    int reach_class;

    reach_class = (int)g_op_reachability_class[rec->op];
    if (reach_class == REACH_INVALID) {
        report_compiler_message(0, 0, SHCGEN_MSG_UNKNOWN_OPCODE, 0, 0);
    }
    if (g_in_unreachable_code == 1) {
        if (reach_class == REACH_LABEL) {
            g_in_unreachable_code = 0;
        } else if (reach_class != REACH_KEEP) {
            if (rec->first.operand != 0) {
                free_ea(rec->first.operand);
            }
            if (rec->second.operand != 0) {
                free_ea(rec->second.operand);
            }
            rec->op = SHC_OP_DUMMY;
            rec->flg = 0;
            rec->misc = 0;
            rec->tmp = 0;
            rec->sptravel = 0;
            rec->serial = 0;
            rec->filno = 0;
            rec->linno = 0;
            rec->second.operand = 0;
            rec->first.operand = 0;
        }
    } else if (reach_class == REACH_TERMINATOR) {
        g_in_unreachable_code = 1;
    }
}
