// The choice of each DSP mnemonic's form: its registers, the rows of its
// table, and the form whose shapes and classes its operands fit.
#include "asmsh_diagnostic.h"
#include "asmsh_dsp.h"
#include "asmsh_symbol.h"

// Whether a row of the mnemonic's fits: one does, none that has the
// operands' shapes takes their registers, or none has the shapes.
#define ROW_FITS 0
#define REGISTERS_REFUSED 1
#define SHAPES_REFUSED 2

// The parts of an address, and the place of part i in its shape.
#define ADDRESS_PARTS 4
#define PART_SHIFT(i) (12 - 4 * (i))

short SHC_CDECL dsp_register_id(const char *text, short length)
{
    asmsh_symbol_name name;
    asmsh_symbol *label_entry;
    short lookup, n;
    short scan_status, reg_id;
    int flags;

    scan_status = read_symbol_name(text, length, &name);
    if (scan_status & (NAME_BAD | NAME_TRUNCATED | NAME_LOCAL)) {
        return 0;
    }
    lookup = lookup_symbol(LOOKUP_USE, &name, &label_entry);
    if (lookup & FOUND_REGISTER) {
        reg_id = lookup & FOUND_CODE;
        return reg_id;
    } else if ((label_entry->flags & (SYMBOL_ALIAS | SYMBOL_REGISTER)) ==
               (SYMBOL_ALIAS | SYMBOL_REGISTER)) {
        // .REG gave the name its register's bit, 1 << (code - 1).
        flags = (int)label_entry->value.low;
        for (n = 1; n <= REGISTER_BITS; n++) {
            if (flags == 1) {
                break;
            }
            flags >>= 1;
        }
        return n;
    } else {
        return 0;
    }
}

unsigned int SHC_CDECL dsp_register_mask(short id)
{
    unsigned int mask;
    int row;

    mask = 0;
    for (row = 0; row < DSP_REGISTER_ROWS; row++) {
        if (id == g_dsp_registers[row].id) {
            mask = g_dsp_registers[row].mask;
            break;
        }
    }
    return mask;
}

short SHC_CDECL select_dsp_operation(void)
{
    asmsh_dsp_slot *record;
    short rc, table_no, i, j, found, row_no, form_id, refusal;
    short failed_shape, failed_masks;
    unsigned int selections[DSP_OPERANDS];

    if (((signed char)g_dsp_encoding.flags &
         (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION)) == DSP_FIRST_OPERATION) {
        table_no = 1;
        record = g_dsp_encoding.slots[0];
    } else {
        table_no = 2;
        record = g_dsp_encoding.slots[1];
    }
    // found counts the mnemonic's rows, and row_no is the one tried.
    refusal = SHAPES_REFUSED;
    found = find_dsp_operations(table_no, record->opcode, &row_no);
    if (!found) {
        report_dsp_error(ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_351, NULL,
                         g_dsp_operation_slots[0].opcode,
                         g_dsp_operation_slots[1].opcode);
        return 1;
    }
#if !defined(_MSC_VER)
    // A form selects a class for each register, and the loop below copies
    // all three. The originals copy what their frame held.
    selections[0] = selections[1] = selections[2] = 0;
#endif
    for (i = 0; i < found; i++) {
        form_id = dsp_operation_form(table_no, row_no);
        failed_shape = check_operation_form(form_id, record->shape);
        if (!failed_shape) {
            refusal = REGISTERS_REFUSED;
            failed_masks = check_operation_masks(form_id, record->operands,
                                                 record->registers, selections);
            if (!failed_masks) {
                for (j = 0; j < DSP_OPERANDS; j++) {
                    record->operands[j].selected = selections[j];
                }
                record->index = row_no;
                record->form = form_id;
                refusal = ROW_FITS;
                break;
            }
        }
        row_no++;
    }
    switch (refusal) {
    case ROW_FITS:
        rc = 0;
        break;
    case REGISTERS_REFUSED:
        report_dsp_error(ASMSH_ILLEGAL_REGISTER_NAME_355, NULL, record->opcode,
                         0);
        rc = 1;
        break;
    case SHAPES_REFUSED:
        report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354, NULL,
                         record->opcode, 0);
        rc = 1;
        break;
    default:
        rc = 1;
    }
    return rc;
}

