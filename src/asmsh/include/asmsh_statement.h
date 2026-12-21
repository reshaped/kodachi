// Statements: a statement's first field and its label (statement/start.c),
// and its operation field, the mnemonic or the directive with its qualifier
// and its size (statement/operation.c). dsp/identify.c finds the DSP's
// mnemonics and REPEAT there. The tables of the instructions and the
// directives are the standalone program's (tables/opcodes.c,
// tables/directives.c).
#ifndef ASMSH_STATEMENT_H
#define ASMSH_STATEMENT_H

#include "asmsh_types.h"

// What a statement is, by its operation field. STATEMENT_NONE is a line
// without one, or one that an error has set aside.
#define STATEMENT_NONE 0
#define STATEMENT_INSTRUCTION 1
#define STATEMENT_DIRECTIVE 2
#define STATEMENT_MACRO_CALL 3
#define STATEMENT_DSP 4
#define STATEMENT_REPEAT 5
extern unsigned char g_statement_kind;

// The field read last: its text, its length, the reader's status for it,
// a READ_ status, and the byte that ended it. The readers of the operation
// field move the text forward and shorten the length as they take its
// parts.
extern char *g_field_text;
extern short g_field_length;
extern char g_field_status;
extern char g_field_separator;

// The statement's label, as read_symbol_name read it. g_has_label is 1 for
// a label to define, and g_label_local for one that starts with '?'.
extern asmsh_symbol_name g_label;
extern char g_has_label, g_label_local;

// 1 while the statement lies in a branch that a conditional skips. Its
// reports are dropped. identify_opcode clears it for .END, .AIF, .AIFDEF,
// .AELIF, .AELSE and .AENDI.
extern unsigned char g_statement_skipped;

// The bytes the statement adds to the location, which advance_location
// adds once the statement is done.
extern asmsh_value g_statement_size;

// The statement's first line: its number among all the lines read, its
// file's number, and its number in that file, which is 0 for a line an
// expansion made. g_line_expanded is 1 for such a line. g_statement_level is
// the depth of .INCLUDE the statement was read at.
extern int g_line_serial, g_line_number;
extern short g_line_file, g_statement_level;
extern char g_line_expanded;

// Begin a statement: read its first field, and its label if it has one.
// Return 0 with the operation field in g_field_text and its companions,
// and 1 for a line that holds no statement, with g_statement_kind
// STATEMENT_NONE. The statement's line goes to g_line_serial, g_line_file
// and g_line_number.
//
// A field that starts in the line's first column is a label, with or
// without a ':' after it. A field elsewhere is one only if it ends in ':'.
// The label is read into g_label and the next field replaces it. A label
// that is no name reports ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_202, and
// one over NAME_LIMIT bytes ASMSH_SYMBOL_NAME_TOO_LONG. A '+' line that
// continues no statement reports ASMSH_ILLEGAL_CONTINUATION_LINE.
int SHC_CDECL read_statement_start(void);

// An entry of a size list: a size's letter and the code it stands for. A
// list ends at letter -1, and its ' ' entry is the size of a statement that
// names none. An instruction's code goes into its bits. A directive's is an
// item's SIZE_ bytes, or PRECISION_SINGLE or PRECISION_DOUBLE.
typedef struct asmsh_suffix {
    char letter;
    unsigned char code;
} asmsh_suffix;
extern const asmsh_suffix g_size_lists[];

// A qualifier, the condition after an instruction's '/': its name, padded
// with spaces, the forms it selects, and the number the instruction's bits
// take for it. delayed marks /S, and nothing reads it. A list ends at a
// name of 255.
typedef struct asmsh_qualifier {
    unsigned char name[3];
    unsigned char pad_03;
    short forms;
    signed char number;
    unsigned char delayed;
    unsigned char pad_08[2];
} asmsh_qualifier;
ASMSH_RECORD_SIZE(asmsh_qualifier, 10);
extern const asmsh_qualifier g_qualifiers[];

struct asmsh_operand_rule;

// An operand table: the rules of an instruction's first operand. Nothing
// reads field_00, or the entry that ends each table.
typedef struct asmsh_operand_table {
    int field_00;
    const struct asmsh_operand_rule *rules;
} asmsh_operand_table;
ASMSH_RECORD_SIZE(asmsh_operand_table, 8);
extern const asmsh_operand_table g_operand_tables[];

