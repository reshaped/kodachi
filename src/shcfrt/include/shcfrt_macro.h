// Integrated C preprocessor macro definition and expansion, hide-set stack,
// #if constant-expression evaluator, conditional compilation directives,
// symbol hash table operations, and .lst / .obl source listing writers.
#ifndef SHCFRT_MACRO_H
#define SHCFRT_MACRO_H

#include "shcfrt_lexer.h"

// Macro rescanning hide-set depth, conditional compilation nesting limit, and
// #if operator-precedence stack capacity.
#define SHCFRT_HIDE_LIMIT 32
#define SHCFRT_COND_LIMIT 32
#define SHCFRT_IF_LIMIT 512

// Operator codes indexing g_if_op_prec[32] in shcfrt_if_entry.op. When unary
// '!' or '~' appears in binary position (e.g. "#if 1 ! 2"), the precedence
// reducer pops the integer operand value as an operator code, looping
// indefinitely on value 1 (SHCFRT_IF_LPAREN) and reporting 4106 on value
// 0.
#define SHCFRT_IF_VALUE 0
#define SHCFRT_IF_LPAREN 1
#define SHCFRT_IF_RPAREN 2
#define SHCFRT_IF_POS 3
#define SHCFRT_IF_NEG 4
#define SHCFRT_IF_NOT 5
#define SHCFRT_IF_COMPLEMENT 6
#define SHCFRT_IF_MUL 7
#define SHCFRT_IF_DIV 8
#define SHCFRT_IF_MOD 9
#define SHCFRT_IF_ADD 10
#define SHCFRT_IF_SUB 11
#define SHCFRT_IF_SHL 12
#define SHCFRT_IF_SHR 13
#define SHCFRT_IF_LT 14
#define SHCFRT_IF_GT 15
#define SHCFRT_IF_LE 16
#define SHCFRT_IF_GE 17
#define SHCFRT_IF_EQ 18
#define SHCFRT_IF_NE 19
#define SHCFRT_IF_BIT_AND 20
#define SHCFRT_IF_BIT_XOR 21
#define SHCFRT_IF_BIT_OR 22
#define SHCFRT_IF_LOGICAL_AND 23
#define SHCFRT_IF_LOGICAL_OR 24
#define SHCFRT_IF_QUESTION 25
#define SHCFRT_IF_COLON 26

// Predefined macro table row in g_predef_macros[5] (__LINE__, __FILE__,
// __TIME__, __DATE__, __STDC__ in dispatch order).
typedef struct shcfrt_predefined_macro {
    int len;
    char name[12];
} shcfrt_predefined_macro;

// Active macro-rescanning hide-set entry in g_hide_stack[32] (0x14 bytes on
// x86). name owns name_len raw bytes without a trailing NUL.
typedef struct shcfrt_hide_entry {
    int name_len;
    char *name;
    int depth;
    char *end;
    char *buffer;
} shcfrt_hide_entry;

// Collected actual argument for one parameter of a function-like macro call
// (0x18 bytes on x86). expanded and raw borrow slices of the collector's
// scratch buffers until substitute_macro_params completes.
typedef struct shcfrt_macro_argument {
    shcfrt_macro_param param;
    char *expanded;
    char *raw;
    int pad_14;
} shcfrt_macro_argument;

// Value-or-operator slot on g_if_expr_stack[512] (0x08 bytes on x86). op holds
// one of the SHCFRT_IF_* codes above; only SHCFRT_IF_VALUE reads val.
typedef struct shcfrt_if_entry {
    int val;
    int op;
} shcfrt_if_entry;

// Predefined macros, hide-set stack, macro expansion work buffers, #if
// conditional and expression stacks, and listing state.
extern shcfrt_predefined_macro g_predef_macros[5];
extern shcfrt_hide_entry g_hide_stack[SHCFRT_HIDE_LIMIT];
extern shcfrt_hide_entry *g_hide_sp;
extern char g_hide_marker_copy[];
extern short g_hide_marker_cnt;
// The hide marker's two bytes, which follow a name that must not expand
// again.
#define SHCFRT_MARKER_LEAD 0xff
#define SHCFRT_MARKER_TRAIL 0x7f
extern int g_macro_depth;

