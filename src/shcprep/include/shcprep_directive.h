// Preprocessing directives and the conditional groups they select: the
// dispatch, #line, the short directives and the step to the next line
// (directive/directives.c), the conditionals (directive/conditionals.c),
// #define (directive/define.c) and #include (directive/include.c).
#ifndef SHCPREP_DIRECTIVE_H
#define SHCPREP_DIRECTIVE_H

#include "shcprep_token.h"

// R28 keeps a directive's scratch line on the stack. Every other
// release allocates it on entry and frees it on return. Failure here
// reports the current token's position and calls finish_and_exit.
// SHCPREP_ACQUIRE_LINE reads the lvalue after assigning it.
#if SHC_RELEASE == 5028
#define SHCPREP_LINE_BUFFER(name) char name[SHCPREP_LINE_ROOM]
#define SHCPREP_ACQUIRE_LINE(line) ((void)0)
#define SHCPREP_RELEASE_LINE(line) ((void)0)
#else
#define SHCPREP_LINE_BUFFER(name) char *name
#define SHCPREP_ACQUIRE_LINE(line)                                             \
    do {                                                                       \
        (line) = stock_malloc(SHCPREP_LINE_ROOM);                              \
        if ((line) == 0) {                                                     \
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,       \
                                 SHC_MSG_MEMORY_OVERFLOW, 0);                  \
            finish_and_exit(SHC_STAGE_STATUS_FATAL);                           \
        }                                                                      \
    } while (0)
#define SHCPREP_RELEASE_LINE(line) stock_free(line)
#endif

// List the current line in an expansion listing. Otherwise echo it
// for text output. Advance g_cur_line_buf to its end and pass the
// stage status to finish_and_exit.
void SHC_CDECL abort_listing_line(int status);

// #include and #line keep at most this many bytes of a file name, excluding
// the delimiters and the terminating NUL.
#if SHC_RELEASE >= 5101
#define SHCPREP_FILE_NAME_LIMIT 251
#else
#define SHCPREP_FILE_NAME_LIMIT 128
#endif

// Each open #if, #ifdef or #ifndef has one entry, even in skipped text.
// g_cond_sp points to the innermost entry and is null outside a
// conditional. An attempt to open one more at the limit reports
// SHCPREP_MSG_CONDITIONAL_DEPTH and ends the run.
#define SHCPREP_COND_LIMIT 32
extern short g_cond_stack[SHCPREP_COND_LIMIT];
extern short *g_cond_sp;

// A value of 1 marks skipped lines in the listing. Only the six
// conditional directives take effect while skipping.
extern unsigned char g_cond_skip_state;

// Directive handlers and skip_to_next_line pass this with
// SHCPREP_PP_BLANK_LINE. That mode ignores it and writes
// g_str_pp_newline.
extern char g_str_directive_newline[];

// Enter with g_line_ptr just past the '#' found by refill_input_line.
// Process consecutive directives and pass over the groups they exclude.
// Return 0 with g_line_ptr at the next ordinary line, or -1 at the end
// of input. The end of input clears the skip flag but leaves any open
// conditional on the stack for report_open_conditional.
int SHC_CDECL process_directive_line(void);

// Each directive handler starts with g_line_ptr past the directive name.
// It reads ahead and leaves refill_input_line's result in g_line_read_status.
// A directive gives 1, an ordinary line 0 and the end of input -1.
// Allocation failure reports SHC_MSG_MEMORY_OVERFLOW and ends the run.

// Inside skipped text, #if, #ifdef and #ifndef each push a conditional
// without reading the operand. No group in that conditional can be taken.
// Otherwise #if takes the first group for a nonzero result. A failed
// evaluation leaves the conditional open with no group selected.
void SHC_CDECL handle_if_directive(void);

// Select the first group if the name denotes a defined macro. A cleared
// symbol counts as undefined. Outside skipped text, a malformed #ifdef
// reports SHCPREP_MSG_SYNTAX and leaves the stack unchanged. The
// browser records a use only for a defined macro.
void SHC_CDECL handle_ifdef_directive(void);