// A form of an instruction: the qualifiers it serves, as a mask, and its
// operand table. A list ends at mask -1. A qualifier takes the first form
// whose mask shares a bit with its own, and a statement without one the
// list's first.
typedef struct asmsh_opcode_form {
    short mask;
    const asmsh_operand_table *table;
} asmsh_opcode_form;
ASMSH_RECORD_SIZE(asmsh_opcode_form, 8);
extern const asmsh_opcode_form g_opcode_forms[];

// An instruction's flags. INSTRUCTION_CALL is BSR, BSRF and JSR, which the
// line records mark. INSTRUCTION_REGISTER_TARGET is a branch through a
// register or a return, which has no target to save. INSTRUCTION_PC_DATA is
// LDRE, LDRS, MOV and MOVA, whose displacement from the PC the second pass
// works out. INSTRUCTION_OPTIONAL_QUALIFIER is BF and BT.
// INSTRUCTION_NO_RETURN is BRA, BRAF, JMP, RTE and RTS, which never fall
// through, so a literal pool may follow the delay slot. INSTRUCTION_BRANCH
// is every branch, every return and TRAPA: no pool follows a delay slot
// that holds one. INSTRUCTION_LDC is LDC on SH3, SH3E, SH3DSP and SH4,
// which may not load SR in a delay slot.
#define INSTRUCTION_CALL 1
#define INSTRUCTION_REGISTER_TARGET 2
#define INSTRUCTION_PC_DATA 4
#define INSTRUCTION_OPTIONAL_QUALIFIER 8
#define INSTRUCTION_NO_RETURN 0x10
#define INSTRUCTION_BRANCH 0x20
#define INSTRUCTION_LDC 0x40

// An instruction's row. name is its mnemonic, twelve bytes padded with
// spaces, four to a word with the first in the high byte. targets has bit
// CPU - 1 set for each CPU that has it. On SH4, TARGET_PRIVATE offers it
// under g_private_option and TARGET_EMULATION under g_emulation. Rows that
// share a name have no CPU in common.
#define OPCODE_NAME_BYTES 12
#define TARGET_EMULATION 0x20000000
#define TARGET_PRIVATE 0x40000000
typedef struct asmsh_opcode {
    int name[3];
    const asmsh_qualifier *qualifiers;
    const asmsh_suffix *sizes;
    const asmsh_opcode_form *forms;
    int targets;
    unsigned char flags;
} asmsh_opcode;
ASMSH_RECORD_SIZE(asmsh_opcode, 32);

// Whether opcode's row has flag. R10's originals test the byte in memory,
// which VC4.0 at /Od does for a comparison with the flag: for the flag
// alone, it loads the byte into a register first.
#define INSTRUCTION_HAS(opcode, flag) (((opcode)->flags & (flag)) == (flag))

// The instructions, sorted by name, and how many. filter_opcodes keeps
// only the target CPU's.
extern asmsh_opcode g_opcodes[];
extern short g_opcode_count;

// The directives' codes. From DIRECTIVE_MACRO up they are the macro
// processor's, which dispatch_macro_directive runs.
#define DIRECTIVE_ALIGN 1
#define DIRECTIVE_ASSIGN 2
#define DIRECTIVE_DATA 3
#define DIRECTIVE_DATAB 4
#define DIRECTIVE_DEBUG 5
#define DIRECTIVE_END 7
#define DIRECTIVE_EQU 8
#define DIRECTIVE_EXPORT 9
#define DIRECTIVE_FDATA 10
#define DIRECTIVE_FDATAB 11
#define DIRECTIVE_FORM 12
#define DIRECTIVE_FRES 13
#define DIRECTIVE_GLOBAL 15
#define DIRECTIVE_HEADING 16
#define DIRECTIVE_IMPORT 17
#define DIRECTIVE_LIST 18
#define DIRECTIVE_ORG 20
#define DIRECTIVE_OUTPUT 21
#define DIRECTIVE_PAGE 22
#define DIRECTIVE_PRINT 23
#define DIRECTIVE_FREG 24
#define DIRECTIVE_PROGRAM 26
#define DIRECTIVE_RADIX 27
#define DIRECTIVE_RES 28
#define DIRECTIVE_REG 29
#define DIRECTIVE_SDATA 30
#define DIRECTIVE_SDATAB 31
#define DIRECTIVE_SDATAC 32
#define DIRECTIVE_SDATAZ 33
#define DIRECTIVE_SECTION 34
#define DIRECTIVE_SPACE 35
#define DIRECTIVE_SRES 36
#define DIRECTIVE_SRESC 37
#define DIRECTIVE_SRESZ 38
#define DIRECTIVE_CPU 39
#define DIRECTIVE_POOL 40
#define DIRECTIVE_NOPOOL 41
#define DIRECTIVE_LINE 42
#define DIRECTIVE_COMMAND 43
#define DIRECTIVE_DEFINE 44
#define DIRECTIVE_ENDIAN 45
#define DIRECTIVE_XDATA 46
#define DIRECTIVE_MACRO 50
#define DIRECTIVE_AIF 51
#define DIRECTIVE_AELSE 52
#define DIRECTIVE_AENDI 53
#define DIRECTIVE_INCLUDE 54
#define DIRECTIVE_AELIF 55
#define DIRECTIVE_AERROR 56
#define DIRECTIVE_AIFDEF 57
#define DIRECTIVE_ASSIGNA 64
#define DIRECTIVE_ASSIGNC 65
#define DIRECTIVE_EXITM 81
#define DIRECTIVE_ENDM 82
#define DIRECTIVE_AREPEAT 83
#define DIRECTIVE_AWHILE 84
#define DIRECTIVE_AENDR 85
#define DIRECTIVE_AENDW 86
#define DIRECTIVE_ALIMIT 87

