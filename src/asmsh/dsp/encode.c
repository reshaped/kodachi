// A DSP statement's code: the bits of its pairs, the fields its registers
// and its immediate fill, its condition and MOVS's size.
#include "asmsh_dsp.h"

// The most fields a row of g_dsp_transfer_bits or g_dsp_operation_bits
// lists.
#define TRANSFER_FIELDS 4
#define OPERATION_FIELDS 6

// The bits of the transfers that the high half of a 32-bit code holds.
#define MERGED_TRANSFER_BITS 0x3ff

// MOVS's size bit, set for .L.
#define TRANSFER_SIZE_BIT 2

// Where the condition goes in a 32-bit code: bits 8 and 9.
#define CONDITION_SHIFT 8
#define CONDITION_BITS 2
#define CONDITION_FIELD 0x300U

// The bits of a class mask.
#define CLASS_BITS 32

void SHC_CDECL encode_dsp(void)
{
    encode_dsp_transfers();
    if ((g_dsp_encoding.flags & DSP_FIRST_OPERATION) == DSP_FIRST_OPERATION) {
        encode_dsp_operation();
    }
}

void SHC_CDECL merge_dsp_transfers(void)
{
    unsigned int bits;

    if (!((signed char)g_dsp_encoding.flags & DSP_FIRST_OPERATION)) {
        return;
    }
    // R10's original reads the transfer word signed and masks the bits again
    // after the shift. Written plainly, R10's code is 10 bytes shorter.
    bits = (short)g_dsp_encoding.transfer_word & MERGED_TRANSFER_BITS;
    bits = (bits << 16) & (MERGED_TRANSFER_BITS << 16);
    g_dsp_encoding.operation_word |= bits;
}

void SHC_CDECL encode_dsp_transfers(void)
{
    unsigned short code;
    short position, field;

    code = dsp_transfer_bits(g_dsp_encoding.transfer_index);
    for (position = 0; position < TRANSFER_FIELDS; position++) {
        field = dsp_transfer_field(g_dsp_encoding.transfer_index, position);
        if (!field) {
            break;
        }
        insert_dsp_transfer(field, &code);
    }
    set_dsp_transfer_size(g_dsp_transfer_slots[0].opcode,
                          g_dsp_transfer_slots[0].size, &code);
    g_dsp_encoding.transfer_word = code;
}

void SHC_CDECL encode_dsp_operation(void)
{
    unsigned int code;
    short position, field;

    code = dsp_operation_bits(g_dsp_encoding.operation_index);
    for (position = 0; position < OPERATION_FIELDS; position++) {
        field = dsp_operation_field(g_dsp_encoding.operation_index, position);
        if (!field) {
            break;
        }
        insert_dsp_operation(field, &code);
    }
    set_dsp_condition(&code);
    g_dsp_encoding.operation_word = code;
}

unsigned short SHC_CDECL dsp_transfer_bits(short index)
{
    unsigned short bits;

    bits = g_dsp_transfer_bits[index - 1].bits;
    return bits;
}

short SHC_CDECL dsp_transfer_field(short index, short position)
{
    short value;

    value = g_dsp_transfer_bits[index - 1].fields[position];
    return value;
}

void SHC_CDECL insert_dsp_transfer(short field, unsigned short *word)
{
    short start, length, field_slot, reg_no, reg_id, index;
    unsigned int selected_mask;
    signed char register_code;
    short bit_mask;

    start = g_dsp_transfer_fields[field - 1].start;
    length = g_dsp_transfer_fields[field - 1].width;
    field_slot = g_dsp_transfer_fields[field - 1].slot;
    reg_no = g_dsp_transfer_fields[field - 1].reg;
    if (field_slot == 1) {
        reg_id = g_dsp_transfer_slots[0].operands[reg_no - 1].id;
        selected_mask = g_dsp_transfer_slots[0].operands[reg_no - 1].selected;
    } else {
        reg_id = g_dsp_transfer_slots[1].operands[reg_no - 1].id;
        selected_mask = g_dsp_transfer_slots[1].operands[reg_no - 1].selected;
    }
    register_code = (signed char)dsp_register_code(reg_id, selected_mask);
    bit_mask = 0;
    for (index = 0; index < length; index++) {
        bit_mask |= 1 << index;
    }
    bit_mask = (short)((register_code & bit_mask) & 0xff);
    bit_mask = (short)(bit_mask << (16 - (length + start)));
    // R10's original reads the word signed. VC4.0 at /Od does that only from
    // the cast. With |=, R10's code is 2 bytes longer.
    *word = (unsigned short)((short)*word | bit_mask);
}

