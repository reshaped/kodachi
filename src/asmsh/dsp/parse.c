// A DSP statement's parse: its mnemonics, the operands of its operations and
// its transfers, the pairs they make, and the code it queues.
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_pass.h"
#include "asmsh_statement.h"

// The row and the form of NOPX, which a statement without a transfer
// takes.
#define NOPX_ROW 21
#define NOPX_FORM 1

// The form of PSHA and PSHL that takes an immediate.
#define SHIFT_IMMEDIATE_FORM 12

// The most bytes of an operand's token, and the buffer that holds it.
#define TOKEN_LIMIT 255
#define TOKEN_BYTES 260

short SHC_CDECL assemble_dsp(void)
{
    short status;

    status = parse_dsp();
    if (status == 1) {
        return 1;
    }
    queue_dsp_code();
    return 0;
}

short SHC_CDECL parse_dsp(void)
{
    short ended, status;

    ended = 0;
    if ((g_dsp_encoding.flags & DSP_FIRST_OPERATION) == DSP_FIRST_OPERATION) {
        status = parse_dsp_operation(g_dsp_encoding.slots[0]);
        if (status == 1) {
            return 1;
        }
        status = next_dsp_opcode();
        if (status == 1) {
            return 1;
        } else if (status == 2) {
            default_dsp_transfer();
            ended = 1;
        }
        if (((signed char)g_dsp_encoding.flags &
             (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION)) ==
            (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION)) {
            status = parse_dsp_operation(g_dsp_encoding.slots[1]);
            if (status == 1) {
                return 1;
            }
            status = next_dsp_opcode();
            if (status == 1) {
                return 1;
            } else if (status == 2) {
                default_dsp_transfer();
                ended = 1;
            }
        }
        status = find_dsp_operation_pair();
        if (!status) {
            report_dsp_error(ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_351, NULL,
                             g_dsp_operation_slots[0].opcode,
                             g_dsp_operation_slots[1].opcode);
            return 1;
        }
        g_dsp_encoding.operation_index = status;
        status = invalid_dsp_condition();
        if (status == 1) {
            report_dsp_error(ASMSH_ILLEGAL_CONDITION, NULL,
                             g_dsp_operation_slots[0].opcode, 0);
            return 1;
        }
        check_dsp_operation_conflict();
    } else {
        status = invalid_dsp_condition();
        if (status == 1) {
            report_dsp_error(ASMSH_ILLEGAL_CONDITION, NULL,
                             g_dsp_transfer_slots[0].opcode, 0);
            return 1;
        }
    }
    if (ended != 1) {
        status = parse_dsp_transfer(g_dsp_encoding.slots[2]);
        if (status == 1) {
            return 1;
        }
        status = next_dsp_opcode();
        if (status == 1) {
            return 1;
        } else if (!status) {
            status = parse_dsp_transfer(g_dsp_encoding.slots[3]);
            if (status == 1) {
                return 1;
            }
        }
    }
    status = find_dsp_transfer_pair();
    if (!status) {
        report_dsp_error(ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_371, NULL,
                         g_dsp_transfer_slots[0].opcode,
                         g_dsp_transfer_slots[1].opcode);
        return 1;
    }
    g_dsp_encoding.transfer_index = status;
    status = invalid_dsp_pair();
    if (status == 1) {
        report_dsp_error(ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_357, NULL,
                         g_dsp_operation_slots[0].opcode,
                         g_dsp_transfer_slots[0].opcode);
        return 1;
    }
    status = check_dsp_end();
    if (status == 1) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_350, NULL);
        return 1;
    }
    check_dsp_transfer_conflict();
    return 0;
}

