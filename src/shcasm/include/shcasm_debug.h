// The object file's debug information. While the emitter runs, the tracker
// (sysrof/debug_track.c) follows the scopes, the source lines, R15 and the live
// ranges, and spools them to temporary files. After the last instruction,
// sysrof/debug_info.c writes the debug records from those files, from the
// .db1 file that SHCFRT wrote and from the .db2 file that SHCGEN wrote.
// sysrof/debug_tables.c reads .db2. The tracker's list of source lines also
// serves the .LINE directives of assembly source. The functions below that end
// the run with a message report it through report_message_at_source_line.
#ifndef SHCASM_DEBUG_H
#define SHCASM_DEBUG_H

#include "shcasm_types.h"

#define SHCASM_DEBUG_HASH_SIZE 127
#define SHCASM_DEBUG_SCOPE_SLOTS 0x48
#define SHCASM_DEBUG_STRING_BLOCK_SIZE 0x100

// Entries of the spooled streams, which are big-endian. A line's entry ends
// with a count of the call addresses that follow it. A prolog entry is an
// address and R15's offset from there on. An interrupt function's stack switch
// gives only the address.
#define SHCASM_DEBUG_ADDRESS_BYTES 4
#define SHCASM_LINE_CALL_COUNT_OFFSET 14
#define SHCASM_LINE_ENTRY_BYTES 16
#define SHCASM_PROLOG_ENTRY_BYTES 8

// The kinds of scope. .db1 has the first three. With optimization, the writer
// gives each function one SHCASM_SCOPE_BLOCK of its own for the body, and in it
// an SHCASM_SCOPE_LIVE_BLOCK for each span of code that the live ranges tell
// apart. SHCASM_SCOPE_END in the kind closes a scope.
#define SHCASM_SCOPE_FILE 0
#define SHCASM_SCOPE_FUNCTION 3
#define SHCASM_SCOPE_BLOCK 4
#define SHCASM_SCOPE_LIVE_BLOCK 9
#define SHCASM_SCOPE_KIND_MASK 0x7f
#define SHCASM_SCOPE_END 0x80

// The first byte of a symbol record holds the symbol's kind, shifted up by 1,
// and SHCASM_DBG_HAS_LOCATION where a location and a size follow the name. A
// record of SHCASM_DBG_DWI_SYMBOL only marks its symbol for the .dwi file.
#define SHCASM_DBG_HAS_LOCATION 1
#define SHCASM_DBG_KIND(first_byte) (((first_byte) >> 1) & 0x7f)
#define SHCASM_DBG_VARIABLE 0
#define SHCASM_DBG_FUNCTION 3
#define SHCASM_DBG_MEMBER 7
#define SHCASM_DBG_ENUMERATOR 8
#define SHCASM_DBG_TAG 9
#define SHCASM_DBG_PARAMETER 0x0e
#define SHCASM_DBG_DWI_SYMBOL 0x7e

// Where a symbol's value is. A GLOBAL, EXTERN or STATIC symbol is one of the
// assembler's, and .db2 gives the register or frame offset of the others.
#define SHCASM_LOC_REGISTER 1
#define SHCASM_LOC_GLOBAL 2
#define SHCASM_LOC_EXTERN 3
#define SHCASM_LOC_STATIC 4
#define SHCASM_LOC_FRAME_OFFSET 6

// A parameter that its function moves from where it arrives has
// SHCASM_HAS_INCOMING in its flags. SHCASM_INCOMING_REGISTER says that it
// arrives in a register and not in the frame.
#define SHCASM_HAS_INCOMING 0x80
#define SHCASM_INCOMING_REGISTER 0x40