extern shcfrt_token g_exp_tok_a;
extern shcfrt_token g_exp_tok_b;
extern shcfrt_token *g_exp_cur_tok;
extern char g_exp_tok_copy_buf[];
extern char g_macro_arg_buf[];
extern char g_exp_work_buf[0x10004];
extern char g_exp_pool_buf[0x10004];
extern char *g_exp_buf_ptr;
extern char *g_exp_saved_line_ptr;
extern int g_exp_space_flag;
extern int g_exp_if_mode;
extern char *g_macro_arg_out;
extern char *g_macro_arg_src;
extern int g_arg_eof_abort_flag;
extern int g_arg_multiline_flag;

extern short g_cond_stack[SHCFRT_COND_LIMIT];
extern short *g_cond_sp;
extern unsigned char g_cond_skip_state;

extern shcfrt_if_entry g_if_expr_stack[SHCFRT_IF_LIMIT];
extern shcfrt_if_entry *g_if_expr_sp;
extern unsigned char g_if_expr_ovf;
extern int g_if_expr_top_op;
extern unsigned char g_if_expr_err;
extern int g_if_op_prec[32];

extern short g_list_line_no;
extern short g_list_page_no;
extern char g_lst_line_buf[];
extern char *g_lst_buf_ptr;
extern int g_lst_mark_mode;
extern int g_lst_phys_line;
extern char *g_lst_spaces;
extern char g_list_indent_spaces[];
extern char g_list_filename_label[];
extern char g_list_title_banner[];
extern char g_list_col_ruler[];

// Run the directive whose name follows the # at g_line_ptr. Each handler
// reads through its line and leaves the next line's kind in
// g_line_read_status. Return that kind once ordinary text can resume or the
// input ends. While a group is skipped, only the conditional directives run.
// A lone # is an empty directive, and an unknown name reports message 2000.
int SHC_CDECL process_directive_line(void);

// #define: enter the macro the line defines in the symbol table, with its
// parameters and replacement list. A name that is already a macro goes to
// check_macro_redefinition instead, and defined reports
// SHCFRT_MSG_RESERVED_MACRO. Only a ( right after the name opens a parameter
// list. The replacement list keeps one space for each run of white space
// after its first token, and a # in it must precede a parameter's name. A
// name longer than SHCFRT_MACRO_NAME_LIMIT bytes reports
// SHCFRT_MSG_IDENTIFIER_TRUNCATED and is cut. A 64th parameter reports
// SHCFRT_MSG_TOO_MANY_MACRO_PARAMS and ends the run. A definition that
// reports SHCFRT_MSG_SYNTAX defines nothing.
void SHC_CDECL handle_define_directive(void);

// Parse a repeated #define of name_tok's macro by the original's kind, and
// keep the original in force. If the first line defines A as (x) x, a second
// line defining A(x) as x has the same replacement. In the reverse order, the
// space before ( defeats the match. Each space token after the first
// replacement token counts, a final space or a comment included. A
// difference reports SHCFRT_MSG_MACRO_REDEFINED.
//
// A predefined name reports SHCFRT_MSG_RESERVED_MACRO. A binding of subkind
// SHCFRT_MACRO_UNDEFINED is removed, and the caller leaves the name
// undefined. Each name compares at most SHCFRT_MACRO_NAME_LIMIT bytes, and a
// longer one reports SHCFRT_MSG_IDENTIFIER_TRUNCATED.
void SHC_CDECL check_macro_redefinition(shcfrt_token *name_tok);

// #undef: free the named macro's body and parameter nodes, and unlink it
// from the symbol table. The parameters' names stay allocated. A predefined
// macro or defined reports SHCFRT_MSG_RESERVED_MACRO and is kept. A name
// that isn't a macro is ignored. Anything else, or anything after the name,
// reports SHCFRT_MSG_SYNTAX.
//
// The scanner allocates a token's text for a name the symbol table lacks.
// Only the native build frees that text, here and in #ifdef, #ifndef and
// #error, and the original leaks it.
void SHC_CDECL handle_undef_directive(void);

