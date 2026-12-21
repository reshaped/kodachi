// The DSP statements of SHDSP and SH3DSP: the names that begin them
// (dsp/identify.c), their parsing (dsp/parse.c), the choice of each form
// (dsp/select.c), their encoding (dsp/encode.c), the immediate and the
// second pass (dsp/operands.c), and the REPEAT loop (dsp/repeat.c, and
// repeat_record.c, _check.c, _emit.c, _ldrs.c and _code.c beside it).
//
// A DSP statement is a condition, DCT or DCF, then up to two operations
// and up to two transfers, each a mnemonic with its operands. An operation
// is one of the P mnemonics. A transfer is MOVS, MOVX, MOVY, NOPX or NOPY.
// The tables allow a second operation only as PMULS, a second transfer only
// as MOVY or NOPY after MOVX or NOPX, and no operation beside MOVS.
#ifndef ASMSH_DSP_H
#define ASMSH_DSP_H

#include "asmsh_types.h"

// A register of a DSP operand, in a slot. id is the register's code. mask
// has a bit for each operand class the register can fill, from
// g_dsp_registers. selected is the one class the chosen form takes it
// as.
typedef struct asmsh_dsp_operand {
    short id, pad_02;
    unsigned int mask, selected;
} asmsh_dsp_operand;
ASMSH_RECORD_SIZE(asmsh_dsp_operand, 12);

// An operand's shape: a register, an immediate, or an address of up to four
// parts, each a nibble, the first in the top nibble. @R4+ is 0x5430.
#define DSP_SHAPE_REGISTER 0x4000
#define DSP_SHAPE_IMMEDIATE 0x2100
#define DSP_PART_PLUS 3
#define DSP_PART_REGISTER 4
#define DSP_PART_AT 5
#define DSP_PART_MINUS 6

// A size suffix: none, .W or .L.
#define DSP_SIZE_NONE 0
#define DSP_SIZE_WORD 1
#define DSP_SIZE_LONG 2

// One mnemonic of a DSP statement and its operands. opcode is the
// mnemonic's id and count its operand count. shape holds each operand's
// shape. operands holds the registers they name, and registers counts them.
// select_dsp_operation or select_dsp_transfer sets index, the row of the
// mnemonic's table that fits, counted from 1, and form, that row's form.
// immediate is the value of a '#' operand, or 0 for one left to the second
// pass. Nothing uses field_3c. reset_dsp_state clears the opcode, the index,
// the shapes and the register count, and leaves the rest.
#define DSP_OPERANDS 3
typedef struct asmsh_dsp_slot {
    short opcode, form, count, index;
    char size, pad_09;
    short shape[DSP_OPERANDS], registers, pad_12;
    asmsh_dsp_operand operands[DSP_OPERANDS];
    unsigned int immediate, field_3c;
} asmsh_dsp_slot;
ASMSH_RECORD_SIZE(asmsh_dsp_slot, 64);

// The four slots: the first and second operation, and the first and second
// transfer.
extern asmsh_dsp_slot g_dsp_operation_slots[2], g_dsp_transfer_slots[2];

// Which slots the statement fills. DSP_SECOND_OPERATION comes only with
// DSP_FIRST_OPERATION, and DSP_SECOND_TRANSFER only with
// DSP_FIRST_TRANSFER.
#define DSP_FIRST_OPERATION 1
#define DSP_SECOND_OPERATION 2
#define DSP_FIRST_TRANSFER 4
#define DSP_SECOND_TRANSFER 8

// The statement being assembled. condition is 0, DSP_DCF or DSP_DCT. flags
// says which of slots it fills, the four slots above in order.
// operation_index and transfer_index are the rows of g_dsp_operation_bits
// and g_dsp_transfer_bits that its pair of operations and its pair of
// transfers choose. transfer_word is the 16-bit code of the transfers, and
// operation_word the 32-bit code of a statement with an operation, which
// holds the transfers' low 10 bits in its high half.
#define DSP_DCF 1
#define DSP_DCT 2
typedef struct asmsh_dsp_encoding {
    short condition;
    unsigned char flags;
    asmsh_dsp_slot *slots[4];
    short operation_index, transfer_index;
    unsigned short transfer_word;
    unsigned int operation_word;
} asmsh_dsp_encoding;
ASMSH_RECORD_SIZE(asmsh_dsp_encoding, 32);
extern asmsh_dsp_encoding g_dsp_encoding;

