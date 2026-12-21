// Macros: the table they share with the keywords (macro/symbols.c), the
// predefined macros (macro/predefined.c), expansion (macro/expand.c), a
// function-like macro's call (macro/calls.c) with its arguments
// (macro/arguments.c) and replacement list (macro/function_macros.c), and
// the parameter search of #define (directive/define.c). An expansion
// rescans its replacement with the remaining input. One macro can
// supply the name of a function-like macro while the source line
// supplies the arguments.
#ifndef SHCPREP_MACRO_H
#define SHCPREP_MACRO_H

#include "shcprep_token.h"

// A new symbol goes ahead of older ones of its kind.
extern shcprep_symbol_bucket *g_sym_hash_table[SHCPREP_HASH_SLOTS];
extern shcprep_symbol_bucket *g_bucket_free_list;
extern shcprep_symbol *g_macro_free_list;
// The next unused keyword slot. Keywords stay in the table for the run.
extern shcprep_keyword_slot *g_kw_pool_ptr;

// Both insertion and lookup set g_cur_bucket. Only insertion sets
// g_cur_sym and only lookup sets g_found_sym.
extern shcprep_symbol_bucket *g_cur_bucket;
extern shcprep_symbol *g_cur_sym;
extern shcprep_symbol *g_found_sym;

// With SHCPREP_DEBUG_NEW_MACRO, insert_symbol prints the new macro's
// address and the request's symbol count.
extern char g_fmt_new_macro_ptr[];
extern char g_fmt_symtab_no[];

// Return the slot for the len bytes at name. The hash weights each
// signed byte by its position, counting from 1.
int SHC_CDECL hash_identifier(const char *name, int len);

// Insert the len bytes at name in the slot hash_identifier gave them.
// A new bucket takes ownership of name. If the spelling already has a
// bucket, the caller keeps name. Return the new symbol in g_cur_sym,
// with only its links, head flag and kind filled in. The caller supplies
// the definition or keyword fields. Pass 0 for unused.
//
// Exhausting a pool of buckets or macros requests another. A failed
// refill calls fatal_macro_error with SHC_MSG_MEMORY_OVERFLOW. A kind
// other than SHCPREP_SYM_MACRO or SHCPREP_SYM_KEYWORD ends the run with
// SHCPREP_MSG_BAD_INSERT_KIND.
shcprep_symbol *SHC_CDECL insert_symbol(int hash, int kind,
                                        char *name, int len,
                                        int unused);

// Find the len bytes at name in the slot hash_identifier gave them.
// Return the first symbol whose kind is in mask, or null, and leave
// that result in g_found_sym. SHCPREP_SYM_BOTH finds even an empty macro
// ahead of a keyword. SHCPREP_SYM_KEYWORD can still find the keyword.
// g_cur_bucket is null only if the spelling is absent. An unknown kind
// in the list reports SHCPREP_MSG_BAD_LOOKUP_KIND and ends the run.
// Pass 0 for unused.
shcprep_symbol *SHC_CDECL lookup_symbol(int hash, int mask,
                                        const char *name, int len,
                                        int unused);

// Refill g_bucket_free_list when empty. It stays null on failure.
void SHC_CDECL alloc_bucket_pool(void);

// Refill g_macro_free_list when empty. It stays null on failure.
void SHC_CDECL alloc_macro_pool(void);

// Return the first macro in its bucket to g_macro_free_list. The caller
// disposes of its body and parameters. The next symbol inherits the name.
// With no successor, the name is freed, invalidating any token or browser
// record that still points to it.
void SHC_CDECL unlink_macro_sym(shcprep_symbol *macro);

// Remove bucket through prev_or_slot, free its name and return the bucket
// to g_bucket_free_list. The successor can become the head with is_head
// still clear.
void SHC_CDECL unlink_sym_bucket(shcprep_symbol_bucket *bucket);

// Report code at the current file and line and end the run with
// SHC_STAGE_STATUS_FATAL. Before init_source_file sets g_cur_file_ctx,
// the report itself faults. handle_fatal_signal then ends the run with
// SHC_STAGE_STATUS_FATAL_SIGNAL.
void SHC_CDECL fatal_macro_error(int code);

