// #pragma, with the names it leaves for later declarations and the
// assembly text it leaves for the back end (directive/pragma.c,
// directive/pragma_interrupt.c, directive/pragma_inline.c,
// r32/pragma_parts.c and r03/pragma_aligndata32.c).
#ifndef SHCPREP_PRAGMA_H
#define SHCPREP_PRAGMA_H

#include "shcprep_token.h"

// The scanner sets keyc from the keyword after #pragma.
#define SHCPREP_PRAGMA_KW_INTERRUPT 0x0e
#define SHCPREP_PRAGMA_KW_ASM 0x0f
#define SHCPREP_PRAGMA_KW_ENDASM 0x10
#define SHCPREP_PRAGMA_KW_SECTION 0x11
#define SHCPREP_PRAGMA_KW_INLINE 0x12
#define SHCPREP_PRAGMA_KW_INLINE_ASM 0x13
#define SHCPREP_PRAGMA_KW_GBR_BASE 0x14
#define SHCPREP_PRAGMA_KW_GBR_BASE1 0x15
#define SHCPREP_PRAGMA_KW_NOREGSAVE 0x16
#define SHCPREP_PRAGMA_KW_NOREGALLOC 0x17
#define SHCPREP_PRAGMA_KW_REGSAVE 0x18
#define SHCPREP_PRAGMA_KW_ABS16 0x19
#define SHCPREP_PRAGMA_KW_GLOBAL_REGISTER 0x1a
#define SHCPREP_PRAGMA_KW_ALIGNDATA8 0x1b
#if SHC_RELEASE >= 5101
#define SHCPREP_PRAGMA_KW_ALIGNDATA32 0x1c
#endif

// Parsing starts at g_line_ptr, after the directive word. The handler
// lists or echoes the line as requested and leaves the next line's read
// status in g_line_read_status. An allocation failure in a parser reports
// SHC_MSG_MEMORY_OVERFLOW and ends the run with SHC_STAGE_STATUS_FATAL.
//
// Each expanded size, tn or sp value must fit in SHCPREP_LINE_ROOM
// bytes with a space after each macro token and a final newline.

// Dispatch known keywords, skipping inline when nestinline is zero.
// Through R32 only the SH-4 accepts aligndata8. R01 adds aligndata32
// under the same restriction. From R03 on every CPU accepts both. Object
// output rejects inline_asm with SHCPREP_MSG_INLINE_ASM_IN_OBJECT. It
// rejects asm with SHCPREP_MSG_ASM_IN_OBJECT but still consumes the
// asm block.
//
// A malformed asm line reports SHCPREP_MSG_SYNTAX and opens no block. A
// bad size reports it twice, once for the size and once for the opening
// '('. The following lines remain C input. A stray endasm reports
// SHCPREP_MSG_SYNTAX too.
void SHC_CDECL handle_pragma_directive(void);

extern short g_pragma_section_err;

#define SHCPREP_SECTION_NAME_LIMIT 31

// Read one unexpanded identifier or unsuffixed decimal without a leading
// zero. A name over SHCPREP_SECTION_NAME_LIMIT bytes reports
// SHCPREP_MSG_SECTION_NAME_TOO_LONG. Bad syntax reports
// SHCPREP_MSG_SYNTAX. An omitted name is silent. All three set
// g_pragma_section_err and give the section record a zero length. A
// valid name clears the flag. Nothing outside parse_pragma_section
// reads it. Only token output writes a record.
void SHC_CDECL parse_pragma_section(void);

// Ordinary identifiers and pragma names share the .id file. bucket_next
// links either a hash chain or the free list. order_next keeps first-use
// order, so the one-based row number in .id is the symbol's token ID.
typedef struct shcprep_id_node {
    struct shcprep_id_node *bucket_next;
    char *name;
    short name_len;
    short sym_id;
    int reserved_0c;
    struct shcprep_id_node *order_next;
} shcprep_id_node;

extern shcprep_id_node *g_pragma_sym_buckets[SHCPREP_HASH_SLOTS];
extern shcprep_id_node *g_pragma_sym_free;
extern shcprep_id_node *g_id_list_head;
extern shcprep_id_node *g_pragma_sym_tail;
extern short g_pragma_sym_count;

