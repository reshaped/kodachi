// An instruction record's code size before layout, the registers that a
// function saves, and the distance of a frame slot from R15.

#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_relax.h"
#include "shcasm_state.h"

// Count a 16-bit operand's code past its first instruction, where
// SHCASM_SYNTHESIZE_IMMEDIATE builds the operand instead of loading it. shll8
// is the SHLL8 that the longer sequences have. It is 2, but a MOVI passes 0 and
// comes out 2 bytes short unless it has SHCASM_ZERO_EXTEND.
#if SHC_RELEASE >= 5101
// A value that fits in a single MOV adds no bytes.
#define ADD_IMMEDIATE_SIZE(shll8)                                              \
    do {                                                                       \
        if (SHCASM_FITS_WORD(operand) &&                                       \
            (g_request_copy->extra_assembler & SHCASM_SYNTHESIZE_IMMEDIATE)) { \
            low = operand % 256;                                               \
            if (SHCASM_FITS_BYTE(operand)) {                                   \
            } else if (operand >= 128 && operand <= 255) {                     \
                new_size += 2;                                                 \
            } else if (operand >= 260 && operand <= 508 && operand % 4 == 0) { \
                new_size += 2;                                                 \
            } else if (operand >= 0x7f80 && operand <= 0x7ffe) {               \
                new_size += (shll8) + 4;                                       \
            } else if (operand == 0x7fff) {                                    \
                new_size += (shll8) + 2;                                       \
            } else if (SHCASM_FITS_BYTE(low)) {                                \
                new_size += (shll8);                                           \
                if (low != 0) {                                                \
                    new_size += 2;                                             \
                }                                                              \
            } else if (operand >= 1 && operand <= 0x7f7f && low >= 128) {      \
                new_size += (shll8) + 2;                                       \
            } else if (low < -128) {                                           \
                new_size += (shll8) + 2;                                       \
            }                                                                  \
        }                                                                      \
    } while (0)
#else
#define ADD_IMMEDIATE_SIZE(shll8) ((void)0)
#endif

// R10's sequences for FADD, FMUL and FDIV, and for FSUB, in bytes.
#define FLOAT_OP_BYTES 30
#define FSUB_BYTES 32

