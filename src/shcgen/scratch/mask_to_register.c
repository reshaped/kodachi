// The register that a mask of one bank names.
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"

short SHC_CDECL mask_to_register(unsigned int mask)
{
    short reg;

    if (mask == 0) {
        reg = -1;
    } else {
        reg = 0;
        while ((mask & (1U << reg)) == 0) {
            reg++;
        }
    }
    return reg;
}

short SHC_CDECL float_mask_to_register(unsigned short mask)
{
    short reg;
    unsigned int bit;

    if (mask == 0) {
        reg = -1;
    } else {
        reg = SHC_REG_FR0;
        bit = 1;
        while ((bit & (int)(short)mask) == 0) {
            reg++;
            bit <<= 1;
        }
        if (SHCGEN_FR_PAIR(reg, bit, mask)) {
            if ((reg % 2) != 0) {
                SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_FR_PAIR);
            } else {
                reg = (short)(reg + (SHC_REG_DR0 - SHC_REG_FR0));
            }
        } else if (SHCGEN_DECODE_FR_PAIRS && reg > SHC_REG_FR15) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_FR_PAIR);
        }
    }
    return reg;
}
