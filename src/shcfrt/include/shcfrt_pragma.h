// Hitachi SuperH #pragma directives (#pragma interrupt, asm/endasm, section,
// inline, inline_asm, gbr_base/gbr_base1, noregsave/noregalloc/regsave, abs16,
// global_register, aligndata8, and aligndata32) and #line handling.
#ifndef SHCFRT_PRAGMA_H
#define SHCFRT_PRAGMA_H

#include "shcfrt_macro.h"

// Pragma subcodes stored in shcfrt_token.dir_code from g_kw_init_table.
// PRAGMA_GLOBAL_REGISTER is active from R26 on, and PRAGMA_ALIGNDATA32 from
// R01 on.
#define PRAGMA_INTERRUPT 0x0e
#define PRAGMA_ASM 0x0f
#define PRAGMA_ENDASM 0x10
#define PRAGMA_SECTION 0x11
#define PRAGMA_INLINE 0x12
#define PRAGMA_INLINE_ASM 0x13
#define PRAGMA_GBR_BASE 0x14
#define PRAGMA_GBR_BASE1 0x15
#define PRAGMA_NOREGSAVE 0x16
#define PRAGMA_NOREGALLOC 0x17
#define PRAGMA_REGSAVE 0x18
#define PRAGMA_ABS16 0x19
#define PRAGMA_GLOBAL_REGISTER 0x1a
#define PRAGMA_ALIGNDATA8 0x1b
#define PRAGMA_ALIGNDATA32 0x1c

// Function register-save pragma attribute bits in shcfrt_pragma_attr.attr
// (matching the .sym function attribute byte).
#define SHCFRT_ATTR_NOREGSAVE 0x04
#define SHCFRT_ATTR_NOREGALLOC 0x08
#define SHCFRT_ATTR_REGSAVE 0x10
#define SHCFRT_ATTR_REGISTER_PRAGMAS 0x1c

// Option presence bits in shcfrt_pragma_interrupt.flags.
#define SHCFRT_INTR_HAS_TN 0x01
#define SHCFRT_INTR_HAS_SP 0x02
#define SHCFRT_INTR_SP_SYMBOL 0x04
#define SHCFRT_INTR_SP_ADDRESS 0x08

// Queued #pragma asm..#pragma endasm block node on g_asmb_head (0x14 bytes on
// x86). Top-level blocks emit AST_ASM; blocks inside a function emit a call to
// _builtin_asm(file_off, declared_size).
typedef struct shcfrt_asm_block {
    struct shcfrt_asm_block *next;
    short file_no;
    unsigned short line_no;
    short list_no;
    short pad_0a;
    int file_off;
    int declared_size;
} shcfrt_asm_block;

// #pragma inline_asm function descriptor on g_inlasm_list (0x1c bytes on x86).
// body_offset records the 10-byte .asl record header position once the
// matching C function body is captured.
typedef struct shcfrt_inline_asm {
    struct shcfrt_inline_asm *next;
    short file_no;
    unsigned short line_no;
    short list_no;
    short name_len;
    char *name;
    int body_offset;
    short in_first_line;
    short pad_16;
    int declared_size;
} shcfrt_inline_asm;

// #pragma interrupt descriptor on g_pragma_intr_list (0x14 bytes on x86),
// holding optional tn= trap vector and sp= stack switch settings.
typedef struct shcfrt_pragma_interrupt {
    struct shcfrt_pragma_interrupt *next;
    unsigned char flags;
    unsigned char pad_05;
    short name_len;
    char *name;
    union {
        int int_val;
        short sym_id;
    } sp;
    int tn_val;
} shcfrt_pragma_interrupt;

// #pragma gbr_base (mode == 0) or #pragma gbr_base1 (mode == 1) variable entry
// on g_pragma_gbr_list (0x10 bytes on x86).
typedef struct shcfrt_pragma_gbr {
    struct shcfrt_pragma_gbr *next;
    char *name;
    int name_len;
    short mode;
    short pad_0e;
} shcfrt_pragma_gbr;

// #pragma noregsave / noregalloc / regsave function entry on
// g_pragma_attr_list (0x10 bytes on x86).
typedef struct shcfrt_pragma_attr {
    struct shcfrt_pragma_attr *next;
    char *name;
    int name_len;
    unsigned char attr;
    unsigned char definition_pending;
    short sym_id;
} shcfrt_pragma_attr;

