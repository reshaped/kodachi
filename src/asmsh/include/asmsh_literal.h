// Literal pools: the literals that MOV #imm and MOVA #imm leave to a pool
// and the pool of each section (literal/pool.c, write.c, directive.c), the
// pool's packets between the passes (pass/pools.c), and the second pass's
// pool writer and its rows (literal/emit.c and literal/pool_*.c).
//
// A MOV whose immediate doesn't fit in a byte loads it from a pool,
// relative to the PC, and so does every MOVA #imm. The assembler names
// each literal _$$ and five digits, and places a section's pool after an
// unconditional branch's delay slot, or where .POOL says.
#ifndef ASMSH_LITERAL_H
#define ASMSH_LITERAL_H

#include "asmsh_operand.h"

struct asmsh_source_name;

// A literal of a pool. value is a known value, and terms the count terms
// of any other, in an array that a type of TERM_DROPPED ends. flags are the
// value's VALUE_ flags and width its expression's width. is_long is 0 for a
// word and 1 for a long. line and source say where it was used. number is
// the number in its name. A literal equal to an earlier one of its pool
// shares that one's number: it is flagged shared and chained behind it
// through next. A known value leaves terms unset.
typedef struct asmsh_literal {
    int value;
    unsigned char flags;
    signed char is_long, count;
    unsigned char shared;
    asmsh_term *terms;
    int line, number;
    struct asmsh_literal *next;
    struct asmsh_source_name *source;
    char width;
} asmsh_literal;
ASMSH_RECORD_SIZE(asmsh_literal, 32);

// A pool's state. POOL_WAITING holds literals. POOL_BRANCHED has seen the
// unconditional branch it can follow, and POOL_DUE that branch's delay
// slot: the pool goes out before the next statement.
#define POOL_EMPTY 0
#define POOL_WAITING 1
#define POOL_BRANCHED 2
#define POOL_DUE 3

// A section's pool: its literals, POOL_LITERALS at most, how many it
// holds, its state, and its section. branch is 1 for a pool that .POOL
// places in the path of the code, which a BRA jumps over.
#define POOL_LITERALS 510
typedef struct asmsh_literal_pool {
    asmsh_literal *literals;
    unsigned short count;
    char state;
    unsigned char branch;
    asmsh_section *section;
} asmsh_literal_pool;
ASMSH_RECORD_SIZE(asmsh_literal_pool, 12);

// The pools, one for each of POOL_LIMIT sections at a time. A section's
// pool is the slot its pool field numbers, from 1. Slot 0 holds no pool but
// the totals: the number of the next literal, and the slots in use. A
// section without a pool has pool 0. A literal refused there in a delay
// slot writes POOL_WAITING into the third byte of sequence, and the
// literals after it are numbered from 65536 up.
#define POOL_LIMIT 16
typedef union asmsh_pool_slot {
    asmsh_literal_pool pool;
    struct {
        void *field_00;
        int sequence, pools;
    } totals;
} asmsh_pool_slot;
extern asmsh_pool_slot g_pool_slots[POOL_LIMIT + 1];

// The pool in slot index. The originals reach it from slot 1, as the pool
// index - 1 there.
#define LITERAL_POOL(index) ((g_pool_slots + 1)[(index) - 1].pool)

// The current section's pool.
#define CURRENT_POOL LITERAL_POOL(g_section->pool)

// R26's write_literal_pool refers to g_location's low word by its own name.
#if SHC_VC4 && SHC_RELEASE != 5010
extern unsigned int g_current_address;
#define CURRENT_ADDRESS g_current_address
#else
#define CURRENT_ADDRESS LOCATION.low
#endif

// Write the section's pool, which is due, unless the location lies inside
// the section's open REPEAT loop: there the pool goes back to waiting.
#define WRITE_DUE_POOL()                                                       \
    do {                                                                       \
        if (!g_section->loop) {                                                \
            write_literal_pool(g_section->pool, NULL, 0);                      \
        } else if ((signed char)g_section->loop->state < LOOP_AT_START) {      \
            write_literal_pool(g_section->pool, NULL, 0);                      \
        } else {                                                               \
            CURRENT_POOL.state = POOL_WAITING;                                 \
        }                                                                      \
    } while (0)

// A literal's name, "_$$" and five digits, as queue_literal builds it and
// as write_literal_pool does, and the format of the digits. R10 holds a
// copy of the format wherever it prints with it, and R26 shares
// g_literal_format.
#define LITERAL_NAME_BYTES 8
#define LITERAL_NUMBER_LIMIT 99999
extern char g_queued_literal_name[LITERAL_NAME_BYTES + 1];
extern char g_literal_name[LITERAL_NAME_BYTES + 1];
extern const char g_literal_format[];
#if SHC_VC4 && SHC_RELEASE == 5010
#define LITERAL_FORMAT "%05.5ld"
#else
#define LITERAL_FORMAT g_literal_format
#endif

// An instruction that -LITERAL can let a pool follow, and its bit in the
// option's mask.
typedef struct asmsh_literal_instruction {
    int name[3];
    unsigned int mask;
} asmsh_literal_instruction;
extern const asmsh_literal_instruction g_literal_instructions[];

