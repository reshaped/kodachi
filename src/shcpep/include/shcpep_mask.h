// A register mask has two words. A register number below SHCPEP_HIGH_REG
// selects the first and the rest select the second. The table gives
// the bits within that word. DR0 overlaps FR1. From R26 on, R0 and SR
// have equal table entries but select different words. Only R10 gives
// XMTRX all the bits of XF0 through XF15.
#ifndef SHCPEP_MASK_H
#define SHCPEP_MASK_H

#include "shcpep_state.h"

extern unsigned int g_reg_mask_table[128];

#define REG_MASK_INTERSECT(a, b)                                               \
    (((a)[0] & (b)[0]) != 0 || ((a)[1] & (b)[1]) != 0)

// The macros can evaluate each argument more than once. A number
// outside 0 through 127 leaves its mask alone.

// Pass a nonnegative register number. The originals compare it with
// 0x7f as a signed number, a test that a signed char always passes.
// Compared unsigned, 16 functions change under VC4.1 and VC6. GCC's
// -Wextra calls the test always true for a signed char, so the native
// build compares unsigned.
#if SHC_VC4 || SHC_VC6
#define REG_MASK_IN_TABLE(r) ((r) <= 0x7f)
#else
#define REG_MASK_IN_TABLE(r) ((unsigned int)(int)(r) <= 0x7fU)
#endif

// Use each macro as a statement inside braces. Under VC4.1, in R10 to R03,
// wrapping the mask updates in do ... while (0) shortens
// compute_record_register_masks by 40 to 52 bytes.
#define REG_MASK_ADD(m, r)                                                     \
    {                                                                          \
        if ((r) >= 0 && (r) < SHCPEP_HIGH_REG) {                               \
            (m)[0] |= g_reg_mask_table[(r)];                                   \
        } else if ((r) >= SHCPEP_HIGH_REG && REG_MASK_IN_TABLE(r)) {           \
            (m)[1] |= g_reg_mask_table[(r)];                                   \
        }                                                                      \
    }

// The scheduler and flow passes allow an absent mask. Even a local
// array goes through the pointer tests in the Windows builds.
#define REG_MASK_PTR(m) ((unsigned int *)(m))
#define SHCPEP_HAS_R0(m)                                                       \
    (REG_MASK_PTR(m) != 0 ? ((m)[0] & g_reg_mask_table[SHC_REG_R0]) != 0 : 0)
#define CLEAR_REGISTER_MASK(m)                                                 \
    {                                                                          \
        if (REG_MASK_PTR(m) != 0) {                                            \
            (m)[0] = 0;                                                        \
            (m)[1] = 0;                                                        \
        }                                                                      \
    }
#define COPY_REGISTER_MASK(dst, src)                                           \
    {                                                                          \
        if (REG_MASK_PTR(dst) != 0 && REG_MASK_PTR(src) != 0) {                \
            (dst)[0] = (src)[0];                                               \
            (dst)[1] = (src)[1];                                               \
        }                                                                      \
    }
#define ADD_REGISTER(m, r)                                                     \
    {                                                                          \
        if (REG_MASK_PTR(m) != 0 && (r) >= 0 && (r) < SHCPEP_HIGH_REG) {       \
            (m)[0] |= g_reg_mask_table[(r)];                                   \
        } else if (REG_MASK_PTR(m) != 0 && (r) >= SHCPEP_HIGH_REG &&           \
                   REG_MASK_IN_TABLE(r)) {                                     \
            (m)[1] |= g_reg_mask_table[(r)];                                   \
        }                                                                      \
    }

// Pass a register constant in range.
#define ADD_FIXED_REGISTER(m, r)                                               \
    {                                                                          \
        if (REG_MASK_PTR(m) != 0) {                                            \
            (m)[(r) >= SHCPEP_HIGH_REG] |= g_reg_mask_table[(r)];              \
        }                                                                      \
    }

// VC6 in R04 to R13 retains address tests even for the macro instruction
// queries' local masks.
#if SHC_VC6
#define ADD_QUERY_REGISTER ADD_REGISTER
#define CLEAR_QUERY_MASK CLEAR_REGISTER_MASK
#else
#define ADD_QUERY_REGISTER REG_MASK_ADD
#define CLEAR_QUERY_MASK(m)                                                    \
    do {                                                                       \
        (m)[0] = 0;                                                            \
        (m)[1] = 0;                                                            \
    } while (0)