// Open the header that #include names. A leading backslash, or a drive and a
// backslash, takes the path as it stands. Otherwise <name> searches the
// include directories in order. "name" first tries the current directory,
// or with search_src_dir the main source's. A name that no directory holds
// reports SHCFRT_MSG_INCLUDE_FAILED, and a missing name SHCFRT_MSG_SYNTAX.
void SHC_CDECL handle_include_directive(void);

// #error: report SHCFRT_MSG_ERROR_DIRECTIVE with the decoded text of the
// line's one string literal. White space and comments may surround it. A
// macro's name, bare words or a second literal report SHCFRT_MSG_SYNTAX. No
// macro expands here.
void SHC_CDECL handle_error_directive(void);

// #if: push a conditional, and take its first group if the line's expression
// is nonzero. Inside a skipped group, the expression isn't read and no group
// of the conditional is taken. A conditional past SHCFRT_COND_LIMIT reports
// message 3002 and ends the run.
void SHC_CDECL handle_if_directive(void);

// #elif: take this group if no earlier group was taken and the line's
// expression is nonzero. The expression is read only then. An #elif after
// #else, or outside a conditional, reports SHCFRT_MSG_UNEXPECTED_ELIF. In a
// conditional inside a skipped group, #elif reports nothing and takes no
// group.
void SHC_CDECL handle_elif_directive(void);

// #else: take this group if no earlier group was taken. Outside a
// conditional, #else reports message 2009 whatever follows it. Inside one,
// anything after #else reports SHCFRT_MSG_SYNTAX, and the directive is
// ignored. A second #else reports message 2009. In a conditional inside a
// skipped group, #else takes no group, and a second one reports nothing.
void SHC_CDECL handle_else_directive(void);

// #endif: pop the innermost conditional. Skipping goes on if the group
// around it is skipped, and stops otherwise. Outside a conditional, #endif
// reports message 2013 whatever follows it. Anything after #endif reports
// SHCFRT_MSG_SYNTAX, and the conditional stays open.
void SHC_CDECL handle_endif_directive(void);

// #ifdef: push a conditional, and take its first group if the name is a
// macro of a subkind other than SHCFRT_MACRO_UNDEFINED. #ifdef without a
// name, or with anything after it, reports SHCFRT_MSG_SYNTAX and closes the
// conditional it just opened. The next #endif then closes the one around it.
// Inside a skipped group the name goes unread. #ifndef does the same, and
// takes the first group if the name isn't such a macro.
void SHC_CDECL handle_ifdef_directive(void);
void SHC_CDECL handle_ifndef_directive(void);

// Put the next token of a macro's expansion in *g_macro_tok, and return 0.
// Return -1 once the expansion is used up, with g_line_ptr past the macro's
// name and arguments. While g_in_macro_expansion is clear, the call starts
// expanding the macro that *g_macro_tok names, whose name ends at
// g_line_ptr. Callers on a directive's line pass mode 1, which keeps a
// call's arguments on that line, and the C text's token stream passes 0.
//
// Adjacent string literals come back as one token. A token of
// SHCFRT_LINE_END bytes or more reports SHCFRT_MSG_MACRO_OVERFLOW and ends
// the expansion. A joined literal does the same at SHCFRT_LINE_END - 2 bytes
// or more, since the join tests the length before it drops the two quotes
// where the literals meet.
int SHC_CDECL expand_macro_token(int mode);

// Scan the expansion's next token into tok, past white space.
// g_exp_space_flag says whether white space came first. A name whose macro
// expands gives way to its replacement in g_exp_pool_buf, and the scan goes
// on there.
void SHC_CDECL fetch_next_macro_tok(shcfrt_token *tok);

// Append tok's text at dst, or one space for white space, and return the
// position past it. No NUL follows. Text that would pass limit reports
// SHCFRT_MSG_MACRO_OVERFLOW, sets *err_flag and appends nothing. With
// *err_flag already set, it appends nothing. The original then returns no
// value, and the native build returns dst.
char *SHC_CDECL append_macro_arg_tok(char *dst, shcfrt_token *tok,
                                     char *limit, int *err_flag);