// A predefined macro's body points into this table. len excludes the
// NUL. __STDC__ ends the five entries common to C and C++.
typedef struct shcprep_predefined_macro {
    int len;
    char name[12];
} shcprep_predefined_macro;

#define SHCPREP_PREDEF_LINE 0
#define SHCPREP_PREDEF_FILE 1
#define SHCPREP_PREDEF_TIME 2
#define SHCPREP_PREDEF_DATE 3
#define SHCPREP_PREDEF_STDC 4
#define SHCPREP_PREDEF_CPLUSPLUS 5
#define SHCPREP_PREDEF_COUNT 6

extern shcprep_predefined_macro g_predef_macros[SHCPREP_PREDEF_COUNT];

// Point g_macro_tok at g_macro_exp_tok_buf and install the predefined
// macros. R26 and R28 install all six names. From R31 on only C++
// gets __cplusplus.
//
// Then apply the request's macro options in order. NAME and NAME= have
// empty replacements. NAME=VALUE defines an object-like macro. Only the
// first SHCPREP_MACRO_NAME_LIMIT bytes of NAME count. Skip an empty name.
// A predefined name or 'defined' reports SHCPREP_MSG_RESERVED_MACRO and
// is skipped. If the request contains both A=1 and A=2 in that order, A
// gives 2 until #undef A exposes the first definition. The browser gets
// just the last definition of each name.
//
// Failure to allocate a replacement or browser node reports
// SHC_MSG_MEMORY_OVERFLOW and ends the run. A failed name copy or pool
// refill reaches fatal_macro_error before a source file is open.
void SHC_CDECL init_predefined_macros(void);

// A command-line definition keeps its first place in this list and
// its most recent symbol. The symbol retains the replacement text.
typedef struct shcprep_predef_xref {
    struct shcprep_predef_xref *next;
    short name_len;
    char *name;
    const shcprep_symbol *sym;
} shcprep_predef_xref;

// Return the first entry for the len bytes of name, or null.
shcprep_predef_xref *SHC_CDECL find_predef_xref_node(
    shcprep_predef_xref *head, int len, const char *name);

// Write one cross-reference record per entry and free the list nodes.
// The names and symbols survive the call.
void SHC_CDECL emit_predef_macro_xrefs(shcprep_predef_xref *node);

// Write __LINE__ as five columns, right-aligned and padded with spaces.
// Leave room for the whole decimal number and a NUL. A wider number is
// written in full before the NUL at dst[5] cuts it to five digits.
void SHC_CDECL format_line_macro(char *dst);

// Write __FILE__ as the current file name in double quotes with each
// backslash doubled. Terminate the result with a NUL.
void SHC_CDECL format_file_macro(char *dst);

// Write __TIME__ from the request as "hh:mm:ss", including the quotes
// and a trailing NUL.
void SHC_CDECL format_time_macro(char *dst);

// Write __DATE__ from the request as "Mmm dd yyyy", including the quotes
// and a trailing NUL. A day below ten keeps its leading space.
void SHC_CDECL format_date_macro(char *dst);

// Write the digit 1 and a NUL for __STDC__.
void SHC_CDECL format_stdc_macro(char *dst);

// Write the digit 1 and a NUL for __cplusplus.
void SHC_CDECL format_cplusplus_macro(char *dst);

// A rescan buffer ends its text with a newline at SHCPREP_EXP_TEXT_MAX.
// Argument strings in a collector's buffer end in NULs instead.
#define SHCPREP_EXP_TEXT_MAX 0x10001
#define SHCPREP_EXP_BUF_SIZE (SHCPREP_EXP_TEXT_MAX + 2)