// A DSP mnemonic. name is its 12 characters, padded with blanks, four to a
// word with the first in the high byte. kind is DSP_OPERATION or
// DSP_TRANSFER, and operands its operand count. flags holds the sizes it
// takes, and DSP_SIZE_BIT for MOVS, whose code has a size bit. No row sets
// DSP_NEEDS_SIZE. The ids run from 1 to 23 and from 26 to 28.
#define DSP_OPERATION 1
#define DSP_TRANSFER 2
#define DSP_TAKES_WORD 1
#define DSP_TAKES_LONG 2
#define DSP_SIZE_BIT 0x40
#define DSP_NEEDS_SIZE 0x80
typedef struct asmsh_dsp_mnemonic {
    unsigned int name[3];
    short id, kind, operands;
    char flags, pad_13;
} asmsh_dsp_mnemonic;
ASMSH_RECORD_SIZE(asmsh_dsp_mnemonic, 20);
#define DSP_MNEMONIC_ROWS 26
extern asmsh_dsp_mnemonic g_dsp_mnemonics[DSP_MNEMONIC_ROWS];

// The most bytes a mnemonic may take in the source.
#define DSP_NAME_LIMIT 32

// Pack the next four bytes at cursor into word as the tables spell a name,
// the first in the high byte. Each byte is cast before its shift, since
// shifting a negative char's int left is undefined.
#define DSP_NAME_BYTES 12
#define DSP_NAME_WORD(word, cursor)                                            \
    ((word) = (unsigned int)*(cursor)++ << 24,                                 \
     (word) |= (unsigned int)*(cursor)++ << 16,                                \
     (word) |= (unsigned int)*(cursor)++ << 8,                                 \
     (word) |= (unsigned int)*(cursor)++)

// The mnemonics the code names by id.
#define DSP_NOPX 4
#define DSP_PSHA 20
#define DSP_PSHL 21

// The flags of the mnemonic numbered id. g_dsp_mnemonics has no rows for
// ids 24 and 25. The originals read row id - 1 for every id. So PXOR, 26,
// gets the row of PSTS, and PLDS and PSTS read past the table into
// g_dsp_registers. Every byte read that way is 0, as their own flags are.
// The native build finds 26 to 28 at id - 3.
#if !defined(_MSC_VER)
#define DSP_MNEMONIC_FLAGS(id)                                                 \
    g_dsp_mnemonics[(id) >= 26 ? (id) - 3 : (id) - 1].flags
#else
#define DSP_MNEMONIC_FLAGS(id) g_dsp_mnemonics[(id) - 1].flags
#endif

// A condition: its name, as a mnemonic's, its id, DSP_DCF or DSP_DCT, and
// the two bits it puts in the code.
typedef struct asmsh_dsp_condition {
    unsigned int name[3];
    short id;
    unsigned char code, pad_0f;
} asmsh_dsp_condition;
ASMSH_RECORD_SIZE(asmsh_dsp_condition, 16);
#define DSP_CONDITION_ROWS 2
extern asmsh_dsp_condition g_dsp_conditions[DSP_CONDITION_ROWS];

// A DSP register: the operand classes it fills, as bits of mask, and its
// code in each, by the class's bit number. A code's high nibble is the one
// a field takes beside a second operation.
#define DSP_CLASSES 22
typedef struct asmsh_dsp_register {
    short id;
    unsigned char code[DSP_CLASSES];
    unsigned int mask;
} asmsh_dsp_register;
ASMSH_RECORD_SIZE(asmsh_dsp_register, 28);
#define DSP_REGISTER_ROWS 20
extern asmsh_dsp_register g_dsp_registers[DSP_REGISTER_ROWS];

// A row of a mnemonic's table: one form the mnemonic may take. A
// mnemonic's rows are adjacent, and index numbers the table's rows from
// 1.
typedef struct asmsh_dsp_row {
    short index, opcode, form;
} asmsh_dsp_row;
ASMSH_RECORD_SIZE(asmsh_dsp_row, 6);

// A form: the shape of each operand, and for each register, in the order
// the operands name them, the classes it may be. Nothing reads index, count
// or field_0a.
typedef struct asmsh_dsp_form {
    short index, count, shape[DSP_OPERANDS], field_0a;
    unsigned int masks[DSP_OPERANDS];
} asmsh_dsp_form;
ASMSH_RECORD_SIZE(asmsh_dsp_form, 24);