void SHC_CDECL queue_dsp_code(void)
{
    short size;

    encode_dsp();
    merge_dsp_transfers();
    // The code goes into g_packet after a tag of 0 and its size, which
    // emit_dsp_code reads back as a packet's tag and length.
    if ((g_dsp_encoding.flags & DSP_FIRST_OPERATION) == DSP_FIRST_OPERATION) {
        size = 4;
        g_packet.tag = 0;
        g_packet.length = (unsigned char)size;
#if SHC_VC4
        // R26's original loads operation_word again for its top byte. VC4.0
        // at /O2 makes that load only for a volatile read. R10's code is the
        // same either way.
        g_packet.data[0] =
            (unsigned char)(*(volatile int *)&g_dsp_encoding.operation_word >>
                            24);
#else
        g_packet.data[0] =
            (unsigned char)((int)g_dsp_encoding.operation_word >> 24);
#endif
        // Both originals shift the word signed, with SAR. VC4.0 does that
        // only from the cast.
        g_packet.data[1] =
            (unsigned char)((int)g_dsp_encoding.operation_word >> 16);
        g_packet.data[2] = (unsigned char)(g_dsp_encoding.operation_word >> 8);
        g_packet.data[3] = (unsigned char)g_dsp_encoding.operation_word;
    } else {
        size = 2;
        g_packet.tag = 0;
        g_packet.length = (unsigned char)size;
        g_packet.data[0] =
            (unsigned char)((short)g_dsp_encoding.transfer_word >> 8);
        g_packet.data[1] = (unsigned char)g_dsp_encoding.transfer_word;
    }
    queue_dsp_packet(TAG_DSP, size + 2);
    queue_dsp_immediate();
    queue_dsp_packet(TAG_DSP_END, 0);
    g_statement_size.high = 0;
    // Both originals take the size from its low byte. Without the cast,
    // R10's code differs in a byte and R26's is 3 bytes shorter.
    g_statement_size.low = (char)size;
    advance_location();
    g_statement_size.high = 0;
    g_statement_size.low = 0;
}

short SHC_CDECL next_dsp_opcode(void)
{
    char base_name[DSP_NAME_LIMIT], text_buffer[DSP_NAME_LIMIT], sep;
    short dsp_opcode, opcode_kind, text_bytes, name_size, size, operand_count;
    short found;
    short result;

    result = read_dsp_token(DSP_READ_MNEMONIC, DSP_NAME_LIMIT, text_buffer,
                            &text_bytes, &sep);
    if (result == 1) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_350, NULL);
        return 1;
    }
    if (!text_bytes) {
        if (!sep) {
            // A transfer without operands may end its line, and the second
            // transfer then stands on the '+' line that continues it.
            found = 0;
            if ((signed char)g_dsp_encoding.flags == DSP_FIRST_TRANSFER) {
                operand_count = g_dsp_encoding.slots[2]->count;
                if (!operand_count) {
                    result = read_dsp_token(DSP_READ_MNEMONIC, DSP_NAME_LIMIT,
                                            text_buffer, &text_bytes, &sep);
                    if (text_bytes) {
                        found = 1;
                    }
                }
            }
            if (!found) {
                return 2;
            }
        } else {
            report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_350, NULL);
            return 1;
        }
    }
    size = split_dsp_size(text_buffer, text_bytes, base_name, &name_size);
    dsp_opcode =
        find_dsp_opcode(base_name, name_size, &opcode_kind, &operand_count);
    if (!dsp_opcode) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_350, NULL);
        return 1;
    }
    if (size == -1) {
        report_dsp_error(ASMSH_ILLEGAL_OPERATION_SIZE_702, NULL, dsp_opcode, 0);
        size = DSP_SIZE_NONE;
    } else {
        result = check_dsp_size(dsp_opcode, size);
        if (result == 1) {
            size = DSP_SIZE_NONE;
        }
    }
    // The tests after the first transfer's ask what that test has
    // answered, so neither can hold.
    if (((signed char)g_dsp_encoding.flags &
         (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION)) ==
        (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION)) {
        if (opcode_kind == DSP_OPERATION) {
            report_dsp_error(ASMSH_ILLEGAL_POSITION_OF_INSTRUCTION, NULL,
                             dsp_opcode, 0);
            return 1;
        }
    } else if ((g_dsp_encoding.flags & DSP_FIRST_TRANSFER) ==
               DSP_FIRST_TRANSFER) {
        if (opcode_kind == DSP_OPERATION) {
            report_dsp_error(ASMSH_ILLEGAL_POSITION_OF_INSTRUCTION, NULL,
                             dsp_opcode, 0);
            return 1;
        }
    } else if (((signed char)g_dsp_encoding.flags &
                (DSP_FIRST_OPERATION | DSP_FIRST_TRANSFER)) ==
               (DSP_FIRST_OPERATION | DSP_FIRST_TRANSFER)) {
        if (opcode_kind == DSP_OPERATION) {
            report_dsp_error(ASMSH_ILLEGAL_POSITION_OF_INSTRUCTION, NULL,
                             dsp_opcode, 0);
            return 1;
        }
    } else if (((signed char)g_dsp_encoding.flags &
                (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION |
                 DSP_FIRST_TRANSFER)) ==
               (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION |
                DSP_FIRST_TRANSFER)) {
        if (opcode_kind == DSP_OPERATION) {
            report_dsp_error(ASMSH_ILLEGAL_POSITION_OF_INSTRUCTION, NULL,
                             dsp_opcode, 0);
            return 1;
        }
    }
    if (opcode_kind == DSP_TRANSFER) {
        if ((signed char)g_dsp_encoding.flags & DSP_FIRST_TRANSFER) {
            g_dsp_encoding.flags =
                (signed char)g_dsp_encoding.flags | DSP_SECOND_TRANSFER;
            g_dsp_transfer_slots[1].size = (char)size;
            g_dsp_transfer_slots[1].count = operand_count;
            g_dsp_transfer_slots[1].opcode = dsp_opcode;
        } else {
            g_dsp_encoding.flags =
                (signed char)g_dsp_encoding.flags | DSP_FIRST_TRANSFER;
            g_dsp_transfer_slots[0].size = (char)size;
            g_dsp_transfer_slots[0].count = operand_count;
            g_dsp_transfer_slots[0].opcode = dsp_opcode;
        }
    } else {
        g_dsp_encoding.flags =
            (signed char)g_dsp_encoding.flags | DSP_SECOND_OPERATION;
        g_dsp_operation_slots[1].size = (char)size;
        g_dsp_operation_slots[1].count = operand_count;
        g_dsp_operation_slots[1].opcode = dsp_opcode;
    }
    return 0;
}