// R28 keeps a rescan buffer on the stack. Every other release allocates it
// on entry, or reports SHC_MSG_MEMORY_OVERFLOW at the current token and
// ends the run, and frees it on return. SHCPREP_ACQUIRE_EXP reads its
// lvalue after assigning it.
#if SHC_RELEASE == 5028
#define SHCPREP_EXP_BUFFER(name) char name[SHCPREP_EXP_BUF_SIZE]
#define SHCPREP_ACQUIRE_EXP(buffer) ((void)0)
#define SHCPREP_RELEASE_EXP(buffer) ((void)0)
#else
#define SHCPREP_EXP_BUFFER(name) char *name
#define SHCPREP_ACQUIRE_EXP(buffer)                                            \
    do {                                                                       \
        (buffer) = stock_malloc(SHCPREP_EXP_BUF_SIZE);                         \
        if ((buffer) == 0) {                                                   \
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,       \
                                 SHC_MSG_MEMORY_OVERFLOW, 0);                  \
            finish_and_exit(SHC_STAGE_STATUS_FATAL);                           \
        }                                                                      \
    } while (0)
#define SHCPREP_RELEASE_EXP(buffer) stock_free(buffer)
#endif

// The expansion buffers' size, 4 bytes smaller in the Windows build from
// R04 on than in the earlier releases and the native build.
#if SHC_VC6
#define SHCPREP_EXP_WORK_SIZE 0x10004
#else
#define SHCPREP_EXP_WORK_SIZE 0x10008
#endif

// g_macro_tok points to the same record for the name and its expansion.
extern shcprep_token g_macro_exp_tok_buf;
extern shcprep_token *g_macro_tok;
extern unsigned char g_in_macro_expansion;
// A directive confines the expansion to one logical line.
extern int g_exp_one_line;
// The listing marks a replacement with E. A function name alone on
// its line can also get that mark after lookahead crosses a newline.
extern int g_exp_list_mark;
// A directive's newline cut off an open argument list.
extern int g_arg_eof_abort_flag;
// The last call of expand_func_macro left the name unexpanded.
extern short g_func_macro_unexpanded;
// A new outer expansion clears this. Once set it stops line refills
// through read_next_macro_line.
extern unsigned char g_line_overflow_flag;

// g_exp_buf_ptr starts the unread part of the outer expansion. The
// replacement ends where g_macro_span locates the copy of the input.
extern char g_exp_pool_buf[0x10004];
extern char *g_exp_buf_ptr;
extern shcprep_macro_span g_macro_span_obj;
extern shcprep_macro_span *g_macro_span;
// The input line's end after the first fetch. No code reads it.
extern char *g_exp_end_ptr;

// The two tokens trade places on each fetch. The lookahead tells the
// listing whether a space follows the token about to be handed out.
extern shcprep_token g_exp_tok_a;
extern shcprep_token g_exp_tok_b;
extern shcprep_token *g_exp_prev_tok;
extern shcprep_token *g_exp_cur_tok;
extern int g_exp_space_flag;
// The spelling being handed out and the spelling saved for next time.
// Scanning an identifier can overwrite the scanner's copy of either.
extern char g_exp_work_buf[SHCPREP_EXP_WORK_SIZE];
extern char g_exp_tok_copy_buf[SHCPREP_EXP_WORK_SIZE];

#define SHCPREP_EXPAND_TEXT 0
#define SHCPREP_EXPAND_DIRECTIVE 1

// Start with g_line_ptr just past the name in g_macro_tok. Pass
// SHCPREP_EXPAND_TEXT for program text or SHCPREP_EXPAND_DIRECTIVE for
// a directive throughout the expansion. Return 0 for each token in
// g_macro_tok. Consume its text before the next call. The listing or
// preprocessed output receives each spelling as it goes. In program
// text those outputs use the operator spelling of a digraph or operator
// word, even a macro name spelled as an operator word.
//
// Return -1 at the end, immediately for an empty replacement. g_line_ptr
// then resumes the source, g_in_macro_expansion is clear and the hidden
// names are freed. With the browser on, write and free the queued uses.
int SHC_CDECL expand_macro_token(int mode);

// Fetch a token into tok, expanding names in the outer buffer as needed.
// The first scan skips spaces and end markers and records the gap in
// g_exp_space_flag. After replacing a name, skip just one such token
// without setting the flag. A second separator can reach tok. An end
// marker there keeps its kind but its two bytes become spaces.
//
// A call can consume arguments from the copied input. At the boundary
// with the remaining input, return the buffer's newline in tok.
// Allocation failure reports SHC_MSG_MEMORY_OVERFLOW and ends the run.
void SHC_CDECL fetch_next_macro_tok(shcprep_token *tok);

