// Print SHCPRM's messages, to the request's error file or to stdout.
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_options.h"

// How many messages g_error_table lists by code. R10 has no
// SHCPRM_MSG_DOUBLE_FLOAT_IGNORED, and SHCPRM_MSG_BROWSER_IGNORED comes
// with R31.
#if SHC_RELEASE == 5010
#define SHCPRM_ERROR_COUNT 15
#elif SHC_RELEASE >= 5031
#define SHCPRM_ERROR_COUNT 17
#else
#define SHCPRM_ERROR_COUNT 16
#endif

// The two records after the listed ones: an internal error's, and the text
// of code -1.
#define SHCPRM_INTERNAL_RECORD SHCPRM_ERROR_COUNT
#define SHCPRM_NOT_CREATED_RECORD (SHCPRM_ERROR_COUNT + 1)

// The record whose line and text follow a failed close of the error file.
// It is R10's SHC_MSG_OPEN_FAILED. The messages added since have put
// SHCPRM_MSG_SOURCE_NOT_FOUND there in R26 and R28, and
// SHC_MSG_MEMORY_OVERFLOW from R31 on.
#define SHCPRM_CLOSE_FAILED_RECORD 4

void SHC_CDECL report_message(int code)
{
    int shown;
    unsigned int record;
    long number;
    // Either arm counts a warning and leaves status at the record's severity.
    // In R04 and later, VC6 builds the original only with the severity in a
    // local of its own. VC6 also needs an error's branch that tests
    // g_prm.request, as a warning's does. Without them, VC6 keeps status in
    // DI and drops the error's branch, where the original keeps status on the
    // stack. In R10 to R03, VC4.1 builds the original only with an error's
    // branch that tests the error file and does nothing. That branch is a
    // CMP SI,3 and a JMP. With VC6's arm, VC4.1 also tests g_prm.request
    // there and moves 3 into SI.
#if SHC_VC6
    short severity;
#endif
    short status;
    char digits[16];
    char *tok;
    shc_file *fp;

    status = 0;
    if (g_prm.request != 0 && g_prm.request->err_file != 0) {
        fp = stock_fopen(g_prm.request->err_file, g_str_mode_a);
        if (fp == 0) {
            fp = &g_stdout_file;
            shown = SHC_MSG_OPEN_FAILED;
        } else {
            shown = code;
        }
    } else {
        fp = &g_stdout_file;
        shown = code;
    }

    for (record = 0; record < SHCPRM_ERROR_COUNT; record++) {
        if (g_error_table[record].code == shown) {
            break;
        }
    }

    if (record < SHCPRM_ERROR_COUNT) {
        if (g_need_newline != 0) {
            stock_fputs(g_str_newline, fp);
            g_need_newline = 0;
        }
#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
        stock_fputs(g_error_table[record].prefix, fp);
#endif
        if (g_prm.request != 0 && g_prm.request->src_file != 0) {
            stock_fputs(g_prm.request->src_file, fp);
        }
        stock_fputs(g_error_table[record].sep, fp);
        stock_fputs(g_error_table[record].line, fp);
        number = (long)g_error_table[record].code;
        format_long_decimal(&number, digits);
        stock_fputs(digits, fp);
#if SHC_RELEASE == 5010
        stock_fputs(g_error_table[record].message, fp);
#elif SHC_RELEASE >= 5031
        switch (g_error_table[record].code) {
        case SHCPRM_MSG_BROWSER_IGNORED:
        case SHCPRM_MSG_DOUBLE_FLOAT_IGNORED:
            stock_fprintf(fp, g_error_table[record].message, g_tok.cur);
            break;
        default:
            stock_fputs(g_error_table[record].message, fp);
            break;
        }
#else
        if (g_error_table[record].code != SHCPRM_MSG_DOUBLE_FLOAT_IGNORED) {
            stock_fputs(g_error_table[record].message, fp);
        } else {
            stock_fprintf(fp, g_error_table[record].message, g_tok.cur);
        }
#endif
        if (g_error_table[record].has_token == 1) {
            if (g_tok.cur != 0) {
                tok = g_tok.cur;
            } else if (g_tok.prev != 0) {
                tok = g_tok.prev;
            } else if (g_tok.prev2 != 0) {
                tok = g_tok.prev2;
            } else {
                tok = 0;
            }
            if (tok != 0) {
                stock_fputs(g_str_dquote, fp);
                stock_fputs(tok, fp);
                stock_fputs(g_str_dquote, fp);
            }
            stock_fputs(g_str_newline, fp);
        }
#if SHC_VC6
        severity = g_error_table[record].severity;
        status = severity;
        if (severity == SHC_STAGE_STATUS_WARNING) {
#else
        status = g_error_table[record].severity;
        if (status == SHC_STAGE_STATUS_WARNING) {
#endif
            if (g_prm.request != 0) {
                (**g_prm.warning_count_slot)++;
            }
#if SHC_VC6
        } else if (severity == SHC_STAGE_STATUS_ERROR) {
            if (g_prm.request != 0) {
                status = SHC_STAGE_STATUS_ERROR;
            }
#elif SHC_VC4
        } else if (status == SHC_STAGE_STATUS_ERROR) {
            if (g_prm.request != 0 && g_prm.request->err_file != 0) {
            }
#endif
        }
    } else if (shown / 1000 == SHCPRM_MSG_INTERNAL_ERROR / 1000) {
        if (g_need_newline != 0) {
            stock_fputs(g_str_newline, fp);
            g_need_newline = 0;
        }
        number = (long)shown;
        format_long_decimal(&number, digits);
#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
        stock_fputs(g_error_table[SHCPRM_INTERNAL_RECORD].prefix, fp);
#endif
        if (g_prm.request != 0 && g_prm.request->src_file != 0) {
            stock_fputs(g_prm.request->src_file, fp);
        }
        stock_fputs(g_error_table[SHCPRM_INTERNAL_RECORD].sep, fp);
        stock_fputs(g_error_table[SHCPRM_INTERNAL_RECORD].line, fp);
        stock_fputs(digits, fp);
        stock_fputs(g_error_table[SHCPRM_INTERNAL_RECORD].message, fp);
        status = g_error_table[SHCPRM_INTERNAL_RECORD].severity;
    } else if (shown == -1) {
        if (g_need_newline != 0) {
            stock_fputs(g_str_newline, fp);
            g_need_newline = 0;
        }
        stock_fputs(g_error_table[SHCPRM_NOT_CREATED_RECORD].prefix, fp);
    }

    // When the error file wouldn't open, fp is stdout. The original closes
    // it here, and the native build only flushes it.
    if (g_prm.request != 0 && g_prm.request->err_file != 0) {
        if (stock_fclose(fp) != 0) {
            if (g_need_newline != 0) {
                // The original writes the newline to fp, the stream it just
                // failed to close. The native build has freed fp by then.
#if defined(_MSC_VER)
                stock_fputs(g_str_newline, fp);
#endif
                g_need_newline = 0;
            }
#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
            stock_fputs(g_error_table[SHCPRM_CLOSE_FAILED_RECORD].prefix,
                        &g_stdout_file);
#endif
            stock_fputs(g_error_table[SHCPRM_CLOSE_FAILED_RECORD].sep,
                        &g_stdout_file);
            stock_fputs(g_error_table[SHCPRM_CLOSE_FAILED_RECORD].line,
                        &g_stdout_file);
            number = (long)shown;
            format_long_decimal(&number, digits);
            stock_fputs(digits, &g_stdout_file);
            stock_fputs(g_error_table[SHCPRM_CLOSE_FAILED_RECORD].message,
                        &g_stdout_file);
        }
    }

    if (status >= SHC_STAGE_STATUS_ERROR &&
        status <= SHC_STAGE_STATUS_INTERNAL) {
        g_prm.exit_severity = status;
        finish_and_exit(0);
    }
}

void SHC_CDECL report_message_for_token(int code, char *tok)
{
    char *saved;

    saved = g_tok.cur;
    g_tok.cur = tok;
    report_message(code);
    g_tok.cur = saved;
}

short SHC_CDECL report_fatal_message(const char *file, int line, int code,
                                     const char *arg)
{
    (void)file;
    (void)line;
    (void)arg;
    report_message(code);
    return 0;
}
