// The preprocessed text that -preprocessor writes.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

// A source line number runs to 65535.
#define LINE_DIGITS 5

void SHC_CDECL emit_pp_line_marker(void)
{
    char marker[SHCPREP_PP_MARKER_ROOM];
    char number[8];
    char *out;
    char *digit;
    int line;

    strcpy(marker, "#line ");
    out = marker + sizeof("#line ") - 1;
    line = g_cur_file_ctx->line_no;
    if (line == 0) {
        ++line;
    }
    format_int_padded(line, number, LINE_DIGITS);
    number[LINE_DIGITS] = '\0';
    for (digit = number; *digit != '\0'; ++digit) {
        if (*digit != ' ') {
            *out++ = *digit;
        }
    }
    *out++ = ' ';
    *out++ = '"';
#if defined(_MSC_VER)
    *out = '\0';
    stock_strncat(marker, g_cur_file_ctx->file_node->name,
                  strlen(g_cur_file_ctx->file_node->name));
    out += strlen(g_cur_file_ctx->file_node->name);
    *out++ = '"';
    *out++ = '\n';
    *out = '\0';
    emit_pp_raw_line(marker, (int)strlen(marker), 0, SHCPREP_PP_TEXT);
#else
    // The include directory can make the path longer than the name
    // in the directive. Only the last piece ends the line.
    emit_pp_raw_line(marker, (int)(out - marker), 0, SHCPREP_PP_TEXT);
    emit_pp_raw_line(g_cur_file_ctx->file_node->name,
                     (int)strlen(g_cur_file_ctx->file_node->name), 0,
                     SHCPREP_PP_TEXT);
    emit_pp_raw_line("\"\n", 2, 0, SHCPREP_PP_TEXT);
#endif
}

void SHC_CDECL emit_pp_raw_line(const char *buf, int len, short defer_nl,
                                short mode)
{
    short i;

    i = 0;
    if (len <= 0) {
        return;
    }
    if (mode == SHCPREP_PP_BLANK_LINE) {
        buf_write(g_pp_stream, g_str_pp_newline, 1);
        g_pp_line_ptr = g_pp_line_buf;
        while (g_deferred_nl_cnt > 0) {
            buf_write(g_pp_stream, g_str_pp_newline, 1);
            --g_deferred_nl_cnt;
        }
        return;
    }

    while (i < len) {
        if (g_pp_line_ptr - g_pp_line_buf > SHCPREP_PP_LINE_BYTES - 1) {
            g_pp_line_ptr[-1] = '\n';
            buf_write(g_pp_stream, g_pp_line_buf,
                      (int)(g_pp_line_ptr - g_pp_line_buf));
            REPORT_LINE(SHCPREP_MSG_LINE_TOO_LONG, 0);
            finish_and_exit(SHC_STAGE_STATUS_FATAL);
        } else {
            *g_pp_line_ptr++ = buf[i];
            ++i;
        }
    }
    if (g_pp_line_ptr[-1] != '\n') {
        return;
    }
    if (defer_nl == 0) {
        buf_write(g_pp_stream, g_pp_line_buf,
                  (int)(g_pp_line_ptr - g_pp_line_buf));
        g_pp_line_ptr = g_pp_line_buf;
        if (mode != SHCPREP_PP_DROP_DEFERRED) {
            // VC4.1 builds R26, R32 and R03, and VC4.0 R28 and R01,
            // only with this if around a do loop. With a while loop, they
            // reverse the mode test and place the counter reset before
            // the loop. VC6 builds either.
            if (g_deferred_nl_cnt > 0) {
                do {
                    buf_write(g_pp_stream, g_str_pp_newline, 1);
                    --g_deferred_nl_cnt;
                } while (g_deferred_nl_cnt > 0);
            }
            return;
        }
        g_deferred_nl_cnt = 0;
    } else {
        --g_pp_line_ptr;
        ++g_deferred_nl_cnt;
    }
}
