// What ASA's function record tells SHCPEP of a function.
#ifndef SHCGEN_ASA_H
#define SHCGEN_ASA_H
#include "shcgen_codegen.h"

// Expression serials over which scratch_reg holds var_reg's variable.
typedef struct shcgen_remap_range {
    struct shcgen_remap_range *next;
    unsigned char var_reg;
    unsigned char scratch_reg; // R0 to R3, or FR0 to FR3.
    unsigned char pad_06[2];
    unsigned int start;
    unsigned int end; // Both serials are inclusive.
} shcgen_remap_range;

// In shcgen_func_aux's flags, from R03 on: the function's EXIT was dead, and is
// omitted.
#define SHCGEN_AUX_DROPPED_EXIT 0x0080

// A function's frame sizes, saved registers and register remapping, which
// the ASA function record carries to SHCPEP. Every size is in bytes.
typedef struct shcgen_func_aux {
    unsigned int frame_size; // Locals and the largest temporary area.
    unsigned short gpr_mask, fpr_mask; // The saved Rn and FRn, by bit n.
    unsigned char sys_mask; // Saved SHC_SAVE_FPUL and SHC_SAVE_FPSCR.
    unsigned char pad_09;
    unsigned short flags;   // SHC_AUX_ bits and SHCGEN_AUX_DROPPED_EXIT.
    unsigned int max_frame; // frame_size plus peak stack travel.
    int pad_10;
    short remap_count; // ASA writes only remap_count's low byte.
    unsigned char pad_16;
    unsigned char mac_mask; // Saved SHC_SAVE_MACL and SHC_SAVE_MACH.
    shcgen_remap_range *remap_list;
    int pad_1c;
    unsigned int end_serial; // The function's last expression serial.
    int exit_sp_adjust; // SHCGEN writes 0. SHCPEP folds an ADD to R15 in.
    // The register SHCPEP copies to R0 on entry, or 0xff.
    unsigned char r0_var_reg;
    unsigned char pad_29[SHCGEN_FROM_R03(3, 1)];
    SHCGEN_R03_FIELD(short call_count;)
    SHCGEN_R03_FIELD(struct shcgen_call_record *calls;)
    unsigned char used_routines[SHC_AS_ROUTINE_BYTES];
    unsigned char pad_after_routines;
    SHCGEN_R03_FIELD(unsigned char extra_48[0x34];)
} shcgen_func_aux;
#if defined(_M_IX86) || defined(__i386__)
// One assertion checks both records. Each assertion declares a typedef, one
// more of the names whose count breaks VC4's register ties.
SHC_STATIC_ASSERT(sizeof(shcgen_remap_range) == 0x10 &&
                      sizeof(shcgen_func_aux) == SHCGEN_FROM_R03(0x44, 0x7c) &&
                      SHC_OFFSETOF(shcgen_func_aux, remap_list) == 0x18 &&
                      SHC_OFFSETOF(shcgen_func_aux, used_routines) ==
                          SHCGEN_FROM_R03(0x2c, 0x30),
                  asa_function_layout);
#endif

#if SHC_RELEASE >= 5103
#define SHCGEN_CALL_RECORD_SH4 0x10000000U

// A call the function makes, filled by record_call_registers. ASA lists
// them after r0_var_reg in emission order, and SHCPEP reverses the list.
typedef struct shcgen_call_record {
    struct shcgen_call_record *next;
    // SHCGEN_CALL_RECORD_SH4 for an SH-4's call of one label, else 0 or all
    // ones.
    unsigned int flags;
    unsigned int reg_mask; // GPRs in the low half, FPRs in the high half.
    short label;           // The callee's label, or 0.
    unsigned char pad_0e[2];
} shcgen_call_record;
#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shcgen_call_record, 0x10);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_func_aux, call_count, 0x2a);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_func_aux, calls, 0x2c);
#endif
#endif

#endif
