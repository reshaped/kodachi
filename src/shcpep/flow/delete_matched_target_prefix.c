// Delete a target's prefix that the incoming path already executes, and
// fold a block's short conditional skips.
#include "shcpep_flow.h"
#include "shcpep_mask.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_reorder.h"

char SHC_CDECL delete_matched_target_prefix(shcpep_node *target_code,
                                            shcpep_node *pred_code,
                                            shcpep_psd **out_ends)
{
    shcpep_node *node;
    shcpep_psd *rec;
    unsigned int reads[2];
    unsigned int writes[2];
    unsigned int uses[2];
    unsigned int defs[2];
    int i;
    char in_suffix;

    in_suffix = 0;
#if !defined(_MSC_VER)
    // Without this store GCC warns that rec may be read unset after the
    // loops. The originals leave it unset.
    rec = 0;
#endif
    // Keep the reads before any write and all writes of the match.
    // Most calls to compute_record_register_use_def replace both
    // global masks.
    SHCPEP_SAVE_MASK(reads, g_common_use_mask);
    SHCPEP_SAVE_MASK(writes, g_common_def_mask);
    if (out_ends[1] != 0) {
        for (node = pred_code; node != 0; node = node->next) {
            rec = node->recs;
            for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
                if (rec == out_ends[1]) {
                    in_suffix = 1;
                }
                if (SHCPEP_FLOW_SKIP(rec->op)) {
                    continue;
                }
                if (in_suffix == 1) {
#if SHC_RELEASE == 5010
                    if (SHCPEP_R10_BARRIER(rec)) {
                        return 0;
                    }
#endif
                    if (rec->op == SHC_OP_CASEJMP) {
                        return 0;
                    }
                    if (compute_record_register_use_def(rec, uses, defs) != 0 ||
                        REG_MASK_INTERSECT(defs, writes) ||
                        REG_MASK_INTERSECT(defs, reads)) {
                        return 0;
                    }
                }
            }
        }
    }
    for (node = target_code; node != 0; node = node->next) {
        rec = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            if (rec == out_ends[0]) {
                break;
            }
            if (SHCPEP_FLOW_SKIP(rec->op)) {
                continue;
            }
#if SHC_RELEASE == 5010
            if (SHCPEP_R10_BARRIER(rec)) {
                return 0;
            }
#endif
            if (is_record_volatile(rec) != 0) {
                return 0;
            }
        }
        if (i < SHCPEP_NODE_CAPACITY) {
            break;
        }
    }
    if (out_ends[0] != 0 && rec != out_ends[0]) {
        return 0;
    }
    for (node = target_code; node != 0; node = node->next) {
        rec = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            if (rec == out_ends[0]) {
                break;
            }
            if (SHCPEP_FLOW_SKIP(rec->op)) {
                continue;
            }
            delete_psd_record(rec);
        }
        if (i < SHCPEP_NODE_CAPACITY) {
            break;
        }
    }
    return 1;
}

#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
void SHC_CDECL scan_conditional_skips(shcpep_flow_block *block)
{
    shcpep_node *node;
    shcpep_psd *rec;
    int i;
    int op;

    for (node = block->code; node != 0; node = node->next) {
        rec = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            if (SHCPEP_FLOW_SKIP(rec->op)) {
                continue;
            }
            // VC6 in R04 to R13 switches on a copy of the opcode. Switching on
            // rec->op makes the function a byte shorter.
            op = rec->op;
            switch (op) {
            case SHC_OP_JUMPT:
            case SHC_OP_JUMPF:
                fold_conditional_skip(block, rec);
                break;
#if SHC_RELEASE >= 5031
            case SHC_OP_MOVT:
                fold_movt_test_branch(block, rec, i);
                break;
#endif
            }
        }
    }
}
#endif