// A symbol's entry in .db2, by offset. It starts with the length of the rest.
// The last three are a parameter's alone. They lie SHCASM_DB2_OFFSET_SHIFT
// bytes further on where the location is a frame offset, of 4 bytes, and not a
// register, of 1.
#define SHCASM_DB2_KIND 1
#define SHCASM_DB2_ID 2
#define SHCASM_DB2_LOC_TYPE 4
#define SHCASM_DB2_LOCATION 5
#define SHCASM_DB2_VARIADIC 6
#define SHCASM_DB2_INCOMING_FLAGS 7
#define SHCASM_DB2_INCOMING 8
#define SHCASM_DB2_OFFSET_SHIFT 3

// The unsigned value of a length byte in a debug buffer. VC4 sign-extends the
// byte and masks it, and from the cast it zero-extends the byte. VC6 does the
// reverse.
#if SHC_VC4
#define SHCASM_DEBUG_LENGTH(byte) ((byte) & 0xff)
#else
#define SHCASM_DEBUG_LENGTH(byte) ((unsigned char)(byte))
#endif

// A scope that covers the code from start_addr up to end_addr. init_debug_state
// pushes a root, and under it the file's scope for the functions' scopes. The
// writer takes each scope off its parent's list of children as it closes.
typedef struct shcasm_dbg_scope {
    int start_addr;
    int end_addr;
    struct shcasm_dbg_scope *sibling;
    struct shcasm_dbg_scope *child;
} shcasm_dbg_scope;

// A location: an offset in the frame, or a register in the first byte.
union shcasm_debug_value {
    int frame_offset;
    char reg_no;
    char bytes[4];
};

// What .db2 says of a parameter beyond its home. incoming is where it arrives,
// if incoming_flags has SHCASM_HAS_INCOMING.
typedef struct shcasm_debug_ext {
    char variadic; // 1 for the last parameter a variadic function declares.
    char incoming_flags;
    char pad_02[2];
    union shcasm_debug_value incoming;
} shcasm_debug_ext;

// A parameter or local of the current function. .db2 gives its home, and its
// .db1 record the rest, which later live ranges repeat.
typedef struct shcasm_debug_sym {
    struct shcasm_debug_sym *next;
    short sym_id;       // As .db1 and .db2 number it.
    char kind_bits;     // A symbol record's first byte.
    char loc_type;      // An SHCASM_LOC_* code, or 0 if .db2 lacks it.
    char file_bytes[2]; // The index of its source file, from 0.
    char line_bytes[2];
    short block_idx; // The scope that declares it, as g_dbg_block_index.
    short pad_0e;
    char size_bytes[4];
    union shcasm_debug_value location;
    char *name;            // In the string pool, or null for none.
    shcasm_debug_ext *ext; // A parameter's, and null for a local.
} shcasm_debug_sym;

// A logical register's home, which every symbol that lives in it shares.
typedef struct shcasm_debug_loc {
    struct shcasm_debug_loc *next;
    short logical_reg;
    char loc_type;
    char pad_07;
    union shcasm_debug_value location;
} shcasm_debug_loc;

// A block of the string pool that holds the symbols' names.
typedef struct shcasm_str_block {
    struct shcasm_str_block *next;
    char data[SHCASM_DEBUG_STRING_BLOCK_SIZE];
} shcasm_str_block;

// A statement of the current block, and how many of the block's instructions
// came from it.
typedef struct shcasm_dt_live_ref {
    struct shcasm_dt_live_ref *next;
    unsigned int stmt_id;
    short count;
    short pad_0a;
} shcasm_dt_live_ref;

// A symbol and the logical register it lives in. A list of them belongs to a
// statement, or to a run of blocks.
typedef struct shcasm_dt_live_node {
    struct shcasm_dt_live_node *next;
    short sym_id;
    short logical_reg;
} shcasm_dt_live_node;

// How many instructions of the block find a symbol in a logical register. alt
// is the same symbol's count for another register, and next another symbol.
typedef struct shcasm_dt_live_merge {
    struct shcasm_dt_live_merge *next;
    short sym_id;
    short logical_reg;
    short count;
    short pad_0a;
    struct shcasm_dt_live_merge *alt;
} shcasm_dt_live_merge;