// #pragma inline function entry on g_pragma_func_inline_list (0x10 bytes on
// x86). definition_pending is set while emitting the matching function body.
typedef struct shcfrt_inline_pragma {
    struct shcfrt_inline_pragma *next;
    char *name;
    int name_len;
    short definition_pending;
    short pad_0e;
} shcfrt_inline_pragma;

// Named variable entry shared by #pragma abs16 (g_pragma_abs16_list), #pragma
// aligndata8 (g_pragma_align8_list), and #pragma aligndata32
// (g_pragma_align32_list, from R01 on) (0x0c bytes on x86).
typedef struct shcfrt_pragma_name {
    struct shcfrt_pragma_name *next;
    char *name;
    int name_len;
} shcfrt_pragma_name;

// #pragma global_register variable binding on g_pragma_greg_list (0x10 bytes
// on x86).
typedef struct shcfrt_global_register {
    struct shcfrt_global_register *next;
    char *name;
    int name_len;
    signed char reg_code;
    unsigned char pad_0d[3];
} shcfrt_global_register;
// A register's number in reg_code: Rn is n, FRn is 0x10 + n and DRn is
// 0x20 + n.
#define SHCFRT_REG_R8 0x08
#define SHCFRT_REG_R15 0x0f
#define SHCFRT_REG_FR0 0x10
#define SHCFRT_REG_FR4 0x14
#define SHCFRT_REG_FR15 0x1f
#define SHCFRT_REG_DR0 0x20
#define SHCFRT_REG_DR4 0x24
#define SHCFRT_REG_DR14 0x2e

// Register name lookup row in g_reg_name_table[41] from R26 on (0x08 bytes on
// x86), terminated by reg_code == -1. R10 uses a 32-entry char * table
// instead.
typedef struct shcfrt_register_name {
    signed char reg_code;
    signed char name_len;
    unsigned char pad_02[2];
    char *name;
} shcfrt_register_name;

// Pragma queues, assembly capture state, and register/option keyword tables.
extern shcfrt_asm_block *g_asmb_head;
extern shcfrt_asm_block *g_asmb_tail;
extern int g_asmb_count;
extern int g_asmb_active;
extern int g_asmb_body_len;
extern int g_asmb_size_pos;

extern shcfrt_inline_asm *g_inlasm_list;
extern shcfrt_inline_asm *g_cur_inlasm;
extern unsigned char g_inlasm_capturing;
extern char *g_inlasm_end_ptr;
extern int g_inlasm_skip_cnt;

extern shcfrt_pragma_interrupt *g_pragma_intr_list;
extern shcfrt_inline_pragma *g_pragma_func_inline_list;
extern shcfrt_pragma_name *g_pragma_abs16_list;
extern shcfrt_pragma_gbr *g_pragma_gbr_list;
extern shcfrt_pragma_attr *g_pragma_attr_list;
extern shcfrt_global_register *g_pragma_greg_list;
extern shcfrt_pragma_name *g_pragma_align8_list;
#if SHC_RELEASE >= 5101
extern shcfrt_pragma_name *g_pragma_align32_list;
#endif
#if SHC_RELEASE >= 5103
extern unsigned char g_section_allow_dollar;
#endif

#if SHC_RELEASE == 5010
extern char *g_reg_name_table[32];
#else
extern shcfrt_register_name g_reg_name_table[41];
#endif

extern char g_tn_kw_str[];
extern char g_sp_kw_str[];
extern char g_builtin_asm_name[];
extern char g_size_kw_str[];

// #pragma: run the pragma whose keyword g_line_ptr is at, then read past its
// line, or past #pragma asm's block. g_line_read_status holds
// refill_input_line's status for the line after that. An unknown keyword, or
// none, is ignored. While the request writes machine code, #pragma asm
// reports message 2708 and inline_asm message 2808. A #pragma endasm outside
// a block reports SHCFRT_MSG_SYNTAX, and #pragma section inside a function
// message 2709. #pragma inline does nothing while the request's
// pragma_inline is 0.
void SHC_CDECL parse_pragma_directive(void);

// #line: number the next line n. A "name" after n becomes the current file's
// name from the next line on. n is decimal without a leading 0, and its value
// is its low 32 bits as a signed int, which must be from 1 to 32767. A name
// too long reports SHCFRT_MSG_FILE_NAME_TRUNCATED and is cut. An unclosed
// name reports SHCFRT_MSG_UNCLOSED_FILE_NAME and is taken as it is. A value
// of 0, or a decimal n above 32767, reports SHCFRT_MSG_BAD_LINE_NUMBER. A
// negative value reports SHCFRT_MSG_SYNTAX, as does anything else #line
// refuses. Neither of those two changes the line number or the name.
void SHC_CDECL parse_line_directive(void);

