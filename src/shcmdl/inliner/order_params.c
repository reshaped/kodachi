// The order of a function's parameters in its .ila body: stack, then
// register.
#include "shcmdl_driver.h"

void SHC_CDECL order_params_stack_then_register(int func_symx,
                                                short *out_params)
{
#if !(SHC_VC4 && (SHC_RELEASE == 5026 || SHC_RELEASE == 5028))
#if SHC_RELEASE >= 5103
    char floating;
    char integer;
#else
    char integer;
    char floating;
#endif
#define INTEGER_REGS_LEFT integer
#define FLOATING_REGS_LEFT floating
    short reg_buf[12];
#if SHC_RELEASE >= 5101
#if !SHC_VC6
    int start_idx;
#endif
    int j;
    int last_idx;
    int i;
    int idx;
#if SHC_VC4
    short *copy;
#endif
#elif SHC_RELEASE == 5031 || SHC_RELEASE == 5032
    int start_idx;
    int last_idx;
    int j;
    int i;
    int idx;
#else
    int idx;
    int j;
    int last_idx;
    int i;
    int start_idx;
#endif
    char type;
    int reg_pos;
    int reg_end;
#else
    // VC4.1 builds R26's and R28's originals only with the two counts in a
    // struct: as separate chars, R26's has 714 bytes, not 715, and 6 of R28's
    // 758 differ.
    struct {
        char integer;
        char floating;
    } remaining;
#define INTEGER_REGS_LEFT remaining.integer
#define FLOATING_REGS_LEFT remaining.floating
    short reg_buf[12];
#if SHC_RELEASE == 5028
    int j;
#endif
    int idx;
    int last_idx;
    int start_idx;
#if SHC_RELEASE == 5028
    // VC4.1 builds R28's original only with 32 more names declared here:
    // without them, 2 of its 758 bytes differ.
    typedef int r28_slot_01, r28_slot_02, r28_slot_03, r28_slot_04, r28_slot_05,
        r28_slot_06, r28_slot_07, r28_slot_08, r28_slot_09, r28_slot_10,
        r28_slot_11, r28_slot_12, r28_slot_13, r28_slot_14, r28_slot_15,
        r28_slot_16, r28_slot_17, r28_slot_18, r28_slot_19, r28_slot_20,
        r28_slot_21, r28_slot_22, r28_slot_23, r28_slot_24, r28_slot_25,
        r28_slot_26, r28_slot_27, r28_slot_28, r28_slot_29, r28_slot_30,
        r28_slot_31, r28_slot_32;
    int i;
    char type;
    int reg_pos;
    int reg_end;
#else
    int i;
    int j;
    char type;
    int reg_end;
    int reg_pos;
#endif
#endif

    idx = g_symtab[func_symx].info->function.nparams - 1;
    last_idx = idx;
#if SHC_VC4 && SHC_RELEASE >= 5031
    // VC4.1 builds R32's, R01's and R03's originals only with the parameters
    // read at a byte offset that steps beside the index: from the plain loop,
    // 38 of R32's 748 bytes differ, and R01's and R03's have 704 bytes, not
    // 703. R01's and R03's also need the destination walked by copy: from
    // R32's loop, each has 704 bytes, not 703.
#define PARAM_AT_OFFSET(off)                                                   \
    (*(const short *)((const char *)g_symtab[func_symx]                        \
                          .info->function.params +                             \
                      (off)))
#if SHC_RELEASE >= 5101
    i = 0;
    if (i <= idx) {
        j = 0;
        copy = out_params;
        for (; i <= idx; j += (int)sizeof(short), i++, copy++) {
            *copy = PARAM_AT_OFFSET(j);
        }
    }
    out_params[i] = 0;
#else
    j = 0;
    if (j <= idx) {
        i = 0;
        for (; j <= idx; i += (int)sizeof(short), j++) {
            out_params[j] = PARAM_AT_OFFSET(i);
        }
    }
    out_params[j] = 0;
#endif
#undef PARAM_AT_OFFSET
#else
    for (i = 0; i <= idx; i++) {
        out_params[i] = g_symtab[func_symx].info->function.params[i];
    }
    out_params[i] = 0;
#endif
    // A variadic function's last named parameter, entry 0 of this reversed
    // list, stays on the stack ahead of the unnamed arguments. VC6 builds
    // R04's to R13's originals only with the first index kept in i: from
    // start_idx, each has 640 bytes, not 646. VC4.1 builds R26's from
    // either and the rest only from start_idx: from i, 4 of R01's and R03's
    // 703 bytes differ, and R10's, R28's and R32's are 10, 43 and 45 bytes
    // short.
#if SHC_VC6
    if ((signed char)g_symtab[func_symx].function_flags & SYM_VARIADIC) {
        i = 1;
    } else {
        i = 0;
    }
#else
    start_idx = (g_symtab[func_symx].function_flags & SYM_VARIADIC) ? 1 : 0;
#endif
    // VC6 builds R04's to R13's originals only with reg_pos set in each
    // branch, and with a double's entry cleared below before the count drops:
    // from reg_pos set once after them, the function has 655 bytes, not 646,
    // and from the count first, 9 of its bytes differ. VC4.1 takes either.
    if (SHCMDL_HAS_FLOAT_REGISTERS(g_cmn_info)) {
        FLOATING_REGS_LEFT = (char)g_float_arg_regs;
        reg_end = g_float_arg_regs + 3;
        reg_pos = reg_end;
    } else {
        FLOATING_REGS_LEFT = 0;
        reg_end = 7;
        reg_pos = reg_end;
    }
    INTEGER_REGS_LEFT = SHCMDL_GPR_ARG_REGS;
#if SHC_VC6
    for (; i <= idx; idx--) {
#else
    for (; idx >= start_idx; idx--) {
#endif
        if (INTEGER_REGS_LEFT + FLOATING_REGS_LEFT == 0) {
            break;
        }
#if SHC_RELEASE == 5010
        // In R10 the SH-4 passes a float as the SH-3E does, and a double on
        // the stack.
        if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
            type = (char)g_symtab[out_params[idx]].type;
            if ((type & TY_KIND_MASK) == TY_FLOATING &&
                (type & TY_SIZE_MASK) == TY_SIZE_FLOAT) {
                if (FLOATING_REGS_LEFT != 0) {
                    reg_buf[reg_pos--] = out_params[idx];
                    out_params[idx] = -1;
                    FLOATING_REGS_LEFT--;
                }
            } else if ((type & TY_KIND_MASK) == TY_INTEGER ||
                       (type & TY_BASE_MASK) == TY_POINTER) {
#else
        // From R31 the originals test the SH-2 before the SH-3, the reverse of
        // SHCMDL_SINGLE_FLOAT_BANK's order.
#if SHC_RELEASE >= 5031
        if ((g_cmn_info->cpu == SHCMDL_CPU_SH2 &&
             (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) ||
            (g_cmn_info->cpu == SHCMDL_CPU_SH3 &&
             (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0)) {
#else
        if (SHCMDL_SINGLE_FLOAT_BANK(g_cmn_info)) {
#endif
            if ((g_symtab[out_params[idx]].type & TY_KIND_MASK) ==
                    TY_FLOATING &&
                (g_symtab[out_params[idx]].type & TY_SIZE_MASK) ==
                    TY_SIZE_FLOAT) {
                if (FLOATING_REGS_LEFT != 0) {
                    reg_buf[reg_pos--] = out_params[idx];
#if SHC_VC6
                    // VC6 builds R04's to R13's originals only with this -1
                    // stored through an unsigned short, which keeps this arm
                    // apart from the integer arm below: from the plain store,
                    // each has 624 bytes, not 646.
                    *(unsigned short *)&out_params[idx] = (unsigned short)-1;
#else
                    out_params[idx] = -1;
#endif
                    FLOATING_REGS_LEFT--;
                }
            } else if ((g_symtab[out_params[idx]].type & TY_KIND_MASK) ==
                           TY_INTEGER ||
                       (g_symtab[out_params[idx]].type & TY_BASE_MASK) ==
                           TY_POINTER) {
                if (INTEGER_REGS_LEFT != 0) {
                    reg_buf[reg_pos--] = out_params[idx];
                    out_params[idx] = -1;
                    INTEGER_REGS_LEFT--;
                }
            }
        } else if (g_cmn_info->cpu == SHCMDL_CPU_SH4) {
            unsigned char kind;
            type = (char)g_symtab[out_params[idx]].type;
            // VC6 builds R04's to R13's originals only with kind holding the
            // whole type: masked, each has 652 bytes, not 646. VC4.1 builds
            // R26's and R28's only with it masked: whole, R26's has 714 bytes,
            // not 715, and 11 of R28's 758 differ.
#if SHC_VC6
            kind = (unsigned char)type;
#else
            kind = (unsigned char)(type & TY_KIND_MASK);
#endif
            if ((kind & TY_KIND_MASK) == TY_FLOATING) {
                if ((kind & TY_KIND_MASK) == TY_FLOATING &&
                    (type & TY_SIZE_MASK) == TY_SIZE_FLOAT) {
                    if (FLOATING_REGS_LEFT != 0) {
                        reg_buf[reg_pos--] = out_params[idx];
                        out_params[idx] = -1;
                        FLOATING_REGS_LEFT--;
                    }
                } else if ((kind & TY_KIND_MASK) == TY_FLOATING &&
                           (type & TY_SIZE_MASK) == TY_SIZE_DOUBLE) {
                    if (FLOATING_REGS_LEFT >= 2) {
                        reg_buf[reg_pos--] = out_params[idx];
                        out_params[idx] = -1;
                        FLOATING_REGS_LEFT -= 2;
                    }
                }
            } else if ((kind & TY_KIND_MASK) == TY_INTEGER ||
                       (g_symtab[out_params[idx]].type & TY_BASE_MASK) ==
                           TY_POINTER) {
#endif
                if (INTEGER_REGS_LEFT != 0) {
                    reg_buf[reg_pos--] = out_params[idx];
                    out_params[idx] = -1;
                    INTEGER_REGS_LEFT--;
                }
            }
        } else {
            type = (char)g_symtab[out_params[idx]].type;
            if ((type & TY_KIND_MASK) == TY_INTEGER ||
                ((type & TY_KIND_MASK) == TY_FLOATING &&
                 (type & TY_SIZE_MASK) == TY_SIZE_FLOAT) ||
                (type & TY_BASE_MASK) == TY_POINTER) {
                if (INTEGER_REGS_LEFT != 0) {
                    reg_buf[reg_pos--] = out_params[idx];
                    out_params[idx] = -1;
                    INTEGER_REGS_LEFT--;
                }
            }
        }
    }
#if SHC_VC6
    for (; i <= last_idx; i++) {
#else
    for (i = start_idx; i <= last_idx; i++) {
#endif
        if (out_params[i] == -1) {
            for (j = i; j <= last_idx && out_params[j] == -1; j++) {
            }
            if (j > last_idx) {
                break;
            }
            out_params[i] = out_params[j];
            out_params[j] = -1;
        }
    }
    if (out_params[i] != -1) {
        i++;
    }
    for (reg_pos++; reg_pos <= reg_end; reg_pos++) {
        out_params[i++] = reg_buf[reg_pos];
    }
}

#undef INTEGER_REGS_LEFT
#undef FLOATING_REGS_LEFT
