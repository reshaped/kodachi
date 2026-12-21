// The instruction encoder: the tables that give each opcode its formats, and
// the operand encoders that the formats name.
#ifndef SHCASM_ENCODE_H
#define SHCASM_ENCODE_H

#include "shcasm_types.h"

// The fmt_idx that stands for no format.
#define SHCASM_NO_FORMAT 0xff

// One variant of an opcode that has several formats. It fits a record whose
// access size is size_kind and whose operands have these modes. An operand that
// the record lacks fits any mode. reg_match is the control or system register
// of an LDC, LDS, STC or STS, which must match too. Other opcodes' variants
// have -1 there. The last entry of a list has SHCASM_NO_FORMAT.
typedef struct shcasm_opcode_match_entry {
    unsigned char fmt_idx;
    char size_kind;
    char op1_mode;
    char op2_mode;
    char reg_match;
    char pad_05[3];
} shcasm_opcode_match_entry;

// An opcode's index into g_instruction_format_table. SHCASM_NO_FORMAT leaves
// the choice to the first of variants that fits. An opcode that no instruction
// encodes has SHCASM_NO_FORMAT and null.
typedef struct shcasm_opcode_dispatch_entry {
    unsigned char fmt_idx;
    char pad_01[3];
    shcasm_opcode_match_entry *variants;
} shcasm_opcode_dispatch_entry;

// One 16-bit instruction format. base_opcode is the instruction with its
// operand fields 0. The encoder of each operand returns that operand's bits,
// and takes the operand's two shifts.
typedef struct shcasm_inst_format_entry {
    short base_opcode;
    short issue_group;
    short(SHC_CDECL *emit_op1)(shcasm_ea_operand *op, int shift1,
                               int shift2, int size_kind, int file_no,
                               int line_no);
    short(SHC_CDECL *emit_op2)(shcasm_ea_operand *op, int shift1,
                               int shift2, int size_kind, int file_no,
                               int line_no);
    char op1_shift1;
    char op1_shift2;
    char op2_shift1;
    char op2_shift2;
    const char *mnemonic;
} shcasm_inst_format_entry;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(
    sizeof(shcasm_opcode_match_entry) == 0x08 &&
        sizeof(shcasm_opcode_dispatch_entry) == 0x08 &&
        SHC_OFFSETOF(shcasm_opcode_dispatch_entry, variants) == 0x04 &&
        sizeof(shcasm_inst_format_entry) == 0x14 &&
        SHC_OFFSETOF(shcasm_inst_format_entry, emit_op1) == 0x04 &&
        SHC_OFFSETOF(shcasm_inst_format_entry, op1_shift1) == 0x0c &&
        SHC_OFFSETOF(shcasm_inst_format_entry, mnemonic) == 0x10,
    shcasm_encode_layouts);
#endif

// An entry for each of the 256 opcodes.
extern shcasm_opcode_dispatch_entry g_opcode_format_index[];
extern shcasm_inst_format_entry g_instruction_format_table[];

// "@-", "; ", "; Line " and "H'" twice.
extern const char g_str_at_minus[];
extern const char g_str_semi_sp[];
extern const char g_str_semi_line[];
extern const char g_str_enc_hex_1[];
extern const char g_str_enc_hex_2[];

// Encode rec as one instruction and advance g_location_counter by 2. Object
// output gets the instruction's two bytes, in the target's byte order. The
// object listing gets its location, its code and its text, and otherwise
// assembly output gets the text. A record that no format fits reports
// SHCASM_MSG_NO_INSTRUCTION_FORMAT, which exits. With -extra=asm's
// SHCASM_COMMENT_SOURCE_LINE and optimization, a comment in the listing gives
// rec's source line. R10's assembly output then has a comment too, with the
// format's issue_group. From R03 on, rec also goes to the IOP file's lists
// when the request wants that file.
void SHC_CDECL assemble_instruction(shcasm_inst_record *rec);

// Write on channel, as a comment, the literal that rec loads from the pool.
// rec is a MOV from @(disp,PC), and the pool's tables must still hold the
// literal. The comment has the literal's hexadecimal value, or its labels
// after any value that is not 0.
void SHC_CDECL print_pc_relative_literal_comment(short channel,
                                                 shcasm_inst_record *rec);

