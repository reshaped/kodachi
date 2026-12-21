// The instruction encoder, and the operand encoders that the formats name.

#include "shcasm_encode.h"
#include "shcasm_iop.h"
#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_state.h"
#include "shcasm_sysrof.h"

// Whether the pass writes an instruction's text, in an object listing or in
// assembly output.
#define WRITES_TEXT                                                            \
    ((g_request->list_flags & SHCASM_LIST_OBJECT) ||                           \
     g_request->code_mode != SHCASM_OUTPUT_OBJECT)

// Set channel to the one that gets the text.
#define CHOOSE_TEXT_CHANNEL(channel)                                           \
    do {                                                                       \
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {                      \
            (channel) = SHCASM_CHANNEL_LISTING;                                \
        } else {                                                               \
            (channel) = SHCASM_CHANNEL_TEXT;                                   \
        }                                                                      \
    } while (0)

// Write op's labels, if it has any, and set has_labels to whether it has.
#define WRITE_LABELS(channel, op, has_labels)                                  \
    do {                                                                       \
        (has_labels) = 0;                                                      \
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {                      \
            if ((op)->labels != 0) {                                           \
                print_label_ref_expression_to_listing((op)->labels, 0);        \
                (has_labels) = 1;                                              \
            }                                                                  \
        } else if ((op)->labels != 0) {                                        \
            print_label_ref_expression((channel), (op)->labels, 0);            \
            (has_labels) = 1;                                                  \
        }                                                                      \
    } while (0)

// Whether op is one symbol less the start of $G0, which a relocation gives.
#define IS_FROM_G0(op)                                                         \
    ((op)->labels != 0 && (op)->labels->sym2 == SHC_LABEL_GBR_BASE &&          \
     (op)->labels->next == 0)

// Where an instruction's low byte lies. A big-endian target has it second.
#define LOW_BYTE_LOCATION                                                      \
    ((char)g_request->little_endian == 0 ? g_location_counter + 1              \
                                         : g_location_counter)