// The address of a call in a source line's code.
typedef struct shcasm_dt_call_site {
    struct shcasm_dt_call_site *next;
    int addr;
} shcasm_dt_call_site;

// A source line with code in the current block, from start_addr up to end_addr.
// Two lines' spans overlap where a delay slot takes an instruction of another
// line. For .LINE directives, only the file and the line are kept.
typedef struct shcasm_dt_line_entry {
    struct shcasm_dt_line_entry *next;
    short file_no;
    unsigned short line_no;
    short sec_num;
    short call_count;
    int start_addr;
    int end_addr;
    shcasm_dt_call_site *calls;
} shcasm_dt_line_entry;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcasm_dbg_scope) == 0x10 &&
                      sizeof(shcasm_debug_ext) == 0x08 &&
                      sizeof(shcasm_debug_sym) == 0x20 &&
                      sizeof(shcasm_debug_loc) == 0x0c &&
                      sizeof(shcasm_str_block) == 0x104 &&
                      sizeof(shcasm_dt_live_ref) == 0x0c &&
                      SHC_OFFSETOF(shcasm_dt_live_ref, stmt_id) == 0x04 &&
                      SHC_OFFSETOF(shcasm_dt_live_ref, count) == 0x08 &&
                      sizeof(shcasm_dt_live_node) == 0x08 &&
                      SHC_OFFSETOF(shcasm_dt_live_node, sym_id) == 0x04 &&
                      SHC_OFFSETOF(shcasm_dt_live_node, logical_reg) == 0x06 &&
                      sizeof(shcasm_dt_live_merge) == 0x10 &&
                      SHC_OFFSETOF(shcasm_dt_live_merge, alt) == 0x0c &&
                      sizeof(shcasm_dt_call_site) == 0x08 &&
                      sizeof(shcasm_dt_line_entry) == 0x18,
                  shcasm_debug_layouts);
#endif

// The .db1 and .db2 files, which emit_debug_information opens.
extern shc_file *g_dbg_rec_input;
extern shc_file *g_debug_symbol_input;
// The .reg file, which is open only with optimization. It lists each function's
// logical registers, with their symbols and live ranges.
extern shc_file *g_dbg_reg_stream;
// The streams the tracker spools: the entries of the source lines and of the
// prologs, and the live symbols of each run of blocks. A live symbol is its
// number and logical register, two shorts in host byte order, and a number of
// -1 ends the run.
extern shc_file *g_dbg_line_stream;
extern shc_file *g_dbg_prolog_stream;
extern shc_file *g_dbg_live_stream;

// The open scopes, with the innermost at g_debug_scope_depth.
extern shcasm_dbg_scope *g_debug_scope_stack[SHCASM_DEBUG_SCOPE_SLOTS];
extern int g_debug_scope_depth;
// The scope before the open one under the same parent, or null.
extern shcasm_dbg_scope *g_dbg_saved_scope;
// The current function's label ID.
extern short g_debug_function_label;
// How many of .db1's scopes are open, less 1.
extern short g_dbg_block_index;
// R15's offset from its value at the function's entry, which a push lowers.
extern int g_dbg_sp_offset;
// The entries in g_dbg_line_stream.
extern unsigned short g_dbg_line_entry_count;

// .db2's two tables for the current function. A live range names an entry of
// each.
extern shcasm_debug_sym *g_debug_symbol_hash[SHCASM_DEBUG_HASH_SIZE];
extern shcasm_debug_loc *g_debug_location_hash[SHCASM_DEBUG_HASH_SIZE];
// The string pool: its blocks, newest first, and the free part of the
// newest.
extern shcasm_str_block *g_string_pool_blocks;
extern char *g_string_pool_pos;
extern char *g_string_pool_end;

