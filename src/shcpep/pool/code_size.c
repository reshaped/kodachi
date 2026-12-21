// Move a record, estimate its code bytes, and convert a frame offset to an
// SP displacement.
#include "shcpep_literals.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

// The .sua reader retains only bit 0x20 of MOVI's misc byte. The
// zero extension that SHCASM would append for this bit never applies.
#define MOVI_ZERO_EXTEND 0x40

void SHC_CDECL move_psd_record(shcpep_psd *src, shcpep_psd *dst)
{
    unsigned char op;

    if (src == 0 || dst == 0 || src == dst) {
        return;
    }
    op = dst->op;
    if (op != SHC_OP_CASEJMP && op != SHC_OP_LABEL && op != SHC_OP_CLABEL &&
        op != SHC_OP_DLABEL && op != SHC_OP_FLABEL && op != SHC_OP_CTBL &&
        op != SHC_OP_CENT && op != SHC_OP_LINE && op != SHC_OP_ASM &&
        op != SHC_OP_PROGRAM) {
        if (dst->u1.ea1 != 0) {
            free_ea(dst->u1.ea1);
            dst->u1.ea1 = 0;
        }
        if (dst->u2.ea2 != 0) {
            free_ea(dst->u2.ea2);
            dst->u2.ea2 = 0;
        }
    }

    dst->op = src->op;
    dst->flg = src->flg;
    dst->misc = src->misc;
    dst->tmp = src->tmp;
    dst->sp_travel = src->sp_travel;
    dst->expno = src->expno;
    op = src->op;
    if (op == SHC_OP_CASEJMP) {
        SHCPEP_COPY_INLINE(dst, src);
        src->filno = 0;
        src->linno = 0;
        src->u1.casmin = 0;
        src->u2.val = 0;
    } else if (op >= SHC_OP_LABEL && op <= SHC_OP_FLABEL) {
        SHCPEP_COPY_INLINE(dst, src);
        src->filno = 0;
        src->linno = 0;
        src->u1.lbl.labno = 0;
        src->u1.lbl.pad_02 = 0;
        src->u2.val = 0;
    } else if (op == SHC_OP_CTBL || op == SHC_OP_CENT) {
        // Joining this case with the labels shortens VC6's code in R04 to R13
        // by 62 bytes.
        SHCPEP_COPY_INLINE(dst, src);
        src->filno = 0;
        src->linno = 0;
        src->u1.lbl.labno = 0;
        src->u1.lbl.pad_02 = 0;
        src->u2.val = 0;
    } else if (op == SHC_OP_LINE) {
        SHCPEP_COPY_INLINE(dst, src);
        src->filno = 0;
        src->linno = 0;
        src->u1.lin.state = 0;
        src->u1.lin.pad_01 = 0;
        src->u1.lin.pad_02 = 0;
        src->u2.val = 0;
    } else if (op == SHC_OP_ASM) {
        SHCPEP_COPY_INLINE(dst, src);
        src->filno = 0;
        src->linno = 0;
        src->u1.body_offset = 0;
        src->u2.asm_size = 0;
    } else if (op == SHC_OP_PROGRAM) {
        SHCPEP_COPY_INLINE(dst, src);
        src->filno = 0;
        src->linno = 0;
        src->u1.casmin = 0;
        src->u2.val = 0;
    } else {
        SHCPEP_COPY_POSITION(dst, src);
        src->filno = 0;
        src->linno = 0;
        if (src->u1.ea1 != 0) {
            dst->u1.ea1 = src->u1.ea1;
            src->u1.ea1 = 0;
        } else {
            dst->u1.ea1 = 0;
        }
        if (src->u2.ea2 != 0) {
            dst->u2.ea2 = src->u2.ea2;
            src->u2.ea2 = 0;
        } else {
            dst->u2.ea2 = 0;
        }
    }
    src->op = SHC_OP_DUMMY;
    src->flg = 0;
    src->misc = 0;
    src->tmp = SHCPEP_NO_TMP;
    src->sp_travel = 0;
    src->expno = 0;
}

