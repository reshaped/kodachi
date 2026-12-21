// The allocators of the registers that variables live in.
#include "shcgen_frame.h"

#define R14_BIT (1 << SHC_REG_R14)
#define FR15_BIT (1 << (SHC_REG_FR15 - SHC_REG_FR0))
#define DR14_BITS (3 << (SHC_REG_DR14 - SHC_REG_DR0))

short SHC_CDECL alloc_variable_fr_pair(int lowest)
{
    short ret;
    short reg;
    unsigned short bits;

    ret = -1;
    bits = DR14_BITS;
    for (reg = SHC_REG_DR14; reg >= lowest; bits >>= 2, reg -= 2) {
        if (((short)g_var_fpr_mask & bits) == 0) {
            ret = reg;
            g_var_fpr_mask |= bits;
            g_used_fpr_mask |= bits;
            break;
        }
    }
    return ret;
}

short SHC_CDECL alloc_variable_gpr(int lowest)
{
    short ret;
    unsigned short bit;
    short reg;
#if SHC_VC4 && SHC_RELEASE == 5010
    short occupied;
#endif

    ret = -1;
    bit = R14_BIT;
    for (reg = SHC_REG_R14; reg >= lowest; bit >>= 1, reg--) {
#if SHC_VC4 && SHC_RELEASE == 5010
        // VC4.1 builds this and alloc_variable_fr in one unit, as
        // R10's originals, only with the mask read once here. Read again, it
        // is in SI, where the original has CX.
        occupied = (short)g_var_gpr_mask;
        if ((occupied & bit) == 0) {
            ret = reg;
            g_var_gpr_mask = (unsigned short)(occupied | bit);
            g_used_gpr_mask |= bit;
            break;
        }
#else
        if (((short)g_var_gpr_mask & bit) == 0) {
            ret = reg;
            g_var_gpr_mask |= bit;
            g_used_gpr_mask |= bit;
            break;
        }
#endif
    }
    return ret;
}

short SHC_CDECL alloc_variable_fr(int lowest)
{
    short ret;
    unsigned short bit;
    short reg;

    ret = -1;
    bit = FR15_BIT;
    for (reg = SHC_REG_FR15; reg >= lowest; bit >>= 1, reg--) {
        if (((short)g_var_fpr_mask & bit) == 0) {
            ret = reg;
            g_var_fpr_mask |= bit;
            g_used_fpr_mask |= bit;
            break;
        }
    }
    return ret;
}