// The symbols live at each statement of the current function, indexed by the
// statement's serial, or null if it has none.
extern shcasm_dt_live_node **g_dbg_live_table;
// The live symbols of the block that ends, each with one register, and those of
// the run of blocks before it, which isn't spooled yet.
extern shcasm_dt_live_node *g_dbg_live_cur;
extern shcasm_dt_live_node *g_dbg_live_prev;
// The current block's statements, and the counts of its symbols.
extern shcasm_dt_live_ref *g_dbg_live_block_refs;
extern shcasm_dt_live_merge *g_dbg_live_merge_list;
// The current block's source lines.
extern shcasm_dt_line_entry *g_dbg_line_list;
// The opcode that update_debug_record_state saw last, and the one that
// track_line_directive did. Each turns a BF/S or BT/S into a BT as its delay
// slot goes by, so that the next instruction starts a block.
extern unsigned char g_dbg_prev_opcode;
extern unsigned char g_dbg_prev_directive_opcode;

// The .db1 record being read and the debug record built from it.
extern char g_dbg_in_buf[0x100];
extern char *g_dbg_in_ptr;
extern char g_dbg_out_buf[0x200];
extern char *g_dbg_out_ptr;
// The open SHCASM_SYSROF_TAG_TYPE groups.
extern int g_dbg_nesting_depth;
// 1 while the records of a symbol, its types included, are dropped.
extern int g_dbg_skip_emit;
// 1 once the assembler turns out to lack a symbol, so that a function's records
// are dropped through its closing scope.
extern int g_dbg_skip_func;
// 1 while the two .db2 tables hold the current function's.
extern int g_dbg_tables_loaded;
// The words 0 and 0x1001.
extern short g_dbg_const_0;
extern short g_dbg_const_1001;
#if SHC_RELEASE >= 5031
// The symbols marked SHCASM_SYM_IN_DWI.
extern short g_dwi_symbol_count;
#endif

extern char g_str_rb_dbg_rec[];
extern char g_str_rb_dbg_sym[];
extern char g_str_rb_dbg_opt[];
#if SHC_RELEASE >= 5031
extern char g_str_mode_abp[];
#endif
extern char g_str_fmt_d_0[];
extern char g_str_fmt_d_1[];
extern char g_str_fmt_d_2[];
extern char g_str_fmt_d_3[];
extern char g_str_fmt_d_4[];
extern char g_str_fmt_d_5[];
extern char g_str_fmt_d_6[];
extern char g_str_fmt_d_7[];

// debug_track.c

// Start the tracker: push the root scope and the file's, from address 0, and
// open the three temporary streams and, with optimization, the .reg file. A
// failed open ends the run with SHC_MSG_OPEN_FAILED.
void SHC_CDECL init_debug_state(void);

// Track rec, an assembled record of a code section, whose code ends at
// g_location_counter. Only expand_switch_jump passes its records before they
// are assembled, with g_location_counter at their start. A label starts a
// block. So does the record after a BF or BT, or the second after a BF/S or
// BT/S. As a block starts, all of g_dbg_line_list but the last line is spooled.
// A function's label sets g_dbg_sp_offset to 0. Any other label sets it from
// the record's stack_adj and the function's frame, and spools a prolog entry if
// that changes it.
//
// With optimization, each block is a scope, whose live ranges are committed as
// it closes. A function's label then also closes the last function's scopes and
// reads the new function's live ranges.
void SHC_CDECL update_debug_record_state(const shcasm_inst_record *rec);

// Open a scope at g_location_counter, as the last child of the innermost one.
// With adjust nonzero it starts 2 bytes earlier, for a block whose first
// instruction is assembled already. g_dbg_saved_scope becomes the child before
// it, or null.
void SHC_CDECL push_debug_block_scope(int adjust);

// Close the innermost scope. With merge_prev nonzero, the scope before it, if
// there is one, takes over its end, and it is freed. The end is
// g_location_counter, or 2 bytes earlier with adjust nonzero. With adjust 0 and
// optimization, a scope that closes outside the function's section, or at
// location 0, ends where the function's section does.
void SHC_CDECL pop_debug_block_scope(int adjust, int merge_prev);