void SHC_CDECL assemble_instruction(shcasm_inst_record *rec)
{
    unsigned char format_idx;
    short instruction;
#if SHC_RELEASE != 5010
    shcasm_opcode_match_entry *entry;
#endif
    short channel;

#if !defined(_MSC_VER)
    // Every read follows a store, which a compiler can't see.
    channel = 0;
#endif
#if SHC_RELEASE >= 5103
    if (g_request->iop_enabled) {
        collect_iop_instruction(rec);
    }
#endif
    if (rec->u1.op1 != 0) {
        check_operand_registers(rec->u1.op1);
    }
    if (rec->u2.op2 != 0) {
        check_operand_registers(rec->u2.op2);
    }
#if SHC_RELEASE == 5010
    format_idx = (unsigned char)select_instruction_format(rec);
    if (format_idx == SHCASM_NO_FORMAT) {
        report_message_at_source_line(rec->file_no, rec->line_no,
                                      SHCASM_MSG_NO_INSTRUCTION_FORMAT, 0, 0);
    }
#else
    if (g_opcode_format_index[SHCASM_OPCODE(rec)].fmt_idx != SHCASM_NO_FORMAT) {
        format_idx = g_opcode_format_index[SHCASM_OPCODE(rec)].fmt_idx;
    } else if (g_opcode_format_index[SHCASM_OPCODE(rec)].variants != 0) {
        for (entry = g_opcode_format_index[SHCASM_OPCODE(rec)].variants;
             entry->fmt_idx != SHCASM_NO_FORMAT; entry++) {
            if (entry->size_kind == (rec->flags & SHC_SIZE_MASK) &&
                (rec->u1.op1 == 0 ||
                 entry->op1_mode == SHCASM_EA_MODE(rec->u1.op1)) &&
                (rec->u2.op2 == 0 ||
                 entry->op2_mode == SHCASM_EA_MODE(rec->u2.op2))) {
                if (SHCASM_OPCODE(rec) == SHC_OP_LDC ||
                    SHCASM_OPCODE(rec) == SHC_OP_LDS) {
                    if (entry->reg_match == rec->u2.op2->reg) {
                        break;
                    }
                } else if (SHCASM_OPCODE(rec) == SHC_OP_STC ||
                           SHCASM_OPCODE(rec) == SHC_OP_STS) {
                    if (entry->reg_match == rec->u1.op1->reg) {
                        break;
                    }
                } else {
                    break;
                }
            }
        }
        format_idx = entry->fmt_idx;
        if (format_idx == SHCASM_NO_FORMAT) {
            report_message_at_source_line(rec->file_no, rec->line_no,
                                          SHCASM_MSG_NO_INSTRUCTION_FORMAT, 0,
                                          0);
        }
    } else {
        report_message_at_source_line(rec->file_no, rec->line_no,
                                      SHCASM_MSG_NO_INSTRUCTION_FORMAT, 0, 0);
#if !defined(_MSC_VER)
        return; // The message exits, but a compiler can't see that.
#endif
    }
#endif
    if (g_request->list_flags & SHCASM_LIST_OBJECT) {
        format_listing_location(g_location_counter);
    }
    instruction = g_instruction_format_table[format_idx].base_opcode;
    if (g_request->list_flags & SHCASM_LIST_OBJECT) {
        channel = SHCASM_CHANNEL_LISTING;
    } else if (g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
        channel = SHCASM_CHANNEL_TEXT;
    }
    if (WRITES_TEXT) {
        put_text_at_column(channel,
                           g_instruction_format_table[format_idx].mnemonic,
                           SHCASM_FIELD_MNEMONIC);
        // FMAC's first operand is always FR0, so its record leaves it out.
        if (SHCASM_OPCODE(rec) == SHC_OP_FMAC) {
            write_register_name(channel, SHC_REG_FR0);
            put_char_at_column(channel, ',', SHCASM_FIELD_OPERAND);
        }
    }
    if (rec->u1.op1 != 0) {
        instruction |= g_instruction_format_table[format_idx].emit_op1(
            rec->u1.op1, g_instruction_format_table[format_idx].op1_shift1,
            g_instruction_format_table[format_idx].op1_shift2,
            rec->flags & SHC_SIZE_MASK, rec->file_no, rec->line_no);
        if (rec->u2.op2 != 0) {
            if (WRITES_TEXT) {
                put_char_at_column(channel, ',', SHCASM_FIELD_OPERAND);
            }
            instruction |= g_instruction_format_table[format_idx].emit_op2(
                rec->u2.op2, g_instruction_format_table[format_idx].op2_shift1,
                g_instruction_format_table[format_idx].op2_shift2,
                rec->flags & SHC_SIZE_MASK, rec->file_no, rec->line_no);
#if SHC_RELEASE == 5010
            if (SHCASM_OPCODE(rec) == SHC_OP_FIPR ||
                SHCASM_OPCODE(rec) == SHC_OP_FTRV) {
                instruction |=
                    (short)((unsigned int)(rec->u2.op2->reg % 16 / 4) << 10);
                if (SHCASM_OPCODE(rec) == SHC_OP_FIPR) {
                    instruction |=
                        (short)((unsigned int)(rec->u1.op1->reg % 16 / 4) << 8);
                }
            }
#endif
        }
    }
#if SHC_RELEASE == 5010
    if ((g_request->extra_assembler & SHCASM_COMMENT_SOURCE_LINE) &&
        g_request->optimize != 0) {
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {
            put_text_at_column(channel, g_str_semi_line, SHCASM_FIELD_COMMENT);
            write_decimal(channel, rec->line_no, SHCASM_FIELD_COMMENT);
        }
        if (g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
            put_text_at_column(channel, g_str_semi_sp, SHCASM_FIELD_COMMENT);
            write_decimal(channel,
                          g_instruction_format_table[format_idx].issue_group,
                          SHCASM_FIELD_COMMENT);
        }
    }
#else
    if ((g_request->extra_assembler & SHCASM_COMMENT_SOURCE_LINE) &&
        (g_request->list_flags & SHCASM_LIST_OBJECT) &&
        g_request->optimize != 0) {
        put_text_at_column(channel, g_str_semi_line, SHCASM_FIELD_COMMENT);
        write_decimal(channel, rec->line_no, SHCASM_FIELD_COMMENT);
    }
#endif
    if (g_request->list_flags & SHCASM_LIST_OBJECT) {
        list_object_code_word(instruction, 0);
    }
    if (WRITES_TEXT) {
        if (SHCASM_OPCODE(rec) == SHC_OP_MOV &&
            SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_PC_REL) {
            print_pc_relative_literal_comment(channel, rec);
        }
        flush_output_line(channel);
    }
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        if ((char)g_request->little_endian == 0) {
            append_object_record_word(instruction, SHCASM_SYSROF_TAG_DATA);
        } else {
            append_object_record_word(
                (((unsigned int)instruction << 8) & 0xff00) |
                    ((instruction & 0xff00) >> 8),
                SHCASM_SYSROF_TAG_DATA);
        }
    }
    g_location_counter += 2;
}

