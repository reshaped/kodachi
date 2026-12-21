// #include: the header's name, the search for it and its opening.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_io.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

#include <stddef.h>

void SHC_CDECL scan_include_header_name(char *pos)
{
    char *name;
    char *open;
    unsigned char saved;
    char close;
#if SHC_RELEASE >= 5031
    char *invalid;

    invalid = 0;
#endif
    g_lex_ptr = pos;
    do {
        g_rescan_flag = 0;
        advance_lex_char();
        while (*g_lex_ptr == ' ' || *g_lex_ptr == '\t' || *g_lex_ptr == '\v' ||
               *g_lex_ptr == '\f') {
            ++g_lex_ptr;
            advance_lex_char();
        }
        if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
            saved = g_scan_sub_mode;
            g_scan_sub_mode = SHCPREP_SCAN_SUBTOKEN;
            if (skip_comment() == -1) {
                g_rescan_flag = 0;
            } else {
                g_rescan_flag = 1;
            }
            g_scan_sub_mode = saved;
        } else if (*g_lex_ptr == '/' && g_lex_ptr[1] == '/') {
            saved = g_scan_sub_mode;
            g_scan_sub_mode = SHCPREP_SCAN_SUBTOKEN;
            if (skip_comment() == -1) {
                g_rescan_flag = 0;
            }
            g_scan_sub_mode = saved;
        }
    } while (g_rescan_flag == 1);

    g_inc_hdr_start = g_lex_ptr;
    if (*g_lex_ptr == '"' || *g_lex_ptr == '<') {
        close = (char)(*g_lex_ptr == '"' ? '"' : '>');
        open = g_lex_ptr;
        g_lex_mode = SHCPREP_LEX_HEADER_NAME;
        name = g_lex_ptr + 1;
        g_lex_ptr = name;
        advance_lex_char();
        while (*g_lex_ptr != close && *g_lex_ptr != '\n') {
            g_lex_ptr += get_mb_char_bytes(*g_lex_ptr);
            advance_lex_char();
        }
        g_lex_mode = 0;
        g_inc_hdr_end = g_lex_ptr;
        if (*g_lex_ptr == close) {
            g_inc_hdr_kind =
                (short)(close == '"' ? SHCPREP_HDR_QUOTED : SHCPREP_HDR_ANGLED);
#if SHC_RELEASE >= 5031
            if (!is_valid_dos_basename(name, (int)(g_lex_ptr - open) - 1,
                                       &invalid)) {
                g_lex_ptr = invalid;
#else
            if (!is_valid_dos_basename(name, (int)(g_lex_ptr - open) - 1)) {
#endif
#if defined(_MSC_VER)
                // Only this call pushes the opening delimiter's address.
                // The cdecl callee ignores it and consults g_lex_ptr.
                ((void(SHC_CDECL *)(char *))handle_mb_or_invalid_char)(open);
#else
                handle_mb_or_invalid_char();
#endif
            }
        } else {
            g_inc_hdr_kind = (short)(close == '"' ? -SHCPREP_HDR_QUOTED
                                                  : -SHCPREP_HDR_ANGLED);
        }
    } else {
        g_inc_hdr_end = g_lex_ptr;
        if (g_eof_flag == 1) {
            g_inc_hdr_kind = SHCPREP_HDR_EOF;
        } else {
            g_inc_hdr_kind = SHCPREP_HDR_NONE;
        }
    }
}

