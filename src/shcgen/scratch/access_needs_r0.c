#include "shcgen_crt.h"
#include "shcgen_frame.h"
#include "shcgen_r0.h"

// Whether disp is in MOV.B's range for a char access, or MOV.W's for a short
// one. Those two take a displacement only with R0 as their data register. Zero
// is left out, since @Rn reaches it with any register. The short range admits
// odd displacements, which MOV.W can't encode.
#define R0_DISPLACEMENT(type, disp)                                            \
    ((((type) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR && (disp) >= 1 &&       \
      (disp) <= SHCGEN_MAX_DISP_BYTE) ||                                       \
     (((type) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT && (disp) >= 2 &&      \
      (disp) <= SHCGEN_MAX_DISP_WORD))

int SHC_CDECL operand_access_needs_r0(shcgen_ea *operand, signed char type)
{
    int needs_r0;
    unsigned char mode;
    int sp_disp;

    needs_r0 = 0;
    mode = (unsigned char)(operand->type & SHC_EA_MODE_MASK);
    if ((mode == SHC_EA_INDIRECT || mode == SHC_EA_DISP) &&
        operand->base != SHCGEN_FRAME_BASE && operand->labels == 0 &&
        R0_DISPLACEMENT(type, operand->disp)) {
        needs_r0 = 1;
    } else if (SHCGEN_EA_IS_FRAME(operand)) {
        sp_disp = frame_operand_sp_displacement(operand);
        if (R0_DISPLACEMENT(type, sp_disp)) {
            needs_r0 = 1;
        }
    } else if (mode == SHCGEN_EA_DIRECT_MEMORY &&
               ((type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||
                (type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER ||
                (type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT)) {
        // The first label's symbol is GBR-relative if it has either GBR
        // attribute, from #pragma gbr_base or gbr_base1.
        if ((g_symbol_table[SHCGEN_ABS_INDEX(SHCGEN_EA_LAB0(operand))].attr &
             SHCGEN_ATTR_GBR_MASK) != 0) {
            if (SHCGEN_FPU_LEVEL() == 0 ||
                (type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_FLOAT) {
                needs_r0 = 1;
            }
        }
    }
    return needs_r0;
}
