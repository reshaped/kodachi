// The binary message stream goes to SHCTIL. If that file fails,
// SHCASM must print the diagnostic itself.
#include "shcasm_crt.h"
#include "shcasm_platform.h"
#include "shcasm_request.h"

#define SHCASM_EXTRA_LIMIT 255

short SHC_CDECL report_message_by_code(const char *file, int linno, int code,
                                       const char *extra)
{
    unsigned char length;
    short number;
    short reserved;
    short file_id;
    int line;
    shc_cmn_file_tag *entry;
    shc_file *fp;
    int severity;
    short size;

    if (g_common_info != 0) {
        entry = g_common_info->file_tags;
        while (entry != 0 && file != 0 && strcmp(entry->name, file) != 0) {
            entry = entry->next;
        }
        file_id = entry == 0 ? 0 : entry->tag;
        number = (short)code;
        line = linno;
        reserved = 0;
        severity = code / 1000;
        if (severity >= 1 ||
            (g_common_info->driver_flags & SHC_CMN_SHOW_INFO) ||
            g_common_info->message_all == 1) {
            fp = stock_fopen(g_common_info->msg_path, g_str_mode_ab);
            if (fp == 0) {
                report_message_file_error_and_exit(SHC_MSG_OPEN_FAILED);
            }
            if (write_file_bytes(fp, &number, sizeof(number)) == -1) {
                report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            if (write_file_bytes(fp, &line, sizeof(line)) == -1) {
                report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            if (write_file_bytes(fp, &reserved, sizeof(reserved)) == -1) {
                report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            if (write_file_bytes(fp, &file_id, sizeof(file_id)) == -1) {
                report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            if (extra != 0) {
                size = (short)(strlen(extra) + 1);
                length = SHCASM_EXTRA_LIMIT;
                if (size < SHCASM_EXTRA_LIMIT) {
                    length = (unsigned char)size;
                }
                if (write_file_bytes(fp, &length, sizeof(length)) == -1) {
                    report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
                }
                if (write_file_bytes(fp, extra, length) == -1) {
                    report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
                }
            } else {
                length = 0;
                if (write_file_bytes(fp, &length, sizeof(length)) == -1) {
                    report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
                }
            }
            if (stock_fclose(fp) != 0) {
                report_message_file_error_and_exit(SHC_MSG_CLOSE_FAILED);
            }
            if (severity == 2 || severity == 6) {
                g_common_info->err_count++;
            } else if (severity == 1 || severity == 5) {
                g_common_info->warn_count++;
            } else if (severity == 0) {
                g_common_info->info_count++;
            }
        }
    }
    return 0;
}

void SHC_CDECL report_message_file_error_and_exit(int code)
{
    short status;
    int severity;

    status = SHC_STAGE_STATUS_INTERNAL;
    stock_sprintf(g_fatal_code_buf, g_fmt_pct_d, code);
    stock_fputs(g_str_nl_indent, &g_stdout_file);
    stock_fputs(g_common_info->src_file, &g_stdout_file);
    stock_fputs(g_str_line0_sep, &g_stdout_file);
    stock_fputs(g_fatal_code_buf, &g_stdout_file);
    stock_fputs(g_str_space, &g_stdout_file);

    severity = code / 1000;
    if (severity == 4) {
        stock_fputs(g_fatal_internal_msg, &g_stdout_file);
    } else if (severity == 3) {
        stock_fputs(g_fatal_msg_table[code - SHCASM_FIRST_FATAL_MESSAGE],
                    &g_stdout_file);
        status = SHC_STAGE_STATUS_FATAL;
    }
    status |= SHC_STAGE_MESSAGE_PRINTED;
    close_and_delete_temp_files();
    stock_exit(SHC_STAGE_EXIT_CODE(status));
}