// A directive's row: its name as an instruction's, its size list or NULL,
// and its handler in each pass. code is a DIRECTIVE_ code. stores_data
// marks a directive that a STACK section refuses and a DUMMY section warns
// of. settles_cpu marks one after which .CPU is out of place. steps_pool
// has advance_directive_pool step the section's literal pool before the
// first pass runs it. A directive without a second-pass handler queues no
// record.
typedef void SHC_CDECL asmsh_directive_handler(void);
typedef struct asmsh_directive {
    int name[3];
    const asmsh_suffix *sizes;
    asmsh_directive_handler *first_pass, *second_pass;
    signed char code, stores_data, settles_cpu, steps_pool;
} asmsh_directive;
ASMSH_RECORD_SIZE(asmsh_directive, 28);

// The directives, sorted by name, and how many.
extern asmsh_directive g_directives[];
extern int g_directive_count;

// The statement's row, by g_statement_kind: an instruction's or a
// directive's.
typedef union asmsh_operation {
    asmsh_opcode instruction;
    asmsh_directive directive;
} asmsh_operation;

// The sizes B, W and L by their bytes, a bit each.
#define SIZE_BYTE 1
#define SIZE_WORD 2
#define SIZE_LONG 4

// The statement's operation, or NULL for a name that no table has. Its
// size, or NULL if the operation takes none. Its qualifier, the forms that
// qualifier selects, or 0, and the form and the operand table chosen.
// run_first_pass clears all of them at each statement, with
// g_opcode_state and g_opcode_detail, which nothing else touches.
extern const asmsh_operation *g_operation;
extern const asmsh_suffix *g_suffix;
extern const asmsh_qualifier *g_qualifier;
extern int g_form_mask;
extern const asmsh_opcode_form *g_opcode_form;
extern const asmsh_operand_table *g_opcode_table;
extern unsigned char g_opcode_state;
extern const void *g_opcode_detail;

// 1 once filter_opcodes and filter_registers have run.
extern char g_opcodes_ready;

// Read the statement's operation field: its name, its qualifier, its
// sizes, and for an instruction its form. Return 1 if the statement has no
// operation field, with g_statement_kind STATEMENT_NONE, and else 0. A name
// that no table has, or a qualifier the instruction refuses, returns 0 with
// g_operation NULL, which is the caller's only sign of it. A macro call, a
// DSP statement and REPEAT return as soon as they are known.
int SHC_CDECL parse_opcode(void);

// Find what the operation field names, and set g_statement_kind. A name
// with a '.' before it is a directive. Any other is an instruction, then a
// DSP mnemonic, then REPEAT, then a macro call. The first statement that is
// no directive settles the CPU, and so does a directive whose row says so.
// Return 0 with g_operation the instruction's or the directive's row, or 1
// after reporting ASMSH_ILLEGAL_MNEMONIC at the field. A name is 32 bytes
// at most.
int SHC_CDECL identify_opcode(void);