#define SHCPREP_PRAGMA_LAST_ID 32767
#define SHCPREP_PRAGMA_IDS_PER_POOL 1024

// Return the ID of the len bytes at name, using hash_identifier's result
// for hash. The table borrows name for a lookup. For a new spelling it
// assigns the next ID and keeps name for the rest of the run, even if
// the enclosing directive fails. A new spelling after ID
// SHCPREP_PRAGMA_LAST_ID reports SHCPREP_MSG_ID_LIMIT. A failed
// allocation reports SHC_MSG_MEMORY_OVERFLOW. Either ends the run with
// SHC_STAGE_STATUS_FATAL.
short SHC_CDECL intern_pragma_sym_id(int hash, char *name,
                                     int len);

// Replace the exhausted free list with SHCPREP_PRAGMA_IDS_PER_POOL
// zeroed nodes linked through bucket_next. A failed allocation leaves
// g_pragma_sym_free null.
void SHC_CDECL alloc_pragma_sym_pool(void);

#if SHC_RELEASE >= 5031
// In A::B::C, first_id names A, head lists B and C, and count is three.
// A list entry's name and name_len describe A alone.
typedef struct shcprep_pragma_part {
    struct shcprep_pragma_part *next;
    short id;
} shcprep_pragma_part;

typedef struct shcprep_pragma_parts {
    shcprep_pragma_part *head;
    short first_id;
    short count;
} shcprep_pragma_parts;

// Start after the first identifier with first_id set, count one and head
// null. Add the unexpanded identifiers following each '::'. Leave the next
// nonblank token in *tok. In place of a missing identifier the parser
// scans a token into a temporary and leaves '::' in *tok. A newline
// stays under g_line_ptr. A string clears g_str_concat_open.
//
// On error the parser frees the parts. The count and the IDs already
// assigned survive. The original leaves head pointing at the freed list.
// The native build clears it so discarding an entry cannot free it
// again.
void SHC_CDECL parse_pragma_parts(shcprep_pragma_parts *parts,
                                  shcprep_token *tok);

// Free the chain at node, if any. The IDs remain in the .id table.
void SHC_CDECL free_pragma_parts(shcprep_pragma_part *node);
#endif

// Lists keep a terminated spelling with a byte count excluding the null.
// Before R31 an inline entry uses inline_id and the other lists use sym_id.
// From R31 on a qualified name is distinct from every unqualified name.
typedef struct shcprep_pragma_name {
    struct shcprep_pragma_name *next;
    char *name;
    int name_len;
#if SHC_RELEASE >= 5031
    shcprep_pragma_parts parts;
#else
    short sym_id;
    short inline_id;
#endif
} shcprep_pragma_name;

typedef struct shcprep_pragma_gbr {
    struct shcprep_pragma_gbr *next;
    char *name;
    int name_len;
    short mode;
#if SHC_RELEASE >= 5031
    shcprep_pragma_parts parts;
#else
    short sym_id;
#endif
} shcprep_pragma_gbr;

// The three register attributes share one list. Each entry carries the
// bit for a single directive, including repeated uses of that directive.
#define SHCPREP_ATTR_NOREGSAVE 0x04
#define SHCPREP_ATTR_NOREGALLOC 0x08
#define SHCPREP_ATTR_REGSAVE 0x10

typedef struct shcprep_pragma_attr {
    struct shcprep_pragma_attr *next;
    char *name;
    int name_len;
    unsigned char attr;
#if SHC_RELEASE >= 5031
    shcprep_pragma_parts parts;
#else
    short sym_id;
#endif
} shcprep_pragma_attr;

extern shcprep_pragma_name *g_pragma_inline_list;
extern shcprep_pragma_name *g_pragma_abs16_list;
extern shcprep_pragma_gbr *g_pragma_gbr_list;
extern shcprep_pragma_attr *g_pragma_attr_list;