void SHC_CDECL default_dsp_transfer(void)
{
    g_dsp_encoding.flags =
        (signed char)g_dsp_encoding.flags | DSP_FIRST_TRANSFER;
    g_dsp_transfer_slots[0].opcode = DSP_NOPX;
    g_dsp_transfer_slots[0].form = NOPX_FORM;
    g_dsp_transfer_slots[0].count = 0;
    g_dsp_transfer_slots[0].index = NOPX_ROW;
    g_dsp_transfer_slots[0].size = DSP_SIZE_NONE;
}

short SHC_CDECL parse_dsp_operation(asmsh_dsp_slot *slot)
{
    char continuation[TOKEN_BYTES], text_buffer[TOKEN_BYTES];
    short text_bytes;
    unsigned int value, register_mask;
    short parsed, rest_length, registers, code;
    char ended;
    short status, i;

    registers = 0;
    rest_length = 0;
    parsed = 0;
    while (parsed < slot->count) {
        status = read_dsp_token(DSP_READ_OPERAND, TOKEN_LIMIT, text_buffer,
                                &text_bytes, &ended);
        if (status == 1) {
            report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354, NULL,
                             slot->opcode, 0);
            return 1;
        }
        if (!text_bytes) {
            report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354, NULL,
                             slot->opcode, 0);
            return 1;
        }
        if (*text_buffer == '#') {
            // A blank may stand between the '#' and the value, or within
            // the value. What follows up to the ',' is joined on.
            if (text_bytes == 1) {
                if (ended == ' ' || ended == '\t') {
                    status = read_dsp_token(DSP_READ_IMMEDIATE, TOKEN_LIMIT,
                                            continuation, &rest_length, &ended);
                    if (status == 1) {
                        report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354,
                                         NULL, slot->opcode, 0);
                        return 1;
                    }
                    if (!rest_length) {
                        report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354,
                                         NULL, slot->opcode, 0);
                        return 1;
                    }
                } else {
                    report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354, NULL,
                                     slot->opcode, 0);
                    return 1;
                }
            } else if (ended == ' ' || ended == '\t') {
                status = read_dsp_token(DSP_READ_IMMEDIATE, TOKEN_LIMIT,
                                        continuation, &rest_length, &ended);
                if (status == 1) {
                    report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354, NULL,
                                     slot->opcode, 0);
                    return 1;
                }
            }
            // Both originals test text_bytes again, though the test above
            // settles the result. Without the repeated test, R10's code is
            // 12 bytes shorter and R26's 8.
            if (text_bytes) {
#if !defined(_MSC_VER)
                if (text_bytes + 1 + rest_length > (int)sizeof(text_buffer)) {
                    report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354, NULL,
                                     slot->opcode, 0);
                    return 1;
                }