short SHC_CDECL find_dsp_operations(short slot, short opcode, short *first)
{
    short row, j, n;

    n = 0;
    if (slot == 1) {
        for (row = 0; row < DSP_OPERATION_ROWS; row++) {
            if (g_dsp_operation_rows[row].opcode == opcode) {
                *first = g_dsp_operation_rows[row].index;
                for (j = row; j < DSP_OPERATION_ROWS; j++) {
                    if (g_dsp_operation_rows[j].opcode != opcode) {
                        break;
                    }
                    n++;
                }
                break;
            }
        }
    } else if (slot == 2) {
        for (row = 0; row < DSP_SECOND_OPERATION_ROWS; row++) {
            if (g_dsp_second_operation_rows[row].opcode == opcode) {
                *first = g_dsp_second_operation_rows[row].index;
                for (j = row; j < DSP_SECOND_OPERATION_ROWS; j++) {
                    if (g_dsp_second_operation_rows[j].opcode != opcode) {
                        break;
                    }
                    n++;
                }
                break;
            }
        }
    }
    return n;
}

short SHC_CDECL dsp_operation_form(short slot, short index)
{
    short form;

#if !defined(_MSC_VER)
    form = 0;
#endif
    if (slot == 1) {
        form = g_dsp_operation_rows[index - 1].form;
    } else if (slot == 2) {
        form = g_dsp_second_operation_rows[index - 1].form;
    }
    return form;
}

short SHC_CDECL check_operation_form(short form, const short *shape)
{
    short result;

    result = 1;
    if (g_dsp_operation_forms[form - 1].shape[0] == shape[0] &&
        g_dsp_operation_forms[form - 1].shape[1] == shape[1] &&
        g_dsp_operation_forms[form - 1].shape[2] == shape[2]) {
        result = 0;
    }
    return result;
}

short SHC_CDECL check_operation_masks(short form,
                                      const asmsh_dsp_operand *operands,
                                      short count, unsigned int *out)
{
    short operand, refused;

    refused = 0;
    for (operand = 0; operand < count; operand++) {
        if (!(operands[operand].mask &
              g_dsp_operation_forms[form - 1].masks[operand])) {
            refused = 1;
            break;
        } else {
            out[operand] = g_dsp_operation_forms[form - 1].masks[operand];
        }
    }
    return refused;
}

short SHC_CDECL parse_dsp_address(asmsh_dsp_slot *slot, const char *text,
                                  short length, short *shape)
{
    const char *cursor = text;
    short position;
    short reg_id;
    short i;
    short rc;
    unsigned int mask;
    short index;
    char name_buffer[260];
    short k;

    *shape = 0;
    rc = 0;
    index = slot->registers;
    position = 0;
    for (i = 0; i < ADDRESS_PARTS && position < length; i++) {
        if (*cursor == '@') {
            *shape |= DSP_PART_AT << PART_SHIFT(i);
            cursor++;
            position++;
        } else if (*cursor == '+') {
            *shape |= DSP_PART_PLUS << PART_SHIFT(i);
            cursor++;
            position++;
        } else if (*cursor == '-') {
            *shape |= DSP_PART_MINUS << PART_SHIFT(i);
            cursor++;
            position++;
        } else {
            for (k = 0; k < NAME_LIMIT; k++) {
                if (position >= length) {
                    break;
                }
                if (*cursor == '@' || *cursor == '+' || *cursor == '-') {
                    break;
                }
                name_buffer[k] = *cursor++;
                position++;
            }
            reg_id = dsp_register_id(name_buffer, k);
            if (!reg_id) {
                report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_372, NULL,
                                 slot->opcode, 0);
                return 1;
            }
            *shape |= DSP_PART_REGISTER << PART_SHIFT(i);
            mask = dsp_register_mask(reg_id);
            if (!mask) {
                report_dsp_error(ASMSH_ILLEGAL_REGISTER_NAME_373, NULL,
                                 slot->opcode, 0);
                return 1;
            }
#if !defined(_MSC_VER)
            if ((unsigned short)index >= DSP_OPERANDS) {
                report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_372, NULL,
                                 slot->opcode, 0);
                return 1;
            }
#endif
            slot->operands[index].id = reg_id;
            slot->operands[index++].mask = mask;
        }
    }
    slot->registers = index;
    if (position < length) {
        report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_372, NULL, slot->opcode,
                         0);
        return 1;
    }
    return rc;
}