int SHC_CDECL open_include_file(char *path, int name_len)
{
    shc_file *fp;
    int status;

#if SHC_RELEASE >= 5103
    fp = stock_fopen(path, "rb");
#else
    fp = stock_fopen(path, "r");
#endif
    // On the return to a depth that closed an ancestor, pop_and_close_file
    // clears g_reopen_depth before the next open at that depth.
    if (g_reopen_depth != g_include_depth && fp != 0) {
        if (g_include_depth >= SHCPREP_CLOSE_DEPTH &&
            g_include_depth <= SHCPREP_MAX_DEPTH - 1) {
            if (g_include_depth >= SHCPREP_CLOSE_DEPTH + 1) {
                ++g_cur_reopen;
            }
            // The outer test makes this check redundant. VC4.1 builds R26 to
            // R03 only with both checks. Without this check, VC4.1 is 8 bytes
            // short. VC6 builds either way.
            if (g_reopen_depth != g_include_depth) {
                if (stock_fclose(g_cur_reopen->fp) != 0) {
                    REPORT_LINE(SHCPREP_MSG_SOURCE_CLOSE_FAILED, 0);
                    finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
                }
                g_reopen_depth = g_include_depth;
            }
        }
    }
    if (fp == 0) {
        return 1;
    }
    if (g_include_depth >= SHCPREP_FIRST_SAVED_DEPTH &&
        g_include_depth <= SHCPREP_LAST_SAVED_DEPTH) {
        g_reopen_stack[SHCPREP_REOPEN_INDEX(g_include_depth)].fp =
            g_cur_file_ctx->fp;
        g_reopen_stack[SHCPREP_REOPEN_INDEX(g_include_depth)].file_node =
            g_cur_file_ctx->file_node;
        g_reopen_stack[SHCPREP_REOPEN_INDEX(g_include_depth)].file_pos =
            stock_ftell(g_cur_file_ctx->fp);
    }
    push_file_ctx(path, name_len, fp);
    if (g_cmn_info->cpp_info->preprocessor == 1) {
        if (g_preinc_cur == 0 || g_cur_file_ctx->file_node->tag != 1) {
            emit_pp_line_marker();
        }
    }
    if (g_cmn_info->cpp_info->browser && g_include_depth > 1) {
        write_xref_include();
    }
#if SHC_RELEASE >= 5031
    if (g_cmn_info->dwi_enabled && g_include_depth > 1) {
        write_disp_include();
    }
#endif
    status = refill_input_line();
    if (status == 1) {
        status = process_directive_line();
    }
    return status;
}

// #include joins the tokens of an expansion without separators.
#define APPEND_TOKEN(out, tok)                                                 \
    do {                                                                       \
        if ((tok).varc == SHCPREP_WORD_MACRO) {                                \
            copy_dwords(&(tok), g_macro_tok, sizeof(tok) / 4);                 \
            while (expand_macro_token(SHCPREP_EXPAND_DIRECTIVE) == 0) {        \
                stock_strncpy(out, g_macro_tok->text, g_macro_tok->len);       \
                (out) += g_macro_tok->len;                                     \
            }                                                                  \
        } else {                                                               \
            stock_strncpy(out, (tok).text, (tok).len);                         \
            (out) += (tok).len;                                                \
        }                                                                      \
    } while (0)

#define SCAN_AFTER_HEADER(tok)                                                 \
    READ_NONBLANK(g_inc_hdr_end, tok, SHCPREP_FIND_MACROS,                     \
                  SHCPREP_SCAN_SPELLING)

// A positive kind leaves the cursor on the closing delimiter. The scan is
// written out in both arms because every release has a call in each.
#define READ_HEADER(name, len, tok)                                            \
    do {                                                                       \
        (len) = (int)(g_inc_hdr_end - g_inc_hdr_start) - 1;                    \
        if ((len) > SHCPREP_FILE_NAME_LIMIT) {                                 \
            REPORT(SHCPREP_MSG_FILE_NAME_TRUNCATED);                           \
            (len) = SHCPREP_FILE_NAME_LIMIT;                                   \
        }                                                                      \
        stock_strncpy(name, g_inc_hdr_start + 1, len);                         \
        (name)[len] = '\0';                                                    \
        if (g_inc_hdr_kind > 0) {                                              \
            ++g_inc_hdr_end;                                                   \
            SCAN_AFTER_HEADER(tok);                                            \
        } else {                                                               \
            SCAN_AFTER_HEADER(tok);                                            \
        }                                                                      \
    } while (0)

#define ABSOLUTE(name)                                                         \
    (((name)[1] == ':' && (name)[2] == '\\') || (name)[0] == '\\')