// Copy text before g_exp_buf_ptr, replacing the NUL with a space.
// Move g_exp_buf_ptr to the copy. If a call consumed copied input,
// advance the active span by the same distance and give the
// replacement the call's column.
// The first push activates the span with its original column. With too
// little room, report SHCPREP_MSG_MACRO_OVERFLOW and set
// g_line_overflow_flag. The span can have moved even though
// g_exp_buf_ptr stays put.
void SHC_CDECL push_macro_arg_to_buf(const char *text,
                                     unsigned short invocation_col);

// A hide marker follows a name that must survive the next scan. An end
// marker separates a nested replacement from the caller's unread text.
#define SHCPREP_HIDE_MARK_LEAD 0xff
#define SHCPREP_END_MARK_LEAD 0xfe
#define SHCPREP_MARK_TRAIL 0x7f
#define SHCPREP_MARK_LEN 2

// Both tests read p[0]. Only a matching first byte requires a readable
// p[1]. Pass a pointer expression with no side effects.
#define SHCPREP_IS_HIDE_MARKER(p)                                              \
    ((unsigned char)(p)[0] == SHCPREP_HIDE_MARK_LEAD &&                        \
     (p)[1] == SHCPREP_MARK_TRAIL)
#define SHCPREP_IS_END_MARKER(p)                                               \
    ((unsigned char)(p)[0] == SHCPREP_END_MARK_LEAD &&                         \
     (p)[1] == SHCPREP_MARK_TRAIL)

extern char g_hide_marker[SHCPREP_MARK_LEN + 1];
extern char g_hide_marker_copy[SHCPREP_MARK_LEN + 1];
extern char g_macro_end_marker[SHCPREP_MARK_LEN + 1];
// Each hide marker the lexer recognizes spends one count. The first
// successful prepend enables end markers for the rest of the run.
// In comments, strings and header names, multibyte characters take
// precedence over both markers.
extern short g_hide_marker_cnt;
extern short g_end_markers_enabled;

// Put replacement before unread in buffer, replacing its NUL with the
// end marker. Set g_end_markers_enabled and return the start of the copy.
// With too little room, report SHCPREP_MSG_MACRO_OVERFLOW, set
// g_line_overflow_flag and return unread without writing.
char *SHC_CDECL prepend_macro_expansion(char *unread,
                                        const char *replacement,
                                        char *buffer);

// Each active rescan hides the name that produced its replacement.
// The entry owns name_len bytes without a NUL. end points just past the
// replacement in buffer.
typedef struct shcprep_hide_entry {
    int name_len;
    char *name;
    int depth;
    char *end;
    char *buffer;
} shcprep_hide_entry;

// A chain of replacements can fill the hide stack even at depth zero.
// Only calls still inside dispatch_macro_expand count toward depth.
#define SHCPREP_HIDE_LIMIT 32
#define SHCPREP_MACRO_DEPTH_LIMIT 32
extern shcprep_hide_entry g_hide_stack[SHCPREP_HIDE_LIMIT];
extern shcprep_hide_entry *g_hide_sp;
extern int g_macro_depth;

// Copy tok's name into the first free entry, g_hide_sp, at g_macro_depth
// and advance g_hide_sp. A full stack reports SHCPREP_MSG_MACRO_DEPTH.
// Allocation failure reports SHC_MSG_MEMORY_OVERFLOW. Either ends the
// run.
void SHC_CDECL push_macro_hide_entry(const shcprep_token *tok,
                                     char *end, char *buffer);

// An entry ends when the depth drops below its own or cursor passes
// its end in the same buffer. Equality keeps it hidden. Free the oldest
// finished entry's name and every name above it, then move g_hide_sp
// back to that entry.
void SHC_CDECL pop_finished_macros(char *cursor, char *buffer);

