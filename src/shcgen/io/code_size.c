// SHCGEN's estimate of the bytes a record takes, by which it places labels and
// literal pools before SHCASM's relaxation settles the sizes.
#include "shcgen_psd.h"

// Whether ENTER and EXIT take their larger estimate. R26 and R28 ask for
// flush-and-truncate mode, even on the SH-4. R10 takes every SH-4, and from R31
// on every CPU with an FPU counts.
#if SHC_RELEASE == 5010
#define RECORD_HAS_FPU(request)                                                \
    (((request)->cpu == SHCGEN_CPU_SH3 &&                                      \
      (request)->fpu_flags == SHCGEN_FPU_SH3E)                                 \
         ? 1                                                                   \
         : ((request)->cpu == SHCGEN_CPU_SH4 ? 2 : 0))
#elif SHC_RELEASE < 5031
#define RECORD_HAS_FPU(request)                                                \
    (((request)->cpu == SHCGEN_CPU_SH3 &&                                      \
      (request)->fpu_flags == SHCGEN_FPU_SH3E) ||                              \
     ((request)->cpu == SHCGEN_CPU_SH4 &&                                      \
      (request)->fpu_flags == SHCGEN_FPU_SH3E))
#else
#define RECORD_HAS_FPU(request)                                                \
    (((request)->fpu_flags & SHCGEN_FPU_PRESENT) != 0)
#endif

// The pseudo-instructions' estimates. ENTER's and EXIT's reserve room for
// register saves, whatever the function saves.
#define ENTER_BYTES_FPU 90
#define ENTER_BYTES 54
#define EXIT_BYTES_FPU 84
#define EXIT_BYTES 48
#define RETURN_BYTES 16
#define MOV_LOC_BYTES SHCGEN_FROM_R01(6, 12)
#define MOVA_LC_BYTES SHCGEN_FROM_R01(4, 10)
// FMOV_IMM, when its work register is R0 and when it isn't.
#define FMOV_IMM_R0_BYTES 4
#define FMOV_IMM_BYTES 6
// The sequences SHCASM expands R10's FADD, FMUL, FDIV and FSUB to under
// SHCGEN_ASM_EXPAND_FLOAT_OPS.
#define EXPANDED_FLOAT_BYTES 30
#define EXPANDED_FSUB_BYTES 32

SHCGEN_FROM_R01(int, short) SHC_CDECL compute_record_code_size(shcgen_psd *rec)
{
    int size;

    size = g_op_code_size_table[rec->op];
    switch (rec->op) {
    case SHC_OP_CTBL:
        // A CTBL record keeps its entry count in filno, 4 bytes each.
        size = (int)rec->filno * 4;
        break;
    case SHC_OP_ENTER:
        if (RECORD_HAS_FPU(g_stage_request)) {
            size = ENTER_BYTES_FPU;
        } else {
            size = ENTER_BYTES;
        }
        break;
    case SHC_OP_RETURN:
        size = RETURN_BYTES;
        break;
    case SHC_OP_EXIT:
        if (RECORD_HAS_FPU(g_stage_request)) {
            size = EXIT_BYTES_FPU;
        } else {
            size = EXIT_BYTES;
        }
        break;
    case SHC_OP_MOV_LOC:
        size = MOV_LOC_BYTES;
        break;
    case SHC_OP_MOVA_LC:
        size = MOVA_LC_BYTES;
        break;
    case SHC_OP_MOVI:
#if SHC_RELEASE >= 5101
    {
        int disp;
        int low;

        if (rec->first.operand->labels == 0 &&
            (disp = rec->first.operand->disp) >= -32768 && disp <= 32767 &&
            (SHCGEN_ASM_FLAGS_HI(g_stage_request) &
             SHCGEN_ASM_BUILD_IMMEDIATE) != 0) {
            // Here SHCASM builds disp from MOV #imm, then ADDs or a shift.
            // The estimate counts the ADDs but can miss the shift. For 256,
            // MOV #1 and SHLL8, it adds nothing. low keeps disp's sign.
            low = disp % 256;
            if (disp < -128 || disp > 127) {
                if ((disp >= 128 && disp <= 255) ||
                    (disp >= 260 && disp <= 508 && disp % 4 == 0)) {
                    size += 2;
                } else if (disp >= 0x7f80 && disp <= 0x7ffe) {
                    size += 4;
                } else if (disp == 0x7fff) {
                    size += 2;
                } else if (low >= -128 && low <= 127) {
                    if (low != 0) {
                        size += 2;
                    }
                } else if ((disp >= 1 && disp <= 0x7f7f && low >= 128) ||
                           low < -128) {
                    size += 2;
                }
            }
        }
    }
#endif
        if ((rec->misc & SHCGEN_ZERO_EXTEND) == 0) {
            size -= 2;
        }
        break;
    case SHC_OP_FMOV_IMM:
        size = (rec->tmp == SHC_REG_R0) ? FMOV_IMM_R0_BYTES : FMOV_IMM_BYTES;
        break;
    case SHC_OP_ASM:
        // An asm_size of 0 keeps the table's estimate. Any other size rounds
        // up to whole instructions, plus a word to align to 4.
        if (rec->second.asm_size != 0) {
            size = (rec->second.asm_size & 1) + rec->second.asm_size + 2;
        }
        break;
    case SHC_OP_MOV:
        if ((SHCGEN_ASM_FLAGS_HI(g_stage_request) & SHCGEN_ASM_PAD_MOV_R0) !=
                0 &&
            (rec->flg & SHCGEN_IN_DELAY_SLOT) == 0 &&
            (rec->first.operand->type & SHC_EA_MODE_MASK) == SHC_EA_REG &&
            (rec->second.operand->type & SHC_EA_MODE_MASK) == SHC_EA_REG &&
            rec->second.operand->base == SHC_REG_R0) {
            size += 2;
        }
        break;
#if SHC_RELEASE >= 5111
    // From R11 an SH-3E FDIV or FSQRT outside a delay slot grows by a word.
    case SHC_OP_FDIV:
    case SHC_OP_FSQRT:
        if (g_stage_request->cpu == SHCGEN_CPU_SH3 &&
            (g_stage_request->fpu_flags & SHCGEN_FPU_PRESENT) != 0 &&
            (rec->flg & SHCGEN_IN_DELAY_SLOT) == 0) {
            size += 2;
        }
        break;
#endif
#if SHC_RELEASE == 5010
    case SHC_OP_SHAD:
    case SHC_OP_SHLD:
        if ((SHCGEN_ASM_FLAGS_HI(g_stage_request) & SHCGEN_ASM_PAD_SHIFT) !=
                0 &&
            (rec->flg & SHCGEN_IN_DELAY_SLOT) == 0) {
            size += 2;
        }
        break;
    case SHC_OP_FADD:
    case SHC_OP_FMUL:
    case SHC_OP_FDIV:
        if ((SHCGEN_ASM_FLAGS_LO(g_stage_request) &
             SHCGEN_ASM_EXPAND_FLOAT_OPS) != 0) {
            size = EXPANDED_FLOAT_BYTES;
        }
        break;
    case SHC_OP_FSUB:
        if ((SHCGEN_ASM_FLAGS_LO(g_stage_request) &
             SHCGEN_ASM_EXPAND_FLOAT_OPS) != 0) {
            size = EXPANDED_FSUB_BYTES;
        }
        break;
#endif
    default:
        break;
    }
    if ((rec->flg & SHCGEN_IN_DELAY_SLOT) != 0) {
        size -= 2;
    }
    return size;
}