#if SHC_RELEASE >= 5101
// SHCASM can build a signed word from immediate operands. The first
// instruction is in size already. Longer forms add an instruction for
// a frame address, so base is two bytes there and zero for MOVI.
// A value that fits in a single MOV adds no bytes.
#define ADD_IMMEDIATE_SIZE(base)                                               \
    do {                                                                       \
        if (disp >= -32768 && disp <= 32767 &&                                 \
            (g_driver_info_dup->extra_assembler &                              \
             SHCPEP_SYNTHESIZE_IMMEDIATE)) {                                   \
            int low = disp % 256;                                              \
            if (disp >= -128 && disp <= 127) {                                 \
            } else if (disp >= 128 && disp <= 255) {                           \
                size += 2;                                                     \
            } else if (disp >= 260 && disp <= 508 && disp % 4 == 0) {          \
                size += 2;                                                     \
            } else if (disp >= 0x7f80 && disp <= 0x7ffe) {                     \
                size += (base) + 4;                                            \
            } else if (disp == 0x7fff) {                                       \
                size += (base) + 2;                                            \
            } else if (low >= -128 && low <= 127) {                            \
                size += (base);                                                \
                if (low != 0) {                                                \
                    size += 2;                                                 \
                }                                                              \
            } else if (disp >= 1 && disp <= 0x7f7f && low >= 128) {            \
                size += (base) + 2;                                            \
            } else if (low < -128) {                                           \
                size += (base) + 2;                                            \
            }                                                                  \
        }                                                                      \
    } while (0)
#else
#define ADD_IMMEDIATE_SIZE(base) ((void)0)
#endif

#define CURRENT_FRAME g_func_aux_table[g_cur_func_idx]
// VC6 in R04 to R13 tests the masked word. Without the cast it tests just the
// high byte for interrupt and TRAPA flags.
#if SHC_VC6
#define FRAME_BITS(aux, mask) ((short)((aux)->flags & (mask)))
#else
#define FRAME_BITS(aux, mask) ((aux)->flags & (mask))
#endif
// VC4.1 in R10 to R03 loads the width into ECX before masking it. Treating flg
// as unsigned masks DL before widening. VC6 in R04 to R13 can reuse the
// unsigned result in the displacement limit.
#if SHC_VC4
#define MOVE_SIZE(rec) ((signed char)(rec)->flg & SHC_SIZE_MASK)
#else
#define MOVE_SIZE(rec) ((rec)->flg & SHC_SIZE_MASK)
#endif
#define STACK_KIND(aux) FRAME_BITS(aux, SHCPEP_AUX_SP_KIND)