void SHC_CDECL set_dsp_transfer_size(short opcode, short size,
                                     unsigned short *word)
{
    if ((DSP_MNEMONIC_FLAGS(opcode) & DSP_SIZE_BIT) == DSP_SIZE_BIT) {
        if (!size || size == DSP_SIZE_LONG) {
            // As in insert_dsp_transfer, R10's original reads the word
            // signed. With |=, R10's code is 2 bytes longer.
            *word = (unsigned short)((short)*word | TRANSFER_SIZE_BIT);
        }
#if SHC_VC4 && SHC_RELEASE == 5010
        // R10's original jumps to this return, which VC4.0 at /Od builds
        // only when the return is written.
    } else {
        return;
#endif
    }
}

unsigned int SHC_CDECL dsp_operation_bits(short index)
{
    unsigned int bits;

    bits = g_dsp_operation_bits[index - 1].bits;
    return bits;
}

short SHC_CDECL dsp_operation_field(short index, short position)
{
    short value;

    value = g_dsp_operation_bits[index - 1].fields[position];
    return value;
}

void SHC_CDECL insert_dsp_operation(short field, unsigned int *word)
{
    short start, length, field_slot, kind, reg_no, reg_id, index;
    unsigned int selected_mask, imm;
    signed char register_code;
    unsigned int bit_mask;

    start = g_dsp_operation_fields[field - 1].start;
    length = g_dsp_operation_fields[field - 1].width;
    field_slot = g_dsp_operation_fields[field - 1].slot;
    reg_no = g_dsp_operation_fields[field - 1].reg;
    kind = g_dsp_operation_fields[field - 1].kind;
    bit_mask = 0;
    for (index = 0; index < length; index++) {
        bit_mask |= 1U << index;
    }
#if !defined(_MSC_VER)
    // Every row names slot 1 or 2, and only slot 1 for an immediate. The
    // originals leave these unset for any other.
    reg_id = 0;
    selected_mask = imm = 0;
#endif
    if (kind == DSP_FIELD_REGISTER) {
        if (field_slot == 1) {
            reg_id = g_dsp_operation_slots[0].operands[reg_no - 1].id;
            selected_mask =
                g_dsp_operation_slots[0].operands[reg_no - 1].selected;
        } else if (field_slot == 2) {
            reg_id = g_dsp_operation_slots[1].operands[reg_no - 1].id;
            selected_mask =
                g_dsp_operation_slots[1].operands[reg_no - 1].selected;
        }
        register_code = (signed char)dsp_register_code(reg_id, selected_mask);
        if (((signed char)g_dsp_encoding.flags &
             (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION)) ==
            (DSP_FIRST_OPERATION | DSP_SECOND_OPERATION)) {
            // R10's original masks the code's high nibble before its shift,
            // and R26's after. VC4.0 builds each only from its own spelling.
#if SHC_VC4 && SHC_RELEASE == 5010
            bit_mask &= (register_code & 0xf0U) >> 4;
#else
            bit_mask &= (register_code >> 4) & 15;
#endif
        } else {
            bit_mask &= register_code & 0xff;
        }
        bit_mask <<= 32 - (length + start);
        *word |= bit_mask;
    } else if (kind == DSP_FIELD_IMMEDIATE) {
        if (field_slot == 1) {
            imm = g_dsp_operation_slots[0].immediate;
        }
        bit_mask &= imm;
        bit_mask <<= 32 - (length + start);
        *word |= bit_mask;
    }
}

void SHC_CDECL set_dsp_condition(unsigned int *word)
{
    unsigned int bits;
    signed char code;
    short bit;

    if (!g_dsp_encoding.condition) {
        return;
    } else {
        code = (signed char)dsp_condition_code(g_dsp_encoding.condition);
    }
    bits = 0;
    for (bit = 0; bit < CONDITION_BITS; bit++) {
        bits |= 1U << bit;
    }
    bits &= code & 0xff;
    bits <<= CONDITION_SHIFT;
    *word = (*word & ~CONDITION_FIELD) | bits;
}

unsigned char SHC_CDECL dsp_register_code(short id, unsigned int mask)
{
    short bit, i;
    unsigned int selection_mask;
    unsigned char register_code;

    for (i = 0; i < DSP_REGISTER_ROWS; i++) {
        if (id == g_dsp_registers[i].id) {
            break;
        }
    }
    selection_mask = 1;
    for (bit = 0; bit < CLASS_BITS; bit++) {
        if (selection_mask == mask) {
            break;
        }
        selection_mask <<= 1;
    }
#if !defined(_MSC_VER)
    if (i == DSP_REGISTER_ROWS || bit >= DSP_CLASSES) {
        return 0;
    }
#endif
    register_code = g_dsp_registers[i].code[bit];
    return register_code;
}

unsigned char SHC_CDECL dsp_condition_code(short index)
{
    unsigned char code;

    code = g_dsp_conditions[index - 1].code;
    return code;
}