#endif
                text_buffer[text_bytes] = ' ';
                text_bytes++;
                for (i = 0; i < rest_length; i++) {
                    text_buffer[text_bytes + i] = continuation[i];
                }
                text_bytes = (short)(rest_length + text_bytes);
            }
            slot->count = 2;
            text_bytes--;
            status = parse_dsp_immediate(text_buffer + 1, text_bytes, &value,
                                         &slot->opcode);
            switch (status) {
            case 0:
                slot->shape[parsed] = DSP_SHAPE_IMMEDIATE;
                slot->immediate = value;
                break;
            case 1:
                report_dsp_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_350,
                                 NULL, slot->opcode, 0);
                // fall through
            default:
                return 1;
            }
            parsed++;
        } else {
            code = dsp_register_id(text_buffer, text_bytes);
            if (!code) {
                report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354, NULL,
                                 slot->opcode, 0);
                return 1;
            } else {
                slot->shape[parsed] = DSP_SHAPE_REGISTER;
                register_mask = dsp_register_mask(code);
                if (!register_mask) {
                    report_dsp_error(ASMSH_ILLEGAL_REGISTER_NAME_355, NULL,
                                     slot->opcode, 0);
                    return 1;
                }
                slot->operands[registers].id = code;
                slot->operands[registers].mask = register_mask;
                registers++;
            }
            parsed++;
        }
        if (parsed < slot->count) {
            if (ended == ' ' || ended == '\t') {
                read_dsp_token(DSP_READ_IMMEDIATE, TOKEN_LIMIT, text_buffer,
                               &text_bytes, &ended);
                if (text_bytes) {
                    report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354, NULL,
                                     slot->opcode, 0);
                    return 1;
                }
            }
            if (ended != ',') {
                report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354, NULL,
                                 slot->opcode, 0);
                return 1;
            }
        } else if (ended == ',') {
            report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_354, NULL,
                             slot->opcode, 0);
            return 1;
        }
    }
    slot->registers = registers;
    status = select_dsp_operation();
    if (status == 1) {
        return 1;
    }
    if ((slot->opcode == DSP_PSHA || slot->opcode == DSP_PSHL) &&
        slot->form == SHIFT_IMMEDIATE_FORM) {
        check_shift_range((int)slot->immediate, slot->opcode);
    }
    return 0;
}

short SHC_CDECL invalid_dsp_condition(void)
{
    short index, result, takes_condition;

    if (!g_dsp_encoding.condition) {
        return 0;
    }
    if (!((signed char)g_dsp_encoding.flags & DSP_FIRST_OPERATION)) {
        return 1;
    }
    index = g_dsp_encoding.operation_index - 1;
    takes_condition = g_dsp_operation_pairs[index].compatible;
    if (!takes_condition) {
        result = 1;
    } else {
        result = 0;
    }
    return result;
}

short SHC_CDECL find_dsp_operation_pair(void)
{
    short index, found, position;

    index = 0;
    found = 0;
    for (position = 0; position < DSP_OPERATION_PAIRS; position++) {
        if (g_dsp_operation_pairs[position].first ==
                g_dsp_operation_slots[0].index &&
            g_dsp_operation_pairs[position].second ==
                g_dsp_operation_slots[1].index) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        index = g_dsp_operation_pairs[position].index;
    }
    return index;
}