// These four lists, interrupt and inline_asm start after the keyword at
// g_line_ptr. They require '(' and read unexpanded names to the newline.
// Each name with its options must end in ',' or ')'. Either delimiter
// permits another name or a newline. Even '(' alone is a valid list.
// From R31 on all but inline_asm accept '::' in names. Each occurrence gets
// its own entry. A string in place of a name or delimiter clears
// g_str_concat_open.
//
// The first error stops the list. Earlier entries stay in source order.
// Token output writes only the new entries, including those before an
// error, with the exception below for interrupt. An unqualified inline,
// interrupt or register attribute conflicts with inline_asm in either
// order. The later directive reports SHCPREP_MSG_INLINE_ASM_CONFLICT.
// Through R28 the check comes just after the name. From R31 on all but
// inline_asm scan one token further to rule out a qualified name.

// Append functions to g_pragma_inline_list. Bad syntax reports
// SHCPREP_MSG_INLINE_SYNTAX.
void SHC_CDECL parse_pragma_inline_list(void);

// Append variables to g_pragma_abs16_list. Bad syntax reports
// SHCPREP_MSG_ABS16_SYNTAX.
void SHC_CDECL parse_pragma_abs16_list(void);

#define SHCPREP_GBR_BASE 0
#define SHCPREP_GBR_BASE1 1

// Append variables to g_pragma_gbr_list with mode SHCPREP_GBR_BASE for
// gbr_base or SHCPREP_GBR_BASE1 for gbr_base1. Bad syntax reports
// SHCPREP_MSG_GBR_SYNTAX.
void SHC_CDECL parse_pragma_gbr_list(short mode);

// Append functions to g_pragma_attr_list with the SHCPREP_ATTR_ bit in
// flag_bits. Bad syntax reports SHCPREP_MSG_ATTRIBUTE_SYNTAX.
void SHC_CDECL parse_pragma_attr_list(signed char flag_bits);

// Return the first unqualified attribute entry matching the len bytes
// at name, or null.
shcprep_pragma_attr *SHC_CDECL find_pragma_attr(const char *name,
                                                int len);

// Return the first unqualified inline entry matching the len bytes at
// name. Return null for no match, a null name or a negative len.
shcprep_pragma_name *SHC_CDECL find_pragma_inline(const char *name,
                                                  int len);

// TN and SP mark present options. SP_SYMBOL selects sp.sym_id in place of
// sp.int_val. SP_ADDRESS marks a symbol with a leading '&'.
#define SHCPREP_INTR_TN 0x01
#define SHCPREP_INTR_SP 0x02
#define SHCPREP_INTR_SP_SYMBOL 0x04
#define SHCPREP_INTR_SP_ADDRESS 0x08

typedef struct shcprep_pragma_interrupt {
    struct shcprep_pragma_interrupt *next;
    unsigned char flags;
    short name_len;
    char *name;
    union {
        int int_val;
        short sym_id;
    } sp;
    int tn_val;
#if SHC_RELEASE >= 5031
    shcprep_pragma_parts parts;
#else
    short sym_id;
#endif
} shcprep_pragma_interrupt;

extern shcprep_pragma_interrupt *g_pragma_interrupt_list;
extern char g_str_tn[];
extern char g_str_sp[];

// The list parser adds the inline_asm conflict to the option results.
#define SHCPREP_INTR_ERR_TN_RANGE 1
#define SHCPREP_INTR_ERR_INLASM 2
#define SHCPREP_INTR_ERR_REPEATED 3
#define SHCPREP_INTR_ERR_SYNTAX 4

#define SHCPREP_TN_MAX 255U

// Append interrupt functions with optional parenthesized options.
// A repeated option reports SHCPREP_MSG_REPEATED_OPTION. Only this
// error leaves the current entry in the list. A tn outside
// 0..SHCPREP_TN_MAX reports SHCPREP_MSG_TN_RANGE. Bad syntax reports
// SHCPREP_MSG_INTERRUPT_SYNTAX and suppresses token output for the
// whole directive. Earlier entries can still conflict with a later
// inline_asm.
void SHC_CDECL parse_pragma_interrupt_list(void);