void SHC_CDECL print_pc_relative_literal_comment(short channel,
                                                 shcasm_inst_record *rec)
{
    shcasm_label_ref *terms;
    shcasm_pool_literal *literal;
    shcasm_sym_entry *table_sym;
    int has_prev;
    int pool_index;

    // A long's offset counts from the pool's label, and the longs start at
    // long_pool_addr. The words start at the label.
    if ((rec->flags & SHC_SIZE_MASK) == SHC_SIZE_LONG) {
        literal = g_long_literal_table.head;
        table_sym = find_symbol_by_id(rec->u1.op1->labels->sym1);
        pool_index = (rec->u1.op1->offset -
                      (table_sym->u24.long_pool_addr - table_sym->addr.value)) /
                     4;
    } else {
        literal = g_word_literal_table.head;
        pool_index = rec->u1.op1->offset / 2;
    }
    while (pool_index-- != 0) {
        literal = literal->next;
    }
    put_text_at_column(channel, g_str_semi_sp, SHCASM_FIELD_COMMENT);
    if (literal->labels == 0) {
        put_text_at_column(channel, g_str_enc_hex_1, SHCASM_FIELD_COMMENT);
        if ((rec->flags & SHC_SIZE_MASK) == SHC_SIZE_LONG) {
            write_hex_long(channel, literal->value, SHCASM_FIELD_COMMENT);
        } else {
            write_hex_word(channel, literal->value, SHCASM_FIELD_COMMENT);
        }
    } else {
        has_prev = 0;
        if (literal->value != 0) {
            put_text_at_column(channel, g_str_enc_hex_2, SHCASM_FIELD_COMMENT);
            write_hex_long(channel, literal->value, SHCASM_FIELD_COMMENT);
            has_prev = 1;
        }
        for (terms = literal->labels; terms != 0; terms = terms->next) {
            if (has_prev == 1 && terms->sym1 > 0) {
                put_char_at_column(channel, '+', SHCASM_FIELD_COMMENT);
            }
            write_label_name(channel, terms->sym1, SHCASM_FIELD_COMMENT);
            has_prev = 1;
            if (terms->sym2 != 0) {
                if (terms->sym2 > 0) {
                    put_char_at_column(channel, '+', SHCASM_FIELD_COMMENT);
                }
                write_label_name(channel, terms->sym2, SHCASM_FIELD_COMMENT);
                has_prev = 1;
            }
        }
    }
}