void SHC_CDECL check_dsp_operation_conflict(void)
{
    short first_last, second_last, first_written, second_written;

    if (((signed char)g_dsp_encoding.flags &
         (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION)) !=
        (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION)) {
        return;
    }
    first_last = g_dsp_operation_slots[0].registers - 1;
    second_last = g_dsp_operation_slots[1].registers - 1;
    first_written = g_dsp_operation_slots[0].operands[first_last].id;
    second_written = g_dsp_operation_slots[1].operands[second_last].id;
    if (second_written == first_written) {
        report_dsp_error(ASMSH_MULTIPLE_REGISTER_IN_DESTINATION_701, NULL,
                         g_dsp_operation_slots[0].opcode,
                         g_dsp_operation_slots[1].opcode);
    }
}

short SHC_CDECL parse_dsp_transfer(asmsh_dsp_slot *slot)
{
    short text_bytes;
    char text_buffer[TOKEN_BYTES];
    short parsed, status;
    char ended;
    short shape;

    parsed = 0;
    while (parsed < slot->count) {
        status = read_dsp_token(DSP_READ_OPERAND, TOKEN_LIMIT, text_buffer,
                                &text_bytes, &ended);
        if (status == 1) {
            report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_372, NULL,
                             slot->opcode, 0);
            return 1;
        }
        if (!text_bytes) {
            report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_372, NULL,
                             slot->opcode, 0);
            return 1;
        }
        status = parse_dsp_address(slot, text_buffer, text_bytes, &shape);
        if (status == 1) {
            return 1;
        } else {
            slot->shape[parsed] = shape;
        }
        parsed++;
        if (parsed < slot->count) {
            if (ended == ' ' || ended == '\t') {
                read_dsp_token(DSP_READ_IMMEDIATE, TOKEN_LIMIT, text_buffer,
                               &text_bytes, &ended);
                if (text_bytes) {
                    report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_372, NULL,
                                     slot->opcode, 0);
                    return 1;
                }
            }
            if (ended != ',') {
                report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_372, NULL,
                                 slot->opcode, 0);
                return 1;
            }
        } else if (ended == ',') {
            report_dsp_error(ASMSH_ILLEGAL_ADDRESSING_MODE_372, NULL,
                             slot->opcode, 0);
            return 1;
        }
    }
    status = select_dsp_transfer();
    if (status == 1) {
        return 1;
    }
    return 0;
}

short SHC_CDECL find_dsp_transfer_pair(void)
{
    short index, matched, pair;

    index = 0;
    matched = 0;
    for (pair = 0; pair < DSP_TRANSFER_PAIRS; pair++) {
        if (g_dsp_transfer_pairs[pair].first == g_dsp_transfer_slots[0].index &&
            g_dsp_transfer_pairs[pair].second ==
                g_dsp_transfer_slots[1].index) {
            matched = 1;
            break;
        }
    }
    if (matched == 1) {
        index = g_dsp_transfer_pairs[pair].index;
    }
    return index;
}