// Return the first unqualified interrupt entry matching the len bytes
// at name, or null.
shcprep_pragma_interrupt *SHC_CDECL
find_pragma_interrupt(const char *name, int len);

// Append node to g_pragma_interrupt_list with its next link intact.
void SHC_CDECL append_pragma_interrupt(shcprep_pragma_interrupt *node);

// Return SHCPREP_INTR_TN for tn, SHCPREP_INTR_SP for sp or zero for any
// other spelling. Macro names count without expansion.
short SHC_CDECL parse_interrupt_opt_kw(shcprep_token *tok);

// Read comma-separated tn and sp assignments after '(', each at most
// once. Expand the values. tn takes an integer, sp an integer, a symbol
// or its address. Add each option's bits to node->flags. Return zero
// after ')' or the SHCPREP_INTR_ERR_ result for the error reported.
// Only the first option error is reported. Macro expansion can report
// others. The parser scans the source delimiter before checking the
// expanded value. A newline stays under g_line_ptr.
//
// Earlier options survive an error. An integer is saved before the
// range and trailing-token checks. Its flag is set only if that option
// succeeds. A symbol gets both its ID and flags before the trailing-token
// check.
short SHC_CDECL parse_interrupt_opts(shcprep_pragma_interrupt *node);

// Register codes are n for Rn, 16+n for FRn and 32+n for DRn. A DR takes
// an even n. The table ends with code -1.
typedef struct shcprep_register_name {
    signed char reg_code;
    signed char name_len;
    unsigned char pad_02[2];
    char *name;
} shcprep_register_name;

typedef struct shcprep_global_register {
    struct shcprep_global_register *next;
#if SHC_RELEASE >= 5031
    shcprep_pragma_parts parts;
#else
    short sym_id;
#endif
    signed char reg_code;
} shcprep_global_register;

extern shcprep_register_name g_reg_name_table[41];

// Reserve the register spelled by the len bytes at name, matching case.
// Return its code and set its bit in global_reg_mask. DRn takes the bits
// of FRn and FRn+1. An unknown, unavailable or overlapping register
// returns -1 with the mask unchanged.
//
// Every target offers R8 through R14. The SH-3E and, from R31 on, the SH-2E
// also offer FRs. The SH-4 offers FRs unless -fpu=double and DRs unless
// -fpu=single. FR0 through FR3 and the extra_reg argument registers from
// FR4 stay reserved, as do the DRs containing them.
signed char SHC_CDECL parse_pragma_register_name(char *name,
                                                 int len);

#define SHCPREP_REGISTER_NAME_ROOM 32

// Read global_register's comma-separated variable=register pairs in
// parentheses. The closing ')' must end the line. Neither name expands.
// A refused register reports SHCPREP_MSG_REGISTER_UNAVAILABLE. Its
// spelling must fit in SHCPREP_REGISTER_NAME_ROOM bytes including the
// NUL. The original has no length check. Bad syntax reports
// SHCPREP_MSG_REGISTER_SYNTAX. Either stops the list without writing
// it. Only a complete list reaches token output.
//
// Free the linked entries on return. Every reservation survives, even
// one in a rejected pair. Through R28 the variable gets its ID after
// a valid delimiter. From R31 on it may be qualified and gets its ID and
// list entry before '='. A bad pair leaves that entry unlinked and
// unfreed.
void SHC_CDECL parse_pragma_global_register(void);

extern shcprep_pragma_name *g_pragma_aligndata8_list;
#if SHC_RELEASE >= 5101
extern shcprep_pragma_name *g_pragma_aligndata32_list;
#endif

// Append aligndata8 variables from a parenthesized, comma-separated
// list ending at the newline. The names stay unexpanded and from R31 on
// may be qualified. Bad syntax reports SHCPREP_MSG_ALIGNMENT_SYNTAX and
// preserves earlier entries. A missing '(' or a bad delimiter after a
// name sets the error flag. A missing name or text after ')' reports
// the error without setting the flag. A trailing string leaves
// g_str_concat_open set.
//
// From R31 on only token output with a clear flag writes new entries. R26
// and R28 take either condition, so even text output can call the writer
// with its token stream null.
void SHC_CDECL parse_pragma_aligndata8_list(void);