// Each include directory already ends in its separator. The caller leaves 1
// in g_line_read_status, which stands for no file if the list is empty.
#define SEARCH_DIRS(path, name, len)                                           \
    do {                                                                       \
        shc_cmn_sized_str *dir;                                                \
                                                                               \
        dir = g_cmn_info->include_dirs;                                        \
        while (dir != 0) {                                                     \
            strcpy(path, dir->str);                                            \
            strcat(path, name);                                                \
            g_line_read_status =                                               \
                open_include_file(path, (int)strlen(dir->str) + (len));        \
            if (g_line_read_status != 1) {                                     \
                break;                                                         \
            }                                                                  \
            dir = dir->next;                                                   \
        }                                                                      \
    } while (0)

#define REPORT_MISSING(name)                                                   \
    do {                                                                       \
        if (g_line_read_status == 1) {                                         \
            REPORT_WITH(SHCPREP_MSG_INCLUDE_FAILED, name);                     \
            g_line_read_status = refill_input_line();                          \
        }                                                                      \
    } while (0)

// Only a backslash ends the source file's directory: src/a.c counts as a file
// in the working directory. The four kinds of header each have a search of
// their own in every release, so none of them falls through to another. VC4.1
// builds R26, R28, R32 and R03, and VC4.0 builds R01, only with --i, which
// takes two DECs for the last index. Subtracting 1 from strlen(path) gives one
// SUB instead. VC6 builds either.
#define OPEN_QUOTED(path, name, len, i)                                        \
    do {                                                                       \
        int path_len;                                                          \
                                                                               \
        if (ABSOLUTE(name)) {                                                  \
            strcpy(path, name);                                                \
            g_line_read_status = open_include_file(path, len);                 \
            REPORT_MISSING(name);                                              \
        } else {                                                               \
            if (g_cmn_info->search_src_dir != 0) {                             \
                strcpy(path, g_cmn_info->src_file);                            \
                i = (int)strlen(path);                                         \
                --i;                                                           \
                while (i > 0 && (path)[i] != '\\') {                           \
                    --i;                                                       \
                }                                                              \
                if (i > 0) {                                                   \
                    (path)[i + 1] = '\0';                                      \
                    path_len = (int)strlen(path) + (len);                      \
                } else {                                                       \
                    (path)[0] = '\0';                                          \
                    path_len = (len);                                          \
                }                                                              \
            } else {                                                           \
                (path)[0] = '\0';                                              \
                path_len = (len);                                              \
            }                                                                  \
            strcat(path, name);                                                \
            g_line_read_status = open_include_file(path, path_len);            \
            if (g_line_read_status == 1) {                                     \
                SEARCH_DIRS(path, name, len);                                  \
                REPORT_MISSING(name);                                          \
            }                                                                  \
        }                                                                      \
    } while (0)

#define OPEN_ANGLED(path, name, len)                                           \
    do {                                                                       \
        if (ABSOLUTE(name)) {                                                  \
            strcpy(path, name);                                                \
            g_line_read_status = open_include_file(path, len);                 \
        } else {                                                               \
            SEARCH_DIRS(path, name, len);                                      \
        }                                                                      \
        REPORT_MISSING(name);                                                  \
    } while (0)