// Copy str, without its NUL, into the bytes before cur_pos, and return its
// start. A str that doesn't fit after buf_base reports
// SHCFRT_MSG_MACRO_OVERFLOW, and the result is cur_pos. push_macro_arg_to_buf
// does the same before g_exp_buf_ptr in g_exp_pool_buf, and moves
// g_exp_buf_ptr to the copy's start.
char *SHC_CDECL prepend_macro_expansion(char *cur_pos,
                                        const char *str,
                                        char *buf_base);
void SHC_CDECL push_macro_arg_to_buf(const char *str);

// Expand the macro tok names, whose name ends at scan_ptr, into out_buf, and
// return where scanning resumes. A hide marker after the name, or a name on
// the hide-set stack, keeps it from expanding, and out_buf then gets its
// text and a NUL. Set *expanded_out to 1 if it expanded, else 0. An
// expansion nested past SHCFRT_HIDE_LIMIT reports SHCFRT_MSG_MACRO_DEPTH and
// ends the run.
char *SHC_CDECL dispatch_macro_expand(char *scan_ptr,
                                      char *out_buf,
                                      shcfrt_token *tok,
                                      int *expanded_out,
                                      char *end_limit);

// Copy sym's body to dst, with each ## and the white space around it
// removed, and a NUL. Names are copied, not expanded. Nothing bounds dst,
// which takes at most body_len bytes and the NUL.
void SHC_CDECL expand_object_macro(char *dst, shcfrt_macro *sym);

// Expand a call of def, a function-like macro whose name ends at scan_ptr,
// into out_buf, and return where scanning resumes. Without a ( next, the
// name is copied unchanged, and scanning resumes before the token after it.
// A call's ( and arguments may lie on later lines, except while
// g_exp_if_mode marks a directive's line. Each argument is kept raw, as
// written, and fully expanded. Too few or too many arguments report message
// 2010, and a missing one is empty. A call cut off before its ) reports
// SHCFRT_MSG_SYNTAX and expands to nothing, or on a directive's line to its
// name and (.
char *SHC_CDECL expand_func_macro(char *scan_ptr, char *out_buf,
                                  shcfrt_macro *def,
                                  char *end_limit);

// Expand the macro orig_tok names, whose name ends at scan_ptr, and then each
// name its expansion holds, into out_p. Return where scanning resumes. A name
// that does not expand goes out with the hide marker after it. Text past
// out_limit reports SHCFRT_MSG_MACRO_OVERFLOW, and the expansion stops
// there. g_macro_arg_buf survives the call.
char *SHC_CDECL expand_macro_arg_recursive(char *scan_ptr,
                                           char *out_p,
                                           shcfrt_token *orig_tok,
                                           char *out_limit);

// Substitute the call's arguments, on macro's params list, into macro's body
// at out_buf. macro is expand_func_macro's copy of the definition, and each
// node on that list begins a shcfrt_macro_argument. exp_buf is unused. #
// quotes its argument's raw text, drops each hide marker in it and escapes
// no quote or backslash. A # before anything but a parameter reports message
// 4101 and ends the run. Text past out_limit reports
// SHCFRT_MSG_MACRO_OVERFLOW, and substitution stops there. Each hide marker
// in the result counts in g_hide_marker_cnt.
void SHC_CDECL substitute_macro_params(char *out_buf,
                                       shcfrt_macro *macro,
                                       char *exp_buf,
                                       char *out_limit);

// Read the source's next lines while tok is a line end in g_input_line_buf.
// Return the position past the token that ends the run, which tok then
// holds. Given any other tok, return pos. Return null at the end of input,
// or when read_logical_line returns nonzero.
//
// collect_mode is nonzero while a call's arguments are collected, and white
// space can end the run then. It also appends a space for the lines read at
// *exp_dst and *raw_dst, the argument's two texts. Without it the four text
// pointers may be null. g_tok_file_id, g_tok_line_no and g_tok_list_no move
// to tok.
char *SHC_CDECL read_next_macro_line(
    char *pos, shcfrt_token *tok, int collect_mode,
    char **exp_dst, char **exp_limit, char **raw_dst,
    char **raw_limit, int *overflow_flag);

