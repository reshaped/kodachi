// MOVT copies T into a register. Testing that copy for zero reverses T.
#include "shcpep_records.h"
#include "shcpep_reorder.h"

#if SHC_RELEASE >= 5031
void SHC_CDECL fold_movt_test_branch(shcpep_flow_block *block, shcpep_psd *movt,
                                     int i)
{
    shcpep_node *node;
    shcpep_psd *rec;
    signed char reg;
    shcpep_psd *test;
    unsigned char op;

    reg = movt->u1.ea1->base;
    rec = movt + 1;
    i++;
    if (block->next == 0 || block->next->preds != 0) {
        return;
    }
    test = 0;
    for (node = block->code; node != 0;) {
        for (; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            op = rec->op;
            if (SHCPEP_FLOW_IGNORED(op)) {
                continue;
            }
            if (test == 0 && op == SHC_OP_TST && !is_record_volatile(rec) &&
                SHC_EA_MODE(rec->u1.ea1) == SHC_EA_REG &&
                SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG &&
                rec->u1.ea1->base == reg && rec->u2.ea2->base == reg) {
                test = rec;
                continue;
            }
            if (test == 0) {
                return;
            }
            // The originals read rec->op again for the two jumps. With op the
            // function is 12 bytes longer under VC4.1, and 53 of VC6's 212
            // bytes differ.
            if (rec->op == SHC_OP_JUMPT) {
                delete_psd_record(test);
                rec->op = SHC_OP_JUMPF;
            } else if (rec->op == SHC_OP_JUMPF) {
                delete_psd_record(test);
                rec->op = SHC_OP_JUMPT;
            }
            return;
        }
        i = 0;
        node = node->next;
#if SHC_VC4 || SHC_VC6
        // VC4.1 and VC6 form the next record address before the null
        // test in R32 to R13. A guard adds an extra branch. Integer addition
        // avoids member access through null.
        rec = (shcpep_psd *)((unsigned long)node +
                             SHC_OFFSETOF(shcpep_node, recs));
#else
        if (node == 0) {
            break;
        }
        rec = node->recs;
#endif
    }
}
#endif