short SHC_CDECL compute_record_code_size(shcasm_inst_record *rec)
{
    int row;
    int new_size;
    int saved_count;
    int access_column;
    int operand;
    int sp_adjust;
#if SHC_RELEASE >= 5101
    int low; // In ADD_IMMEDIATE_SIZE's block it moves VC4.1's registers.
#endif

    // R26 and R28 store the 0 first. Without it they are 7 bytes shorter.
    new_size = 0;
    new_size += g_op_code_size_table[SHCASM_OPCODE(rec)];
    switch (SHCASM_OPCODE(rec)) {
    case SHC_OP_CTBL:
        // A CTBL's file_no counts its 4-byte entries.
        new_size = rec->file_no * 4;
        break;
    case SHC_OP_ENTER:
        if (SHCASM_SWITCHES_STACK(SHCASM_SIZED_FUNCTION)) {
            new_size += 8;
            if (((SHCASM_SIZED_FUNCTION.flags & SHC_AUX_SP_MASK) ==
                     SHC_AUX_SP_ADDRESS &&
                 get_symbol_attribute_bits(SHCASM_SIZED_FUNCTION.u10.sym_id) ==
                     SHCASM_SYM_ATTR_G0) ||
                ((SHCASM_SIZED_FUNCTION.flags & SHC_AUX_SP_MASK) ==
                     SHC_AUX_SP_SYMBOL &&
                 get_symbol_attribute_bits(SHCASM_SIZED_FUNCTION.u10.sym_id) ==
                     0)) {
                new_size += 2;
            }
        }
        new_size += count_saved_registers((short)g_current_aux_index) * 2;
        if ((SHCASM_SIZED_FUNCTION.flags & SHC_AUX_NO_PR_SAVE) == 0) {
            new_size += 2;
        }
        // R26 and R28 test for 0 first, here and for sp_adjust below.
        // Removing either empty branch alone makes R26's and R28's code 5
        // bytes shorter.
        if (SHCASM_SIZED_FUNCTION.frame_size == 0) {
        } else if (SHCASM_SIZED_FUNCTION.frame_size <=
                   SHCASM_ADD_IMMEDIATE_LIMIT) {
            new_size += 2;
        } else {
            new_size += 4;
        }
        break;
    case SHC_OP_RETURN:
        saved_count = count_saved_registers((short)g_current_aux_index);
        if (saved_count >= SHCASM_SHARED_EXIT_REGISTERS) {
            new_size = g_op_code_size_table[SHC_OP_JUMP];
            break;
        }
        // Fall through.
    case SHC_OP_EXIT:
#if SHC_VC4 && SHC_RELEASE == 5028
        // VC4.0 adds exit_sp_adjust first in either order. With the + 0 it
        // adds frame_size first, as R28's original does.
        sp_adjust = g_aux_record_table[g_current_aux_index + 0].frame_size +
                    SHCASM_SIZED_FUNCTION.exit_sp_adjust;
#else
        sp_adjust = SHCASM_SIZED_FUNCTION.exit_sp_adjust +
                    SHCASM_SIZED_FUNCTION.frame_size;
#endif
        if (sp_adjust == 0) {
        } else if (sp_adjust < SHCASM_ADD_IMMEDIATE_LIMIT) {
            new_size += 2;
        } else {
            new_size += 4;
        }
        if ((SHCASM_SIZED_FUNCTION.flags & SHC_AUX_NO_PR_SAVE) == 0) {
            new_size += 2;
        }
        new_size += count_saved_registers((short)g_current_aux_index) * 2;
        if (SHCASM_SWITCHES_STACK(SHCASM_SIZED_FUNCTION)) {
            new_size += 4;
        }
        if ((SHCASM_SIZED_FUNCTION.flags & SHC_AUX_INTERRUPT) &&
            (SHCASM_SIZED_FUNCTION.flags & SHC_AUX_TRAPA_EXIT)) {
            new_size += 2;
        } else {
            // RTS's slot can take the last instruction before it.
            new_size += 4;
            if ((SHCASM_SIZED_FUNCTION.flags & SHC_AUX_INTERRUPT) == 0 &&
                (SHCASM_SIZED_FUNCTION.save_mask_gp != 0 ||
                 SHCASM_SIZED_FUNCTION.save_mask_fp != 0 ||
                 ((SHCASM_SIZED_FUNCTION.flags & SHC_AUX_NO_PR_SAVE) &&
                  (sp_adjust != 0 ||
                   (SHCASM_SIZED_FUNCTION.sys_mask &
                    (SHC_SAVE_FPUL | SHC_SAVE_FPSCR)) ||
                   (SHCASM_SIZED_FUNCTION.mac_mask &
                    (SHC_SAVE_MACL | SHC_SAVE_MACH)))))) {
                new_size -= 2;
            }
        }
        break;
    case SHC_OP_MOV_LOC:
#if !defined(_MSC_VER)
        // A quad access leaves access_column unset in the original, which
        // then indexes g_mv_loc_size_table with it.
        access_column = rec->flags & SHC_SIZE_MASK;
        if (access_column == SHCASM_SIZE_QUAD) {
            break;
        }
#endif
        if (rec->flags2 & SHCASM_MOV_LOC_STORE) {
            operand = frame_offset_to_sp_displacement(rec->u2.op2->offset,
                                                      rec->stack_adj);
            switch (rec->flags & SHC_SIZE_MASK) {
            case SHC_SIZE_BYTE:
                access_column = SHCASM_STORE_BYTE;
                break;
            case SHC_SIZE_WORD:
                access_column = SHCASM_STORE_WORD;
                break;
            case SHC_SIZE_LONG:
                if (rec->u1.op1->reg >= SHC_REG_FR0 &&
                    rec->u1.op1->reg <= SHC_REG_FR15) {
                    access_column = SHCASM_STORE_FR;
                } else {
                    access_column = SHCASM_STORE_LONG;
                }
                break;
            default:
                break;
            }
        } else {
            operand = frame_offset_to_sp_displacement(rec->u1.op1->offset,
                                                      rec->stack_adj);
            switch (rec->flags & SHC_SIZE_MASK) {
            case SHC_SIZE_BYTE:
                access_column = SHCASM_LOAD_BYTE;
                break;
            case SHC_SIZE_WORD:
                access_column = SHCASM_LOAD_WORD;
                break;
            case SHC_SIZE_LONG:
                if (rec->u2.op2->reg >= SHC_REG_FR0 &&
                    rec->u2.op2->reg <= SHC_REG_FR15) {
                    access_column = SHCASM_LOAD_FR;
                } else {
                    access_column = SHCASM_LOAD_LONG;
                }
                break;
            default:
                break;
            }
        }
        if (rec->scratch_reg != 0) {
            if (operand == 0) {
                row = SHCASM_SCRATCH_ZERO;
            } else if (SHCASM_FITS_DISP4(operand, rec->flags & SHC_SIZE_MASK)) {
                row = SHCASM_SCRATCH_DISP4;
            } else if (SHCASM_FITS_BYTE(operand)) {
                row = SHCASM_SCRATCH_IMM8;
            } else {
                row = SHCASM_SCRATCH_WIDE;
            }
        } else {
            if (operand == 0) {
                row = SHCASM_R0_ZERO;
            } else if (SHCASM_FITS_DISP4(operand, rec->flags & SHC_SIZE_MASK)) {
                row = SHCASM_R0_DISP4;
            } else if (SHCASM_FITS_BYTE(operand)) {
                row = SHCASM_R0_IMM8;
            } else {
                row = SHCASM_R0_WIDE;
            }
        }
        new_size = g_mv_loc_size_table[row][access_column];
        if ((g_request_copy->extra_assembler & SHCASM_NOP_AFTER_R0_MOVE) &&
            row == SHCASM_R0_DISP4 &&
            (access_column == SHCASM_STORE_BYTE ||
             access_column == SHCASM_STORE_WORD) &&
            rec->scratch_reg == 0 && (rec->flags & SHCASM_IN_DELAY_SLOT) == 0) {
            new_size += 2;
        }
        // relax_mv_loc_record takes these two savings where the moved register
        // is R0. Here the test reads the frame slot's operand, whose register
        // is SHC_REG_FRAME, so the estimate never takes them.
        if (row == SHCASM_R0_DISP4 &&
            (access_column == SHCASM_LOAD_BYTE ||
             access_column == SHCASM_LOAD_WORD) &&
            rec->u1.op1->reg == SHC_REG_R0) {
            new_size -= 2;
        }
        if (row == SHCASM_SCRATCH_DISP4 &&
            (access_column == SHCASM_STORE_BYTE ||
             access_column == SHCASM_STORE_WORD) &&
            rec->u2.op2->reg == SHC_REG_R0) {
            new_size -= 4;
        }
#if SHC_RELEASE >= 5101
        if (row == SHCASM_R0_WIDE || row == SHCASM_SCRATCH_WIDE) {
            ADD_IMMEDIATE_SIZE(2);
        }
#endif
        break;
    case SHC_OP_MOVA_LC:
        operand = frame_offset_to_sp_displacement(rec->u1.op1->offset,
                                                  rec->stack_adj);
        if (operand != 0) {
            new_size += 4;
            ADD_IMMEDIATE_SIZE(2);
        } else {
            // Only a lone MOV R15,R0 can need a NOP. Any other displacement
            // has an ADD after the MOV.
            new_size += 2;
            if ((g_request_copy->extra_assembler & SHCASM_NOP_AFTER_R0_MOVE) &&
                (rec->flags & SHCASM_IN_DELAY_SLOT) == 0 &&
                rec->u2.op2->reg == SHC_REG_R0) {
                new_size += 2;
            }
        }
        break;
    case SHC_OP_MOVI:
#if SHC_RELEASE >= 5101
        if (rec->u1.op1->labels == 0) {
            operand = rec->u1.op1->offset;
            ADD_IMMEDIATE_SIZE(0);
        }
#endif
        if ((rec->flags2 & SHCASM_ZERO_EXTEND) == 0) {
            new_size -= 2;
        }
        break;
    case SHC_OP_FMOV_IMM:
        if (rec->scratch_reg == 0) {
            new_size = 4;
        } else {
            new_size = 6;
        }
        break;
    case SHC_OP_ASM:
        if (rec->u2.inline_size != 0) {
            new_size = (rec->u2.inline_size & 1) + rec->u2.inline_size + 2;
        }
        break;
    case SHC_OP_MOV:
        if ((g_request_copy->extra_assembler & SHCASM_NOP_AFTER_R0_MOVE) &&
            (rec->flags & SHCASM_IN_DELAY_SLOT) == 0 &&
            SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_REG &&
            SHCASM_EA_MODE(rec->u2.op2) == SHC_EA_REG &&
            rec->u2.op2->reg == SHC_REG_R0) {
            new_size += 2;
        }
        break;
#if SHC_RELEASE >= 5111
    case SHC_OP_FDIV:
    case SHC_OP_FSQRT:
        // SH-3E takes an FMOV after either one, outside a delay slot.
        if (SHCASM_IS_SH3E(g_request_copy) &&
            (rec->flags & SHCASM_IN_DELAY_SLOT) == 0) {
            new_size += 2;
        }
        break;
#endif
#if SHC_RELEASE == 5010
    case SHC_OP_SHAD:
    case SHC_OP_SHLD:
        if ((g_request_copy->extra_assembler & SHCASM_R10_PREFIX_SHIFTS) &&
            (rec->flags & SHCASM_IN_DELAY_SLOT) == 0) {
            new_size += 2;
        }
        break;
    case SHC_OP_FADD:
    case SHC_OP_FMUL:
    case SHC_OP_FDIV:
        if (g_request_copy->extra_assembler & SHCASM_R10_EXPAND_FLOAT_OPS) {
            new_size = FLOAT_OP_BYTES;
        }
        break;
    case SHC_OP_FSUB:
        if (g_request_copy->extra_assembler & SHCASM_R10_EXPAND_FLOAT_OPS) {
            new_size = FSUB_BYTES;
        }
        break;
#endif
    }
    if (rec->flags & SHCASM_IN_DELAY_SLOT) {
        new_size -= 2;
    }
    return (short)new_size;
}