void SHC_CDECL check_dsp_transfer_conflict(void)
{
    // Four locals for each slot: the place of its last register among its
    // registers, that register's id, the place of its last operand, and
    // that operand's shape. op1 and op2 are the operations. VC4.0 at /Od
    // lays out R10's frame by its locals' names, so a few have their words
    // another way round.
    short op1_register, transfer1_shape, register_op2, reg_id_transfer2;
    short transfer1_register, op2_last_shape, transfer2_shape, op1_shape;
    short register_index_op1, register_index_op2, reg_place_transfer1;
    short reg_place_transfer2;
    short op1_shape_slot, op2_shape_slot, transfer1_shape_slot;
    short transfer2_shape_slot;

#if !defined(_MSC_VER)
    // Each test after the first reads what an earlier one set, and the
    // flags have the second operation only with the first, and the second
    // transfer only with the first. The native build clears them all the
    // same.
    op1_register = transfer1_shape = register_op2 = reg_id_transfer2 = 0;
    transfer1_register = op2_last_shape = transfer2_shape = op1_shape = 0;
#endif
    if (((signed char)g_dsp_encoding.flags &
         (DSP_FIRST_OPERATION | DSP_FIRST_TRANSFER)) ==
        (DSP_FIRST_OPERATION | DSP_FIRST_TRANSFER)) {
        register_index_op1 = (short)(g_dsp_operation_slots[0].registers - 1);
        reg_place_transfer1 = (short)(g_dsp_transfer_slots[0].registers - 1);
        op1_shape_slot = (short)(g_dsp_operation_slots[0].count - 1);
        transfer1_shape_slot = (short)(g_dsp_transfer_slots[0].count - 1);
        op1_register = g_dsp_operation_slots[0].operands[register_index_op1].id;
        transfer1_register =
            g_dsp_transfer_slots[0].operands[reg_place_transfer1].id;
        op1_shape = g_dsp_operation_slots[0].shape[op1_shape_slot];
        transfer1_shape = g_dsp_transfer_slots[0].shape[transfer1_shape_slot];
        if (op1_shape == DSP_SHAPE_REGISTER &&
            transfer1_shape == DSP_SHAPE_REGISTER &&
            op1_register == transfer1_register) {
            report_dsp_error(ASMSH_MULTIPLE_REGISTER_IN_DESTINATION_703, NULL,
                             g_dsp_operation_slots[0].opcode,
                             g_dsp_transfer_slots[0].opcode);
        }
    }
    if (((signed char)g_dsp_encoding.flags &
         (DSP_FIRST_OPERATION | DSP_SECOND_TRANSFER)) ==
        (DSP_FIRST_OPERATION | DSP_SECOND_TRANSFER)) {
        reg_place_transfer2 = (short)(g_dsp_transfer_slots[1].registers - 1);
        transfer2_shape_slot = (short)(g_dsp_transfer_slots[1].count - 1);
        reg_id_transfer2 =
            g_dsp_transfer_slots[1].operands[reg_place_transfer2].id;
        transfer2_shape = g_dsp_transfer_slots[1].shape[transfer2_shape_slot];
        if (op1_shape == DSP_SHAPE_REGISTER &&
            transfer2_shape == DSP_SHAPE_REGISTER &&
            op1_register == reg_id_transfer2) {
            report_dsp_error(ASMSH_MULTIPLE_REGISTER_IN_DESTINATION_703, NULL,
                             g_dsp_operation_slots[0].opcode,
                             g_dsp_transfer_slots[1].opcode);
        }
    }
    if (((signed char)g_dsp_encoding.flags &
         (DSP_SECOND_OPERATION | DSP_FIRST_TRANSFER)) ==
        (DSP_SECOND_OPERATION | DSP_FIRST_TRANSFER)) {
        register_index_op2 = (short)(g_dsp_operation_slots[1].registers - 1);
        op2_shape_slot = (short)(g_dsp_operation_slots[1].count - 1);
        register_op2 = g_dsp_operation_slots[1].operands[register_index_op2].id;
        op2_last_shape = g_dsp_operation_slots[1].shape[op2_shape_slot];
        if (op2_last_shape == DSP_SHAPE_REGISTER &&
            transfer1_shape == DSP_SHAPE_REGISTER &&
            register_op2 == transfer1_register) {
            report_dsp_error(ASMSH_MULTIPLE_REGISTER_IN_DESTINATION_703, NULL,
                             g_dsp_operation_slots[0].opcode,
                             g_dsp_transfer_slots[1].opcode);
        }
    }
    if (((signed char)g_dsp_encoding.flags &
         (DSP_SECOND_OPERATION | DSP_SECOND_TRANSFER)) ==
        (DSP_SECOND_OPERATION | DSP_SECOND_TRANSFER)) {
        if (op2_last_shape == DSP_SHAPE_REGISTER &&
            transfer2_shape == DSP_SHAPE_REGISTER &&
            register_op2 == reg_id_transfer2) {
            report_dsp_error(ASMSH_MULTIPLE_REGISTER_IN_DESTINATION_703, NULL,
                             g_dsp_operation_slots[0].opcode,
                             g_dsp_transfer_slots[1].opcode);
        }
    }
}

