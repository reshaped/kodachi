// The two single registers of a DR or an XD pair, for R10's moves of one. Only
// R10 has these two functions.
#include "shcgen_addr.h"
#include "shcgen_emit.h"

#if SHC_RELEASE == 5010

void SHC_CDECL split_fmov_register_pair(shcgen_ea *src, shcgen_ea *parts[2])
{
    shcgen_ea *odd;
    shcgen_ea *even;

    odd = copy_ea(src);
    even = copy_ea(src);
    odd->base = (signed char)(odd->base - SHC_REG_DR0 + SHC_REG_FR0 + 1);
    even->base = (signed char)(even->base - SHC_REG_DR0 + SHC_REG_FR0);
    parts[0] = odd;
    parts[1] = even;
    free_ea(src);
}

void SHC_CDECL split_fmov_extended_pair(shcgen_ea *src, shcgen_ea *parts[2])
{
    shcgen_ea *odd;
    shcgen_ea *even;

    odd = copy_ea(src);
    even = copy_ea(src);
    odd->base = (signed char)(odd->base - SHC_REG_XD0 + SHC_REG_FR0 + 1);
    even->base = (signed char)(even->base - SHC_REG_XD0 + SHC_REG_FR0);
    parts[0] = odd;
    parts[1] = even;
    free_ea(src);
}
#endif
