// Two questions of the REG table: which logical registers hold a parameter
// that arrives in R4..R7, and which register a logical register has.
#include "shcgen_frame.h"
#include "shcgen_reg_file.h"

// Register r's bits in a mask of both banks. From R31 on, a DR gives both its
// FRs' bits. Before R31 the shift takes r's low five bits, and DR4 and DR6
// test as R4 and R6.
#if SHC_RELEASE >= 5031
#define ARG_REG_MASK(r)                                                        \
    (((r) <= SHC_REG_FR15 && (r) >= SHC_REG_R0)                                \
         ? SHCGEN_REG_BIT(r)                                                   \
         : ((unsigned int)(SHCGEN_REG_BIT((r) - SHC_REG_DR0) |                 \
                           SHCGEN_REG_BIT((r) - (SHC_REG_DR0 - 1)))            \
            << 16))
#else
#define ARG_REG_MASK(r) SHCGEN_REG_BIT(r)
#endif

void SHC_CDECL mark_arg_register_lregs_holding_parameters(void)
{
    shcgen_lreg_entry *entry;
    int i;

    for (entry = g_lreg_table; entry->lreg != 0; entry++) {
        if (entry->reg > 0 &&
            (ARG_REG_MASK(entry->reg) & SHCGEN_ARG_GPR_MASK) != 0 &&
            entry->count != 0) {
            for (i = 0; i < (short)entry->count; i++) {
                if (is_register_parameter_of_current_function(
                        entry->symbols[i] + SHCGEN_SYMBOL_BIAS) != 0) {
                    entry->flags |= SHCGEN_LREG_PARAMETER;
                }
            }
        }
    }
}

short SHC_CDECL find_lreg_register(short lreg)
{
    shcgen_lreg_entry *entry;
    short reg;
    short target;

    target = (short)SHCGEN_ABS_INDEX((int)lreg);
    reg = -1;
    if (target != 0) {
        for (entry = g_lreg_table; entry->lreg != 0; entry++) {
            if (entry->lreg == target) {
                reg = entry->reg;
                break;
            }
        }
    }
    return reg;
}
