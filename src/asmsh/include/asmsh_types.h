// The records that more than one part of the assembler reads: a value, a
// term, an expression, a symbol, a section and its REPEAT loop, a source
// file, and a queue between the passes. The limits and tests that several
// parts share are here, and the sections' own functions
// (directive/sections.c).
#ifndef ASMSH_TYPES_H
#define ASMSH_TYPES_H

#include "asmsh_crt.h"

// The originals read most of their one-byte flags, kinds and codes as
// signed. VC4.0 at /Od builds that load, a MOVSX, only from a signed char.
// So the sources cast an unsigned byte to signed char where they read it:
// most of the one-byte globals and their members, a term's kind, a literal's
// flags and a size list's codes. Where R10's originals want the byte
// unsigned, they mask the signed byte with 0xff. VC4.0 at /Od builds a
// plain unsigned read 2 to 7 bytes shorter than the masked one.

// A 64-bit value as two words, the high word first. Most of the assembler
// keeps a 32-bit value in low, with high 0.
typedef struct asmsh_value {
    unsigned int high;
    unsigned int low;
} asmsh_value;

// A data field's value: an integer, or the words of a floating constant,
// the most significant first.
typedef union asmsh_field_result {
    asmsh_value integer;
    int words[3];
} asmsh_field_result;

// A term of an expression in postfix order: a value, or an operator that
// works on the values before it. append_term keeps the terms in a pool and
// owns next, which links them. A term saved outside the pool has a next of
// NULL, or SAVED_END on the last. On the evaluator's stack, next points at
// the term a value came from.
//
// A value's flags say how it lies to the sections, and its kind what it is.
// Its value is the number, a register's number, or for ATOM_SYMBOL the
// symbol's address in low. An operator's kind is 0 and its value's low word
// the operator, an OP_ code. A shift folded for the linker keeps its count
// in the high word. subtype is EXPRESSION_IMMEDIATE for a term read after
// '#', and else EXPRESSION_PLAIN. width counts the value's bytes.
//
// The originals read kind as a signed byte in most places. section is the
// evaluator's alone: its two operands hold their section's id there,
// VALUE_IN_NO_SECTION or VALUE_IN_SEVERAL. Elsewhere that word holds 0, or
// the expression's status when a number was read, which nothing reads
// back.
#define TERM_DROPPED 0
#define TERM_VALUE 1
#define TERM_OPERATOR 5
#define SAVED_END ((asmsh_term *)-1)
#define EXPRESSION_IMMEDIATE 3
#define EXPRESSION_PLAIN 5
#define VALUE_IN_NO_SECTION (-1)
#define VALUE_IN_SEVERAL (-2)
typedef struct asmsh_term {
    struct asmsh_term *next;
    signed char type;
    signed char subtype;
    signed char flags;
    unsigned char kind;
    signed char mode;
    unsigned char width;
    unsigned char pad_0a[2];
    asmsh_value value;
    union {
        unsigned short status;
        int section;
    } tail;
} asmsh_term;
ASMSH_RECORD_SIZE(asmsh_term, 24);

// A value's flags. VALUE_RELOCATABLE is a symbol in a section that LOCATE
// didn't place, and VALUE_LOCATION the location in such a section.
// VALUE_EXTERNAL is an import, VALUE_UNDEFINED a symbol not yet defined
// when it was read, and VALUE_ABSOLUTE a symbol with a known address.
// VALUE_CROSS_SECTION marks the difference of two addresses in different
// sections. A value with none of VALUE_UNRESOLVED is known now, and one with
// any of VALUE_RELATIVE is left to the linker.
#define VALUE_CROSS_SECTION 4
#define VALUE_ABSOLUTE 8
#define VALUE_LOCATION 0x10
#define VALUE_UNDEFINED 0x20
#define VALUE_EXTERNAL 0x40
#define VALUE_RELOCATABLE 0x80
#define VALUE_RELATIVE 0xd0
#define VALUE_UNRESOLVED 0xf0