// The rows of the first operation, of the second, which holds PMULS alone,
// and of the transfers, and the forms their rows name.
#define DSP_OPERATION_ROWS 36
#define DSP_SECOND_OPERATION_ROWS 1
#define DSP_TRANSFER_ROWS 22
extern asmsh_dsp_row g_dsp_operation_rows[DSP_OPERATION_ROWS];
extern asmsh_dsp_row g_dsp_second_operation_rows[DSP_SECOND_OPERATION_ROWS];
extern asmsh_dsp_row g_dsp_transfer_rows[DSP_TRANSFER_ROWS];
extern asmsh_dsp_form g_dsp_operation_forms[], g_dsp_transfer_forms[];

// A pair that a statement may hold: the rows of its two operations, or of
// its two transfers, 0 for an empty slot. index is the row of the bits
// table the pair encodes with. compatible is 1 for a pair of operations
// that may take a condition, and for a pair of transfers that may stand
// beside an operation.
typedef struct asmsh_dsp_pair {
    short index, first, second, compatible;
} asmsh_dsp_pair;
ASMSH_RECORD_SIZE(asmsh_dsp_pair, 8);
#define DSP_OPERATION_PAIRS 38
#define DSP_TRANSFER_PAIRS 71
extern asmsh_dsp_pair g_dsp_operation_pairs[DSP_OPERATION_PAIRS];
extern asmsh_dsp_pair g_dsp_transfer_pairs[DSP_TRANSFER_PAIRS];

// A pair's code before its fields are filled in, and the fields to fill,
// as rows of the field tables counted from 1. A 0 ends them. Nothing reads
// id.
typedef struct asmsh_dsp_transfer_bits {
    short id;
    unsigned short bits;
    short fields[4];
} asmsh_dsp_transfer_bits;
typedef struct asmsh_dsp_operation_bits {
    unsigned int id, bits;
    short fields[6];
} asmsh_dsp_operation_bits;
extern asmsh_dsp_transfer_bits g_dsp_transfer_bits[];
extern asmsh_dsp_operation_bits g_dsp_operation_bits[];

// A field of a code: width bits, start bits below the code's top bit. It
// takes the code of register reg of slot slot, both counted from 1. An
// operation's field of kind DSP_FIELD_IMMEDIATE takes the first operation's
// immediate instead. Nothing reads id.
#define DSP_FIELD_REGISTER 1
#define DSP_FIELD_IMMEDIATE 2
typedef struct asmsh_dsp_transfer_field {
    short id, start, width, slot, reg;
} asmsh_dsp_transfer_field;
typedef struct asmsh_dsp_operation_field {
    short id, start, width, slot, kind, reg;
} asmsh_dsp_operation_field;
extern asmsh_dsp_transfer_field g_dsp_transfer_fields[];
extern asmsh_dsp_operation_field g_dsp_operation_fields[];

// The '#' operand of PSHA or PSHL that the first pass couldn't evaluate.
// g_dsp_immediate_class is 0 for none, and else the FIELD_ class of its
// value. g_dsp_immediate is its expression, which the second pass
// evaluates. reset_dsp_state clears the class alone.
extern short g_dsp_immediate_class;
extern asmsh_expression *g_dsp_immediate;

// The bytes of the word that an immediate and a REPEAT's count are read and
// checked as.
#define DSP_VALUE_WIDTH 4

// Assemble the DSP statement whose first mnemonic identify_dsp_opcode has
// put in its slot: parse the rest, and queue its code for the second pass.
// Return 0, or 1 after a reported error, with nothing queued.
short SHC_CDECL assemble_dsp(void);

// Parse the statement's operands and its further mnemonics, and choose its
// forms and its two pairs. Return 0. Each failure reports its code and
// returns 1. Two operations that no pair holds report
// ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_351, and two transfers
// ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_371. A condition without an
// operation, or on operations that take none, reports
// ASMSH_ILLEGAL_CONDITION. Transfers that can't stand beside an operation
// report ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_357. Text after a second
// transfer reports ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_350. A statement
// that ends after its operations takes NOPX as its transfer.
short SHC_CDECL parse_dsp(void);

// Encode the statement and queue its code as a TAG_DSP packet: 4 bytes with
// an operation, and else 2. Then queue the immediate that was left to the
// second pass, if there is one, and a TAG_DSP_END packet, and move the
// location past the code. A full queue reports ASMSH_MEMORY_OVERFLOW_902.
void SHC_CDECL queue_dsp_code(void);