// A function's 16 general registers, and its 16 floating ones, each have a bit
// in one of its two save masks.
#define SAVE_MASK_REGISTERS 16

short SHC_CDECL count_saved_registers(short aux_idx)
{
    short test_bit;
    short saved_gp_registers;
    short saved_fp_registers;
    short register_count;
    short reg_index;

    saved_gp_registers = g_aux_record_table[aux_idx].save_mask_gp;
    saved_fp_registers = g_aux_record_table[aux_idx].save_mask_fp;
    test_bit = 1;
    register_count = 0;
    for (reg_index = 0; reg_index < SAVE_MASK_REGISTERS; reg_index++) {
        if (saved_gp_registers & test_bit) {
            register_count++;
        }
        if (saved_fp_registers & test_bit) {
            register_count++;
        }
        test_bit <<= 1;
    }
    if (SHCASM_SWITCHES_STACK(g_aux_record_table[aux_idx])) {
        if (saved_gp_registers & SHCASM_SAVES_REG15) {
            register_count--;
        }
        if (saved_gp_registers & SHCASM_SAVES_REG0) {
            register_count--;
        }
    }
    if (g_aux_record_table[aux_idx].mac_mask & SHC_SAVE_MACH) {
        register_count++;
    }
    if (g_aux_record_table[aux_idx].mac_mask & SHC_SAVE_MACL) {
        register_count++;
    }
    if (g_aux_record_table[aux_idx].sys_mask & SHC_SAVE_FPUL) {
        register_count++;
    }
    if (g_aux_record_table[aux_idx].sys_mask & SHC_SAVE_FPSCR) {
        register_count++;
    }
    return register_count;
}