// Return sym's parameter that tok names, comparing at most
// SHCFRT_MACRO_NAME_LIMIT bytes, or null.
shcfrt_macro_param *SHC_CDECL find_macro_param(const shcfrt_token *tok,
                                               const shcfrt_macro *sym);

// Push tok's name on the hide-set stack, with the end and buffer of the
// expansion it covers and the current g_macro_depth. A push past
// SHCFRT_HIDE_LIMIT entries reports SHCFRT_MSG_MACRO_DEPTH, and a failed
// allocation SHC_MSG_MEMORY_OVERFLOW. Either ends the run.
void SHC_CDECL push_macro_hide_entry(const shcfrt_token *tok,
                                     char *end, char *buffer);

// Pop the first hide-set entry, and every entry above it, that is deeper
// than g_macro_depth or covers an expansion in buffer that ends before
// cursor. Each popped name is freed.
void SHC_CDECL pop_macro_hide_set(char *cursor, char *buffer);

// Install __LINE__, __FILE__, __TIME__, __DATE__ and __STDC__, then the
// request's -define and -undefine entries. -define=NAME without =value
// defines an empty replacement list rather than 1.
void SHC_CDECL init_predefined_macros(void);

// Write a predefined macro's expansion to dst, and a NUL. __LINE__ is the
// current file's line number, right-aligned in 5 columns. __FILE__ is the
// current file's name as a string literal, each backslash doubled so that
// the literal's value is the name. __DATE__ is "Mmm dd yyyy" and __TIME__
// "hh:mm:ss", both from g_cmn_info->timestamp. __STDC__ is 1.
void SHC_CDECL format_line_macro(char *dst);
void SHC_CDECL format_file_macro(char *dst);
void SHC_CDECL format_date_macro(char *dst);
void SHC_CDECL format_time_macro(char *dst);
void SHC_CDECL format_stdc_macro(char *dst);

// Nothing calls the five functions below.

// Return 1 if every use of param in sym's body is an operand of # or ##.
// Return 0 if one isn't, or if there is none.
short SHC_CDECL is_param_stringized_or_pasted(
    const shcfrt_macro_param *param, const shcfrt_macro *sym);

// Write 1 to dst, and a NUL, as format_stdc_macro does.
void SHC_CDECL format_hitachi_macro(char *dst);

// Return the length of the literal at src once escaped for a string. quote
// opens and closes the literal. Each " and backslash in it takes a backslash
// before it, its quotes included. *consumed_len gets the literal's length at
// src.
short SHC_CDECL measure_stringized_literal(const char *src,
                                           char quote,
                                           short *consumed_len);

// Copy the literal at src to dst as measure_stringized_literal measures it,
// and a NUL, and return dst. *consumed_len gets the literal's length at src.
char *SHC_CDECL copy_stringized_literal(char *dst,
                                        const char *src,
                                        char quote,
                                        short *consumed_len);

// Copy len bytes of src to dst and return len, if cur_len + len stays below
// 0x10001. Otherwise set *overflow and return 0.
int SHC_CDECL append_macro_chunk(char *dst, const char *src,
                                 int len, int *overflow,
                                 int cur_len);

// Evaluate the #if or #elif expression on the rest of the line, and return
// it as a truth value. Macros expand as the expression is read. Outside
// defined, a name left after expansion reports SHCFRT_MSG_SYNTAX and gives
// false. The parser reduces both operands of && and || and both arms of ?:.
// So even 1 || UNKNOWN reports SHCFRT_MSG_SYNTAX and gives false. In
// 1 || (1 / 0) the division reports SHCFRT_MSG_ZERO_DIVISOR, and the
// expression still gives true. The limit of SHCFRT_IF_LIMIT entries counts
// operators, operands and opening parentheses, and defined(NAME) counts as
// two.
short SHC_CDECL eval_if_expr_line(void);

// Push op, with val for SHCFRT_IF_VALUE, on g_if_expr_stack. A push past
// SHCFRT_IF_LIMIT entries reports SHCFRT_MSG_IF_EXPR_TOO_LONG and sets
// g_if_expr_err and g_if_expr_ovf.
void SHC_CDECL push_if_expr_entry(int op, int val);

