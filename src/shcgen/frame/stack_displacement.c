#include "shcgen_frame.h"

// How many GPRs a function with SHCGEN_ATTR_REGSAVE saves: R8 to R14.
#define REGSAVE_GPRS 7

#define FUNCTION_SYMBOL                                                        \
    g_symbol_table[SHCGEN_ABS_INDEX((int)g_current_function)]

int SHC_CDECL frame_operand_sp_displacement(shcgen_ea *operand)
{
    int disp;
    unsigned int sp_disp;
    unsigned char ret_type;
    short save_mask;

    sp_disp = g_local_frame_size + g_max_temp_frame + g_sptravel;
    disp = operand->disp;
    if (disp < 0) {
        sp_disp += disp - SHCGEN_FRAME_START;
    } else {
        sp_disp += disp;
        if ((FUNCTION_SYMBOL.attr & SHCGEN_ATTR_REGSAVE) != 0) {
            sp_disp += REGSAVE_GPRS * 4;
        } else if ((FUNCTION_SYMBOL.attr & SHCGEN_ATTR_NOREGSAVE) == 0 &&
                   (FUNCTION_SYMBOL.attr & SHCGEN_ATTR_NOREGALLOC) == 0) {
            for (save_mask = (short)(g_used_gpr_mask & SHCGEN_CALLEE_GPR_MASK);
                 save_mask != 0; save_mask >>= 1) {
                if ((save_mask & (1 << SHC_REG_R8)) != 0) {
                    sp_disp += 4;
                }
            }
            if (g_request->macsave != 0) {
                if ((g_mac_regs_used & SHC_SAVE_MACL) != 0) {
                    sp_disp += 4;
                }
                if ((g_mac_regs_used & SHC_SAVE_MACH) != 0) {
                    sp_disp += 4;
                }
            }
        }
        if ((FUNCTION_SYMBOL.sym_flags & SHCGEN_SYMFLAG_NO_PR_SAVE) == 0) {
            sp_disp += 4;
        }
        // A struct or double result adds a result pointer, even where a
        // double comes back in DR0.
        ret_type = FUNCTION_SYMBOL.ret_type;
        if ((ret_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
            (ret_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE) {
            sp_disp += 4;
        }
    }
    return (int)sp_disp;
}