short SHC_CDECL emit_register_operand(shcasm_ea_operand *op, int shift1,
                                      int shift2, int size_kind, int file_no,
                                      int line_no)
{
    short field;

    (void)shift2;
    (void)size_kind;
    (void)file_no;
    (void)line_no;
    field = 0;
    if (shift1 != -1) {
#if SHC_RELEASE == 5010
        field = (short)((unsigned int)(op->reg % 16) << shift1);
#else
        // R26 and R28 store each FV register's number in field before they
        // shift it. Shifting the constant instead makes them 23 bytes
        // shorter.
        switch (op->reg) {
        case SHC_REG_FV0:
            field = 0;
            field = (short)(field << shift1);
            break;
        case SHC_REG_FV4:
            field = 1;
            field = (short)(field << shift1);
            break;
        case SHC_REG_FV8:
            field = 2;
            field = (short)(field << shift1);
            break;
        case SHC_REG_FV12:
            field = 3;
            field = (short)(field << shift1);
            break;
        default:
            field |= (op->reg % 16) << shift1;
        }
#endif
    }
    if (g_request->code_mode != SHCASM_OUTPUT_OBJECT) {
        write_register_name(SHCASM_CHANNEL_TEXT, op->reg);
    } else if (g_request->list_flags & SHCASM_LIST_OBJECT) {
        write_register_name(SHCASM_CHANNEL_LISTING, op->reg);
    }
    return field;
}

short SHC_CDECL emit_memory_operand(shcasm_ea_operand *op, int shift1,
                                    int shift2, int size_kind, int file_no,
                                    int line_no)
{
    short field;
    int labeled;
    short mask;
    int byte_disp;
    int placed;
    short channel;

    field = 0;
    if (shift1 != -1) {
        field |= op->reg << shift1;
    }
    if (shift2 != -1) {
        if (!IS_FROM_G0(op)) {
            byte_disp = evaluate_label_expression(op->offset, op->labels);
            if (SHCASM_EA_MODE(op) == SHC_EA_PC_REL) {
                if (size_kind == SHC_SIZE_LONG) {
                    byte_disp = (int)((unsigned int)byte_disp -
                                      ((unsigned int)(g_location_counter +
                                                      SHCASM_PC_BIAS) &
                                       0xfffffffcU));
                } else {
                    byte_disp = (int)((unsigned int)byte_disp -
                                      ((unsigned int)(g_location_counter +
                                                      SHCASM_PC_BIAS) &
                                       0xfffffffeU));
                }
            }
            placed = byte_disp;
        } else {
            byte_disp = op->offset;
            // Only object output sets placed here. Native builds start it at
            // the addend, so that nothing reads it unset.
#if !defined(_MSC_VER)
            placed = byte_disp;
#endif
            if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
                placed = emit_relocation_expression(
                    op->labels, op->offset, LOW_BYTE_LOCATION, 8, size_kind, 0);
            }
        }
        // No format gives @Rn a displacement. The 4-bit field is
        // @(disp,Rn)'s.
        if (SHCASM_EA_MODE(op) == SHC_EA_INDIRECT) {
            mask = 0x0f;
        } else {
            mask = 0xff;
        }
        if (byte_disp % (1 << size_kind) != 0) {
            report_message_at_source_line(file_no, (unsigned short)line_no,
                                          SHCASM_MSG_MISALIGNED_DISPLACEMENT, 0,
                                          0);
        }
        if (((byte_disp >> size_kind) & ~mask) != 0) {
            if (!IS_FROM_G0(op)) {
                report_message_at_source_line(file_no, (unsigned short)line_no,
                                              SHCASM_MSG_OUT_OF_RANGE, 0, 0);
            } else {
                report_message_at_source_line(file_no, (unsigned short)line_no,
                                              SHCASM_MSG_ADDEND_OUT_OF_RANGE, 0,
                                              0);
                if (g_max_error_severity < SHC_STAGE_STATUS_ERROR) {
                    g_max_error_severity = SHC_STAGE_STATUS_ERROR;
                }
            }
        }
#if SHC_RELEASE >= 5103
        if (g_request->code_mode == SHCASM_OUTPUT_OBJECT)
#endif
        {
            field |= (((placed >> size_kind) & mask) << shift2);
        }
    }
    if (WRITES_TEXT) {
        CHOOSE_TEXT_CHANNEL(channel);
        if (SHCASM_EA_MODE(op) != SHC_EA_PC_REL) {
            put_char_at_column(channel, '@', SHCASM_FIELD_OPERAND);
        }
        if (SHCASM_EA_MODE(op) == SHC_EA_INDIRECT) {
            write_register_name(channel, op->reg);
        } else {
            if (SHCASM_EA_MODE(op) != SHC_EA_PC_REL) {
                put_char_at_column(channel, '(', SHCASM_FIELD_OPERAND);
            }
            if (shift2 != -1) {
                WRITE_LABELS(channel, op, labeled);
                write_operand_offset(channel, op->offset, labeled);
            } else {
                write_register_name(channel, op->index_reg);
            }
            if (SHCASM_EA_MODE(op) != SHC_EA_PC_REL) {
                put_char_at_column(channel, ',', SHCASM_FIELD_OPERAND);
                write_register_name(channel, op->reg);
                put_char_at_column(channel, ')', SHCASM_FIELD_OPERAND);
            }
        }
    }
    return field;
}

