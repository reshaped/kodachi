// Whether a register is free to take as a temporary: held by no variable.
#ifndef SHCGEN_SCRATCH_REG_H
#define SHCGEN_SCRATCH_REG_H

#include "shcgen_state.h"

// Whether no variable holds register b. b must be a register, since -1 reads as
// held by none too. -1's bit is 31, the sign of SHCGEN_AVAILABLE_REGS's int,
// which is set while no variable holds R15. R15 itself, the stack pointer,
// never counts. SHCGEN_TEMP_REG_FROM(first, b) evaluates first before it reads
// b, so a caller can pass (b = value) as first.
#define SHCGEN_IS_TEMP_REG(b) SHCGEN_TEMP_REG_FROM(b, b)

#define SHCGEN_SINGLE_TEMP_REG_FROM(first, b)                                  \
    (((first) < SHC_REG_SP &&                                                  \
      ((SHCGEN_AVAILABLE_REGS(g_var_gpr_mask) & SHCGEN_REG_BIT(b)) != 0)) ||   \
     ((b) <= SHC_REG_FR15 && (b) >= SHC_REG_FR0 &&                             \
      ((SHCGEN_AVAILABLE_REGS(g_var_fpr_mask) &                                \
        SHCGEN_REG_BIT((b) - SHC_REG_FR0)) != 0)))

// From R26 on, a DR counts when no variable holds either of its FRs. R10 takes
// single registers only.
#if SHC_RELEASE == 5010
#define SHCGEN_TEMP_REG_FROM(first, b) SHCGEN_SINGLE_TEMP_REG_FROM(first, b)
#else
#define SHCGEN_TEMP_REG_FROM(first, b)                                         \
    (SHCGEN_SINGLE_TEMP_REG_FROM(first, b) ||                                  \
     ((b) <= SHC_REG_DR14 && (b) >= SHC_REG_DR0 &&                             \
      (((short)g_var_fpr_mask & SHCGEN_DR_PAIR_BITS(b)) == 0)))
#endif

#endif
