// The request's target: its CPU codes and the floating-point ABI they and the
// FPU option select. Also the macros that pick a value by the release.
#ifndef SHCGEN_TARGET_H
#define SHCGEN_TARGET_H

#include "shc_release.h"

// These are the CPU codes in the request.
#define SHCGEN_CPU_SH1 0
#define SHCGEN_CPU_SH2 1 // Includes SH-2E from R31.
#define SHCGEN_CPU_SH3 2 // Includes SH-3E.
#define SHCGEN_CPU_SH4 4

#define SHCGEN_FPU_SH3E 0x03    // Before R31 the SH3E flushes and truncates.
#define SHCGEN_FPU_PRESENT 0x04 // From R31 on the CPU has an FPU.

#define SHCGEN_PRECISION_DEFAULT 0
#define SHCGEN_PRECISION_SINGLE 1
#define SHCGEN_PRECISION_DOUBLE 2

// The FPU that the request's CPU has, or 0 for software floating point. Before
// R31, 1 is the SH-3E's and 2 the SH-4's. R31 puts the SH-2E's at 1, and moves
// the other two to 2 and 3. An SH-4 has its FPU even with fpu_flags clear.
#if SHC_RELEASE >= 5031
#define SHCGEN_FPU_LEVEL()                                                     \
    ((g_request->cpu == SHCGEN_CPU_SH2 &&                                      \
      (g_request->fpu_flags & SHCGEN_FPU_PRESENT) != 0)                        \
         ? 1                                                                   \
     : (g_request->cpu == SHCGEN_CPU_SH3 &&                                    \
        (g_request->fpu_flags & SHCGEN_FPU_PRESENT) != 0)                      \
         ? 2                                                                   \
     : g_request->cpu == SHCGEN_CPU_SH4 ? 3                                    \
                                        : 0)
#else
#define SHCGEN_FPU_LEVEL()                                                     \
    ((g_request->cpu == SHCGEN_CPU_SH3 &&                                      \
      g_request->fpu_flags == SHCGEN_FPU_SH3E)                                 \
         ? 1                                                                   \
         : (g_request->cpu == SHCGEN_CPU_SH4 ? 2 : 0))
#endif

// From R26 on, the SH-4 keeps doubles in DR registers, a result in DR0.
// Where the request fixes no precision, SHCGEN tracks FPSCR.PR.
#if SHC_RELEASE == 5010
#define SHCGEN_DECODE_FR_PAIRS 0
#define SHCGEN_DOUBLE_IN_REGS(req) 0
#define SHCGEN_TRACK_PR(req) 0
#else
#define SHCGEN_DECODE_FR_PAIRS 1
#define SHCGEN_DOUBLE_IN_REGS(req) ((req)->cpu == SHCGEN_CPU_SH4)
#define SHCGEN_TRACK_PR(req)                                                   \
    ((req)->cpu == SHCGEN_CPU_SH4 &&                                           \
     (req)->fpu_precision == SHCGEN_PRECISION_DEFAULT)
#endif

// One of two values, by whether the release is R01 or later, or R03 or
// later. R03 widened several records at once, and SHCGEN_R03_FIELD declares a
// field that only those hold.
#if SHC_RELEASE >= 5101
#define SHCGEN_FROM_R01(earlier, r01) r01
#else
#define SHCGEN_FROM_R01(earlier, r01) earlier
#endif
#if SHC_RELEASE >= 5103
#define SHCGEN_FROM_R03(earlier, r03) r03
#define SHCGEN_R03_FIELD(decl) decl
#else
#define SHCGEN_FROM_R03(earlier, r03) earlier
#define SHCGEN_R03_FIELD(decl)
#endif

#endif // SHCGEN_TARGET_H