int SHC_CDECL frame_offset_to_sp_displacement(int frame_off, int stack_adj)
{
    int unused_local;
    int local_bytes;
    int saved_bytes;

    (void)sizeof(unused_local); // R26's and R28's frames have room for it.
    local_bytes = SHCASM_SIZED_FUNCTION.frame_size;
    if (frame_off >= 0) {
        saved_bytes = count_saved_registers((short)g_current_aux_index) * 4;
        if ((SHCASM_SIZED_FUNCTION.flags & SHC_AUX_NO_PR_SAVE) == 0) {
            saved_bytes += 4;
        }
    } else {
        saved_bytes = 0;
        frame_off += 4;
    }
    return saved_bytes + local_bytes + stack_adj + frame_off;
}

int SHC_CDECL frame_offset_to_sp_displacement_for_pass(int frame_off,
                                                       int stack_adj, int pass)
{
    int local_bytes;
    int saved_bytes;
    short function_label;
    short frame_index;

    if (pass == SHCASM_FINAL_PASS) {
        function_label = g_function_label_pass2;
    } else if (pass == 0) {
        function_label = g_function_label_pass0;
    } else {
        function_label = g_function_label_pass1;
    }
    frame_index = find_symbol_by_id(function_label)->aux_index;
    local_bytes = g_aux_record_table[frame_index].frame_size;
    if (frame_off >= 0) {
        saved_bytes = count_saved_registers(frame_index) * 4;
        if ((g_aux_record_table[frame_index].flags & SHC_AUX_NO_PR_SAVE) == 0) {
            saved_bytes += 4;
        }
    } else {
        saved_bytes = 0;
        frame_off += 4;
    }
    return saved_bytes + local_bytes + stack_adj + frame_off;
}