#if SHC_RELEASE >= 5101
// Apply the aligndata8 rules to aligndata32's own list and record kind.
void SHC_CDECL parse_pragma_aligndata32_list(void);
#endif

// For both forms of assembly, body_offset is a byte offset in .asl. The
// header there holds file_no, line_no and list_no as three shorts, then a
// 4-byte count of the source bytes that follow. declared_size gives
// the code length in bytes, zero if the pragma omits size.
typedef struct shcprep_asm_block {
    struct shcprep_asm_block *next;
    short file_no;
    short line_no;
    short list_no;
    int body_offset;
    int declared_size;
} shcprep_asm_block;

// An inline_asm declaration precedes its definition. The first body in
// .asl has offset zero, so only body_done identifies a completed body.
typedef struct shcprep_inline_asm {
    struct shcprep_inline_asm *next;
    short file_no;
    unsigned short line_no;
    short list_no;
    short name_len;
    char *name;
    int body_offset;
    short in_first_line;
    short reserved_16;
    short sym_id;
    short body_done;
    int declared_size;
} shcprep_inline_asm;

extern shcprep_asm_block *g_asmb_head;
extern shcprep_asm_block *g_asmb_tail;
extern int g_asmb_active;

// The original decrements this on discarding an empty block, but never
// increments it on appending one.
extern int g_asmb_count;

// Both writers count source bytes in g_asmb_body_len. g_asmb_size_pos
// holds the byte offset of the count to patch, zero before the header.
extern int g_asmb_size_pos;
extern int g_asmb_body_len;

extern char g_str_size[];
extern shcprep_inline_asm *g_inlasm_list;
extern shcprep_inline_asm *g_cur_inlasm;
extern unsigned char g_inlasm_capturing;

// The first body line replaces g_inlasm_col_offset leading bytes with
// spaces. g_inlasm_end_ptr points at the closing brace once found.
extern int g_inlasm_col_offset;
extern char *g_inlasm_end_ptr;

#define SHCPREP_ASM_SIZE_LIMIT 4096

// Read size=n) after the opening '(' of asm or an inline_asm name.
// Expansion must leave one positive integer token. Its value counts even
// if the scanner marks it malformed, so 12abc gives 12. Store the value
// in *out_size below SHCPREP_ASM_SIZE_LIMIT and zero otherwise. For
// inline_asm zero asks the back end to estimate the code length in
// bytes. Return zero with g_line_ptr past ')' or one on failure,
// possibly after storing the size. The caller diagnoses bad syntax.
// Macros can report their own errors.
short SHC_CDECL parse_inlasm_size_arg(int *out_size);

// Start with the first line after asm already read. With g_asmb_active
// set, save the block for g_asmb_tail up to the '#' of a valid endasm.
// A prefix before that '#' becomes the last body line, with a newline.
// With g_asmb_active clear, consume the block without writing it.
// Nested asm and trailing text on endasm report SHCPREP_MSG_SYNTAX and
// leave the block open. In token mode an empty block gets a record
// before its removal. It has no .asl header. Its offset points at the
// next header or the end of the file. At endasm patch the length and
// read the next line. Premature end of input reports
// SHCPREP_MSG_SYNTAX, patches any partial body and frees all block
// nodes.
void SHC_CDECL capture_pragma_block_body(void);

// Append unqualified functions to g_inlasm_list. Each may supply a
// parenthesized size. A repeated inline_asm name reports
// SHCPREP_MSG_INLINE_ASM_CONFLICT just like a conflict with another
// pragma. Bad syntax reports SHCPREP_MSG_INLINE_SYNTAX.
void SHC_CDECL parse_pragma_inlasm_list(void);

// Return the inline_asm entry matching the len bytes at name.
// Return null for no match, a null name or a negative len.
shcprep_inline_asm *SHC_CDECL find_pragma_inlasm(const char *name,
                                                 int len);