// 1 under AUTO_LITERAL, which sizes a MOV #imm by its value. 1 once
// -LITERAL names the places a pool may go, and the mask of those places,
// in which LITERAL_AT_POOL is .POOL's bit.
#define LITERAL_AT_POOL 1
extern unsigned char g_auto_literal, g_literal_selected;
extern unsigned int g_literal_options_mask;

// Fill the immediate of a MOV #imm,Rn. A size of B makes it a byte
// immediate, as fill_immediate. W and L queue it as a literal and fill the
// field with the displacement to it. With no size under AUTO_LITERAL, a
// known value from -128 to 127 is a byte, one from -32768 to 32767 a word,
// and any other value a long. The size's code then goes into the record two
// nodes back by address. That is fill_literal_size's, while both lie in the
// first block of nodes, as a statement's first hundred do.
//
// A literal in a delay slot reports
// ASMSH_ILLEGAL_EXTENDED_INSTRUCTION_POSITION and sets the pool back to
// POOL_WAITING. One in a section aligned to less than its size reports
// ASMSH_ILLEGAL_BOUNDARY_ALIGNMENT_VALUE. Both return OPERAND_REPORTED. A
// byte returns 0, and any other size queue_literal's status.
asmsh_field_handler fill_literal;

// Fill the immediate of a MOVA #imm,R0, a long literal, under the checks
// of fill_literal.
asmsh_field_handler fill_long_literal;

// Queue expression's value as a literal of the section's pool, taking a
// pool for the section if it has none, and set out to the literal's label
// as a CHECK_PC_LOAD. A literal equal to an earlier one of the pool, and of
// its size, shares its number, and still takes one of the pool's
// POOL_LITERALS. Any other takes the next number whose name the program
// hasn't defined or declared, and marks the name SYMBOL_LITERAL. Return 0.
//
// A full pool reports ASMSH_LITERAL_POOL_OVERFLOW_453 and returns
// OPERAND_REPORTED. A number past LITERAL_NUMBER_LIMIT reports
// ASMSH_LITERAL_POOL_OVERFLOW_952, and a failed allocation
// ASMSH_MEMORY_OVERFLOW_950. Two literals that aren't known are equal by
// terms_differ, which compares less than the whole term.
asmsh_field_handler queue_literal;

// Return 1 if two runs of count terms differ in a term's type, subtype,
// VALUE_UNRESOLVED flags or value's low word, and else 0.
int SHC_CDECL terms_differ(const asmsh_term *left,
                           const asmsh_term *right, int count);

// Give the section a pool: a free slot and room for POOL_LITERALS. Return
// 0. The count, the state and the branch are left for the caller to set.
// No free slot reports ASMSH_LITERAL_POOL_OVERFLOW_951, and a failed
// allocation ASMSH_MEMORY_OVERFLOW_950.
int SHC_CDECL allocate_literal_pool(void);

// Step the section's pool at an instruction. A waiting pool becomes
// POOL_BRANCHED at an INSTRUCTION_NO_RETURN, but under -LITERAL only at one
// the option names. A branched pool becomes POOL_DUE at the delay slot, but
// goes back to waiting if the slot's instruction is an INSTRUCTION_BRANCH
// or has a label. A due pool is written here by write_literal_pool, but
// inside a REPEAT loop it goes back to waiting.
void SHC_CDECL advance_pool(void);

// Step the section's pool at a directive whose row has steps_pool: a
// branched pool goes back to waiting, and a due pool is written, but
// inside a REPEAT loop goes back to waiting.
void SHC_CDECL advance_directive_pool(void);

// Step the section's pool at a statement that is no instruction, as
// advance_directive_pool does. flush_pool_at_label is for a label alone
// and a macro call's label, and flush_pool_at_data for the directives
// that store data. The two are the same code.
void SHC_CDECL flush_pool_at_label(void);
void SHC_CDECL flush_pool_at_data(void);

// Leave the section's pool at a .SECTION: free an empty one and its slot,
// and write a due one as advance_directive_pool does. A waiting pool and a
// branched one stay as they are.
void SHC_CDECL release_literal_pool(void);

// Write pool index at the location and empty it: queue its start, each
// word literal, two bytes of padding if a long follows at an address that
// 4 doesn't divide, and each long literal. Each literal's name is defined
// as a label at its place. A pool with branch set first leaves 4 bytes for
// the BRA and its NOP. Each row counts as a line of the listing. Unless
// final is set, the section's open REPEAT loop is told of the pool as
// data. The statement's size is kept across the pool. section is the
// section for the second pass's rows to name, or NULL for none. In the
// originals the loop is told the wrong location: the low word of the right
// one as its high word, and whatever lies after it in the frame as its
// low.
void SHC_CDECL write_literal_pool(int index,
                                  asmsh_section *section,
                                  int final);

// A pool's start between the passes: the records of its literals and its
// padding that follow, whether a BRA jumps it, the label and flags of its
// rows in the listing, its size in bytes, and its section.
typedef struct asmsh_pool_start {
    short count, branch;
    char label[3];
    short flags, size;
    asmsh_section *section;
} asmsh_pool_start;
ASMSH_RECORD_SIZE(asmsh_pool_start, 16);