#if SHC_RELEASE == 5010
// Return the index in g_instruction_format_table of rec's format, or
// SHCASM_NO_FORMAT where no variant fits its size and its operands' modes.
int SHC_CDECL select_instruction_format(shcasm_inst_record *rec);
#endif

// The operand encoders. Each returns op's bits in their place in the
// instruction. shift1 places op's register, branch displacement or immediate.
// shift2 places a memory operand's displacement. A shift of -1 says that the
// format has no such field. Each also writes op's text to the object listing,
// or else to the assembly output. size_kind is the access size, which scales a
// memory displacement. file_no and line_no locate the messages, which all exit
// but SHCASM_MSG_ADDEND_OUT_OF_RANGE.

// Encode a register by its number modulo 16. Outside R10, FVn takes n / 4, the
// vector's number. R10 leaves the vectors of FIPR and FTRV to
// assemble_instruction. Assembly output comes first here, before the listing.
// The order doesn't show, since SHCPRM drops the object listing from assembly
// output.
short SHC_CDECL emit_register_operand(shcasm_ea_operand *op,
                                      int shift1, int shift2,
                                      int size_kind, int file_no,
                                      int line_no);

// Encode @Rn, @(disp,Rn), @(R0,Rn), @(disp,PC), @(disp,GBR) or @(R0,GBR). The
// displacement's field counts units of the access size. @(disp,PC) counts from
// the instruction's address plus 4, rounded down to 4 for a longword.
//
// A displacement that is no multiple of the access size, or lies outside 0 to
// 255 units, reports a message. @(disp,Rn) has the same limit, though its
// field has 4 bits. From 16 units on, its displacement spills into the
// register's field without a message.
//
// A symbol less the start of $G0 gets a relocation in object output, and only
// its addend is checked. An addend out of range reports
// SHCASM_MSG_ADDEND_OUT_OF_RANGE, and the run goes on and ends with an error.
// From R03 on, assembly output leaves the displacement's field 0.
short SHC_CDECL emit_memory_operand(shcasm_ea_operand *op, int shift1,
                                    int shift2, int size_kind, int file_no,
                                    int line_no);

// Encode @Rn+ by its register.
short SHC_CDECL emit_postincrement_operand(shcasm_ea_operand *op,
                                           int shift1, int shift2,
                                           int size_kind,
                                           int file_no,
                                           int line_no);

// Encode @-Rn by its register.
short SHC_CDECL emit_predecrement_operand(shcasm_ea_operand *op,
                                          int shift1, int shift2,
                                          int size_kind,
                                          int file_no, int line_no);

// Encode a conditional branch's target as a signed 8-bit count of words from
// the instruction's address plus 4. An odd distance, or one outside -256 to
// 254 bytes, reports a message.
short SHC_CDECL emit_branch_disp8_operand(shcasm_ea_operand *op,
                                          int shift1, int shift2,
                                          int size_kind,
                                          int file_no, int line_no);

// As emit_branch_disp8_operand, for BRA and BSR, with 12 bits and -4096 to
// 4094 bytes.
short SHC_CDECL emit_branch_disp12_operand(shcasm_ea_operand *op,
                                           int shift1, int shift2,
                                           int size_kind,
                                           int file_no,
                                           int line_no);

// Encode an immediate of 0 to 255. Any other value reports a message.
short SHC_CDECL emit_unsigned_imm8_operand(shcasm_ea_operand *op,
                                           int shift1, int shift2,
                                           int size_kind,
                                           int file_no,
                                           int line_no);

// Encode an immediate of -128 to 127. Any other value reports a message. A
// symbol less the start of $G0 is relocated and checked as
// emit_memory_operand's is.
short SHC_CDECL emit_signed_imm8_operand(shcasm_ea_operand *op, int shift1,
                                         int shift2, int size_kind, int file_no,
                                         int line_no);

// Encode TRAPA's vector, 0 to 255, from op's offset alone. Any other value
// reports a message.
short SHC_CDECL emit_trapa_imm8_operand(shcasm_ea_operand *op,
                                        int shift1, int shift2,
                                        int size_kind, int file_no,
                                        int line_no);

#endif // SHCASM_ENCODE_H
