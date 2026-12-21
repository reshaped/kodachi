// Steps the directives and macro calls share: reading the next token that is
// not a blank, reporting at the reader's line, finishing a directive and
// keeping lists in order.
#ifndef SHCPREP_SCAN_H
#define SHCPREP_SCAN_H

#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_output.h"
#include "shcprep_source.h"
#include "shcprep_token.h"

// A newline is a token of its own, so none of these reads past the line.
#define READ_NONBLANK(pos, token, lookup, form)                                \
    do {                                                                       \
        (pos) = scan_token((pos), &(token), (lookup), (form));                 \
        while ((token).sidc == SHCPREP_SPACE) {                                \
            (pos) = scan_token((pos), &(token), (lookup), (form));             \
        }                                                                      \
    } while (0)

// READ_RAW leaves a macro's name an identifier. The other two mark it as a
// macro, and READ_VALUE also decodes constants.
#define READ_RAW(token)                                                        \
    READ_NONBLANK(g_line_ptr, token, SHCPREP_NO_MACROS, SHCPREP_SCAN_SPELLING)
#define READ_SPELLING(token)                                                   \
    READ_NONBLANK(g_line_ptr, token, SHCPREP_FIND_MACROS, SHCPREP_SCAN_SPELLING)
#define READ_VALUE(token)                                                      \
    READ_NONBLANK(g_line_ptr, token, SHCPREP_FIND_MACROS, SHCPREP_SCAN_VALUE)

// Take the next token even if it is a blank.
#define SCAN(token, lookup)                                                    \
    (g_line_ptr =                                                              \
         scan_token(g_line_ptr, &(token), (lookup), SHCPREP_SCAN_SPELLING))

// Report at the line the source reader is on, ahead of any current token.
#define REPORT_LINE(code, text)                                                \
    emit_diag_by_file_name(g_cur_file_ctx->file_node->name,                    \
                           g_cur_file_ctx->line_no, (code), (text))

// A name is an identifier, whether or not it is also a macro.
#define IS_NAME(token)                                                         \
    ((token).varc == SHCPREP_WORD_IDENT || (token).varc == SHCPREP_WORD_MACRO)

// A failed allocation in a directive still lists or echoes its line.
#define CHECK_SPACE(ptr)                                                       \
    do {                                                                       \
        if ((ptr) == 0) {                                                      \
            REPORT(SHC_MSG_MEMORY_OVERFLOW);                                   \
            abort_listing_line(SHC_STAGE_STATUS_FATAL);                        \
        }                                                                      \
    } while (0)

// A rejected string cannot join the next literal the lexer reads.
#define DISCARD_STRING(token)                                                  \
    do {                                                                       \
        if ((token).conc == SHCPREP_CONST_STRING) {                            \
            g_str_concat_open = 0;                                             \
        }                                                                      \
    } while (0)

// A size, tn or sp option expands into a buffer, which is scanned again. A
// space after each token of a macro keeps it from joining the next one.
#define COPY_OPTION_TOKEN(out, token)                                          \
    do {                                                                       \
        if ((token).varc == SHCPREP_WORD_MACRO) {                              \
            copy_dwords(&(token), g_macro_tok, sizeof(token) / 4);             \
            while (!expand_macro_token(SHCPREP_EXPAND_DIRECTIVE)) {            \
                stock_strncpy((out), g_macro_tok->text, g_macro_tok->len);     \
                (out) += g_macro_tok->len;                                     \
                *(out)++ = ' ';                                                \
            }                                                                  \
        } else if ((token).sidc == SHCPREP_SPACE) {                            \
            *(out)++ = ' ';                                                    \
        } else {                                                               \
            stock_strncpy((out), (token).text, (token).len);                   \
            (out) += (token).len;                                              \
        }                                                                      \
        g_line_ptr = scan_token(g_line_ptr, &(token), SHCPREP_FIND_MACROS,     \
                                SHCPREP_SCAN_SPELLING);                        \
    } while (0)
#define READ_OPTION(pos, token)                                                \
    READ_NONBLANK(pos, token, SHCPREP_FIND_MACROS, SHCPREP_SCAN_SPELLING)

// Finish a directive. The preprocessed text gets the line as written, or a
// blank one to keep the line count.
#define ECHO_AND_ADVANCE()                                                     \
    do {                                                                       \
        if (g_cmn_info->cpp_info->preprocessor == 1) {                         \
            emit_pp_raw_line(g_cur_line_buf, (int)strlen(g_cur_line_buf), 0,   \
                             SHCPREP_PP_TEXT);                                 \
        }                                                                      \
        g_line_read_status = flush_listing_and_read_line();                    \
    } while (0)

// This is blank_and_advance's body. The originals' conditional handlers
// repeat it inline, and only the null directive calls the function.
#define BLANK_AND_ADVANCE()                                                    \
    do {                                                                       \
        if (g_cmn_info->cpp_info->preprocessor == 1) {                         \
            emit_pp_raw_line(g_str_directive_newline, 1, 0,                    \
                             SHCPREP_PP_BLANK_LINE);                           \
        }                                                                      \
        g_line_read_status = flush_listing_and_read_line();                    \
    } while (0)

// last is the list's final entry, or zero for an empty list. A pragma's
// writer starts after it, at the entries this directive added.
#define FIND_LAST(last, head)                                                  \
    do {                                                                       \
        if ((head) == 0) {                                                     \
            (last) = 0;                                                        \
        } else {                                                               \
            (last) = (head);                                                   \
            while ((last)->next) {                                             \
                (last) = (last)->next;                                         \
            }                                                                  \
        }                                                                      \
    } while (0)
#define APPEND_ENTRY(head, last, entry)                                        \
    do {                                                                       \
        if ((head) == 0) {                                                     \
            (head) = (entry);                                                  \
        } else {                                                               \
            (last) = (head);                                                   \
            while ((last)->next) {                                             \
                (last) = (last)->next;                                         \
            }                                                                  \
            (last)->next = (entry);                                            \
        }                                                                      \
    } while (0)

#endif // SHCPREP_SCAN_H