void SHC_CDECL handle_include_directive(void)
{
    char name[SHCPREP_FILE_NAME_LIMIT + 1];
    int i;
    shcprep_token tok;
    int len SHCPREP_NATIVE_INIT(0);
    SHCPREP_LINE_BUFFER(path);
    char *out;
    char *after;

    SHCPREP_ACQUIRE_LINE(path);
    scan_include_header_name(g_line_ptr);
    if (g_inc_hdr_kind == SHCPREP_HDR_NONE) {
        out = path;
        *out = '\0';
        READ_SPELLING(tok);
        if (tok.varc == SHCPREP_WORD_MACRO) {
            while (tok.sidc != SHCPREP_NEWLINE && tok.sidc != SHCPREP_EOF) {
                APPEND_TOKEN(out, tok);
                SCAN(tok, SHCPREP_FIND_MACROS);
            }
            *out = '\n';
            scan_include_header_name(path);
        }
        if (g_inc_hdr_kind == SHCPREP_HDR_NONE) {
            // These sentinels stand in for an empty name.
            g_inc_hdr_end = (char *)1;
            g_inc_hdr_start = 0;
        } else {
            READ_HEADER(name, len, tok);
            if (tok.sidc != SHCPREP_NEWLINE) {
                g_inc_hdr_kind = SHCPREP_HDR_NONE;
            }
        }
    } else if (g_inc_hdr_kind != SHCPREP_HDR_EOF) {
        READ_HEADER(name, len, tok);
        if (tok.varc == SHCPREP_WORD_MACRO) {
            g_line_ptr = g_inc_hdr_end;
            out = path;
            *out = '\0';
            while (tok.sidc != SHCPREP_NEWLINE && tok.sidc != SHCPREP_EOF) {
                APPEND_TOKEN(out, tok);
                READ_SPELLING(tok);
            }
            *out = '\n';
            after = path;
            READ_NONBLANK(after, tok, SHCPREP_FIND_MACROS,
                          SHCPREP_SCAN_SPELLING);
        }
        if (tok.sidc != SHCPREP_NEWLINE) {
            g_inc_hdr_kind = SHCPREP_HDR_NONE;
        }
    }

    // A successful open can process more directives before it returns.
    // List this line now, while g_cur_line_buf still points at it.
    if (g_inc_hdr_kind != SHCPREP_HDR_EOF) {
        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
            if (g_tok_line_no != 0) {
                emit_source_listing_line(
                    g_cur_line_buf, (int)strlen(g_cur_line_buf),
                    get_src_line_num(g_cur_line_buf), SHCPREP_LIST_KEEP_MARK,
                    get_list_line_num(g_cur_line_buf));
            }
            g_cur_line_buf += strlen(g_cur_line_buf);
        } else if (g_cmn_info->cpp_info->preprocessor == 1) {
            if (g_inc_hdr_kind == SHCPREP_HDR_NONE) {
                emit_pp_raw_line(g_cur_line_buf, (int)strlen(g_cur_line_buf), 0,
                                 SHCPREP_PP_TEXT);
                g_cur_line_buf += strlen(g_cur_line_buf);
            } else {
                emit_pp_raw_line(g_str_directive_newline, 1, 0,
                                 SHCPREP_PP_BLANK_LINE);
            }
        }
    } else {
        g_inc_hdr_kind = SHCPREP_HDR_NONE;
    }
    if (g_inc_hdr_kind == SHCPREP_HDR_NONE) {
        REPORT(SHCPREP_MSG_SYNTAX);
        // Unless the input ended, the block above has listed this
        // line. So refill_input_line reads the next, where
        // flush_listing_and_read_line would list this one again.
        g_line_read_status = refill_input_line();
    } else {
        switch (g_inc_hdr_kind) {
        case SHCPREP_HDR_QUOTED:
            OPEN_QUOTED(path, name, len, i);
            break;
        case SHCPREP_HDR_ANGLED:
            OPEN_ANGLED(path, name, len);
            break;
        case -SHCPREP_HDR_QUOTED:
            REPORT(SHCPREP_MSG_UNCLOSED_FILE_NAME);
            OPEN_QUOTED(path, name, len, i);
            break;
        case SHCPREP_HDR_NONE:
#if SHC_RELEASE == 5028
            // This case is unreachable. R28 still tests for zero here.
            // An unconditional return shortens VC4.1's code by 8 bytes.
            // The scratch line is on the stack in this release.
            if (g_inc_hdr_kind == SHCPREP_HDR_NONE) {
                return;
            }
#endif
            break;
        case -SHCPREP_HDR_ANGLED:
            REPORT(SHCPREP_MSG_MISSING_ANGLE);
            OPEN_ANGLED(path, name, len);
            break;
        default:
            REPORT(SHCPREP_MSG_BAD_HEADER_KIND);
            abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
    }
    SHCPREP_RELEASE_LINE(path);
}