short SHC_CDECL emit_postincrement_operand(shcasm_ea_operand *op, int shift1,
                                           int shift2, int size_kind,
                                           int file_no, int line_no)
{
    short field;
    short channel;

    (void)shift2;
    (void)size_kind;
    (void)file_no;
    (void)line_no;
    field = 0;
    if (shift1 != -1) {
        field |= (op->reg & 0xff) << shift1;
    }
    if (WRITES_TEXT) {
        CHOOSE_TEXT_CHANNEL(channel);
        put_char_at_column(channel, '@', SHCASM_FIELD_OPERAND);
        write_register_name(channel, op->reg);
        put_char_at_column(channel, '+', SHCASM_FIELD_OPERAND);
    }
    return field;
}

short SHC_CDECL emit_predecrement_operand(shcasm_ea_operand *op, int shift1,
                                          int shift2, int size_kind,
                                          int file_no, int line_no)
{
    short field;
    short channel;

    (void)shift2;
    (void)size_kind;
    (void)file_no;
    (void)line_no;
    field = 0;
    if (shift1 != -1) {
        field |= (op->reg & 0xff) << shift1;
    }
    if (WRITES_TEXT) {
        CHOOSE_TEXT_CHANNEL(channel);
        put_text_at_column(channel, g_str_at_minus, SHCASM_FIELD_OPERAND);
        write_register_name(channel, op->reg);
    }
    return field;
}

short SHC_CDECL emit_branch_disp8_operand(shcasm_ea_operand *op, int shift1,
                                          int shift2, int size_kind,
                                          int file_no, int line_no)
{
    short field;
    int displacement;
    int has_labels;
    short channel;

    (void)shift2;
    (void)size_kind;
    field = 0;
    displacement = evaluate_label_expression(op->offset, op->labels);
    displacement -= g_location_counter + SHCASM_PC_BIAS;
    if (displacement % 2 != 0) {
        report_message_at_source_line((short)file_no, (unsigned short)line_no,
                                      SHCASM_MSG_ODD_DISPLACEMENT, 0, 0);
    } else if (displacement < -256 || displacement > 254) {
        report_message_at_source_line((short)file_no, (unsigned short)line_no,
                                      SHCASM_MSG_OUT_OF_RANGE, 0, 0);
    }
    if (shift1 != -1) {
        field |= ((displacement >> 1) & 0xff) << shift1;
    }
    if (WRITES_TEXT) {
        CHOOSE_TEXT_CHANNEL(channel);
        WRITE_LABELS(channel, op, has_labels);
        write_operand_offset(channel, op->offset, has_labels);
    }
    return field;
}

short SHC_CDECL emit_branch_disp12_operand(shcasm_ea_operand *op, int shift1,
                                           int shift2, int size_kind,
                                           int file_no, int line_no)
{
    short field;
    int displacement;
    int has_labels;
    short channel;

    (void)shift2;
    (void)size_kind;
    field = 0;
    displacement = evaluate_label_expression(op->offset, op->labels);
    displacement -= g_location_counter + SHCASM_PC_BIAS;
    if (displacement % 2 != 0) {
        report_message_at_source_line((short)file_no, (unsigned short)line_no,
                                      SHCASM_MSG_ODD_DISPLACEMENT, 0, 0);
    } else if (displacement < -4096 || displacement > 4094) {
        report_message_at_source_line((short)file_no, (unsigned short)line_no,
                                      SHCASM_MSG_OUT_OF_RANGE, 0, 0);
    }
    if (shift1 != -1) {
        field |= ((displacement >> 1) & 0xfff) << shift1;
    }
    if (WRITES_TEXT) {
        CHOOSE_TEXT_CHANNEL(channel);
        WRITE_LABELS(channel, op, has_labels);
        write_operand_offset(channel, op->offset, has_labels);
    }
    return field;
}