// Read the current function's part of the .reg file into g_dbg_live_table. A
// logical register without ranges is live at every statement. A statement keeps
// the first range it has for a register. The table stays null for a function
// without statements or symbols. A failed read ends the run with
// SHC_MSG_READ_FAILED, and a failed allocation with
// SHC_MSG_MEMORY_OVERFLOW.
void SHC_CDECL load_debug_live_range_table(void);

// Free g_dbg_live_table with its lists, and set it to null. The function of
// g_debug_function_label, which gives the table's length, must still be the one
// it was read for. A null table is left alone.
void SHC_CDECL free_debug_live_range_table(void);

// Commit the live symbols of the block that ends, and free its statements. Each
// symbol takes the logical register that most of the block's instructions find
// it in, and of two equals the one met first. If the run of blocks before this
// one holds one of the symbols in another register, spool the run, start
// another with this block and return 0. Otherwise the block joins the run, or
// starts the first, and the return is 1. The caller then merges their
// scopes.
int SHC_CDECL commit_debug_live_range_block(void);

// Spool the last run of a function's blocks. If no block had a live symbol,
// free the child of the innermost scope instead.
void SHC_CDECL flush_debug_live_range_block(void);

// Add rec's code to its source line in g_dbg_line_list. A function's label
// starts a span of 2 bytes at g_location_counter, unless the list's first line
// is its own. An instruction extends its line's span to its end. The first of a
// line starts the span, at its own address or, in a delay slot, at the
// branch's. A JSR, BSR or BSRF also adds its address to the line's calls.
// Pseudo-ops, and instructions of line 0, add nothing. From R26 on, neither
// does a label of line 0.
void SHC_CDECL record_debug_line_entry(const shcasm_inst_record *rec);

// Spool g_dbg_line_list and free it. With flush_all 0 the last line stays, for
// the next instruction to extend. More than 65535 lines in all end the run with
// SHCASM_MSG_TOO_MANY_LINE_ENTRIES.
void SHC_CDECL flush_debug_line_entries(int flush_all);

// Add what the instruction rec does to R15 to g_dbg_sp_offset, and spool a
// prolog entry if the offset is then 0 or below. A push or pop counts 4 bytes,
// and an ADD or SUB its immediate. An ADD or SUB of a register takes the next
// value of g_debug_sp_list. So does a call with SHCASM_CALL_ADJUSTS_SP, whose
// runtime helper moves R15.
//
// In an interrupt function that switches stacks, nothing counts before the MOV
// of R0 to R15, which spools its address alone.
void SHC_CDECL
track_debug_prolog_sp_change(const shcasm_inst_record *rec);

// Write a .LINE directive for rec's source line to the assembly source, once
// for each line of a block. Blocks start where update_debug_record_state says,
// and here too the last line stays in g_dbg_line_list from one block to the
// next.
void SHC_CDECL track_line_directive(const shcasm_inst_record *rec);

// Add rec's source line to g_dbg_line_list, with a .LINE directive, unless the
// list has it. For a function's label, only the list's first line counts. The
// records that record_debug_line_entry leaves out add nothing here either.
void SHC_CDECL
record_line_directive_entry(const shcasm_inst_record *rec);

// Free g_dbg_line_list, but for its last line if flush_all is 0.
void SHC_CDECL flush_line_directives(int flush_all);

// debug_tables.c

// Read the current function's two tables from the .db2 file, its symbols and
// then its logical registers. A negative frame offset in .db2 counts the saved
// registers as one word, and here it counts a word for each, PR included. The
// offsets of incoming parameters stay as they are. A failed read ends the run
// with SHC_MSG_READ_FAILED.
void SHC_CDECL load_debug_symbol_tables(void);