#endif

// The regsave pragma takes precedence over both ways of disabling
// register saves. SHCGEN puts all three bits in attributes.
#define SHCPEP_ATTR_NOREGSAVE 0x04
#define SHCPEP_ATTR_NOREGALLOC 0x08
#define SHCPEP_ATTR_REGSAVE 0x10
#define CALLEE_OMITS_SAVES(sym)                                                \
    (((sym)->attributes & SHCPEP_ATTR_REGSAVE) == 0 &&                         \
     ((sym)->attributes & (SHCPEP_ATTR_NOREGSAVE | SHCPEP_ATTR_NOREGALLOC)) != \
         0)

#define IS_CALL_OP(op)                                                         \
    ((op) == SHC_OP_CALL || (op) == SHC_OP_JSR || (op) == SHC_OP_BSR ||        \
     (op) == SHC_OP_TRAPA || (op) == SHC_OP_BSRF)

// The request reserves globals in bit n for Rn and bit 16+n for FRn.
// Calls can change these registers even when the usual convention says
// the callee must save them.
//
// The request counts floating point argument registers from FR4.
// SHCPEP reads that count as signed. The callee saves the registers
// above the arguments. From R26 on each DRn follows FRn.
#define SHCPEP_EXTRA_FPRS ((int)(signed char)g_driver_info->extra_reg)
#define SHCPEP_CALL_TEMP(r)                                                    \
    (((r) >= SHC_REG_R0 && (r) <= SHC_REG_R3) ||                               \
     ((r) >= SHC_REG_FR0 && (r) <= SHC_REG_FR3))
#define SHCPEP_CALL_ARG(r)                                                     \
    (((r) >= SHC_REG_R4 && (r) <= SHC_REG_R7) ||                               \
     ((r) >= SHC_REG_FR4 && (int)(r) <= SHCPEP_EXTRA_FPRS + SHC_REG_FR3))
#define SHCPEP_CALLEE_SAVE(r)                                                  \
    (((r) >= SHC_REG_R8 && (r) <= SHC_REG_R14) ||                              \
     ((int)(r) >= SHCPEP_EXTRA_FPRS + SHC_REG_FR4 && (r) <= SHC_REG_FR15))

#if SHC_RELEASE == 5010
#define IS_CALL_TEMP_REG SHCPEP_CALL_TEMP
#define IS_CALL_ARG_REG SHCPEP_CALL_ARG
#define IS_CALLEE_SAVED_REG SHCPEP_CALLEE_SAVE
// The x86 shift takes the low five bits of the register number.
// Mask the count explicitly on hosts where a larger shift is undefined.
#if SHC_VC4
#define IS_GLOBAL_REG(r) (g_driver_info->global_reg_mask & (1U << (r)))
#else
#define IS_GLOBAL_REG(r) (g_driver_info->global_reg_mask & (1U << ((r) & 31)))
#endif
#else
#define IS_CALL_TEMP_REG(r)                                                    \
    (SHCPEP_CALL_TEMP(r) || (r) == SHC_REG_DR0 || (r) == SHC_REG_DR2)
#define IS_CALL_ARG_REG(r)                                                     \
    (SHCPEP_CALL_ARG(r) ||                                                     \
     ((r) >= SHC_REG_DR4 &&                                                    \
      (int)(r) <= SHCPEP_EXTRA_FPRS + (SHC_REG_DR4 - 1)))
#define IS_CALLEE_SAVED_REG(r)                                                 \
    (SHCPEP_CALLEE_SAVE(r) ||                                                  \
     ((int)(r) >= SHCPEP_EXTRA_FPRS + SHC_REG_DR4 && (r) <= SHC_REG_DR14))

// Pass a nonnegative register number. Either FR half makes a DR global.
// The exclusive bound keeps the compare against 0x2f in VC4.1 and VC6.
#define IS_GLOBAL_REG(r)                                                       \
    ((r) < SHC_REG_DR0                                                         \
         ? (g_driver_info->global_reg_mask & (1U << (r)))                      \
         : ((r) < SHC_REG_DR14 + 1                                             \
                ? (g_driver_info->global_reg_mask &                            \
                   ((1U << ((r) - 0x0f)) | (1U << ((r) - 0x10))))              \
                : 0U))
#endif

#endif // SHCPEP_MASK_H