// Apply the same name, syntax and browser rules as #ifdef, but select
// the first group if the name is undefined.
void SHC_CDECL handle_ifndef_directive(void);

// Evaluate #elif only if the enclosing group is active and no earlier
// group was taken. A nonzero result takes this group. An #elif outside a
// conditional or after #else reports SHCPREP_MSG_UNEXPECTED_ELIF. A
// conditional nested in skipped text ignores even an #elif after #else.
void SHC_CDECL handle_elif_directive(void);

// Take the remaining group if none was taken and the enclosing group is
// active. An unmatched #else reports SHCPREP_MSG_UNEXPECTED_ELSE.
// Inside a conditional, trailing tokens report SHCPREP_MSG_SYNTAX and
// leave the group unchanged. Otherwise a repeated #else reports
// SHCPREP_MSG_UNEXPECTED_ELSE unless the conditional is nested in
// skipped text.
void SHC_CDECL handle_else_directive(void);

// Close the innermost conditional and resume its enclosing group, which
// can itself be skipped. An unmatched #endif reports
// SHCPREP_MSG_UNEXPECTED_ENDIF. Trailing tokens on a matched #endif
// report SHCPREP_MSG_SYNTAX and leave the conditional open.
void SHC_CDECL handle_endif_directive(void);

// Report SHCPREP_MSG_OPEN_CONDITIONAL at file_id and line if a
// conditional remains open.
void SHC_CDECL report_open_conditional(int file_id, int line);

// Install a macro with its parameters and unexpanded replacement list.
// Only a '(' touching the name starts a parameter list. The body keeps
// one space between tokens separated by white space and none at either
// end. A nonempty body ends in a newline that body_len excludes. An
// empty function-like macro still requires a call.
//
// A replacement list may not begin with ##, nor end with # or ##. Each #
// must precede a parameter's name. A syntax error reported as
// SHCPREP_MSG_SYNTAX leaves no new definition. A missing comma reports
// SHCPREP_MSG_MISSING_COMMA and can leave the macro installed but the
// directive in the text output. Duplicate parameters report
// SHCPREP_MSG_DUPLICATE_PARAMETER and stay in the list. More than
// SHCPREP_MACRO_PARAM_LIMIT parameters report
// SHCPREP_MSG_TOO_MANY_PARAMS and end the run. Defining the operator
// 'defined' reports SHCPREP_MSG_RESERVED_MACRO. An existing macro goes
// to check_macro_redefinition.
void SHC_CDECL handle_define_directive(void);

// Compare the rest of the #define at g_line_ptr with name_tok's macro.
// The first definition chooses the grammar and survives the comparison.
// Thus "A (x) x" accepts "A(x) x" as the same object-like definition.
// In reverse order the space before '(' violates the function-like form.
// Parameter names must agree in order and spelling. Compare replacement
// lists after reducing white space as for a new definition.
//
// A predefined macro reports SHCPREP_MSG_RESERVED_MACRO. Return 1 only
// for it, so the caller echoes the directive. A mismatch reports
// SHCPREP_MSG_REDEFINITION, omits the browser record and returns 0,
// leaving a blank line. A match also returns 0. A cleared binding is
// unlinked without installing a replacement. A macro name longer than
// SHCPREP_MACRO_NAME_LIMIT reports SHCPREP_MSG_IDENTIFIER_TRUNCATED
// even on a match.
int SHC_CDECL check_macro_redefinition(shcprep_token *name_tok);

// Remove the named macro and record the removal for the browser. Free
// its body and parameter nodes. The parameter names remain allocated.
// Ignore names without macros. A predefined name or 'defined' reports
// SHCPREP_MSG_RESERVED_MACRO. Bad syntax reports SHCPREP_MSG_SYNTAX.
// Both leave the binding intact.
//
// R26 and R28 borrow the bucket's spelling for the browser record.
// Unlinking the last symbol frees it. The original writes the record
// after unlinking. The native build writes it first. From R31 on the
// record has its own copy, which only the native build frees.
void SHC_CDECL handle_undef_directive(void);