// The flags a plain number lacks: any but VALUE_ABSOLUTE, of the byte.
#define VALUE_NOT_PLAIN 0xf7

// The flags that neither a plain number nor an address in a section has.
#define VALUE_NOT_ADDRESS                                                      \
    (VALUE_NOT_PLAIN & ~(VALUE_RELOCATABLE | VALUE_LOCATION))

// The flags' two low bits, which .EQU and .ASSIGN refuse. 1 marks a
// floating constant of three words, which no literal makes, and nothing
// sets 2.
#define VALUE_LOW_BITS 3

// A value's kind: a literal by its radix or form, a register by its class,
// a symbol, or the location, '$'. ATOM_EXTRA_CONTROL is SGR, DBR, ESR, EPC
// or EBR. An evaluated result has kind 0.
#define ATOM_BINARY 1
#define ATOM_OCTAL 2
#define ATOM_DECIMAL 3
#define ATOM_HEX 4
#define ATOM_SINGLE 5
#define ATOM_DOUBLE 6
#define ATOM_STRING 8
#define ATOM_REGISTER 13
#define ATOM_FLOAT_REGISTER 14
#define ATOM_CONTROL_REGISTER 16
#define ATOM_SYSTEM_REGISTER 17
#define ATOM_PC 18
#define ATOM_DOUBLE_REGISTER 19
#define ATOM_PAIR_REGISTER 20
#define ATOM_VECTOR_REGISTER 21
#define ATOM_MATRIX 22
#define ATOM_EXTRA_CONTROL 23
#define ATOM_SYMBOL 28
#define ATOM_LOCATION 29

// A value's mode. MODE_SYMBOL: the value's low word is a symbol's address,
// whose value is fetched later. MODE_ADDRESS: the value is an address in a
// section. MODE_COMBINED: it combines addresses and is no plain address.
// MODE_SIZED: a size suffix gave its width.
#define MODE_SYMBOL 1
#define MODE_COMBINED 0x20
#define MODE_ADDRESS 0x40
#define MODE_SIZED 0x80

// An operand's expression: its terms, and once evaluate_expression has run,
// what it comes to. first heads count terms of the pool. signature holds the
// operand's classes, which match_operand_rule matches against the instruction's
// forms, and ends at -1. kind is an EXPR_ kind. flags are the result's VALUE_
// flags, and value the result: a number, or a register's number in low.
// place says whether the result is an address. status gathers the STATUS_
// bits of what went wrong. indirection counts the '@' before the operand's
// last name or number. width is 1 for an expression whose '*', '/' and
// shifts may take addresses. numeric_override is OVERRIDE_FIXED while every
// number is a fixed-point fraction, and OVERRIDE_FLOAT while every operator
// is refused.
//
// The originals allocate 176 bytes for each expression and use these 76.
// Nothing reads the field_ members, which allocate_expression sets to 0 or
// to -1.
#define SIGNATURE_CLASSES 32
#define OVERRIDE_FIXED 1
#define OVERRIDE_FLOAT 2
typedef struct asmsh_expression {
    struct asmsh_expression *next;
    asmsh_term *first;
    short count;
    signed char signature[SIGNATURE_CLASSES];
    signed char kind;
    signed char flags;
    asmsh_value value;
    signed char field_34;
    signed char place;
    int field_38;
    signed char field_3c, field_3d;
    int field_40;
    short status;
    unsigned char indirection;
    unsigned char field_47;
    char width;
    unsigned char numeric_override;
} asmsh_expression;
ASMSH_RECORD_SIZE(asmsh_expression, 76);