// #pragma interrupt: append an entry to g_pragma_intr_list for each function
// the list names. parse_interrupt_opts reads the options in parentheses after
// a name, and reports their errors. A name on the interrupt list already
// reports message 2701, and one on the inline or inline_asm list
// SHCFRT_MSG_PRAGMA_ATTR_CONFLICT. A built-in function's name, a global
// defined already, an enumerator or a typedef reports message 2700 with the
// name. A malformed list reports SHCFRT_MSG_INTERRUPT_SYNTAX. The first
// error ends the list, and the names before it stay listed.
void SHC_CDECL parse_pragma_interrupt_list(void);

// Return the flags bit of the option tok names, for tn or sp, or 0 for any
// other token.
short SHC_CDECL parse_interrupt_opt_kw(shcfrt_token *tok);

// Read one #pragma interrupt function's options into node, from g_line_ptr
// past the ( after its name through the closing ). The options are tn= and
// sp=, each at most once, separated by commas. Each value is macro-expanded
// before it is read. Return 0, or 1 after a report. A trap number past 255
// reports message 2707, and a repeated option message 2702. An sp= name that
// names no global variable reports message 2706, one of the wrong type
// message 2705, and anything else SHCFRT_MSG_INTERRUPT_SYNTAX.
short SHC_CDECL parse_interrupt_opts(shcfrt_pragma_interrupt *node);

// Copy the lines between #pragma asm and #pragma endasm into the .asl file,
// as the record of the block at g_asmb_tail. Then read the line after
// #pragma endasm, and leave its status in g_line_read_status. With
// g_asmb_active 0 on entry, nothing is written. A block with no text writes
// no record, and its node leaves the queue. A #pragma asm line in the block,
// or #pragma endasm with more after it, reports SHCFRT_MSG_SYNTAX and stays
// in the text. The end of input reports SHCFRT_MSG_SYNTAX and frees every
// queued block.
void SHC_CDECL capture_pragma_block_body(void);

// #pragma section: set g_cur_secno to the section the rest of the line names.
// The name is an identifier that is no keyword, or a decimal integer with no
// leading 0 or suffix, and from R03 on an identifier can hold a $. A macro's
// name stands for itself. A name in the request's section_list selects its
// ID, and a new one gets the next ID, up to the last a section can take. A
// new name past that reports message 2711, a name longer than 31 bytes
// message 2710, and any other error SHCFRT_MSG_SYNTAX. A line without a name
// selects SHCFRT_SECTION_DEFAULT, and so does each error.
void SHC_CDECL handle_pragma_section(void);

// Return the ID of the section named name[0..len) in the request's
// section_list, or 0 if none is. add_section_name_entry appends one with
// sec_id.
short SHC_CDECL find_section_name_id(char *name, short len);
void SHC_CDECL add_section_name_entry(char *name, short len, short sec_id);

// #pragma inline: append an entry to g_pragma_func_inline_list for each
// function the list names. A name on the interrupt, inline or inline_asm
// list, or one that #pragma regsave named, reports
// SHCFRT_MSG_PRAGMA_ATTR_CONFLICT. A built-in function's name, a global
// defined already, an enumerator or a typedef reports message 2805 with the
// name. Any other error reports message 2807. The first error ends the list,
// and the names before it stay listed.
void SHC_CDECL parse_pragma_inline_list(void);

// #pragma inline_asm: append an entry to g_inlasm_list for each function the
// list names. Its declared_size is the n of a (size=n) after the name, or 0.
// A name on the interrupt, inline or inline_asm list, or one that #pragma
// noregsave, noregalloc or regsave named, reports
// SHCFRT_MSG_PRAGMA_ATTR_CONFLICT. A built-in function's name, or a global
// that #pragma inline refuses, reports message 2805 with the name. A
// malformed list or a bad size= reports message 2807. The first error ends
// the list, and the names before it stay listed.
void SHC_CDECL parse_pragma_inlasm_list(void);

// Read size=n from g_line_ptr, past a (, through the ) after it, into
// *out_size. n is macro-expanded first, and must be an integer constant whose
// low 32 bits, as a signed int, are above 0. Return 0, or 1 for anything
// else, which the caller reports. A failure may leave *out_size written.
short SHC_CDECL parse_inlasm_size_arg(int *out_size);