short SHC_CDECL select_dsp_transfer(void)
{
    asmsh_dsp_slot *record;
    short i, found, j, row_no, form_id, refusal;
    short failed_shape, failed_masks, rc;
    unsigned int selections[DSP_OPERANDS];

    if (((signed char)g_dsp_encoding.flags &
         (DSP_FIRST_TRANSFER | DSP_SECOND_TRANSFER)) == DSP_FIRST_TRANSFER) {
        record = g_dsp_encoding.slots[2];
    } else {
        record = g_dsp_encoding.slots[3];
    }
    refusal = SHAPES_REFUSED;
    found = find_dsp_transfers(record->opcode, &row_no);
#if !defined(_MSC_VER)
    selections[0] = selections[1] = selections[2] = 0;
#endif
    for (i = 0; i < found; i++) {
        form_id = dsp_transfer_form(row_no);
        failed_shape = check_transfer_form(form_id, record->shape);
        if (!failed_shape) {
            refusal = REGISTERS_REFUSED;
            failed_masks = check_transfer_masks(form_id, record->operands,
                                                record->registers, selections);
            if (!failed_masks) {
                for (j = 0; j < DSP_OPERANDS; j++) {
                    record->operands[j].selected = selections[j];
                }
                record->index = row_no;
                record->form = form_id;
                refusal = ROW_FITS;
                break;
            }
        }
        row_no++;
    }
    switch (refusal) {
    case ROW_FITS:
        rc = 0;
        break;
    case REGISTERS_REFUSED:
        report_dsp_error(ASMSH_ILLEGAL_REGISTER_NAME_373, NULL, record->opcode,
                         0);
        rc = 1;
        break;
    case SHAPES_REFUSED:
        report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_372, NULL,
                         record->opcode, 0);
        rc = 1;
        break;
    default:
        rc = 1;
    }
    return rc;
}

short SHC_CDECL find_dsp_transfers(short opcode, short *first)
{
    short row, j, n;

    n = 0;
    for (row = 0; row < DSP_TRANSFER_ROWS; row++) {
        if (g_dsp_transfer_rows[row].opcode == opcode) {
            *first = g_dsp_transfer_rows[row].index;
            for (j = row; j < DSP_TRANSFER_ROWS; j++) {
                if (g_dsp_transfer_rows[j].opcode != opcode) {
                    break;
                }
                n++;
            }
            break;
        }
    }
    return n;
}

short SHC_CDECL dsp_transfer_form(short index)
{
    short form;

    form = g_dsp_transfer_rows[index - 1].form;
    return form;
}

short SHC_CDECL check_transfer_form(short form, const short *shape)
{
    short result;

    result = 1;
    if (g_dsp_transfer_forms[form - 1].shape[0] == shape[0] &&
        g_dsp_transfer_forms[form - 1].shape[1] == shape[1] &&
        g_dsp_transfer_forms[form - 1].shape[2] == shape[2]) {
        result = 0;
    }
    return result;
}

short SHC_CDECL check_transfer_masks(short form,
                                     const asmsh_dsp_operand *operands,
                                     short count, unsigned int *out)
{
    short operand, refused;

    refused = 0;
    for (operand = 0; operand < count; operand++) {
        if (!(operands[operand].mask &
              g_dsp_transfer_forms[form - 1].masks[operand])) {
            refused = 1;
            break;
        } else {
            out[operand] = g_dsp_transfer_forms[form - 1].masks[operand];
        }
    }
    return refused;
}
