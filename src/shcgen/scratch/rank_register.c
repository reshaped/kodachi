#include "shcgen_cache.h"
#include "shcgen_reg_choice.h"

short SHC_CDECL rank_register_choice(short reg, short preferred,
                                     shcgen_reg_content *contents)
{
    short rank;
    unsigned int bit;
    int register_number;

    bit = 1U << reg;
    if ((bit & preferred) != 0) {
        if (reg <= SHCGEN_CACHE_SLOTS - 1 &&
            SHCGEN_CACHE_OCCUPIED(contents[reg])) {
            rank = SHCGEN_RANK_PREFERRED_CACHED;
        } else {
            rank = SHCGEN_RANK_PREFERRED;
        }
    } else if (reg > SHCGEN_CACHE_SLOTS - 1) {
        rank = SHCGEN_RANK_FALLBACK;
    } else {
        register_number = reg;
        rank = SHCGEN_RANK_EMPTY;
        if (SHCGEN_CACHE_OCCUPIED(contents[register_number])) {
            rank = SHCGEN_RANK_CACHED;
        }
        if (contents == g_fpr_contents) {
            register_number += SHC_REG_FR0;
        }
        // g_last_chosen_reg holds the encoded number, FR0 and up for an FR.
        // The register chosen last pays 1 once, though g_avoid_reg_mask may
        // hold it too.
        if (g_last_chosen_reg == register_number) {
            return (short)(rank + 1);
        }
        if (contents != g_fpr_contents &&
            (bit & (short)g_avoid_reg_mask) != 0) {
            rank++;
        }
    }
    return rank;
}
