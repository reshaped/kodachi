// Delete the labels that lose their last reference, and measure a block's
// stack travel since its LABEL.
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

void SHC_CDECL delete_dead_labels_from_node_list(void)
{
    shcpep_node *block;
    shcpep_psd *label;
    short labno;

    for (block = g_current_node_list; block != 0; block = block->next_block) {
        labno = block->labno;
        if (labno != 0) {
            g_current_symbol = g_label_hash_table[SHCPEP_BRANCH_BUCKET(labno)];
            while (g_current_symbol->labno != labno) {
                g_current_symbol = g_current_symbol->hash_next;
            }
            if (g_stage_flags & SHCPEP_TRACE_LABELS) {
                stock_printf(g_fmt_deadlab_ref, (int)labno,
                             g_current_symbol->ref_count);
            }
            // The walk has read through g_current_symbol, so it can't be
            // null. Without the originals' test, VC4.1's function is 12 bytes
            // shorter. Under VC6, 158 of its 283 bytes differ.
            if (g_func_end_flag == 1 && g_current_symbol != 0) {
                // VC6 in R04 to R13 needs the kind spelled out in each test,
                // and the flag compared with its own mask.
                if ((g_current_symbol->kind & SHC_AS_TAG_MASK) ==
                        SHC_AS_LABEL ||
                    ((g_current_symbol->kind & SHC_AS_TAG_MASK) ==
                         SHC_AS_CASE_LABEL &&
                     (g_current_symbol->flags & SHCPEP_SYM_REF_COUNTED) ==
                         SHCPEP_SYM_REF_COUNTED) ||
                    ((g_current_symbol->kind & SHC_AS_TAG_MASK) ==
                         SHC_AS_DEFAULT_LABEL &&
                     (g_current_symbol->flags & SHCPEP_SYM_REF_COUNTED) ==
                         SHCPEP_SYM_REF_COUNTED) ||
                    (g_current_symbol->kind & SHC_AS_TAG_MASK) ==
                        SHC_AS_NAMED_LABEL) {
                    label = g_current_symbol->def_record;
                    if (label != 0) {
                        delete_branch_to_next_label(label);
                        invert_cond_branch_over_jump(label);
                        if (g_current_symbol->ref_count == 0) {
                            delete_psd_record(label);
                            g_current_symbol->def_record = 0;
                        }
                    }
                    if (g_current_symbol->ref_count == 0) {
                        block->labno = 0;
                    }
                }
            }
        }
        if (g_stage_flags & SHCPEP_TRACE_LABELS) {
            stock_printf(g_fmt_deadlab_after, (int)block->labno);
        }
    }
}

int SHC_CDECL compute_block_sptravel_delta(shcpep_node *block, int init_sp)
{
    shcpep_node *node;
#if SHC_VC4 && SHC_RELEASE == 5026
    // With pushed after i, VC4.1 in R26 exchanges ESI and EDI
    // throughout the walk.
    int pushed;
#endif
    shcpep_psd *rec;
    shcpep_psd *prev;
    int i;
#if !SHC_VC4 || SHC_RELEASE != 5026
    int pushed;
#endif
    int delta;
    short helper;
    unsigned char op;

#if !defined(_MSC_VER)
    // The block opens with its LABEL, which sets pushed. The originals
    // leave pushed unset until then. Without this store GCC warns that
    // pushed may be read unset.
    pushed = 0;
#endif
    for (node = block; node != 0; node = node->next) {
        rec = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, rec++) {
            switch (rec->op) {
            case SHC_OP_ASM:
            case SHC_OP_CASEJMP:
            case SHC_OP_CTBL:
            case SHC_OP_CENT:
            case SHC_OP_LINE:
                break;
            case SHC_OP_LABEL:
                pushed = 0;
                break;
            case SHC_OP_ADD:
            case SHC_OP_SUB:
                if (SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG &&
                    rec->u2.ea2->base == SHC_REG_SP) {
                    if (SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE) {
                        pushed -= rec->u1.ea1->disp;
                    } else {
                        prev = find_previous_psd_record(block, rec);
                        // VC4.1 in R10 to R03 widens the stored result with
                        // MOVSX before comparing it with 1. Without the store
                        // it compares AL, four bytes shorter. VC6 builds
                        // either.
                        if (prev != 0 && prev->op == SHC_OP_MOVI &&
                            (delta = record_changes_register(
                                 prev, rec->u1.ea1->base)) == 1 &&
                            SHC_EA_MODE(prev->u1.ea1) == SHC_EA_IMMEDIATE) {
                            if (rec->op == SHC_OP_ADD) {
                                pushed -= prev->u1.ea1->disp;
                            }
                            if (rec->op == SHC_OP_SUB) {
                                pushed += prev->u1.ea1->disp;
                            }
                        }
                    }
                }
                break;
            case SHC_OP_CALL:
                helper = rec->u1.ea1->labels->lab0;
#if !defined(_MSC_VER)
                // The originals add a byte count from before the table for
                // a negative label.
                if (helper < 0) {
                    break;
                }
#endif
                if (helper <= SHCPEP_LAST_HELPER) {
                    pushed += g_helper_sptravel_table[helper];
                }
                break;
            default:
                if (rec->u1.ea1 != 0 &&
                    SHC_EA_MODE(rec->u1.ea1) == SHC_EA_POSTINC &&
                    rec->u1.ea1->base == SHC_REG_SP) {
                    pushed -= psd_operand_size_bytes(rec);
                }
                if (rec->u2.ea2 != 0) {
                    if (SHC_EA_MODE(rec->u2.ea2) == SHC_EA_PREDEC &&
                        rec->u2.ea2->base == SHC_REG_SP) {
                        pushed += psd_operand_size_bytes(rec);
                    }
                    if (SHC_EA_MODE(rec->u2.ea2) == SHC_EA_POSTINC &&
                        rec->u2.ea2->base == SHC_REG_SP) {
                        pushed -= psd_operand_size_bytes(rec);
                    }
                }
                break;
            }
            op = rec->op;
            if (SHCPEP_ENDS_NODE(op)) {
                break;
            }
        }
    }
    delta = init_sp - pushed;
    if (delta < 0) {
        delta = -delta;
    }
    return delta;
}
