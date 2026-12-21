#include "shcgen_r0.h"
#include "shcgen_reg_file.h"

void SHC_CDECL reserve_r0_at_serials(shcgen_serial_block *list)
{
    unsigned int i;

    while (list != 0) {
        for (i = 0; i < SHCGEN_SERIALS_PER_BLOCK; i++) {
            if (list->serial[i] == 0) {
                break;
            }
            remove_serial_from_free_ranges(SHCGEN_R0_MASK, list->serial[i]);
            g_used_gpr_mask |= SHCGEN_R0_MASK;
        }
        list = list->next;
    }
}