// Expand the macro tok names into out and terminate it with a NUL. scan
// points just past the name in buffer. Return where scanning resumes.
// Only argument substitution checks limit, the last byte for the NUL.
//
// Clear *unexpanded before the call. A hide marker or a name on the
// hide stack leaves the name intact and sets *expanded to 0. Skip the
// marker when present. Otherwise *expanded is 1, even for a function
// name with no following '('. That case sets *unexpanded as well. A
// cleared binding also gives *expanded 1 but just copies the name.
//
// With the browser on, queue each use after the uses in its arguments.
// For a use in replacement text, take the line from the last record
// before expanding the arguments. An unexpanded name gets no record.
// Nesting past SHCPREP_MACRO_DEPTH_LIMIT ends the run with
// SHCPREP_MSG_MACRO_DEPTH.
char *SHC_CDECL dispatch_macro_expand(char *scan, char *out,
                                      shcprep_token *tok,
                                      int *expanded, char *limit,
                                      char *buffer,
                                      short *unexpanded);

// Write def's replacement to out, joining tokens around ## without
// intervening space, then write a NUL. For a nonempty body, leave a
// newline at body[body_len]. This replaces a command-line value's NUL.
void SHC_CDECL expand_object_macro(char *out,
                                   shcprep_symbol *def);

// A definition can name this many parameters. A call can supply as
// many arguments, even when the definition names fewer.
#define SHCPREP_MACRO_PARAM_LIMIT 63

// Find tok's exact spelling in the list at head and return the node or
// null. #define cuts each name to SHCPREP_MACRO_NAME_LIMIT bytes before
// checking for a duplicate here.
shcprep_macro_param *SHC_CDECL find_macro_param_exact(
    shcprep_macro_param *head, const shcprep_token *tok);

// Return the first node in def's parameter list named by tok, or null.
// Compare only the first SHCPREP_MACRO_NAME_LIMIT bytes of the token.
shcprep_macro_param *SHC_CDECL find_macro_param(
    const shcprep_token *tok, const shcprep_symbol *def);

// Return 1 if the body uses param and every use has # or ## before it
// or ## after it, ignoring spaces. Return 0 for a plain use, an unused
// parameter or a null param.
short SHC_CDECL is_param_only_stringized_or_pasted(
    const shcprep_macro_param *param, const shcprep_symbol *def);

// The collector copies the definition and gives the copy its own params
// list. Each node starts an argument, so find_macro_param can search
// either list. The name belongs to the definition. Both NUL-terminated
// strings borrow space in the collector's buffers until substitution ends.
typedef struct shcprep_macro_argument {
    shcprep_macro_param param;
    char *exp_text;
    char *raw_text;
    // The collector allocates this word but never reads or writes it.
    int reserved_14;
} shcprep_macro_argument;

// Expand def starting at scan, just past its name in buffer. Pass the
// first symbol in the bucket so def->back.bucket supplies the name.
// Clear *unexpanded first. Return the position after the argument list.
// The result in out ends in a NUL. Only substitution checks limit, the
// last position for that NUL. g_func_macro_unexpanded takes *unexpanded.
//
// Skip end markers in the search for '('. Outside a directive, the
// search can cross lines. With no '(', copy the name, set *unexpanded
// and resume after the name, at a later line's first token or at the
// final newline.
//
// An empty list fits zero parameters or one. A wrong count reports
// SHCPREP_MSG_ARGUMENT_COUNT and still expands, supplying empty
// arguments for missing ones and dropping the extras. More than
// SHCPREP_MACRO_PARAM_LIMIT arguments report
// SHCPREP_MSG_TOO_MANY_PARAMS and end the run. Allocation failure ends
// it with SHC_MSG_MEMORY_OVERFLOW.
//
// An unclosed list reports SHCPREP_MSG_SYNTAX and gives an empty
// result. If a directive ended the list early, keep the name and '('
// instead and set *unexpanded. An argument overflow can leave the list
// open. A raw spelling that overflows at a line break gets only
// SHCPREP_MSG_SYNTAX. Most other overflows report
// SHCPREP_MSG_MACRO_OVERFLOW first.
char *SHC_CDECL expand_func_macro(char *scan, char *out,
                                  shcprep_symbol *def,
                                  char *limit, char *buffer,
                                  short *unexpanded);

