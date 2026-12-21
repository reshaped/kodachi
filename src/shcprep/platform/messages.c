// The message file's records and the fatal reports on stdout.
#include "shc_cmn_records.h"
#include "shcprep_driver.h"
#include "shcprep_io.h"
#include "shcprep_request.h"

#define WRITE_MESSAGE(data, size)                                              \
    do {                                                                       \
        if (write_cmn_bytes(fp, (data), (size)) == -1) {                       \
            report_fatal_io_error(SHC_MSG_WRITE_FAILED);                       \
        }                                                                      \
    } while (0)

short SHC_CDECL append_message(const char *file, int line, int code,
                               const char *arg)
{
    unsigned char arg_len;
    short number;
    short reserved;
    short file_id;
    int line_no;
    shc_cmn_file_tag *tag;
    shc_file *fp;
    int severity;
    short size;

    if (g_installed_cmn_info != 0) {
        tag = g_installed_cmn_info->file_tags;
        while (tag != 0 && file != 0 && strcmp(tag->name, file) != 0) {
            tag = tag->next;
        }
        file_id = tag == 0 ? 0 : tag->tag;
        number = (short)code;
        line_no = line;
        reserved = 0;
        severity = code / SHCPREP_MSG_CLASS_SPAN;
        if (severity >= SHCPREP_C_WARNING_CLASS ||
            (g_installed_cmn_info->driver_flags & SHC_CMN_SHOW_INFO) ||
            g_installed_cmn_info->message_all == 1) {
#if SHC_RELEASE >= 5031
            fp = stock_fopen(g_installed_cmn_info->msg_path, g_str_mode_ab);
#else
            fp = stock_fopen(g_installed_cmn_info->msg_path, "ab");
#endif
            if (fp == 0) {
                report_fatal_io_error(SHC_MSG_OPEN_FAILED);
            }
            WRITE_MESSAGE(&number, sizeof(number));
            WRITE_MESSAGE(&line_no, sizeof(line_no));
            WRITE_MESSAGE(&reserved, sizeof(reserved));
            WRITE_MESSAGE(&file_id, sizeof(file_id));
            if (arg != 0) {
                size = (short)(strlen(arg) + 1);
                if (size >= SHCPREP_MESSAGE_ARG_LIMIT) {
                    arg_len = SHCPREP_MESSAGE_ARG_LIMIT;
                } else {
                    arg_len = (unsigned char)size;
                }
                WRITE_MESSAGE(&arg_len, sizeof(arg_len));
                WRITE_MESSAGE(arg, arg_len);
            } else {
                arg_len = 0;
                WRITE_MESSAGE(&arg_len, sizeof(arg_len));
            }
            if (stock_fclose(fp) != 0) {
                report_fatal_io_error(SHC_MSG_CLOSE_FAILED);
            }
            if (severity == SHCPREP_C_ERROR_CLASS ||
                severity == SHCPREP_CPP_ERROR_CLASS) {
                ++g_installed_cmn_info->err_count;
            } else if (severity == SHCPREP_C_WARNING_CLASS ||
                       severity == SHCPREP_CPP_WARNING_CLASS) {
                ++g_installed_cmn_info->warn_count;
            } else if (severity == SHCPREP_C_INFO_CLASS) {
                ++g_installed_cmn_info->info_count;
            }
        }
    }
    return 0;
}

void SHC_CDECL report_fatal_io_error(int code)
{
    short status;
    int category;

    status = SHC_STAGE_STATUS_INTERNAL;
    stock_sprintf(g_fatal_code_buf, g_fmt_pct_d, code);
    stock_fputs(g_str_nl_indent, &g_stdout_file);
    stock_fputs(g_installed_cmn_info->src_file, &g_stdout_file);
    stock_fputs(g_str_line0_sep, &g_stdout_file);
    stock_fputs(g_fatal_code_buf, &g_stdout_file);
    stock_fputs(g_str_space, &g_stdout_file);
    category = code / SHCPREP_MSG_CLASS_SPAN;
    if (category == SHCPREP_C_INTERNAL_CLASS) {
        stock_fputs(g_fatal_internal_msg, &g_stdout_file);
    } else if (category == SHCPREP_C_FATAL_CLASS) {
        stock_fputs(g_fatal_msg_table[code - SHCPREP_C_FATAL_FIRST],
                    &g_stdout_file);
        status = SHC_STAGE_STATUS_FATAL;
    }
    status |= SHC_STAGE_MESSAGE_PRINTED;
    close_and_delete_temp_files();
    stock_exit(SHC_STAGE_EXIT_CODE(status));
}