// Read the statement's next mnemonic into its slot and set its flag.
// Return 0, or 2 at the statement's end. A transfer after a transfer is
// the second transfer. An operation after two operations or after a
// transfer reports ASMSH_ILLEGAL_POSITION_OF_INSTRUCTION. A name that is no
// DSP mnemonic, that passes DSP_NAME_LIMIT bytes, or that is empty before a
// separator reports ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_350. Each of
// these returns 1. A size the mnemonic doesn't take reports
// ASMSH_ILLEGAL_OPERATION_SIZE_702 and is dropped. After a first transfer
// without operands that ends its line, the second is read from the '+' line
// that continues the statement.
short SHC_CDECL next_dsp_opcode(void);

// Make the first transfer NOPX, for a statement that names none.
void SHC_CDECL default_dsp_transfer(void);

// Read the operands of the operation in slot, then choose its form. A
// register operand takes DSP_SHAPE_REGISTER. An operand that starts with
// '#' is an immediate, which parse_dsp_immediate reads. It ends the
// operands after the second, whatever the mnemonic's count. PSHA and PSHL
// then have the immediate's range checked. Return 0. A malformed operand
// list, or a name that is no register, reports
// ASMSH_ILLEGAL_ADDRESSING_MODE_354, and a register that no DSP operand
// takes ASMSH_ILLEGAL_REGISTER_NAME_355. An immediate that is no value
// reports ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_350. Each returns 1, as do
// an immediate that doesn't parse, which reports nothing here, and the
// errors of select_dsp_operation. An immediate is joined to its
// continuation in a buffer of 260 bytes, which two tokens of 255 overrun in
// the originals. The native build reports
// ASMSH_ILLEGAL_ADDRESSING_MODE_354 for that and returns 1.
short SHC_CDECL parse_dsp_operation(asmsh_dsp_slot *slot);

// Return 1 if the statement's condition is not allowed: it has no
// operation, or its pair of operations takes none. Return 0 otherwise, or
// without a condition.
short SHC_CDECL invalid_dsp_condition(void);

// Return the index of the pair that holds the rows of the two operations,
// or 0 if no pair does. find_dsp_transfer_pair does the same for the two
// transfers.
short SHC_CDECL find_dsp_operation_pair(void);
short SHC_CDECL find_dsp_transfer_pair(void);

// Report ASMSH_MULTIPLE_REGISTER_IN_DESTINATION_701 if the statement's two
// operations have the same register as their last.
void SHC_CDECL check_dsp_operation_conflict(void);

// Read the operands of the transfer in slot, each an address or a
// register, then choose its form. Return 0. An operand that is missing,
// empty or over 255 bytes, or commas out of place, report
// ASMSH_ILLEGAL_ADDRESSING_MODE_372 and return 1, as do the errors of
// parse_dsp_address and select_dsp_transfer.
short SHC_CDECL parse_dsp_transfer(asmsh_dsp_slot *slot);

// Report ASMSH_MULTIPLE_REGISTER_IN_DESTINATION_703 where an operation and
// a transfer have the same destination. A slot's destination is its last
// register, when its last operand is a register. The message names the
// first operation and the first transfer for those two. For any other
// pair that clashes, it names the first operation and the second
// transfer.
void SHC_CDECL check_dsp_transfer_conflict(void);

// Return 1 if the statement has an operation and its pair of transfers
// can't stand beside one. Return 0 otherwise.
short SHC_CDECL invalid_dsp_pair(void);

// Return 1 if anything but a comment follows a second transfer. Return 0
// otherwise, or without a second transfer.
short SHC_CDECL check_dsp_end(void);

// Copy the bytes of text before its first '.' to name, without a
// terminator, and set *size to their count. Return the size suffix:
// DSP_SIZE_NONE without a '.', DSP_SIZE_WORD for .W, DSP_SIZE_LONG for .L,
// in either case, and -1 for any other.
short SHC_CDECL split_dsp_size(const char *text, short length,
                               char *name, short *size);

// Return the id of the DSP mnemonic that the length bytes at name spell, in
// either case, and set *kind and *operands from its row. Return 0 for none,
// with both as they were. Only the first 12 bytes count. For a negative
// length the originals write below a local array, and the native build
// returns 0.
short SHC_CDECL find_dsp_opcode(const char *name, short length,
                                short *kind, short *operands);

// Report ASMSH_ILLEGAL_OPERATION_SIZE_702 and return 1 if the mnemonic
// opcode doesn't take size. Return 0 otherwise. MOVS takes both sizes,
// MOVX and MOVY take .W, and no operation takes any.
short SHC_CDECL check_dsp_size(short opcode, short size);

// Report ASMSH_ILLEGAL_VALUE_IN_OPERAND_700 for a shift count out of range:
// outside -32 to 32 for DSP_PSHA, or -16 to 16 for DSP_PSHL. Any other
// opcode has no range.
void SHC_CDECL check_shift_range(int value, short opcode);