// A nested expansion can consume text beyond the name in its caller's
// argument. g_macro_arg_src starts the part still to save, or is null
// outside a capture. g_macro_arg_out is the next free byte. The caller
// scans the saved text again without expanding names.
extern char g_macro_arg_buf[SHCPREP_EXP_WORK_SIZE];
extern char *g_macro_arg_src;
extern char *g_macro_arg_out;
// A block comment crossed a line here. The argument scanner can put the
// text after the comment before this newline in the expansion buffer.
extern char *g_comment_newline_ptr;
// Set to 1 at the start of an argument used only with # or ##.
extern short g_arg_unexpanded;

// Scan from pos in buffer into tok and return the position after it.
// Pass SHCPREP_FIND_MACROS in mode to recognize macros or
// SHCPREP_NO_MACROS to keep their spelling, and SHCPREP_SCAN_SPELLING
// in kw_suppress. With skip_space set, skip spaces and comments until
// the first other token, an error or the end of input. An unknown name
// borrows its text from the input and a macro from its bucket. A keyword
// can point into g_ident_buf until the next identifier scan.
//
// A block comment that crosses a line updates the token's file, source
// line and listing line in g_tok_file_id, g_tok_line_no and g_tok_list_no.
// During capture save the prefix and a space before resuming after the
// comment. In an expansion buffer copy the rest of the new line there,
// remap g_macro_span and resume at the copy. End of input inside the
// comment leaves tok->len zero and copies nothing. The expansion buffer
// then resumes at its newline.
//
// A prefix that will not fit reports SHCPREP_MSG_MACRO_OVERFLOW and
// sets *error and g_line_overflow_flag. Allocation failure reports
// SHC_MSG_MEMORY_OVERFLOW and ends the run.
char *SHC_CDECL scan_macro_arg_token(char *pos,
                                     shcprep_token *tok, int mode,
                                     int kw_suppress, char *buffer,
                                     int skip_space, int *error);

// While tok is a newline and g_line_overflow_flag is clear, start a new
// logical line. Return the position after the token left in tok, or null
// at end of input. Each line break goes to the expansion listing or
// preprocessed output. In an expansion buffer, map the copy of each new
// line through g_macro_span with its newline at SHCPREP_EXP_TEXT_MAX.
// During capture append each line's raw text and a space. Running out of
// capture space sets *error without a diagnostic here.
//
// Pass unexpanded to suppress macro lookup. With collect clear, pass
// null for the four argument cursors and limits. The scan skips spaces.
// With collect set, crossing one or more newlines adds a single space to
// each of *expanded and *raw through append_macro_arg_tok.
char *SHC_CDECL read_next_macro_line(char *pos, shcprep_token *tok, int collect,
                                     char **expanded, char **expanded_limit,
                                     char **raw, char **raw_limit, int *error,
                                     short unexpanded, char *buffer);

// Append tok to dst, using one space for a space or comment. Return the
// next free byte. A token that would pass limit, reserved for the NUL,
// reports SHCPREP_MSG_MACRO_OVERFLOW, sets *error and
// g_line_overflow_flag and returns dst. The two argument buffers share
// *error. If already set, nothing is appended. The native build returns
// dst then. The original falls through without returning a value.
char *SHC_CDECL append_macro_arg_tok(char *dst,
                                     const shcprep_token *tok,
                                     char *limit, int *error);

// Copy len bytes from src to dst and return len if used + len stays
// below SHCPREP_EXP_TEXT_MAX. Otherwise leave dst untouched, set *error
// and return 0 without a diagnostic.
int SHC_CDECL append_macro_chunk(char *dst, const char *src,
                                 int len, int *error,
                                 int used);