// Copy the body of g_cur_inlasm, an inline_asm function, into the .asl file
// as one record, laid out as capture_pragma_block_body's. The body runs from
// g_line_ptr, past its {, to the closing }. The caller sets
// g_inlasm_capturing and g_cur_inlasm->body_offset, and zeroes
// g_asmb_size_pos and g_asmb_body_len. Every body gets a record, an empty one
// included. The end of input reports SHCFRT_MSG_SYNTAX and ends the record
// there.
void SHC_CDECL capture_inlasm_body(void);

// Emit _builtin_asm(body_offset, declared_size) for g_cur_inlasm as an
// expression statement, and clear g_cur_inlasm. With g_cur_inlasm null it
// does nothing. The symbol table must hold _builtin_asm, since its lookup
// isn't checked.
void SHC_CDECL emit_builtin_asm_call(void);

// Free every entry of g_pragma_func_inline_list and g_inlasm_list, and each
// entry's name. Both heads keep their values, so nothing may read the lists
// after this.
void SHC_CDECL free_pragma_inlasm_lists(void);

// #pragma gbr_base, for a mode of 0, or gbr_base1, for 1: append an entry
// with mode to g_pragma_gbr_list for each name the list gives. A name on that
// list or the global_register list already reports
// SHCFRT_MSG_DUPLICATE_PLACEMENT. A name that is no global variable to
// define reports message 2810 with the name, and a malformed list message
// 2812.
void SHC_CDECL parse_pragma_gbr_list(short mode);

// #pragma noregsave, noregalloc or regsave: set attr_bit in the
// g_pragma_attr_list entry of each function the list names. A name on the
// inline_asm list, a regsave of a name on the inline list, or a second
// attribute that conflicts reports SHCFRT_MSG_PRAGMA_ATTR_CONFLICT. A name
// that is no function to define reports message 2814 with the name, and a
// malformed list message 2815.
void SHC_CDECL parse_pragma_attr_list(signed char attr_bit);

// #pragma abs16: append an entry to g_pragma_abs16_list for each name the
// list gives. A name on that list already reports message 2818, and one on
// the global_register list SHCFRT_MSG_DUPLICATE_PLACEMENT. A built-in
// function's name, a global defined already, an enumerator or a typedef
// reports message 2817 with the name. Any other error reports message 2819.
// The first error ends the list, and the names before it stay listed.
void SHC_CDECL parse_pragma_abs16_list(void);

// Return the reg_code of the register that name[0..len) spells for #pragma
// global_register, and set its bit in the request's global_reg_mask. A DR
// sets the bits of its two FRs. Return -1, with the mask as it was, for a
// name that is no register, a register that isn't free or one whose bit is
// set already. R8 to R14 are free, and with an FPU so is each FRn from
// n = extra_reg + 4. R10 has no DR.
signed char SHC_CDECL parse_pragma_register_name(char *name,
                                                 int len);

// #pragma global_register: append an entry to g_pragma_greg_list for each
// name=register the list gives, with the register's reg_code. A name already
// on the list of global_register, abs16, gbr_base or gbr_base1 reports
// SHCFRT_MSG_DUPLICATE_PLACEMENT. A global defined already, an enumerator or
// a typedef reports message 2821 with the name. A register that
// parse_pragma_register_name refuses reports message 2822 with its name, and
// one the variable can't take message 2824. A malformed list reports message
// 2823. The first error ends the list, and the entries before it stay
// listed.
void SHC_CDECL parse_pragma_global_register(void);

// Return 1 if #pragma global_register can keep sym in node->reg_code's
// register, and 0 if not. sym has to be a global definition, extern or
// static, of an unqualified integer, pointer or floating type. A long double,
// or a double without -double=float, passes only on an SH-4, and never in
// R10. On an SH-4 a floating variable needs an FR or a DR, and on an SH-3E,
// or from R31 on an SH-2E, an FR. Any other variable needs an R there, and on
// another CPU any register passes.
//
// In R26 and R28 the SH-4 test stores SHCFRT_CPU_SH4 rather than compare.
// Every type the three tests before it refuse stores it, a pointer's
// included, and it stays for the rest of the run.
int SHC_CDECL validate_global_reg_var(shcfrt_sym *sym,
                                      shcfrt_global_register *node);

