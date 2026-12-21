// The argument allocators, which give each of a function's parameters the
// register its argument arrives in.
#include "shcgen_frame.h"
#include "shcgen_reg_choice.h"

short SHC_CDECL alloc_argument_gpr(short busy)
{
    short ret;
    unsigned short bit;
    short reg;

    ret = -1;
    bit = 1 << SHC_REG_R4;
    // The loop tests reg <= R7, as the originals' compare does. With reg <
    // SHC_REG_R8, 2 bytes differ in every release.
    if ((busy & SHCGEN_ARG_GPR_MASK) != SHCGEN_ARG_GPR_MASK) {
        for (reg = SHC_REG_R4; reg <= SHC_REG_R8 - 1; bit <<= 1, reg++) {
            if ((busy & bit) == 0) {
                ret = reg;
                g_used_gpr_mask |= (unsigned short)(1 << (signed char)reg);
                break;
            }
        }
    }
    return ret;
}

short SHC_CDECL alloc_argument_fr(short busy)
{
    short ret;
    short reg;
    unsigned short bit;
    short remaining;
    signed char bank_count;

    ret = -1;
    bit = 1 << SHCGEN_FIRST_ARG_FR;
    reg = SHC_REG_FR4;
    bank_count = g_request->extra_reg;
    if ((SHCGEN_ARG_FPR_MASK(bank_count) & (int)busy) !=
        SHCGEN_ARG_FPR_MASK(bank_count)) {
        for (remaining = (short)bank_count; remaining != 0;
             bit <<= 1, remaining--, reg++) {
            if ((busy & bit) == 0) {
                ret = reg;
                g_used_fpr_mask |= (unsigned short)(1 << (reg - SHC_REG_FR0));
                break;
            }
        }
    }
    return ret;
}

short SHC_CDECL alloc_argument_fr_pair(short busy)
{
    short ret;
    short reg;
    unsigned short bits;
    short remaining;
    signed char bank_count;

    ret = -1;
    bits = 3 << SHCGEN_FIRST_ARG_FR;
    reg = SHC_REG_DR4;
    bank_count = g_request->extra_reg;
    if ((SHCGEN_ARG_FPR_MASK(bank_count) & (int)busy) !=
        SHCGEN_ARG_FPR_MASK(bank_count)) {
        for (remaining = (short)bank_count; remaining != 0; bits <<= 2,
            remaining = (short)(remaining - 2), reg = (short)(reg + 2)) {
            if ((busy & bits) == 0) {
                ret = reg;
                g_used_fpr_mask |=
                    (unsigned short)((1 << (reg - (SHC_REG_DR0 - 1))) |
                                     (1 << (reg - SHC_REG_DR0)));
                break;
            }
        }
    }
    return ret;
}