// Inside an argument, expand tok with scan just past its name in buffer.
// Rescan the result against the remaining input. Only a comma or closing
// parenthesis from that input can end the argument. Leave the delimiter
// for the caller. A hidden name goes to out with its hide marker.
//
// Start with g_macro_arg_src just past the name and g_macro_arg_out at
// the next free byte of g_macro_arg_buf. Allow room in out for the name,
// a hide marker and a NUL. Clear *error on entry. Restore g_macro_span
// adjusted for any input consumed. Return the resume position and store
// it in g_macro_arg_src. The captured spelling ends with a newline at
// g_macro_arg_out. Terminate out with a NUL by limit.
//
// Overflow while appending output or saving spelling in the rescan
// reports SHCPREP_MSG_MACRO_OVERFLOW, sets *error and
// g_line_overflow_flag and resumes at line end. A failed prepend also
// reports SHCPREP_MSG_MACRO_OVERFLOW and sets the flag but leaves
// *error alone. If the first name alone overflows out when left
// unexpanded, *error stays clear. Allocation failure reports
// SHC_MSG_MEMORY_OVERFLOW and ends the run.
//
// If capturing the first invocation would fill g_macro_arg_buf, report
// SHCPREP_MSG_MACRO_OVERFLOW, set both flags and return just past the
// invocation. This bypasses the rescan. The output gets no NUL or text.
// The span keeps tok's column. The capture cursors stay where dispatch
// left them, with a newline at g_macro_arg_out. Outside R28 the three
// allocated buffers are lost on this return.
char *SHC_CDECL expand_macro_arg_recursive(char *scan, char *out,
                                           shcprep_token *tok,
                                           char *limit,
                                           char *buffer,
                                           int *error);

// Write call's body to out, taking its params from the collector's list
// of shcprep_macro_argument records. The caller retains the list. Each use
// takes exp_text except at # and ##, which take raw_text. expanded is
// unused because the records already point into that buffer.
//
// # quotes the spelling, omits markers and collapses runs of spaces
// outside literals. It escapes quotes and backslashes in literals as
// copy_stringized_literal does. A missing parameter after # reports
// SHCPREP_MSG_EXPECTED_PARAMETER and ends the run.
//
// ## removes the spaces between its operands. When it joins two
// arguments into one name it drops their hide markers if the right
// argument begins with a letter or underscore. A digit on the right
// leaves the left marker in place. With a hidden A, 1 and C as
// arguments to x##y##z, the second paste goes back to A's marker and
// overwrites the 1. The result is AC. With a plain A the result is A1C.
//
// On overflow report SHCPREP_MSG_MACRO_OVERFLOW, set
// g_line_overflow_flag and stop. Terminate the result with a NUL by
// limit and add the number of surviving hide markers to
// g_hide_marker_cnt.
void SHC_CDECL substitute_macro_params(char *out,
                                       const shcprep_symbol *call,
                                       char *expanded,
                                       char *limit);

// src starts at the opening quote of a complete character or string
// literal. Return the number of bytes copy_stringized_literal writes,
// excluding its NUL. Set *consumed to the source length in bytes,
// including both quotes.
short SHC_CDECL measure_stringized_literal(const char *src,
                                           int quote,
                                           short *consumed);

// Copy the literal to dst as # spells it, escaping double quotes and
// backslashes. Copy a multibyte character whole, even when its second
// byte is a backslash. Append a NUL and return dst. Set *consumed as
// measure_stringized_literal does.
char *SHC_CDECL copy_stringized_literal(char *dst,
                                        const char *src, int quote,
                                        short *consumed);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcprep_predefined_macro) == 0x10 &&
                      sizeof(shcprep_hide_entry) == 0x14 &&
                      SHC_OFFSETOF(shcprep_hide_entry, buffer) == 0x10 &&
                      sizeof(shcprep_macro_argument) == 0x18 &&
                      SHC_OFFSETOF(shcprep_macro_argument, exp_text) == 0x0c &&
                      SHC_OFFSETOF(shcprep_macro_argument, raw_text) == 0x10,
                  shcprep_macro_layouts);
SHC_STATIC_ASSERT(sizeof(shcprep_predef_xref) == 0x10 &&
                      SHC_OFFSETOF(shcprep_predef_xref, name_len) == 0x04 &&
                      SHC_OFFSETOF(shcprep_predef_xref, name) == 0x08 &&
                      SHC_OFFSETOF(shcprep_predef_xref, sym) == 0x0c,
                  shcprep_predef_layout);
#endif

#endif // SHCPREP_MACRO_H
