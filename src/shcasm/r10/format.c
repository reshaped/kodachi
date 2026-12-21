// Select an instruction's format, for R10's scheduler and its encoder.
#include "shcasm_encode.h"

int SHC_CDECL select_instruction_format(shcasm_inst_record *rec)
{
    unsigned char index;
    shcasm_opcode_match_entry *variant;

    index = SHCASM_NO_FORMAT;
    if (g_opcode_format_index[SHCASM_OPCODE(rec)].fmt_idx != SHCASM_NO_FORMAT) {
        index = g_opcode_format_index[SHCASM_OPCODE(rec)].fmt_idx;
    } else if (g_opcode_format_index[SHCASM_OPCODE(rec)].variants != 0) {
        for (variant = g_opcode_format_index[SHCASM_OPCODE(rec)].variants;
             variant->fmt_idx != SHCASM_NO_FORMAT; variant++) {
            if ((rec->flags & SHC_SIZE_MASK) == variant->size_kind &&
                (rec->u1.op1 == 0 ||
                 SHCASM_EA_MODE(rec->u1.op1) == variant->op1_mode) &&
                (rec->u2.op2 == 0 ||
                 SHCASM_EA_MODE(rec->u2.op2) == variant->op2_mode)) {
                // LDC and LDS have a variant for each control or system
                // register they write, and STC and STS for each they read.
                if (SHCASM_OPCODE(rec) == SHC_OP_LDC ||
                    SHCASM_OPCODE(rec) == SHC_OP_LDS) {
#if !defined(_MSC_VER)
                    // The original reads a null operand's reg.
                    if (rec->u2.op2 == 0) {
                        return SHCASM_NO_FORMAT;
                    }
#endif
                    if (rec->u2.op2->reg == variant->reg_match) {
                        break;
                    }
                } else if (SHCASM_OPCODE(rec) == SHC_OP_STC ||
                           SHCASM_OPCODE(rec) == SHC_OP_STS) {
#if !defined(_MSC_VER)
                    if (rec->u1.op1 == 0) {
                        return SHCASM_NO_FORMAT;
                    }
#endif
                    if (rec->u1.op1->reg == variant->reg_match) {
                        break;
                    }
                } else {
                    break;
                }
            }
        }
        index = variant->fmt_idx;
    }
    return index;
}