// A literal between the passes: the count of its terms, its value, whether
// it is a long, the count of line records behind it, its source and its
// width.
typedef struct asmsh_literal_record {
    short count;
    int value;
    short is_long, blocks;
    struct asmsh_source_name *source;
    char width;
} asmsh_literal_record;
ASMSH_RECORD_SIZE(asmsh_literal_record, 20);

// The lines that use a literal, LITERAL_LINES to a record. The literal's
// row names those of the first LITERAL_ROW_RECORDS at most.
#define LITERAL_LINES 62
#define LITERAL_ROW_RECORDS 2
#define LITERAL_ROW_LINES (LITERAL_ROW_RECORDS * LITERAL_LINES)
typedef struct asmsh_literal_lines {
    short count;
    int lines[LITERAL_LINES];
} asmsh_literal_lines;
ASMSH_RECORD_SIZE(asmsh_literal_lines, 252);

// Where the pool's records are built and read. g_pool_padding holds the
// bytes of a pool's padding, 2.
extern asmsh_pool_start g_pool_start;
extern asmsh_literal_record g_literal_record;
extern asmsh_literal_lines g_literal_lines;
extern short g_pool_padding;

// Queue a pool's start as TAG_POOL, after preparing the listing. A full
// queue reports ASMSH_MEMORY_OVERFLOW_902, here and in the four below.
void SHC_CDECL queue_pool_start(int index, int count,
                                int size, asmsh_section *section);

// Queue literal as TAG_LITERAL, with its terms and its lines behind it.
// The count of line records it states is one short for a literal that 125
// lines use, and for some longer chains: emit_pool passes over the extra
// record.
void SHC_CDECL queue_pool_literal(asmsh_literal *literal);

// Queue a literal's terms as TAG_LITERAL_TERM records, if its value isn't
// known, and free them.
void SHC_CDECL queue_literal_terms(asmsh_literal *literal);

// Queue the line of first and of each literal that shares its number, as
// TAG_LITERAL_LINES records.
void SHC_CDECL queue_literal_lines(asmsh_literal *first);

// Queue the pool's padding as TAG_POOL_PADDING.
void SHC_CDECL queue_pool_padding(void);

// Read a TAG_LITERAL record's fields. The record's own length is copied
// into g_literal_record unchecked.
void SHC_CDECL read_literal_record(short *count, int *value,
                                   char *is_long, short *blocks,
                                   struct asmsh_source_name **source,
                                   char *width);

// Read count TAG_LITERAL_TERM records into the first terms of the pool,
// and make them the terms of the first expression, of width, which becomes
// the current one. A record with another tag reports
// ASMSH_MEMORY_OVERFLOW_902.
void SHC_CDECL read_literal_terms(int count, char width);

// Read blocks TAG_LITERAL_LINES records. The lines of the first
// LITERAL_ROW_RECORDS go to lines, which holds LITERAL_ROW_LINES, and
// *count counts them. The rest are dropped.
void SHC_CDECL read_literal_lines(short blocks, int *lines,
                                  int *count);

// Read a TAG_POOL_PADDING record into g_pool_padding.
void SHC_CDECL read_pool_padding(void);

// Write a pool in the second pass, at a TAG_POOL record: its BEGIN-POOL
// row, the BRA and the NOP if a branch jumps it, each literal and the
// padding as their records come, and its END-POOL row. The listing's marks,
// the line and the file that reports name, and the high word of
// g_statement_size are kept across it. The size's low word ends 0. A record
// with a tag of no part of a pool is passed over. The queue must hold the
// whole pool. At its end g_packet keeps the tag read last, and after a
// literal, whose last is its lines', the loop never ends.
void SHC_CDECL emit_pool(void);

// List the row that begins or ends a pool, which names section if it
// isn't NULL. Each counts as a line.
void SHC_CDECL print_pool_start(asmsh_section *section);
void SHC_CDECL print_pool_end(asmsh_section *section);

// Write the BRA over a pool of distance bytes, and its NOP, each as a row
// of its own. A distance over 4094 reports ASMSH_INTERNAL_ERROR_451, and a
// section that isn't NULL ASMSH_ASSEMBLER_OUTPUTS_BRA_INSTRUCTION.
void SHC_CDECL emit_pool_branch(int distance,
                                asmsh_section *section);

// Write a literal from its records: evaluate it, write its 2 or 4 bytes,
// and list its row, which names the lines that use it as far as the page
// is wide. A word outside -32768 to 65535 reports
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_835 at the first line that uses it. A
// value left to the linker goes out as 0 with its relocation.
void SHC_CDECL emit_pool_literal(void);

// Write a pool's padding, two bytes of 0, and list its row.
void SHC_CDECL emit_pool_padding(void);

// The instructions the pool writer makes: 0xa000 for the BRA, 9 for the
// NOP, and 0 for the padding.
extern const unsigned short g_pool_branch_code, g_pool_nop_code;
extern const unsigned short g_pool_alignment_code;

#endif // ASMSH_LITERAL_H
