// live_lreg_mask, for record_call_registers. Only R03 and later have it.
#include "shcgen_frame.h"

unsigned int SHC_CDECL live_lreg_mask(unsigned int serial)
{
    unsigned int mask;
    shcgen_lreg_entry *entry;

    mask = 0;
    for (entry = g_lreg_table; entry->lreg != 0; ++entry) {
        // R03 reads only each entry's first range.
#if SHC_RELEASE >= 5104
        if (entry->reg > 0) {
            shcgen_reg_range *range;

            for (range = entry->live_ranges; range != 0; range = range->next) {
                if (serial >= range->start && serial <= range->end &&
                    entry->reg <= SHC_REG_DR14) {
                    mask |= SHCGEN_BANK_BITS(entry->reg);
                }
            }
        }
#else
        if (entry->reg > 0 && entry->live_ranges != 0 &&
            entry->live_ranges->start <= serial &&
            entry->live_ranges->end >= serial && entry->reg <= SHC_REG_DR14) {
            mask |= SHCGEN_BANK_BITS(entry->reg);
        }
#endif
    }
    return mask;
}
