#include "shcgen_cache.h"
#include "shcgen_reg_choice.h"

short SHC_CDECL rank_register_pair_choice(short reg, short preferred,
                                          shcgen_reg_content *contents)
{
    short rank;
    short high_reg;

    high_reg = (short)(reg + 1);
    if (((int)preferred & (1 << reg)) != 0 &&
        ((int)preferred & (1 << high_reg)) != 0) {
        if (reg <= SHCGEN_CACHE_SLOTS - 1 &&
            ((contents[reg].flags & SHCGEN_CACHE_CONSTANT) != 0 ||
             (contents[high_reg].flags & SHCGEN_CACHE_CONSTANT) != 0 ||
             contents[reg].value != 0 || contents[high_reg].value != 0)) {
            rank = SHCGEN_RANK_PREFERRED_CACHED;
        } else {
            rank = SHCGEN_RANK_PREFERRED;
        }
    } else if (reg > SHCGEN_CACHE_SLOTS - 1) {
        rank = SHCGEN_RANK_FALLBACK;
    } else {
        // The last test repeats the second, where it should read FR(n+1)'s
        // value. So a variable cached in FR(n+1) alone
        // leaves the pair EMPTY.
        rank = SHCGEN_RANK_EMPTY;
        if ((contents[reg].flags & SHCGEN_CACHE_CONSTANT) != 0 ||
            (contents[high_reg].flags & SHCGEN_CACHE_CONSTANT) != 0 ||
            contents[reg].value != 0 ||
            (contents[high_reg].flags & SHCGEN_CACHE_CONSTANT) != 0) {
            rank = SHCGEN_RANK_CACHED;
        }
        // Each compiler needs its form of this test. VC4.1 needs one form for
        // R10 and R26. It needs another for R32's recipe, which R28, R01 and
        // R03 share.
#if SHC_VC4 && SHC_RELEASE >= 5031
        if ((int)reg - (int)g_last_chosen_reg == -SHC_REG_DR0) {
#elif SHC_VC4
        if ((int)g_last_chosen_reg - (int)reg == SHC_REG_DR0) {
#else
        if ((int)g_last_chosen_reg == (int)reg + SHC_REG_DR0) {
#endif
            rank++;
        }
    }
    return rank;
}