// Return the code of the register that the length bytes at text name. A
// register's name gives its code. A .REG name gives the place of its
// register's bit, 1 to 16, or 17 if its mask has no single bit there.
// Return 0 for anything else. The name is looked up as an operand's, so an
// unknown one becomes a symbol.
short SHC_CDECL dsp_register_id(const char *text, short length);

// Return the classes that the register with code id can fill, or 0 if
// g_dsp_registers has no such register.
unsigned int SHC_CDECL dsp_register_mask(short id);

// Choose the form of the operation being parsed: the first row of its
// mnemonic whose form has the operands' shapes and takes each register.
// Set the slot's index and form and each operand's selected class, and
// return 0. A mnemonic without rows in its slot's table reports
// ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_351, which a second operation
// other than PMULS always does. Shapes that no form has report
// ASMSH_ILLEGAL_ADDRESSING_MODE_354, and registers that none takes
// ASMSH_ILLEGAL_REGISTER_NAME_355. Each returns 1.
short SHC_CDECL select_dsp_operation(void);

// Set *first to the index of opcode's first row in the table of slot, 1 for
// the first operation and 2 for the second, and return how many rows it
// has. Return 0 for none, or for another slot. find_dsp_transfers does the
// same in g_dsp_transfer_rows.
short SHC_CDECL find_dsp_operations(short slot, short opcode,
                                    short *first);
short SHC_CDECL find_dsp_transfers(short opcode, short *first);

// Return the form of row index, counted from 1, in slot's table.
// dsp_transfer_form does the same in g_dsp_transfer_rows. For a slot other
// than 1 or 2 the originals return an unset local, and the native build
// 0.
short SHC_CDECL dsp_operation_form(short slot, short index);
short SHC_CDECL dsp_transfer_form(short index);

// Return 0 if form, counted from 1, has the three shapes at shape, and 1
// otherwise. check_transfer_form does the same in g_dsp_transfer_forms.
short SHC_CDECL check_operation_form(short form,
                                     const short *shape);
short SHC_CDECL check_transfer_form(short form,
                                    const short *shape);

// Test each of count registers against form's classes for it. For one that
// shares a class with them, set its entry of out to the form's classes.
// Return 1 at the first register that shares none, and 0 after the last.
// check_transfer_masks does the same in g_dsp_transfer_forms.
short SHC_CDECL check_operation_masks(short form,
                                      const asmsh_dsp_operand *operands,
                                      short count,
                                      unsigned int *out);
short SHC_CDECL check_transfer_masks(short form,
                                     const asmsh_dsp_operand *operands,
                                     short count,
                                     unsigned int *out);

// Split the operand of length bytes at text into its parts, and set *shape.
// '@', '+' and '-' are parts, and any other run of bytes is a register's
// name, which is added to slot's registers. Return 0. A name that is no
// register, or a fifth part, reports ASMSH_ILLEGAL_ADDRESSING_MODE_372, and
// a register that fills no class ASMSH_ILLEGAL_REGISTER_NAME_373. Each
// returns 1. The originals don't check that slot has room for the register:
// a fourth one lies over the slot's immediate. The native build reports
// ASMSH_ILLEGAL_ADDRESSING_MODE_372 for it and returns 1.
short SHC_CDECL parse_dsp_address(asmsh_dsp_slot *slot,
                                  const char *text, short length,
                                  short *shape);

// Choose the form of the transfer being parsed, as select_dsp_operation
// does. Shapes that no form has report ASMSH_ILLEGAL_ADDRESSING_MODE_372,
// and registers that none takes ASMSH_ILLEGAL_REGISTER_NAME_373. Each
// returns 1.
short SHC_CDECL select_dsp_transfer(void);

// Encode the statement into g_dsp_encoding's two words: the transfers, and
// with an operation the operations too.
void SHC_CDECL encode_dsp(void);

// With an operation, put the transfers' low 10 bits in the high half of
// operation_word.
void SHC_CDECL merge_dsp_transfers(void);

// Set transfer_word: the bits of the transfers' pair, each of its fields,
// and MOVS's size bit.
void SHC_CDECL encode_dsp_transfers(void);

// Set operation_word: the bits of the operations' pair, each of its
// fields, and the condition.
void SHC_CDECL encode_dsp_operation(void);