// Pop g_if_expr_stack's top entry, and return its operator code, or its val
// for a SHCFRT_IF_VALUE entry. Popping a binary operator exposes its left
// operand, and the operator's code stays in g_if_expr_top_op until that
// operand is popped too.
int SHC_CDECL pop_if_expr_entry(void);

// Reduce the operator at the top of g_if_expr_stack with its operands. For
// cond ? lhs : rhs, finding : below rhs consumes all five slots and applies
// ?. Both arms have been evaluated by then, as both operands of && and ||
// have. A : without its ? reports SHCFRT_MSG_SYNTAX.
int SHC_CDECL reduce_if_expr_top(void);

// Apply op to its operands, which follow pop order, and return the result.
// Unary operators take rhs, and ?: takes cond. A zero divisor reports
// SHCFRT_MSG_ZERO_DIVISOR and gives 1, without setting g_if_expr_err. A shift
// count of 32 or more shifts out every bit, and right shifts extend the sign.
// A negative count shifts the other way by its magnitude modulo 32, so a
// shift by -32 leaves the operand as it is. An unknown operator reports
// SHCFRT_MSG_BAD_IF_OPERATOR and ends the run.
int SHC_CDECL eval_if_op(int op, int rhs, int lhs,
                         int cond);

// Return the slot of g_sym_hash_tbl for the spelling name[0..len): the sum
// of each char times its position, counted from 1, masked to 1024 slots.
int SHC_CDECL hash_ident_name(const char *name, int len);

// Return the first definition of the spelling name[0..len) that ns_mask's
// SHCFRT_FIND_* bits and mode admit, or null. hash is the spelling's slot in
// g_sym_hash_tbl. g_cur_sym holds the result too. g_cur_bucket holds the
// spelling's bucket even when no definition passes, or null with none. A tag
// takes SHCFRT_FIND_TAG, local or global. Mode 0 skips a hidden definition,
// and modes 1 and 2 admit it. Mode 2 also skips an unhidden tag, enumerator,
// typedef, or local or global whose vrmode is VRMODE_FILE_STATIC or above. A
// definition of an unknown kind reports message 4351 and ends the run.
shcfrt_binding *SHC_CDECL lookup_sym(int hash, int ns_mask,
                                     const char *name, int len,
                                     int mode);

// Link a new binding of kind idcode, one of the SHCFRT_BIND_ kinds, for
// name_ptr[0..name_len) into hash_idx's slot, and return it. g_found_sym
// holds it too. namec gives the name class of a local or
// global symbol. SHCFRT_BIND_BLOCK instead opens the frame at g_block_cur,
// for the block at g_block_level, and the name is unused.
//
// Running out of memory reports SHC_MSG_MEMORY_OVERFLOW. A nested block's
// number past the child pool reports SHCFRT_MSG_TOO_MANY_BLOCKS, and more
// labels than the pool holds SHCFRT_MSG_TOO_MANY_FUNC_LABELS. Each of the
// three ends the run with SHC_STAGE_STATUS_FATAL. An unknown kind reports
// SHCFRT_MSG_UNKNOWN_BINDING_KIND and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void *SHC_CDECL insert_sym(int hash_idx, int idcode, char *name_ptr,
                           int name_len, char namec);

// Allocate zeroed buckets for g_bucket_free_list, each linked to the next,
// and replace the list with them. insert_sym calls it once the list is
// empty. A failed allocation leaves the list null. alloc_macro_pool does the
// same for g_macro_free, and nothing calls it.
void SHC_CDECL alloc_bucket_pool(void);
void SHC_CDECL alloc_macro_pool(void);

// Take the macro sym off its spelling's sym_list, which it heads, and push it
// on g_macro_free. When sym is the spelling's only definition,
// unlink_sym_bucket takes the bucket too. Otherwise the definition after sym
// heads the list. sym's body and params are the caller's to free.
void SHC_CDECL unlink_macro_sym(shcfrt_macro *sym);

// Take bucket off its slot's chain, wherever it stands in it, and push it on
// g_bucket_free_list. The bucket's name_ptr is freed, and its sym_list is
// left as it is. When bucket heads its slot, the bucket after it gets
// flag_08 rather than is_head.
void SHC_CDECL unlink_sym_bucket(shcfrt_symbol_bucket *bucket);