// #pragma aligndata8, and from R01 on aligndata32: append an entry to the
// pragma's list for each name the list gives. A name on that list already
// reports SHCFRT_MSG_DUPLICATE_PLACEMENT, as from R26 on does one on the
// global_register list, and from R01 on one on the other pragma's list. A
// built-in function's name, a global defined already, an enumerator or a
// typedef reports message 2827 with the name. A malformed list reports
// message 2825. The first error ends the list, and the names before it stay
// listed.
void SHC_CDECL parse_pragma_align8_list(void);
#if SHC_RELEASE >= 5101
void SHC_CDECL parse_pragma_align32_list(void);
#endif

// Return the entry of a pragma's list whose name is name[0..len), or null.
// find_pragma_inline_sym and find_pragma_inlasm_sym also find nothing for a
// null name or a negative len.
shcfrt_pragma_interrupt *SHC_CDECL find_pragma_intr_sym(const char *name,
                                                        int len);
shcfrt_inline_pragma *SHC_CDECL find_pragma_inline_sym(const char *name,
                                                       int len);
shcfrt_inline_asm *SHC_CDECL find_pragma_inlasm_sym(const char *name,
                                                    int len);
shcfrt_pragma_gbr *SHC_CDECL find_pragma_gbr_sym(const char *name,
                                                 int len);
shcfrt_pragma_attr *SHC_CDECL find_pragma_attr_sym(const char *name,
                                                   int len);
shcfrt_pragma_name *SHC_CDECL find_pragma_abs16_sym(const char *name,
                                                    int len);
shcfrt_global_register *SHC_CDECL find_pragma_greg_sym(const char *name,
                                                       int len);
shcfrt_pragma_name *SHC_CDECL find_pragma_align8_sym(const char *name,
                                                     int len);
#if SHC_RELEASE >= 5101
shcfrt_pragma_name *SHC_CDECL find_pragma_align32_sym(const char *name,
                                                      int len);
#endif

// Do as flush_listing_and_read_line does, for a caller that reads the status
// from g_line_read_status.
void SHC_CDECL read_next_line_and_emit_nl(void);

// Read past the current line and the text lines after it, and stop at the
// next directive line or the end of input. Leave refill_input_line's status
// in g_line_read_status, and set g_cond_skip_state to 1. The current line is
// listed at the directive's line number, marked X only while
// g_cond_skip_state is already 1. Each text line after it is marked X.
void SHC_CDECL skip_to_next_line(void);

// List the current line as line g_tok_line_no, then end in fatal_exit(code).
// g_cur_line_buf moves past the line first, so that fatal_exit doesn't list
// it again.
void SHC_CDECL abort_listing_line(int code);

// List the current line, marked X while g_cond_skip_state is 1, then read the
// next one. Return refill_input_line's status, which g_line_read_status holds
// too.
int SHC_CDECL flush_listing_and_read_line(void);

#if !defined(_MSC_VER)
// Free a private unbucketed identifier spelling allocated during directive or
// pragma token scanning on native builds.
void SHC_CDECL release_directive_ident(shcfrt_token *tok);
#endif

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcfrt_asm_block) == 0x14 &&
                      SHC_OFFSETOF(shcfrt_asm_block, file_off) == 0x0c &&
                      SHC_OFFSETOF(shcfrt_asm_block, declared_size) == 0x10 &&
                      sizeof(shcfrt_inline_asm) == 0x1c &&
                      SHC_OFFSETOF(shcfrt_inline_asm, body_offset) == 0x10 &&
                      SHC_OFFSETOF(shcfrt_inline_asm, declared_size) == 0x18 &&
                      sizeof(shcfrt_pragma_interrupt) == 0x14 &&
                      SHC_OFFSETOF(shcfrt_pragma_interrupt, sp) == 0x0c &&
                      SHC_OFFSETOF(shcfrt_pragma_interrupt, tn_val) == 0x10 &&
                      sizeof(shcfrt_pragma_gbr) == 0x10 &&
                      sizeof(shcfrt_pragma_attr) == 0x10 &&
                      sizeof(shcfrt_inline_pragma) == 0x10 &&
                      sizeof(shcfrt_pragma_name) == 0x0c &&
                      sizeof(shcfrt_global_register) == 0x10 &&
                      SHC_OFFSETOF(shcfrt_global_register, reg_code) == 0x0c &&
                      sizeof(shcfrt_register_name) == 0x08,
                  shcfrt_pragma_layout);
#endif

#endif // SHCFRT_PRAGMA_H