// Return the bits of row index, counted from 1, of g_dsp_transfer_bits.
// dsp_transfer_field returns that row's field at position, counted from 0.
// dsp_operation_bits and dsp_operation_field do the same in
// g_dsp_operation_bits.
unsigned short SHC_CDECL dsp_transfer_bits(short index);
short SHC_CDECL dsp_transfer_field(short index, short position);
unsigned int SHC_CDECL dsp_operation_bits(short index);
short SHC_CDECL dsp_operation_field(short index, short position);

// OR into *word the field at row field, counted from 1, of
// g_dsp_transfer_fields: its register's code in the class the form
// selected, cut to the field's width.
void SHC_CDECL insert_dsp_transfer(short field,
                                   unsigned short *word);

// Set the size bit of *word for a mnemonic that has one, MOVS, when size
// is not DSP_SIZE_WORD. So MOVS without a size is .L.
void SHC_CDECL set_dsp_transfer_size(short opcode, short size,
                                     unsigned short *word);

// OR into *word the field at row field, counted from 1, of
// g_dsp_operation_fields. A register's field takes its code, or beside a
// second operation the code's high nibble. An immediate's takes the first
// operation's immediate. Either is cut to the field's width.
void SHC_CDECL insert_dsp_operation(short field,
                                    unsigned int *word);

// With a condition, set bits 8 and 9 of *word to its code.
void SHC_CDECL set_dsp_condition(unsigned int *word);

// Return the code of register id in the class that mask's one bit names.
// id must be in g_dsp_registers, and mask a single bit below DSP_CLASSES.
// Otherwise the originals read past the row or the table, and the native
// build returns 0.
unsigned char SHC_CDECL dsp_register_code(short id,
                                          unsigned int mask);

// Return the code of condition index, DSP_DCF or DSP_DCT.
unsigned char SHC_CDECL dsp_condition_code(short index);

// Clear the statement: its condition and flags, the immediate's class, and
// each slot's opcode, index, shapes and register count.
void SHC_CDECL reset_dsp_state(void);

// Return DSP_DCF or DSP_DCT if the length bytes at name spell that
// condition, in either case, and else 0. Only the first 12 bytes count. For
// a negative length the originals write below a local array, and the native
// build returns 0.
short SHC_CDECL find_dsp_condition(const char *name, short length);

// read_dsp_token's modes. DSP_READ_OPERAND reads to a blank, a ',' or the
// statement's end. DSP_READ_MNEMONIC reads a name, and passes over a ','
// after it. DSP_READ_IMMEDIATE reads to a ',' or the statement's end,
// blanks included. DSP_READ_PEEK finds the next byte that is no blank.
#define DSP_READ_OPERAND 1
#define DSP_READ_MNEMONIC 2
#define DSP_READ_IMMEDIATE 3
#define DSP_READ_PEEK 4

// Read the statement's next token into out, without a terminator, and set
// *length to its bytes and *end to the byte that ended it, 0 at the
// statement's end. The read goes on across a continuation line.
// DSP_READ_PEEK copies no token: it sets *end to the next token's first
// byte and *length to 1. Return 0, or 1 when the token would pass limit
// bytes, with *length and *end unset.
short SHC_CDECL read_dsp_token(short mode, short limit,
                               char *out, short *length,
                               char *end);

// Read the immediate of length bytes at text, the operand after its '#',
// and set *out to its value. A plain number sets it and returns 0. Any
// other value sets *out to 0, leaves the expression in g_dsp_immediate for
// the second pass with its class in g_dsp_immediate_class, and returns 0
// too. An operand that is no value returns 1, and an empty one or one that
// doesn't parse 2, each with *out 0. opcode is the mnemonic's id, which only
// a report that nothing reaches reads.
short SHC_CDECL parse_dsp_immediate(const char *text, short length,
                                    unsigned int *out,
                                    const short *opcode);

// The second pass's handler of a TAG_DSP packet: write the statement's code
// to the object and the listing, and move the location past it. An immediate
// that the first pass left takes its value now, in bits 4 to 10 of the
// code. One that is still no number goes to the linker as a relocation of
// those 7 bits. A value out of range reports as check_shift_range does. The
// native build reports ASMSH_MEMORY_OVERFLOW_902 for a packet of neither 2
// nor 4 bytes, and for an immediate after a 2-byte code.
void SHC_CDECL emit_dsp_code(void);

// Take the value of an evaluated immediate. With a status of 0 and an
// expression of kind EXPR_VALUE, set *value to the expression's value and
// return its FIELD_ class. Return FIELD_FAILED otherwise. detail is
// unused.
short SHC_CDECL extract_dsp_immediate(short status,
                                      const asmsh_expression *expression,
                                      asmsh_value *value,
                                      const char *detail);

