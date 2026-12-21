// The backward search stops at the first slot of the head node.
#include "shcpep_delay.h"
#include "shcpep_records.h"

#define IS_MARKER(op)                                                          \
    ((op) == SHC_OP_CASEJMP || (op) == SHC_OP_LINE || (op) == SHC_OP_DUMMY ||  \
     (op) == SHC_OP_CTBL || (op) == SHC_OP_CENT || (op) == SHC_OP_SWBGN ||     \
     (op) == SHC_OP_SWEND)

#define IS_LABEL_OR_ENTER(op)                                                  \
    ((op) == SHC_OP_ENTER || ((op) >= SHC_OP_LABEL && (op) <= SHC_OP_FLABEL))
#define IS_CALL(op)                                                            \
    ((op) == SHC_OP_JSR || (op) == SHC_OP_BSR || (op) == SHC_OP_CALL ||        \
     (op) == SHC_OP_BSRF)

shcpep_psd *SHC_CDECL find_previous_slot_candidate(shcpep_node *block,
                                                   shcpep_psd *rec)
{
    shcpep_psd *first;

    first = block->recs;
    while (rec != 0 && first != rec) {
        if ((rec->op == SHC_OP_ADD && rec->u1.ea1->labels == 0 &&
             SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE &&
             rec->u1.ea1->disp == 0) ||
            IS_MARKER(rec->op) || IS_LABEL_OR_ENTER(rec->op)) {
            rec = find_previous_psd_record(block, rec);
        } else {
            if (IS_CALL(rec->op)
#if SHC_RELEASE == 5010
                || SHCPEP_R10_BARRIER(rec)
#endif
            ) {
                rec = 0;
            }
            break;
        }
    }
    // The first slot reaches this test without the ADD #0 test.
    if (rec != 0) {
        if (IS_MARKER(rec->op) || IS_CALL(rec->op) || IS_LABEL_OR_ENTER(rec->op)
#if SHC_RELEASE == 5010
            || SHCPEP_R10_BARRIER(rec)
#endif
        ) {
            rec = 0;
        }
    }
    return rec;
}