// An expression's kind. A register operand takes its class's kind, PC
// EXPR_PC and a floating constant EXPR_FLOAT. Any other operand is
// EXPR_VALUE, or EXPR_IMMEDIATE after '#'. The second pass changes the kind
// of a field it leaves to the linker. The high digit then says how the
// linker checks the value: 2 as signed, 3 as either, 4 as unsigned. The low
// digit counts the bits it shifts the value right first.
#define EXPR_REGISTER 0
#define EXPR_CONTROL_REGISTER 1
#define EXPR_SYSTEM_REGISTER 2
#define EXPR_FLOAT_REGISTER 3
#define EXPR_DOUBLE_REGISTER 4
#define EXPR_PAIR_REGISTER 5
#define EXPR_VECTOR_REGISTER 6
#define EXPR_MATRIX 7
#define EXPR_EXTRA_CONTROL 8
#define EXPR_PC (-1)
#define EXPR_FLOAT (-14)
#define EXPR_VALUE 0x20
#define EXPR_SIGNED_HALVED 0x21
#define EXPR_IMMEDIATE 0x30
#define EXPR_EITHER_HALVED 0x31
#define EXPR_UNSIGNED 0x40
#define EXPR_UNSIGNED_HALVED 0x41
#define EXPR_UNSIGNED_QUARTERED 0x42

// An expression's place: PLACE_SECTION for an address in a section, and
// PLACE_COMBINED for a combination of addresses that is no plain one.
#define PLACE_SECTION 1
#define PLACE_COMBINED 2

// An expression's status. STATUS_FAILED stops the parse. Each other bit
// stands for the message it was reported with.
#define STATUS_UNDEFINED 1
#define STATUS_BAD_SIZE 4
#define STATUS_OUT_OF_RANGE 0x10
#define STATUS_REGISTER 0x40
#define STATUS_DIVIDE_BY_ZERO 0x80
#define STATUS_OPERAND_REFUSED 0x100
#define STATUS_NO_MEMORY 0x200
#define STATUS_FLOAT_OPERAND 0x400
#define STATUS_FLOAT_RANGE 0x1000
#define STATUS_STRING_TOO_LONG 0x2000
#define STATUS_NAME_TOO_LONG 0x4000
#define STATUS_FAILED 0x8000

// The bits of a status that fail a value: all but STATUS_OUT_OF_RANGE and
// 0x800, which nothing sets.
#define STATUS_FAULTS 0xf7ef

struct asmsh_symbol;
struct asmsh_section;

// The lines a symbol is named on, seven to a block. A line's top bit marks
// the line that defines the symbol, and 0 a free slot.
#define REFERENCE_LINES 7
#define REFERENCE_DEFINES 0x80000000U
typedef struct asmsh_references {
    struct asmsh_references *next;
    unsigned int number[REFERENCE_LINES];
} asmsh_references;
ASMSH_RECORD_SIZE(asmsh_references, 32);

// A symbol. g_symbol_buckets chains the symbols through next, by the sum of
// each name's bytes. name has length bytes and no terminator. A label's
// value is its address and section_id its section's id. An import's
// section_id is its number among the imports, once begin_second_pass has
// numbered it. A .REG or .FREG name's value is a mask of its registers.
//
// references lists the lines that name it, and sorted chains it in its
// group of the listing. line is the listing's number for the line that
// defined or declared it. file is that line's file and origin its number
// there, or 0 for a line an expansion made. used is 1 once an operand has
// named it. An EQU of a value that names an import keeps the value's terms
// in saved, its flags in field_3c and its place in place. listed, kind and
// sibling are the .DWF writer's.
typedef struct asmsh_symbol {
    const unsigned char *name;
    short length;
    asmsh_value value;
    unsigned short section_id;
    struct asmsh_section *section;
    unsigned int flags;
    struct asmsh_symbol *next;
    asmsh_references *references;
    struct asmsh_symbol *sorted;
    short file;
    int line;
    unsigned char used;
    int origin;
    asmsh_term *saved;
    signed char field_3c, place;
    struct asmsh_symbol *listed;
    int kind, sibling;
} asmsh_symbol;
ASMSH_RECORD_SIZE(asmsh_symbol, 76);