// Start after the '(' that follows node's name. Emit declaration tokens
// as usual. A semicolon ends the declaration. At file scope a definition
// opens with '{' and records its body only if capture completes. A second
// definition reports SHCPREP_MSG_DUPLICATE_BODY at the new name's
// location, which the caller has stored in node. A semicolon or return
// from capture clears g_cur_inlasm. An early stop on unbalanced
// delimiters, a duplicate or end of input can leave it pointing at
// node.
void SHC_CDECL scan_inlasm_body_trigger(shcprep_inline_asm *node);

// The caller selects g_cur_inlasm, saves its body_offset, sets
// g_inlasm_capturing and clears g_asmb_size_pos and g_asmb_body_len.
// With g_line_ptr past '{', copy the body to .asl, preserving columns.
// Leave '}' or '%>' for the lexer. Even an empty body gets a header.
// All three location fields are zero. Patch the length, set body_done
// and, for token output, write the ID and offset. Premature end of
// input reports SHCPREP_MSG_SYNTAX and patches a partial body without
// setting body_done.
void SHC_CDECL capture_inlasm_body(void);

// Append g_cur_inlasm's offset and token ID to the request's inlasm_list
// with automatic clear. The original leaves asm_size uninitialized.
// The native build sets it to zero. The front end replaces the ID and takes
// the code size from the inline_asm token record.
void SHC_CDECL record_inlasm_entry(void);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(SHC_OFFSETOF(shc_cmn_info, list_flags) == 0x06 &&
                      SHC_OFFSETOF(shc_cmn_info, code_mode) == 0x12 &&
                      SHC_OFFSETOF(shc_cmn_info, cpu) == 0x18 &&
                      SHC_OFFSETOF(shc_cmn_info, fpu_flags) == 0x37 &&
                      SHC_OFFSETOF(shc_cmn_info, inlasm_list) == 0xbc &&
                      SHC_OFFSETOF(shc_cmn_info, cpp_info) == 0x144 &&
                      SHC_OFFSETOF(shc_cmn_info, extra_reg) == 0x149 &&
                      SHC_OFFSETOF(shc_cmn_info, nestinline) == 0x14c &&
                      SHC_OFFSETOF(shc_cmn_info, global_reg_mask) == 0x150 &&
                      SHC_OFFSETOF(shc_cmn_info, fpu_precision) == 0x157,
                  shcprep_pragma_options);
SHC_STATIC_ASSERT(sizeof(shcprep_id_node) == 0x14 &&
                      SHC_OFFSETOF(shcprep_id_node, name) == 0x04 &&
                      SHC_OFFSETOF(shcprep_id_node, name_len) == 0x08 &&
                      SHC_OFFSETOF(shcprep_id_node, sym_id) == 0x0a &&
                      SHC_OFFSETOF(shcprep_id_node, order_next) == 0x10,
                  shcprep_id_node_layout);
SHC_STATIC_ASSERT(sizeof(shcprep_register_name) == 0x08 &&
                      SHC_OFFSETOF(shcprep_register_name, reg_code) == 0x00 &&
                      SHC_OFFSETOF(shcprep_register_name, name_len) == 0x01 &&
                      SHC_OFFSETOF(shcprep_register_name, name) == 0x04,
                  shcprep_register_layout);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcprep_pragma_name, name) == 0x04 &&
                      SHC_OFFSETOF(shcprep_pragma_name, name_len) == 0x08 &&
                      SHC_OFFSETOF(shcprep_pragma_gbr, mode) == 0x0c &&
                      SHC_OFFSETOF(shcprep_pragma_attr, name) == 0x04 &&
                      SHC_OFFSETOF(shcprep_pragma_attr, name_len) == 0x08 &&
                      SHC_OFFSETOF(shcprep_pragma_attr, attr) == 0x0c,
                  shcprep_pragma_names);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcprep_pragma_interrupt, flags) == 0x04 &&
                      SHC_OFFSETOF(shcprep_pragma_interrupt, name_len) ==
                          0x06 &&
                      SHC_OFFSETOF(shcprep_pragma_interrupt, name) == 0x08 &&
                      SHC_OFFSETOF(shcprep_pragma_interrupt, sp) == 0x0c &&
                      SHC_OFFSETOF(shcprep_pragma_interrupt, tn_val) == 0x10,
                  shcprep_interrupt_layout);