short SHC_CDECL emit_unsigned_imm8_operand(shcasm_ea_operand *op, int shift1,
                                           int shift2, int size_kind,
                                           int file_no, int line_no)
{
    short field;
    int label_value;
    int has_labels;
    short channel;

    (void)shift2;
    (void)size_kind;
    field = 0;
    label_value = evaluate_label_expression(op->offset, op->labels);
    if ((label_value & ~0xff) != 0) {
        report_message_at_source_line((short)file_no, (unsigned short)line_no,
                                      SHCASM_MSG_OUT_OF_RANGE, 0, 0);
    }
    if (shift1 != -1) {
        field |= (label_value & 0xff) << shift1;
    }
    if (WRITES_TEXT) {
        CHOOSE_TEXT_CHANNEL(channel);
        put_char_at_column(channel, '#', SHCASM_FIELD_OPERAND);
        WRITE_LABELS(channel, op, has_labels);
        write_operand_offset(channel, op->offset, has_labels);
    }
    return field;
}

short SHC_CDECL emit_signed_imm8_operand(shcasm_ea_operand *op, int shift1,
                                         int shift2, int size_kind, int file_no,
                                         int line_no)
{
    short field;
    int label_value;
    int stored_imm;
    char has_labels;
    short channel;

    (void)shift2;
    (void)size_kind;
    field = 0;
    if (!IS_FROM_G0(op)) {
        label_value = evaluate_label_expression(op->offset, op->labels);
        stored_imm = label_value;
    } else {
        label_value = op->offset;
        // As for emit_memory_operand's placed.
#if !defined(_MSC_VER)
        stored_imm = label_value;
#endif
        if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
            stored_imm = emit_relocation_expression(op->labels, op->offset,
                                                    LOW_BYTE_LOCATION, 8, 0, 1);
        }
    }
    if (label_value < -128 || label_value > 127) {
        if (!IS_FROM_G0(op)) {
            report_message_at_source_line(file_no, (unsigned short)line_no,
                                          SHCASM_MSG_OUT_OF_RANGE, 0, 0);
        } else {
            report_message_at_source_line(file_no, (unsigned short)line_no,
                                          SHCASM_MSG_ADDEND_OUT_OF_RANGE, 0, 0);
            if (g_max_error_severity < SHC_STAGE_STATUS_ERROR) {
                g_max_error_severity = SHC_STAGE_STATUS_ERROR;
            }
        }
    }
    if (shift1 != -1) {
        field |= (stored_imm & 0xff) << shift1;
    }
    if (WRITES_TEXT) {
        CHOOSE_TEXT_CHANNEL(channel);
        put_char_at_column(channel, '#', SHCASM_FIELD_OPERAND);
        WRITE_LABELS(channel, op, has_labels);
        write_operand_offset(channel, op->offset, has_labels);
    }
    return field;
}

short SHC_CDECL emit_trapa_imm8_operand(shcasm_ea_operand *op, int shift1,
                                        int shift2, int size_kind, int file_no,
                                        int line_no)
{
    short field;
    short channel;

    (void)shift2;
    (void)size_kind;
    field = 0;
    if ((op->offset & ~0xff) != 0) {
        report_message_at_source_line((short)file_no, (unsigned short)line_no,
                                      SHCASM_MSG_OUT_OF_RANGE, 0, 0);
    }
    if (shift1 != -1) {
        field |= (op->offset & 0xff) << shift1;
    }
    if (WRITES_TEXT) {
        CHOOSE_TEXT_CHANNEL(channel);
        put_char_at_column(channel, '#', SHCASM_FIELD_OPERAND);
        write_operand_offset(channel, op->offset, 0);
    }
    return field;
}
