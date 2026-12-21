// Delete a flow block's ADD #0 records and gather its flags and register
// masks.
#include "shcpep_flow.h"
#include "shcpep_mask.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"

// The originals test each mask's address for null, though an array's
// never is. Without the tests, the function is 20 to 32 bytes shorter under
// VC4.1 in R10 to R03, and 53 bytes shorter under VC6 in R04 to R13.
#define MASK_PRESENT(m) (REG_MASK_PTR(m) != 0)
#define HAS_MEMORY(m) (MASK_PRESENT(m) ? (m)[1] & SHCPEP_MEMORY_MASK : 0)

void SHC_CDECL scan_flow_block_records(shcpep_flow_block *block,
                                       char compute_regs)
{
    shcpep_node *node;
    shcpep_psd *rec;
    unsigned int uses[2];
    unsigned int defs[2];
    int i;
    char read_after_write;

    read_after_write = 0;
    if (block == 0) {
        return;
    }
    if (compute_regs != 0) {
        CLEAR_REGISTER_MASK(block->live_in);
        CLEAR_REGISTER_MASK(block->defs);
    }
    for (node = block->code; node != 0; node = node->next) {
        rec = node->recs;
        // Deletions leave holes anywhere in the node.
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            if (rec->op == SHC_OP_ADD &&
                SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE &&
                rec->u1.ea1->labels == 0 && rec->u1.ea1->disp == 0) {
                delete_psd_record(rec);
            }
            if (SHCPEP_FLOW_IGNORED(rec->op)) {
                continue;
            }
            if (compute_regs != 0) {
                compute_record_register_use_def(rec, uses, defs);
                block->live_in[0] |= ~block->defs[0] & uses[0];
                block->live_in[1] |= ~block->defs[1] & uses[1];
                // One memory bit represents all addresses. A read after
                // a write counts at the next write, even one in the
                // reading instruction itself.
                if (HAS_MEMORY(uses) && HAS_MEMORY(block->defs)) {
                    read_after_write = 1;
                }
                block->defs[0] |= defs[0];
                block->defs[1] |= defs[1];
                if (HAS_MEMORY(defs) && read_after_write == 1) {
                    if (MASK_PRESENT(block->live_in)) {
                        block->live_in[1] |= SHCPEP_MEMORY_MASK;
                    }
                }
            }
            if ((block->flags & SHCPEP_FLOW_LABEL_ONLY) != 0 &&
                !SHCPEP_FLOW_TARGET_LABEL(rec->op)) {
                block->flags &= ~SHCPEP_FLOW_LABEL_ONLY;
            }
            if (is_record_volatile(rec) != 0) {
                block->flags |= SHCPEP_FLOW_VOLATILE;
            }
            switch (rec->op) {
            case SHC_OP_CALL:
                block->flags |= SHCPEP_FLOW_CALL;
                break;
            case SHC_OP_ASM:
                block->flags |= SHCPEP_FLOW_ASM;
                break;
            case SHC_OP_EXIT:
                block->flags |= SHCPEP_FLOW_EXIT;
                // Fall through.
            case SHC_OP_RETURN:
            case SHC_OP_JUMP:
            case SHC_OP_BRA:
            case SHC_OP_JMP:
                block->flags |= SHCPEP_FLOW_NO_FALLTHROUGH;
                break;
            case SHC_OP_LABEL:
            case SHC_OP_CLABEL:
            case SHC_OP_DLABEL:
            case SHC_OP_FLABEL:
                block->flags |= SHCPEP_FLOW_LABEL_ONLY;
                break;
            case SHC_OP_CASEJMP:
                block->flags |= SHCPEP_FLOW_CASEJMP;
                break;
            }
        }
    }
}