#if SHC_RELEASE >= 5031
SHC_STATIC_ASSERT(sizeof(shcprep_pragma_part) == 0x08 &&
                      SHC_OFFSETOF(shcprep_pragma_part, id) == 0x04 &&
                      sizeof(shcprep_pragma_parts) == 0x08 &&
                      SHC_OFFSETOF(shcprep_pragma_parts, head) == 0x00 &&
                      SHC_OFFSETOF(shcprep_pragma_parts, first_id) == 0x04 &&
                      SHC_OFFSETOF(shcprep_pragma_parts, count) == 0x06,
                  shcprep_pragma_parts_layout);
SHC_STATIC_ASSERT(sizeof(shcprep_pragma_name) == 0x14 &&
                      SHC_OFFSETOF(shcprep_pragma_name, parts) == 0x0c &&
                      sizeof(shcprep_pragma_gbr) == 0x18 &&
                      SHC_OFFSETOF(shcprep_pragma_gbr, parts) == 0x10 &&
                      sizeof(shcprep_pragma_attr) == 0x18 &&
                      SHC_OFFSETOF(shcprep_pragma_attr, parts) == 0x10 &&
                      sizeof(shcprep_global_register) == 0x10 &&
                      SHC_OFFSETOF(shcprep_global_register, parts) == 0x04 &&
                      SHC_OFFSETOF(shcprep_global_register, reg_code) == 0x0c &&
                      sizeof(shcprep_pragma_interrupt) == 0x1c &&
                      SHC_OFFSETOF(shcprep_pragma_interrupt, parts) == 0x14,
                  shcprep_qualified_pragma_layout);
#else
SHC_STATIC_ASSERT(sizeof(shcprep_pragma_name) == 0x10 &&
                      SHC_OFFSETOF(shcprep_pragma_name, sym_id) == 0x0c &&
                      SHC_OFFSETOF(shcprep_pragma_name, inline_id) == 0x0e &&
                      sizeof(shcprep_pragma_gbr) == 0x10 &&
                      SHC_OFFSETOF(shcprep_pragma_gbr, sym_id) == 0x0e &&
                      sizeof(shcprep_pragma_attr) == 0x10 &&
                      SHC_OFFSETOF(shcprep_pragma_attr, sym_id) == 0x0e &&
                      sizeof(shcprep_global_register) == 0x08 &&
                      SHC_OFFSETOF(shcprep_global_register, sym_id) == 0x04 &&
                      SHC_OFFSETOF(shcprep_global_register, reg_code) == 0x06 &&
                      sizeof(shcprep_pragma_interrupt) == 0x18 &&
                      SHC_OFFSETOF(shcprep_pragma_interrupt, sym_id) == 0x14,
                  shcprep_plain_pragma_layout);
#endif
SHC_STATIC_ASSERT(sizeof(shcprep_asm_block) == 0x14 &&
                      SHC_OFFSETOF(shcprep_asm_block, body_offset) == 0x0c &&
                      SHC_OFFSETOF(shcprep_asm_block, declared_size) == 0x10 &&
                      sizeof(shcprep_inline_asm) == 0x20 &&
                      SHC_OFFSETOF(shcprep_inline_asm, file_no) == 0x04 &&
                      SHC_OFFSETOF(shcprep_inline_asm, line_no) == 0x06 &&
                      SHC_OFFSETOF(shcprep_inline_asm, body_offset) == 0x10 &&
                      SHC_OFFSETOF(shcprep_inline_asm, sym_id) == 0x18 &&
                      SHC_OFFSETOF(shcprep_inline_asm, body_done) == 0x1a &&
                      SHC_OFFSETOF(shcprep_inline_asm, declared_size) == 0x1c &&
                      sizeof(shc_cmn_inline) == 0x10 &&
                      SHC_OFFSETOF(shc_cmn_inline, sym_id) == 0x0e,
                  shcprep_assembly_layout);
#endif

#endif // SHCPREP_PRAGMA_H
