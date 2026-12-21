// Drop the reference counts of the labels in a record's first operand.
#include "shcpep_crt.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

void SHC_CDECL release_label_refs_of_record(shcpep_psd *rec, int mode)
{
    shcpep_label_ref *ref;

    if ((g_stage_flags & SHCPEP_TRACE_LABELS) != 0) {
        stock_printf(g_fmt_rel_labref_start);
    }
    if (rec == 0 || rec->op == SHC_OP_DUMMY) {
        return;
    }
    if ((mode == SHCPEP_RELEASE_BRANCHES &&
         (rec->op == SHC_OP_JUMP || rec->op == SHC_OP_JUMPT ||
          rec->op == SHC_OP_JUMPF)) ||
        (mode == SHCPEP_RELEASE_JUMP && rec->op == SHC_OP_JUMP) ||
        mode == SHCPEP_RELEASE_ANY) {
        if (rec->u1.ea1 == 0 || rec->u1.ea1->labels == 0 ||
            rec->u1.ea1->labels->lab0 == 0) {
            return;
        }
        for (ref = rec->u1.ea1->labels; ref != 0; ref = ref->next) {
            decrement_label_ref_count(ref->lab0);
            if (ref->lab1 != 0) {
                // VC4.1 in R10 to R03 extends the second label into ECX.
                // Passing ref->lab1 directly extends it in EAX.
                short secondary = ref->lab1;
                decrement_label_ref_count(secondary);
            }
        }
    }
}