// A symbol's flags. SYMBOL_REGISTER with SYMBOL_ALIAS is a .REG name, and
// SYMBOL_FLOAT_REGISTER with SYMBOL_ALIAS a .FREG name. SYMBOL_DEBUG is set
// on a symbol defined outside .DEBUG OFF, and SYMBOL_REDEFINED on one
// defined twice. SYMBOL_LITERAL marks a literal pool's label, and
// SYMBOL_LOCAL a label that starts with '?'. A plain label's flags come to
// SYMBOL_DEFINED alone under SYMBOL_LABEL_MASK, which passes over whether
// it is exported, imported, global, visible to the debugger or redefined.
#define SYMBOL_EXPORT 1
#define SYMBOL_IMPORT 2
#define SYMBOL_REGISTER 4
#define SYMBOL_ASSIGN 8
#define SYMBOL_SECTION 0x10
#define SYMBOL_EQU 0x20
#define SYMBOL_GLOBAL 0x40
#define SYMBOL_DEBUG 0x100
#define SYMBOL_ALIAS 0x400
#define SYMBOL_DEFINED 0x4000
#define SYMBOL_REDEFINED 0x8000
#define SYMBOL_LITERAL 0x10000
#define SYMBOL_LOCAL 0x20000
#define SYMBOL_FLOAT_REGISTER 0x80000
#define SYMBOL_LABEL_MASK 0xffff7ebc

// The bits of a .REG name's value, one for each general register from R0
// up. No class of a .FREG name's registers has more.
#define REGISTER_BITS 16

// Clear flag in symbol's flags.
#if SHC_VC4 && SHC_RELEASE == 5010
// R10's originals load the flags, mask them and store them back. VC4.0 at
// /Od does so only for an int. It masks an unsigned int in memory.
#define CLEAR_FLAG(symbol, flag)                                               \
    (*(int *)&(symbol)->flags = (symbol)->flags & ~(unsigned int)(flag))
#else
#define CLEAR_FLAG(symbol, flag) ((symbol)->flags &= ~(unsigned int)(flag))
#endif

// The symbols, by the sum of each name's bytes modulo SYMBOL_BUCKETS.
#define SYMBOL_BUCKETS 64
extern asmsh_symbol *g_symbol_buckets[SYMBOL_BUCKETS];

// A name as read_symbol_name reads it, and where the statement held
// it. spelling holds NAME_LIMIT bytes at most and a terminator. local is 1
// for a label that starts with '?'. line is the listing's number for the
// line it was read on, file that line's file, and origin its number there,
// or 0 for a line an expansion made. size is SPELLING_SHORT for a name of up
// to SPELLING_SHORT_BYTES, SPELLING_LONG for one of up to NAME_LIMIT, and
// SPELLING_CUT for a longer one, cut to NAME_LIMIT.
#define NAME_LIMIT 251
#define SPELLING_SHORT_BYTES 32
#define SPELLING_SHORT 1
#define SPELLING_LONG 2
#define SPELLING_CUT 4
typedef struct asmsh_symbol_name {
    char spelling[NAME_LIMIT + 1];
    short length;
    char local;
    int line;
    short file;
    int origin;
    char size;
} asmsh_symbol_name;
ASMSH_RECORD_SIZE(asmsh_symbol_name, 272);

// A REPEAT loop of a section: the instructions between two labels that the
// DSP's REPEAT names, which the assembler checks and sets up. first and
// last are the labels. form says how the count was given, and count is the
// count, or for REPEAT_REGISTER the register's number plus 1.
//
// track_loop_statement tracks the statements around the loop. kinds[0]
// and values[0] are the kind and the location of the last statement before
// the first label. values[1] is the location of the loop's first statement,
// and values[2] that of its fourth from last. state is a LOOP_ state.
// statements counts the loop's statements. range gathers the RANGE_ faults,
// and gap is the alignment gap before the first label.
#define REPEAT_NO_COUNT 0
#define REPEAT_IMMEDIATE 1
#define REPEAT_REGISTER 2
#define LOOP_STATEMENTS 6
typedef struct asmsh_repeat_loop {
    struct asmsh_repeat_loop *next;
    struct asmsh_symbol *first, *last;
    unsigned char form;
    unsigned short count;
    signed char kinds[LOOP_STATEMENTS];
    asmsh_value values[LOOP_STATEMENTS];
    char state;
    int statements;
    short range;
    int gap;
} asmsh_repeat_loop;
ASMSH_RECORD_SIZE(asmsh_repeat_loop, 88);