// While g_dsp_immediate_class is set, queue g_dsp_immediate for the second
// pass: a TAG_DSP_VALUE packet with its term count, its width and the
// first operation's opcode, then a TAG_DSP_TERM packet for each term. A full
// queue reports ASMSH_MEMORY_OVERFLOW_902.
void SHC_CDECL queue_dsp_immediate(void);

// Read the immediate that follows a TAG_DSP packet into the expression at
// *out, and evaluate it. Return 1 at the end packet, which every statement
// has. Return 0 for an immediate without terms, with *out NULL and *value
// 0. Return 2 otherwise. A plain number then sets *value, has its range
// checked for the packet's opcode, and sets *out to NULL. A relocatable or
// imported value keeps *out, with kind EXPR_EITHER_HALVED, and sets *value
// to 0. Any other sets *out to NULL and *value to 0.
int SHC_CDECL evaluate_dsp_immediate(asmsh_expression **out,
                                     asmsh_value *value,
                                     int width);

// Read the immediate's packets into expression, as read_value_group reads
// a value's, and set the two bytes at opcode to the opcode they carry.
// Return 0, 1 at the end packet, or 2 for an immediate without terms.
int SHC_CDECL read_dsp_immediate(asmsh_expression *expression,
                                 unsigned char *opcode);

// Read the queue's next packet into g_packet, as read_value_packet does,
// for the tags from TAG_DSP to TAG_DSP_END. Return 0, or 1 at the end
// packet. Any other packet reports ASMSH_MEMORY_OVERFLOW_902.
int SHC_CDECL read_dsp_packet(int tag);

// Report code as report_error does, with first and second for the listing
// to print as DSP mnemonics.
void SHC_CDECL report_dsp_error(int code, const char *detail,
                                short first, short second);

// The first pass of REPEAT, whose operands are the loop's first label, its
// last, and optionally a count: '#' and a number from 1 to 255, or a
// general register. Give the section a new loop, open, with the labels and
// the count. Then move the location past the instructions the second pass
// makes of it, 4 bytes without a count and 6 with one, write the
// statement's listing record, and queue the loop's record.
//
// Return 1 after an error. A loop still open reports
// ASMSH_REPEAT_LOOP_NESTING, and a REPEAT in a delay slot
// ASMSH_ILLEGAL_EXTENDED_INSTRUCTION_POSITION. A first label already
// defined reports ASMSH_ILLEGAL_SYMBOL. Missing or malformed operands, a
// fourth operand and a third that is neither form report
// ASMSH_SYNTAX_ERROR_IN_OPERAND_461, but a count that doesn't parse reports
// only the parser's errors. A count out of range reports
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_835 and is kept. A failed allocation
// reports ASMSH_MEMORY_OVERFLOW_958. Nothing checks whether the last label
// is defined: the test reads the first label again. For a success the
// native build returns 0, and the originals have no return.
// run_first_pass, the one caller, ignores the result.
short SHC_CDECL assemble_repeat(void);

// Read the length bytes at text, less the blanks around them, as an
// expression that must come to a plain number, and set *out to its low
// word. Return 0. An empty field, or one that is no plain number, returns
// 1, and one that doesn't parse 2, with *out 0 for all but the empty
// field. The originals parse a field of blanks alone with a negative
// length, and the native build returns 1 for it.
short SHC_CDECL read_absolute_field(const char *text, short length,
                                    unsigned int *out);

// Step the section's open loop for a label that is one of its two. kind is
// STATEMENT_DIRECTIVE for a label that the directive operation defines. The
// first label moves a loop with statements before it to LOOP_AT_START, and
// the last moves one inside to LOOP_AT_END. Any other meeting closes the
// loop with a RANGE_ fault: a label on .ASSIGN, .EQU, .REG, .FREG or .POOL,
// a first label with no statement before it, which also reports
// ASMSH_ILLEGAL_START_ADDRESS_FOR_REPEAT_LOOP, a last label before the
// first, or one right at the first. A label that is both moves the loop to
// LOOP_AT_END.
void SHC_CDECL check_repeat_bound(const asmsh_symbol *symbol,
                                  char kind, char operation);

// Tell the section's open loop of a statement of kind, a TRACK_ kind,
// at the location value. Before the first label, the loop keeps the last
// statement's kind and location. An alignment there also keeps gap, the
// bytes it skipped. From the first label on, the loop counts the statement and
// keeps the locations of the first and of the last four. Data, an alignment or
// an .ORG inside the loop reports ASMSH_ILLEGAL_DIRECTIVE_IN_REPEAT_LOOP. A
// statement after the last label closes the loop.
void SHC_CDECL track_loop_statement(const asmsh_value *value,
                                    signed char kind, int gap);