short SHC_CDECL invalid_dsp_pair(void)
{
    short result, index;

    if (!((signed char)g_dsp_encoding.flags & DSP_FIRST_OPERATION)) {
        return 0;
    }
    result = 0;
    index = g_dsp_encoding.transfer_index - 1;
    if (!g_dsp_transfer_pairs[index].compatible) {
        result = 1;
    }
    return result;
}

short SHC_CDECL check_dsp_end(void)
{
    char text_buffer[TOKEN_BYTES];
    short text_bytes;
    char ended;
    short status, result;

    if ((g_dsp_encoding.flags & DSP_SECOND_TRANSFER) != DSP_SECOND_TRANSFER) {
        return 0;
    }
    status = read_dsp_token(DSP_READ_PEEK, TOKEN_LIMIT, text_buffer,
                            &text_bytes, &ended);
    if (status == 1) {
        return 1;
    }
    if (ended == ';' || ended == 0) {
        result = 0;
    } else {
        result = 1;
    }
    return result;
}

short SHC_CDECL split_dsp_size(const char *text, short length, char *name,
                               short *size)
{
    const char *letter, *from;
    short size_code, index;

    *size = length;
    from = text;
    size_code = DSP_SIZE_NONE;
    for (index = 0; index < length; index++) {
        if (*from == '.') {
            letter = ++from;
            *size = index;
            if (length - (index + 1) != 1) {
                return -1;
            }
            if (*letter == 'W' || *letter == 'w') {
                size_code = DSP_SIZE_WORD;
            } else if (*letter == 'L' || *letter == 'l') {
                size_code = DSP_SIZE_LONG;
            } else {
                size_code = -1;
            }
            break;
        }
        *name++ = *from++;
    }
    return size_code;
}

short SHC_CDECL find_dsp_opcode(const char *name, short length, short *kind,
                                short *operands)
{
    char key[DSP_NAME_BYTES];
    short found;
    int place;
    unsigned int key_second;
    unsigned int key_first;
    const char *at = name;
    unsigned int key_third;

#if !defined(_MSC_VER)
    if (length < 0) {
        return 0;
    }
#endif
    for (place = 0; place < length && place < DSP_NAME_BYTES; place++) {
        if (*at >= 'a' && *at <= 'z') {
            key[place] = *at - ('a' - 'A');
        } else {
            key[place] = *at;
        }
        at++;
    }
    for (place = length; place < DSP_NAME_BYTES; place++) {
        key[place] = ' ';
    }
    at = key;
    DSP_NAME_WORD(key_first, at);
    DSP_NAME_WORD(key_second, at);
    DSP_NAME_WORD(key_third, at);
    for (place = 0; place < DSP_MNEMONIC_ROWS; place++) {
        if (g_dsp_mnemonics[place].name[0] == key_first &&
            g_dsp_mnemonics[place].name[1] == key_second &&
            g_dsp_mnemonics[place].name[2] == key_third) {
            found = g_dsp_mnemonics[place].id;
            *kind = g_dsp_mnemonics[place].kind;
            *operands = g_dsp_mnemonics[place].operands;
            return found;
        }
    }
    return 0;
}

short SHC_CDECL check_dsp_size(short opcode, short size)
{
    short refused;

    refused = 0;
    if (!size) {
        if ((DSP_MNEMONIC_FLAGS(opcode) & DSP_NEEDS_SIZE) == DSP_NEEDS_SIZE) {
            report_dsp_error(ASMSH_ILLEGAL_OPERATION_SIZE_702, NULL, opcode, 0);
            refused = 1;
        }
    } else if (!(DSP_MNEMONIC_FLAGS(opcode) & size)) {
        report_dsp_error(ASMSH_ILLEGAL_OPERATION_SIZE_702, NULL, opcode, 0);
        refused = 1;
    }
    return refused;
}

void SHC_CDECL check_shift_range(int value, short opcode)
{
    switch (opcode) {
    case DSP_PSHA:
        if (value < -32 || value > 32) {
            report_dsp_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_700, NULL, opcode,
                             0);
        }
        break;
    case DSP_PSHL:
        if (value < -16 || value > 16) {
            report_dsp_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_700, NULL, opcode,
                             0);
        }
        break;
    default:
        break;
    }
}