// A loop's state. It is closed or faulted, open with no statement yet, one
// or more statements before the first label, at the first label, inside,
// or at the last label. From LOOP_AT_START on, the location is in the
// loop.
#define LOOP_CLOSED 0
#define LOOP_OPEN 1
#define LOOP_BEFORE 2
#define LOOP_BEFORE_MORE 3
#define LOOP_AT_START 4
#define LOOP_INSIDE 5
#define LOOP_AT_END 6

// A loop's range faults: its last label lies before its first, a label is
// the name of an .ASSIGN, .EQU, .REG, .FREG or .POOL, no statement follows
// the first label, or the first label came with no statement before it.
#define RANGE_REVERSED 1
#define RANGE_ON_DIRECTIVE 2
#define RANGE_EMPTY 4
#define RANGE_UNPRECEDED 8

// What track_loop_statement is told a statement is: an instruction, data,
// an alignment or an .ORG.
#define TRACK_INSTRUCTION 1
#define TRACK_DATA 2
#define TRACK_ALIGNMENT 3
#define TRACK_ORIGIN 4

// A section. name is its name's symbol, and id its number among the
// sections the object holds. A DUMMY section has id 0 and is not counted.
// base is where LOCATE placed it, or 0. end is the highest location reached
// in the pass under way, which the second pass starts again from base.
// first_pass_end keeps the first pass's. alignment is its boundary.
//
// The rest is the state of its code. misaligned is set once an instruction
// at an odd address has been reported. branch_address and branch_target are
// the address of the last delayed branch and a copy of its target's terms,
// and branch is 1 while they hold. pool is its literal pool's slot, counted
// from 1, or 0. loops chains its REPEAT loops, and loop is the open one.
// name_offset is its name's offset in the .DWF file's .shstrtab.
//
// The originals read id as signed in places, so an id from 0x8000 up fails
// those comparisons.
typedef struct asmsh_section {
    struct asmsh_section *next;
    struct asmsh_symbol *name;
    unsigned short id;
    unsigned int flags;
    asmsh_value base, end, alignment, first_pass_end;
    unsigned char misaligned;
    unsigned int branch_address;
    asmsh_term *branch_target;
    unsigned short branch;
    short pool;
    asmsh_repeat_loop *loops, *loop;
    int name_offset;
} asmsh_section;
ASMSH_RECORD_SIZE(asmsh_section, 76);

// A section's flags: its type under SECTION_TYPE, SECTION_LOCATED once
// LOCATE has given it an address, and SECTION_LOW_BITS, which every section
// has and nothing reads.
#define SECTION_TYPE 0xf00000
#define SECTION_CODE 0
#define SECTION_DATA 0x100000
#define SECTION_STACK 0x200000
#define SECTION_DUMMY 0x300000
#define SECTION_COMMON 0x400000
#define SECTION_LOCATED 0x80000000U
#define SECTION_LOW_BITS 0xffc0

// The sections in the order they were made, the last of them, and the count
// of those that are not DUMMY, 65535 at most. g_section_state is
// SECTIONS_NONE until a section exists. queue_section sets SECTIONS_FIRST
// before the program's first .SECTION, for append_section to start the list
// with it.
#define SECTIONS_NONE 0
#define SECTIONS_LISTED 1
#define SECTIONS_FIRST 2
extern asmsh_section *g_sections, *g_section_tail;
extern unsigned int g_section_count;
extern char g_section_state;

// The section being assembled, its id, and the location counter.
extern asmsh_section *g_section;
extern int g_section_id;
extern asmsh_value g_location;

// The bytes from a delayed branch to its delay slot, and from an
// instruction to the program counter it reads.
#define DELAY_SLOT_BYTES 2
#define PC_AHEAD_BYTES 4

