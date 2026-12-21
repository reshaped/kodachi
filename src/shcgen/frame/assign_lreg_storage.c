#include "shcgen_addr.h"
#include "shcgen_frame.h"
#include "shcgen_io.h"

#define CURRENT_LREG (&g_lreg_table[index])
#define LREG_BASE_TYPE (CURRENT_LREG->type & SHCGEN_TY_BASE_MASK)

void SHC_CDECL assign_lreg_storage(void)
{
    int prior;
    int index;
    int location;

    index = 0;
    while (CURRENT_LREG->lreg != 0) {
        location = CURRENT_LREG->reg;
        if (location < 0) {
            // Entries with the same negative reg share the first one's slot.
            for (prior = 0; prior < index; prior++) {
                if (g_lreg_table[prior].reg == location) {
                    break;
                }
            }
            if (index == prior) {
                if (LREG_BASE_TYPE == SHCGEN_TY_DOUBLE ||
                    LREG_BASE_TYPE == SHCGEN_TY_LONG_DOUBLE) {
                    location = g_frame_end -= 8;
                } else {
                    location = g_frame_end -= 4;
                }
                if (location >= 0) {
                    SHCGEN_REPORT_HERE(SHCGEN_MSG_FRAME_OVERFLOW);
                }
                fill_ea(&CURRENT_LREG->storage, SHC_EA_DISP, SHCGEN_FRAME_BASE,
                        -1, 0, location, 0);
            } else {
                copy_ea_into(&CURRENT_LREG->storage,
                             &g_lreg_table[prior].storage);
            }
        } else {
            // A reg of 0 is R0 here, though write_db2_lreg_table records it as
            // a frame location.
            fill_ea(&CURRENT_LREG->storage, SHC_EA_REG, (signed char)location,
                    -1, 0, 0, 0);
            if (SHCGEN_DOUBLE_IN_REGS(g_request) &&
                LREG_BASE_TYPE == SHCGEN_TY_DOUBLE) {
                g_used_fpr_mask |=
                    (unsigned short)SHCGEN_DR_PAIR_BITS(location);
            } else if (SHCGEN_FPU_LEVEL() != 0 &&
                       LREG_BASE_TYPE == SHCGEN_TY_FLOAT) {
                g_used_fpr_mask |=
                    (unsigned short)SHCGEN_REG_BIT(location - SHC_REG_FR0);
            } else {
                g_used_gpr_mask |= (unsigned short)SHCGEN_REG_BIT(location);
            }
        }
        index++;
    }
}