// Read the qualifier after the instruction's name. Return 0 for a
// qualifier of the instruction's, with g_qualifier and g_form_mask set,
// and for none where none is needed. Return 1 after reporting
// ASMSH_ILLEGAL_MNEMONIC, without a place, and clearing g_operation: for a
// qualifier on a directive or on an instruction that takes none, for one
// the instruction's list lacks, for a second '/', and for none on an
// instruction that needs one. Only INSTRUCTION_OPTIONAL_QUALIFIER lets a
// list go unused.
int SHC_CDECL match_opcode_qualifier(void);

// Read the size after a '.' in the operation field and set g_suffix to its
// entry in the operation's size list. A size the list lacks, a second
// size, a size of more than one letter and a '.' alone each report
// ASMSH_ILLEGAL_OPERATION_SIZE_807 at the '.'.
void SHC_CDECL match_opcode_suffix(void);

// Give a statement that names no size the ' ' entry of its instruction's
// size list, or of its directive's. g_suffix stays NULL if the list is
// NULL or has no such entry.
void SHC_CDECL select_instruction_suffix(void);
void SHC_CDECL select_directive_suffix(void);

// Choose the instruction's form by g_form_mask, and set g_opcode_form and
// g_opcode_table. If no form shared a bit with g_form_mask, both would come
// from the row of mask -1 that ends the list, whose table is the address
// -1. Every qualifier of the tables selects a form.
void SHC_CDECL select_opcode_form(void);

// Copy the name at g_field_text to out, in upper case and padded with
// spaces to limit bytes, and take it from the field. The name ends at a
// '.', at the field's end, or under NAME_BEFORE_QUALIFIER at a '/'. Return
// its length, or 0 for a name over limit bytes, which is taken from the
// field whole. out gets no terminator.
#define NAME_BEFORE_QUALIFIER 1
#define NAME_ALONE 2
int SHC_CDECL read_opcode_name(int mode, char *out,
                               int limit);

// Return the row of the instruction or the directive that the
// OPCODE_NAME_BYTES at name spell, or NULL. name is in upper case and
// padded with spaces. The first call of find_opcode or of lookup_symbol,
// whichever comes first, filters the instructions and the register names by
// the target CPU.
const asmsh_opcode *SHC_CDECL find_opcode(const char *name);
const asmsh_directive *SHC_CDECL find_directive(const char *name);

// Keep the rows of g_opcodes that the target CPU has, in order, and set
// g_opcode_count to their number. A row that moves keeps the targets of the
// row it replaces, so the table can't be filtered twice.
void SHC_CDECL filter_opcodes(void);

// A register's name, eight bytes padded with spaces as an instruction's,
// and its code, which indexes g_register_tokens. The codes from 241 up are
// the built-in names: the operators that process_name knows, and '$'.
// targets is as an instruction's.
typedef struct asmsh_register_name {
    int name[2];
    char code;
    int targets;
} asmsh_register_name;
ASMSH_RECORD_SIZE(asmsh_register_name, 16);
extern asmsh_register_name g_register_names[];
extern int g_register_count;

// Keep the names of g_register_names that the target CPU has, in order,
// and set g_register_count to their number. A row that moves keeps the
// targets of the row it replaces, so the table can't be filtered twice.
void SHC_CDECL filter_registers(void);

// See whether the name of length bytes at source is a DSP mnemonic, on a
// CPU that has the DSP. A DCT or DCF before it is its condition, and the
// mnemonic is then the statement's next field. Return 1 with the mnemonic,
// its condition and its size in g_dsp_encoding, 0 for a name that is none,
// and -1 for a condition with no mnemonic after it, which identify_opcode
// reports. Where the name read is no mnemonic, g_field_text goes back to
// the sizes after it, but g_field_length stays short by the sizes taken. A
// size the mnemonic doesn't take reports ASMSH_ILLEGAL_OPERATION_SIZE_702
// and is dropped. Every call on a DSP CPU resets the DSP statement's state.
// R10 takes length as a short. The originals don't bound the sizes they
// gather: a 32-byte name with more than three overruns the buffer. There the
// native build returns -1.
#if SHC_VC4 && SHC_RELEASE == 5010
short SHC_CDECL identify_dsp_opcode(const char *source,
                                    short length);
#else
short SHC_CDECL identify_dsp_opcode(const char *source,
                                    int length);
#endif

// Return 1 if name is REPEAT on a CPU that has the DSP, and else 0. A size
// after it reports ASMSH_ILLEGAL_OPERATION_SIZE_807. On 0, g_field_length
// is left short by the sizes taken.
short SHC_CDECL identify_dsp_repeat(const char *name, int length);

#endif // ASMSH_STATEMENT_H