// Open the header and process its leading directives. A macro can supply
// the name. Expand macros after a literal name. Only white space may
// remain.
//
// Missing names or extra text report SHCPREP_MSG_SYNTAX and open
// nothing. A missing closing quote reports SHCPREP_MSG_UNCLOSED_FILE_NAME.
// A missing '>' reports SHCPREP_MSG_MISSING_ANGLE. Either still permits
// the search. Names over SHCPREP_FILE_NAME_LIMIT report
// SHCPREP_MSG_FILE_NAME_TRUNCATED and the search uses the prefix.
//
// Try an absolute name once. For a relative quoted name, first try the
// main source's directory under -chgincpath, otherwise the working
// directory. If that fails, or the name is in angle brackets, try the
// request's include directories in order. If no file opens, report
// SHCPREP_MSG_INCLUDE_FAILED and continue in the including file.
void SHC_CDECL handle_include_directive(void);

// Report SHCPREP_MSG_ERROR_DIRECTIVE with the unexpanded text after
// #error. Keep literal spellings and reduce each run of white space
// between tokens to one space. End of input before the newline gives
// SHCPREP_MSG_SYNTAX instead.
void SHC_CDECL handle_error_directive(void);

#define SHCPREP_LINE_NUMBER_LIMIT 32767

// Give the next line its number and, optionally, a quoted file name.
// Expand from the first macro. The integer must have no leading zero and
// its low 32 bits, taken as signed, must be in
// 1..SHCPREP_LINE_NUMBER_LIMIT. Zero reports SHCPREP_MSG_LINE_RANGE.
// So does a number above the limit if it has no leading zero. Other bad
// syntax reports SHCPREP_MSG_SYNTAX. Neither error changes the line
// number or file name.
//
// A file name keeps its escapes as written. An unclosed name still takes
// effect after SHCPREP_MSG_UNCLOSED_FILE_NAME. A long name takes effect
// after SHCPREP_MSG_FILE_NAME_TRUNCATED with only its first
// SHCPREP_FILE_NAME_LIMIT bytes between the quotes. An expansion
// listing uses the old location. Otherwise text output echoes the
// directive and drops deferred newlines.
//
// The expanded text must fit in SHCPREP_LINE_ROOM bytes with a space after
// each macro token, a newline and a NUL.
void SHC_CDECL handle_line_directive(void);

// Expand tok and the rest of its line for #line. g_line_ptr starts just
// past tok. The scan overwrites tok with the newline or end of input.
// Return buf. The caller must provide room for the expanded text, a
// newline and a NUL.
//
// Each white-space token contributes a space, even a comment between
// blanks. Each expansion token gets a space after it. At the end of an
// expansion the last byte in buf is dropped if one exists. An empty
// expansion can therefore remove a preceding name's closing quote.
char *SHC_CDECL expand_directive_tokens_to_buf(shcprep_token *tok,
                                               char *buf);

// List the current line if requested, marked skipped while
// g_cond_skip_state is 1. Then read the next line. Return
// refill_input_line's result: 1 at a directive, 0 at any other line and
// -1 at final EOF. g_line_read_status keeps a copy.
int SHC_CDECL flush_listing_and_read_line(void);

// Emit a newline in place of the directive when text output is on.
// Then call flush_listing_and_read_line to list it and read ahead.
void SHC_CDECL blank_and_advance(void);

// Advance to the next directive or end of input. List the current line
// with its old skip flag and mark each intervening line skipped. Without
// a listing, text output gets a newline for each line passed. Leave
// g_cond_skip_state set and g_line_read_status at 1 or -1.
void SHC_CDECL skip_to_next_line(void);

#endif // SHCPREP_DIRECTIVE_H