// The bytes a REPEAT makes: LDRS and LDRE, and SETRC for a loop with a
// count.
#define REPEAT_BYTES 4
#define COUNTED_REPEAT_BYTES 6

// The columns of the operand in the text of an instruction that a REPEAT
// makes: a displacement's or a count's two digits, and what follows them.
#define DIGITS_COLUMN 56
#define SUFFIX_COLUMN 58

// A loop of up to SHORT_LOOP statements is reached from the last statement
// before its first label.
#define SHORT_LOOP 3

// The farthest LDRS and LDRE reach, in bytes.
#define DISPLACEMENT_MAX 254

// A REPEAT's packet between the passes: its loop, and the statement's
// listing flags and label.
typedef struct asmsh_repeat_record {
    asmsh_repeat_loop *loop;
    char flags, label[3];
} asmsh_repeat_record;
ASMSH_RECORD_SIZE(asmsh_repeat_record, 8);

// The record emit_repeat is working from, in g_packet.
extern asmsh_repeat_record *g_repeat_record;

// The instructions a REPEAT makes, before their operands are filled in,
// and the listing's texts for SETRC.
extern const unsigned short g_ldrs_code, g_ldre_code;
extern const unsigned short g_setrc_imm, g_setrc_reg;
extern const char g_setrc_imm_text[], g_setrc_reg_text[], g_setrc_suffix[];

// The code of one of those instructions, as emit_ldrs, emit_ldre and
// emit_setrc read it. R26's originals build and store the code before they
// set the lengths. VC4.0 at /O2 keeps that order only for a volatile read.
// R10's code is the same either way.
#if SHC_VC4
#define CODE_TEMPLATE(code) (*(const volatile short *)&(code))
#else
#define CODE_TEMPLATE(code) ((short)(code))
#endif

// "REPEAT", which identify_dsp_repeat compares a name with.
extern const char g_repeat_opcode[];

// Queue the record of the section's open loop for the second pass. A full
// queue reports ASMSH_MEMORY_OVERFLOW_902.
void SHC_CDECL queue_repeat_record(void);

// The second pass's handler of a TAG_REPEAT packet: write LDRS and LDRE, and
// SETRC for a loop with a count, each with a row in the listing. A loop
// that check_repeat_range refuses writes nothing but its diagnostics. The
// location moves past the instructions either way. The loop must still be
// allocated, and nothing frees one.
void SHC_CDECL emit_repeat(void);

// Check how the first pass left loop. Return 0, or 1 if a check fails. A
// loop that never reached its last label, or that a reversed range or a
// label on a directive closed, reports ASMSH_ILLEGAL_SYMBOL. A loop of up to
// SHORT_LOOP statements whose first label follows data, an .ORG, or an
// alignment that skipped exactly 1 byte reports
// ASMSH_ILLEGAL_DATA_BEFORE_REPEAT_LOOP. A loop with no statement between
// its labels, or none after the last, reports
// ASMSH_NO_INSTRUCTION_IN_REPEAT_LOOP. One closed with RANGE_UNPRECEDED
// fails without a report, as the first pass made one.
int SHC_CDECL check_repeat_range(asmsh_repeat_loop *loop);

// Write the LDRS of loop, whose displacement is the bytes from the location
// to the loop's first statement, less 4. For a loop of up to SHORT_LOOP
// statements it is the bytes to the last statement before the loop, plus 4
// for one statement and 2 for two. emit_ldre writes the LDRE, whose
// displacement is the bytes to the loop's fourth statement from last, or to
// the last before the loop for one of up to SHORT_LOOP. A displacement
// outside 0 to DISPLACEMENT_MAX reports ASMSH_ILLEGAL_VALUE_IN_OPERAND_462.
void SHC_CDECL emit_ldrs(asmsh_repeat_loop *loop);
void SHC_CDECL emit_ldre(asmsh_repeat_loop *loop);

// Write the SETRC of loop: with REPEAT_IMMEDIATE the count's low byte as
// its immediate, and with REPEAT_REGISTER the register, the count less 1.
// For any other form, which emit_repeat rules out, the originals write an
// unset local and the native build a code of 0.
void SHC_CDECL emit_setrc(asmsh_repeat_loop *loop);

#endif // ASMSH_DSP_H
