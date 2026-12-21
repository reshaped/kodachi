// A block of labels shares the address of the following code. The
// branch passes use its last label when setting alias_labno.
#include "shcpep_literals.h"
#include "shcpep_records.h"

shcpep_symbol *SHC_CDECL find_label_symbol_of_label_only_block(shcpep_node *blk)
{
    shcpep_symbol *last;
    // VC4.1's R26 recipe keeps the node in a local. Using blk itself
    // puts the node in ESI and the slot in EBX. VC6 in R04 to R13 adds a MOV
    // for the local.
#if SHC_VC4 && SHC_RELEASE == 5026
    int slot;
    shcpep_node *node;
    shcpep_psd *rec;
#else
    shcpep_psd *rec;
    int slot;
#endif
    unsigned char op;

    last = 0;
#if SHC_VC4 && SHC_RELEASE == 5026
    for (node = blk; node != 0; node = node->next) {
        rec = node->recs;
#else
    for (; blk != 0; blk = blk->next) {
        rec = blk->recs;
#endif
        for (slot = 0; slot < SHCPEP_NODE_CAPACITY && rec != 0; ++slot, ++rec) {
            op = rec->op;
            // The originals test for a target label twice. With one test,
            // VC4.1's function is 15 bytes shorter. Under VC6, 79 of its 112
            // bytes differ.
            if (SHCPEP_FLOW_IGNORED(op) || SHCPEP_FLOW_TARGET_LABEL(op)) {
                if (SHCPEP_FLOW_TARGET_LABEL(op)) {
                    last = find_label_symbol(rec->u1.labno);
                }
            } else {
                return 0;
            }
        }
    }
    return last;
}
