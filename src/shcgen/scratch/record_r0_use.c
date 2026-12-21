#include "shcgen_memory.h"
#include "shcgen_r0.h"

void SHC_CDECL record_r0_candidate_use_serial(void)
{
    shcgen_lreg_entry *entry;
    shcgen_serial_block **link;
    unsigned int i;
    int stored;

    for (entry = g_lreg_table; entry->lreg != 0; entry++) {
        if (entry->lreg == g_r0_candidate->lreg) {
            break;
        }
    }
    if (entry->lreg != 0) {
        // Through the signed view VC4.1 and VC6 clear R0's bit as the
        // originals do, with and BYTE PTR,0xfe. On the unsigned short, VC6
        // gives and WORD PTR,0xfffe.
        SHCGEN_SIGNED_REG_MASK(g_used_gpr_mask) &= ~SHCGEN_R0_MASK;
        link = &entry->r0_serials;
        while (*link != 0) {
            link = &(*link)->next;
        }
        stored = 0;
        if (entry->r0_serials != 0) {
            // link is now the address of the last block's null next. next is
            // the block's first field, so the cast gives that block.
            for (i = 0; i < SHCGEN_SERIALS_PER_BLOCK; i++) {
                if (((shcgen_serial_block *)link)->serial[i] == 0) {
                    ((shcgen_serial_block *)link)->serial[i] = g_stmt_serial;
                    stored = 1;
                    break;
                }
            }
        }
        if (!stored) {
            *link = alloc_zeroed(sizeof **link);
            (*link)->serial[0] = g_stmt_serial;
        }
        if (link == &entry->r0_serials) {
            entry->flags |= SHCGEN_LREG_R0_CANDIDATE;
        }
        if (g_r0_used != 0 && (entry->flags & SHCGEN_LREG_R0_CANDIDATE) != 0) {
            entry->flags &= ~SHCGEN_LREG_R0_CANDIDATE;
        }
    }
}