// Free every entry of g_debug_symbol_hash, and the string pool with their
// names.
void SHC_CDECL free_debug_symbol_table(void);

// Free every entry of g_debug_location_hash.
void SHC_CDECL free_debug_location_table(void);

// Copy len bytes at text to the string pool with a NUL, and return the copy,
// which lasts until free_debug_symbol_table. A len of 0 returns null.
// Before R04, len is a plain char. Names of 128 to 255 bytes can overrun
// their block.
#if SHC_RELEASE >= 5104
char *SHC_CDECL store_string_in_pool(unsigned char len, const char *text);
#else
char *SHC_CDECL store_string_in_pool(char len, const char *text);
#endif

// debug_info.c. Each record below comes from g_dbg_in_buf and goes to the
// object file with its numbers big-endian.

// Close the tracker's scopes and write the debug records: the header and the
// files, what becomes of the .db1 file's records, and the line numbers. From
// R31 on, a C++ request with dwi_enabled also gets its symbols' addresses
// appended to the .dwi file. A failed open, seek, read, write or close ends the
// run with its message. So does a .db1 record of a tag that isn't known, with
// SHCASM_MSG_UNKNOWN_DEBUG_RECORD.
void SHC_CDECL emit_debug_information(void);

// Write the debug header record: each section's number and size, the compiler's
// name and the request's timestamp. Then write the file record, which names the
// source files in the order of their tags, by full path where get_full_path
// finds one. A missing tag ends the run with
// SHCASM_MSG_FILE_NUMBER_MISSING.
void SHC_CDECL emit_debug_header_and_files(void);

// Write what becomes of a .db1 scope record. Without optimization, each record
// opens or closes its scope. With it, only the file's and the functions' do. A
// function's also writes its prolog and reads its .db2 tables. With
// optimization it opens a block for its body too, which the live ranges fill as
// the function closes. A function that g_dbg_skip_func drops is read through
// its closing scope.
void SHC_CDECL emit_debug_block_record(void);

// Write a scope for each child of the function's body, and in it the symbols
// that g_dbg_live_stream gives for its span of code. A symbol whose number is
// above initial_symbol_count and not above symbol_count is one SHCMDL added,
// and is left out. Every other must be in the .db2 tables, with its logical
// register. A symbol that the stream gives twice gets two records.
void SHC_CDECL emit_debug_live_range_records(void);

// Write the current function's prolog record: its number, the count of its
// entries and the entries themselves from g_dbg_prolog_stream.
void SHC_CDECL emit_debug_prolog_records(void);

// Write what becomes of a .db1 symbol record and the name that follows it. A
// parameter or local of a register or the frame takes its location from the
// .db2 tables and stays there for the live ranges. Any other symbol with a
// location takes the assembler's address and name.
//
// g_dbg_skip_emit drops a symbol, with the type records that follow it, if the
// assembler lacks it or holds it in a register, or if it is an external symbol
// that the code doesn't refer to. In R10, find_symbol_by_id ends the run on a
// GLOBAL or EXTERN symbol that the assembler lacks.
void SHC_CDECL emit_debug_symbol_record(void);

// Write what becomes of an array type's record: its element size, and for each
// dimension its bounds.
void SHC_CDECL emit_debug_array_type_record(void);

// Write what becomes of a base type's record. A structure, union or enum adds
// its tag's symbol number.
void SHC_CDECL emit_debug_base_type_record(void);

// Write what becomes of any other type record, of the tag given. A record of
// SHCASM_SYSROF_TAG_TYPE opens a group of type records, or closes it with
// SHCASM_SCOPE_END in its first byte. As the outermost group closes,
// g_dbg_skip_emit is cleared.
void SHC_CDECL emit_debug_simple_record(int tag);

// Write the line number record: the count of entries in g_dbg_line_stream, each
// entry with its call addresses, and the word 0x1001.
void SHC_CDECL emit_debug_line_number_records(void);

#endif // SHCASM_DEBUG_H