// Report message code at the current file and line, and end the run.
void SHC_CDECL fatal_macro_error(int code);

// Copy the character that src starts, get_mb_char_bytes(*src) bytes, to
// dst. No NUL follows the copy.
void SHC_CDECL copy_mb_char(char *dst, const char *src);

// emit_source_listing_line's mode for a line that a false conditional
// skips.
#define SHCFRT_MARK_SKIPPED 2
// The listing column where a source line's text starts.
#define SHCFRT_LIST_TEXT_COLUMN 26

// Add len bytes of buf to the listing's line, and list it once it ends in a
// newline. The line takes its first nonzero line_no and its last piece's
// list_no. Mode 1 marks it E, for macro expansion, and SHCFRT_MARK_SKIPPED
// X. Mode 0 keeps an earlier piece's mark, and a len of 0 still sets the
// mode and line_no. Nothing is listed unless list_enabled is 1, nor an
// included file's line without -show=include or -show=object. A line too
// long for g_lst_line_buf reports SHCFRT_MSG_LINE_TOO_LONG and is listed cut,
// and a failed write reports SHC_MSG_WRITE_FAILED. Either ends the run.
void SHC_CDECL emit_source_listing_line(const char *buf, int len,
                                        int line_no, int mode,
                                        int list_no);

// Write the file name in path, the part after its last \, / or :, to
// out_buf[0..width). A shorter name has spaces before it, and a longer one is
// cut to its first width bytes. out_buf gets no NUL. A null path reports
// message 4429 and ends the run.
void SHC_CDECL format_padded_filename(const char *path,
                                      char *out_buf, int width);

// Pad the current page out and begin the next. Each page opens with its
// title and the column ruler, and on the first page the header comes between
// them. g_list_line_no counts the new page's lines from 1.
void SHC_CDECL start_listing_page(void);

// Write page g_list_page_no's title line and a blank line. A title line over
// 133 bytes reports message 4428 and ends the run.
void SHC_CDECL write_listing_title_line(void);

// Write the banner, then FILE NAME: and the source file's name, then a blank
// line. With a list_width, the name breaks into rows that fit it beside the
// label, and each later row starts with spaces as wide as the label.
void SHC_CDECL write_listing_header(void);

// Write the first list_width bytes of the column ruler, and a newline. A
// list_width of 0 writes all 132 bytes.
void SHC_CDECL write_listing_col_banner(void);

// Write val in decimal to buf, right-aligned in width columns, and a NUL. A
// value with more digits takes more columns. format_uint_padded_trunc
// writes only the last width digits of its unsigned val.
void SHC_CDECL format_int_padded(int val, char *buf,
                                 int width);
void SHC_CDECL format_uint_padded_trunc(unsigned int val,
                                        char *dst, int width);

// Reverse s in place.
void SHC_CDECL reverse_string(char *s);

// Return the length of s.
int SHC_CDECL c_strlen_local(const char *s);

// Pad the current page with newlines through line list_length. Nothing is
// written before the first page, or under -show=object, which starts no
// pages.
void SHC_CDECL flush_listing_page(void);

// Return the spaces from column col of a listing row to its next tab stop.
// Columns count from 0. A row's text starts at SHCFRT_LIST_TEXT_COLUMN, and
// its tab stops lie every 8 columns from there.
int SHC_CDECL calc_tab_spaces(int col);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcfrt_predefined_macro) == 0x10 &&
                      sizeof(shcfrt_hide_entry) == 0x14 &&
                      SHC_OFFSETOF(shcfrt_hide_entry, buffer) == 0x10 &&
                      sizeof(shcfrt_macro_argument) == 0x18 &&
                      SHC_OFFSETOF(shcfrt_macro_argument, expanded) == 0x0c &&
                      SHC_OFFSETOF(shcfrt_macro_argument, raw) == 0x10 &&
                      sizeof(shcfrt_if_entry) == 0x08 &&
                      SHC_OFFSETOF(shcfrt_if_entry, op) == 0x04,
                  shcfrt_macro_layout);
#endif

#endif // SHCFRT_MACRO_H