// Whether the location is the delay slot of the section's last delayed
// branch.
#define IN_DELAY_SLOT                                                          \
    ((short)g_section->branch == 1 &&                                          \
     g_section->branch_address + DELAY_SLOT_BYTES == g_location.low)

// The section a program starts in, before any .SECTION: CODE, aligned to
// 4. ensure_current_section names it P at its first statement.
extern asmsh_section g_initial_section;

#if defined(_MSC_VER)
// The six as the originals hold them, in one block. R10's code takes the
// location's address by adding its offset to the block's, in the line
// entries, the relocations and wherever a statement passes it on. VC4.0 at
// /Od makes that add only from a member of a struct, which LOCATION names.
typedef struct asmsh_section_context {
    asmsh_section *sections;
    unsigned int count;
    char state;
    asmsh_section *current;
    int id;
    asmsh_value location;
} asmsh_section_context;
extern asmsh_section_context g_section_context;
#define LOCATION g_section_context.location
#else
#define LOCATION g_location
#endif

// The location, for code that reaches it through the block in R10's original
// and by its own name in R26's.
#if SHC_VC4 && SHC_RELEASE == 5010
#define NAMED_LOCATION LOCATION
#else
#define NAMED_LOCATION g_location
#endif

// Append a copy of section to the sections and return the copy, which the
// pool holds. A DUMMY section's id is set to 0 first, in section itself.
// Any other counts in g_section_count. The 65536th counted section reports
// ASMSH_SECTION_OVERFLOW, and a full pool ASMSH_MEMORY_OVERFLOW_907.
asmsh_section *SHC_CDECL append_section(asmsh_section *section);

// Make the initial section the program's first, at the first statement
// that needs a section while none exists: count it, and define its name, P,
// at the location. A P that the program has defined already reports
// ASMSH_MULTIPLE_P_DEFINITIONS and becomes the section's name all the
// same, keeping of its flags only SYMBOL_EXPORT, SYMBOL_IMPORT,
// SYMBOL_GLOBAL and SYMBOL_REDEFINED, and losing its value and its line.
void SHC_CDECL ensure_current_section(void);

// Raise the current section's end to the location, if that lies past
// it.
void SHC_CDECL raise_section_end(void);

// Make section the current one, and move the location to its end.
void SHC_CDECL activate_section(asmsh_section *section);

// A source file: its path, of length bytes. truncated is 1 for a path over
// 251 bytes, which a SYSROF debug run doesn't keep.
#define SOURCE_PATH_BYTES 516
typedef struct asmsh_source_file {
    struct asmsh_source_file *next;
    short truncated;
    short length;
    unsigned char path[SOURCE_PATH_BYTES];
} asmsh_source_file;
ASMSH_RECORD_SIZE(asmsh_source_file, 524);

// Whether c, a byte of a path read as unsigned, is the first of a Shift JIS
// character. The second can be 0x5c, a backslash.
#define SJIS_LEAD(c)                                                           \
    (((c) >= 0x81 && (c) <= 0x9f) || ((c) >= 0xe0 && (c) <= 0xef))

// The most messages kept for one statement (asmsh_diagnostic.h).
#define MARK_LIMIT 30

// The digits of the run's date, YYMMDDhhmmss, and the most bytes of
// .PROGRAM's name (asmsh_sysrof.h).
#define STAMP_BYTES 12
#define PROGRAM_NAME_BYTES 251

// A queue of records in memory, which the first pass writes and the second
// reads. Each node holds one record after its link, and the pool holds the
// nodes. current is the node last written or read, and position the bytes
// of it read so far. writing is 1 while the queue is open for writing.
typedef struct asmsh_record_node {
    struct asmsh_record_node *next;
} asmsh_record_node;
typedef struct asmsh_record_queue {
    asmsh_record_node *first, *current;
    int writing, position;
} asmsh_record_queue;
ASMSH_RECORD_SIZE(asmsh_record_queue, 16);

#endif // ASMSH_TYPES_H