short SHC_CDECL compute_record_code_size(shcpep_psd *rec)
{
    int disp;
    int row;
    int col;
    int total_frame;
    int size;
    shcpep_func_aux *aux;

    size = g_op_code_size_table[rec->op];
    switch (rec->op) {
// R04 to R13 put the ASM case after FMOV_IMM. Moving it here shifts VC6's jump
// table and changes the register holding the frame.
#if !SHC_VC6
    case SHC_OP_ASM:
        if (rec->u2.asm_size != 0) {
            size = (rec->u2.asm_size & 1) + rec->u2.asm_size + 2;
        }
        break;
#endif
    case SHC_OP_CTBL:
        // CTBL reuses the file number for the number of entries.
        size = rec->filno * 4;
        break;
    case SHC_OP_ENTER:
        aux = &CURRENT_FRAME;
        // Some tests below index g_func_aux_table again, though aux
        // holds the same record. Reading frame_size through aux changes
        // every release.
        if (FRAME_BITS(aux, SHCPEP_AUX_INTERRUPT) && STACK_KIND(aux)) {
            size += 8;
            if ((STACK_KIND(aux) == SHCPEP_AUX_SP_ADDRESS &&
                 get_symbol_gbr_bits(aux->sp.label) == 1) ||
                (STACK_KIND(&CURRENT_FRAME) == SHCPEP_AUX_SP_SYMBOL &&
                 get_symbol_gbr_bits(CURRENT_FRAME.sp.label) == 0)) {
                size += 2;
            }
        }
        size += count_frame_saves((short)g_cur_func_idx) * 2;
        if ((CURRENT_FRAME.flags & SHCPEP_OMIT_PR_SAVE) == 0) {
            size += 2;
        }
        // ENTER subtracts the frame size. -128 fits an immediate, but
        // the matching positive adjustment at EXIT takes two instructions.
        if (CURRENT_FRAME.frame_size != 0) {
            if (CURRENT_FRAME.frame_size <= 128) {
                size += 2;
            } else {
                size += 4;
            }
        }
        break;
    case SHC_OP_RETURN:
        // A shared epilogue saves space from two saved registers on.
        total_frame = count_frame_saves((short)g_cur_func_idx);
        if (total_frame >= 2) {
            size = g_op_code_size_table[SHC_OP_JUMP];
            break;
        }
        // Fall through.
    case SHC_OP_EXIT:
        aux = &CURRENT_FRAME;
        total_frame = aux->exit_sp_adjust + aux->frame_size;
        if (total_frame != 0) {
            if (total_frame < SHCPEP_ADD_IMMEDIATE_LIMIT) {
                size += 2;
            } else {
                size += 4;
            }
        }
        if ((aux->flags & SHCPEP_OMIT_PR_SAVE) == 0) {
            size += 2;
        }
        size += count_frame_saves((short)g_cur_func_idx) * 2;
        // The originals index the table again after count_frame_saves.
        // Without this reload, VC4.1's R10 is 20 bytes shorter, and its R26 to
        // R03 are 24 bytes shorter. VC6's R04 and R08 lose a byte, and its R11
        // and R13 change in 1730 bytes.
        aux = &CURRENT_FRAME;
        if (FRAME_BITS(aux, SHCPEP_AUX_INTERRUPT) && STACK_KIND(aux)) {
            size += 4;
        }
        if (FRAME_BITS(aux, SHCPEP_AUX_INTERRUPT) &&
            FRAME_BITS(aux, SHCPEP_AUX_TRAPA_EXIT)) {
            size += 2;
        } else {
            size += 4;
            if (!FRAME_BITS(aux, SHCPEP_AUX_INTERRUPT) &&
                (aux->gpr_mask != 0 || aux->fpr_mask != 0 ||
                 ((aux->flags & SHCPEP_OMIT_PR_SAVE) &&
                  (total_frame != 0 ||
                   (aux->sys_mask & (SHCPEP_SAVE_FPUL | SHCPEP_SAVE_FPSCR)) ||
                   (aux->mac_mask & (SHCPEP_SAVE_MACL | SHCPEP_SAVE_MACH)))))) {
                size -= 2;
            }
        }
        break;
    case SHC_OP_MOV_LOC:
#if !defined(_MSC_VER)
        if (MOVE_SIZE(rec) == 3) {
            break;
        }
        // GCC warns that col may be unset. It cannot carry the width
        // check across frame_offset_to_sp_displacement.
        col = 0;
#endif
        // Columns 0 to 2 select byte, word and long loads. Columns
        // 3 to 5 select the corresponding stores. A long move uses
        // column 6 for an FR load and 7 for an FR store.
        if (rec->misc & SHCPEP_MOV_LOC_STORE) {
            disp = frame_offset_to_sp_displacement(rec->u2.ea2->disp,
                                                   rec->sp_travel);
            switch (MOVE_SIZE(rec)) {
            case SHC_SIZE_BYTE:
                col = 3;
                break;
            case SHC_SIZE_WORD:
                col = 4;
                break;
            case SHC_SIZE_LONG:
                if (rec->u1.ea1->base >= SHC_REG_FR0 &&
                    rec->u1.ea1->base <= SHC_REG_FR15) {
                    col = 7;
                } else {
                    col = 5;
                }
                break;
            }
        } else {
            disp = frame_offset_to_sp_displacement(rec->u1.ea1->disp,
                                                   rec->sp_travel);
            switch (MOVE_SIZE(rec)) {
            case SHC_SIZE_BYTE:
                col = 0;
                break;
            case SHC_SIZE_WORD:
                col = 1;
                break;
            case SHC_SIZE_LONG:
                if (rec->u2.ea2->base >= SHC_REG_FR0 &&
                    rec->u2.ea2->base <= SHC_REG_FR15) {
                    col = 6;
                } else {
                    col = 2;
                }
                break;
            }
        }
        if (rec->tmp != 0) {
            if (disp == 0) {
                row = 6;
            } else if (disp > 0 && disp < (16 << (rec->flg & SHC_SIZE_MASK))) {
                row = 5;
            } else if (disp >= -128 && disp <= 127) {
                row = 4;
            } else {
                row = 7;
            }
        } else {
            if (disp == 0) {
                row = 3;
            } else if (disp > 0 && disp < (16 << (rec->flg & SHC_SIZE_MASK))) {
                row = 2;
            } else if (disp >= -128 && disp <= 127) {
                row = 1;
            } else {
                row = 0;
            }
        }
        size = g_mov_loc_size_table[row][col];
        if ((g_driver_info_dup->extra_assembler & SHCPEP_NOP_AFTER_R0_COPY) &&
            row == 2 && (col == 3 || col == 4) && rec->tmp == 0 &&
            !(rec->flg & SHCPEP_IN_DELAY_SLOT)) {
            size += 2;
        }
        if (row == 2 && (col == 0 || col == 1) &&
            rec->u1.ea1->base == SHC_REG_R0) {
            size -= 2;
        }
        if (row == 5 && (col == 3 || col == 4) &&
            rec->u2.ea2->base == SHC_REG_R0) {
            size -= 4;
        }
        if (row == 0 || row == 7) {
            ADD_IMMEDIATE_SIZE(2);
        }
        break;
    case SHC_OP_MOVA_LC:
        disp =
            frame_offset_to_sp_displacement(rec->u1.ea1->disp, rec->sp_travel);
        if (disp != 0) {
            size += 4;
            ADD_IMMEDIATE_SIZE(2);
        } else {
            size += 2;
            if ((g_driver_info_dup->extra_assembler &
                 SHCPEP_NOP_AFTER_R0_COPY) &&
                !(rec->flg & SHCPEP_IN_DELAY_SLOT) &&
                rec->u2.ea2->base == SHC_REG_R0) {
                size += 2;
            }
        }
        break;
    case SHC_OP_MOVI:
#if SHC_RELEASE >= 5101
        if (rec->u1.ea1->labels == 0) {
            disp = rec->u1.ea1->disp;
            ADD_IMMEDIATE_SIZE(0);
        }
#endif
        if (!(rec->misc & MOVI_ZERO_EXTEND)) {
            size -= 2;
        }
        break;
    case SHC_OP_FMOV_IMM:
        if (rec->tmp == 0) {
            size = 4;
        } else {
            size = 6;
        }
        break;
#if SHC_VC6
    case SHC_OP_ASM:
        if (rec->u2.asm_size != 0) {
            size = (rec->u2.asm_size & 1) + rec->u2.asm_size + 2;
        }
        break;
#endif
    case SHC_OP_MOV:
        if ((g_driver_info_dup->extra_assembler & SHCPEP_NOP_AFTER_R0_COPY) &&
            !(rec->flg & SHCPEP_IN_DELAY_SLOT) &&
            SHC_EA_MODE(rec->u1.ea1) == SHC_EA_REG &&
            SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG &&
            rec->u2.ea2->base == SHC_REG_R0) {
            size += 2;
        }
        break;
#if SHC_RELEASE >= 5111
    case SHC_OP_FDIV:
    case SHC_OP_FSQRT:
        // SHCASM can follow either operation with an FMOV to itself.
        // It leaves either one alone in a delay slot.
        if (g_driver_info_dup->cpu == SHCPEP_CPU_SH3 &&
            (g_driver_info_dup->fpu_flags & SHC_FPU_PRESENT) &&
            !(rec->flg & SHCPEP_IN_DELAY_SLOT)) {
            size += 2;
        }
        break;
#endif
#if SHC_RELEASE == 5010
    case SHC_OP_SHAD:
    case SHC_OP_SHLD:
        if ((g_driver_info_dup->extra_assembler &
             SHCPEP_NOP_BEFORE_DYNAMIC_SHIFT) &&
            !(rec->flg & SHCPEP_IN_DELAY_SLOT)) {
            size += 2;
        }
        break;
    // R10 expands these four operations into fixed sequences.
    case SHC_OP_FADD:
    case SHC_OP_FMUL:
    case SHC_OP_FDIV:
        if (g_driver_info_dup->extra_assembler & SHCPEP_EXPAND_FLOAT_OPS) {
            size = 30;
        }
        break;
    case SHC_OP_FSUB:
        if (g_driver_info_dup->extra_assembler & SHCPEP_EXPAND_FLOAT_OPS) {
            size = 32;
        }
        break;
#endif
    default:
        break;
    }
    if (rec->flg & SHCPEP_IN_DELAY_SLOT) {
        size -= 2;
    }
    return (short)size;
}

int SHC_CDECL frame_offset_to_sp_displacement(int disp, int sp_travel)
{
    int frame;
    int saves;

    frame = CURRENT_FRAME.frame_size;
    if (disp >= 0) {
        saves = count_frame_saves((short)g_cur_func_idx) * 4;
        if (!(CURRENT_FRAME.flags & SHCPEP_OMIT_PR_SAVE)) {
            saves += 4;
        }
    } else {
        saves = 0;
        disp += 4;
    }
    return frame + saves + sp_travel + disp;
}
