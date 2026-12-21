// Write the driver's messages to the request's binary .msg file, in the
// record form the stages write.
#include "shc_io.h"

// The most bytes of extra text, its NUL included, that a record holds. A
// text of MSG_EXTRA_MAX to 32766 bytes keeps its first MSG_EXTRA_MAX bytes
// and loses its NUL. A longer text's length wraps as a short, so its record
// can hold fewer bytes. A wrapped length whose low byte is 0 fails the write
// of the text, and the run ends with SHC_MSG_WRITE_FAILED.
#define MSG_EXTRA_MAX 0xff

// R08, R11 and R13 write no .msg file.
#if SHC_RELEASE >= 5108
#include "shc_driver.h"

short SHC_CDECL report_cmn_message(const char *file, int linno, int code,
                                   const char *extra)
{
    (void)file;
    (void)linno;
    (void)extra;
    report_error_and_exit(code);
    return 0;
}
#else
short SHC_CDECL report_cmn_message(const char *file, int linno, int code,
                                   const char *extra)
{
    shc_file *fp;
    int cat;
    int line_val;
    short file_id;
    short zero_val;
    short msg_code;
    unsigned char extra_len;
    short raw_len;
    shc_cmn_file_tag *node;

    if (g_cmn_info != 0) {
        // A null file takes the first entry's tag.
        node = g_cmn_info->file_tags;
        while (node != 0 && file != 0 && strcmp(node->name, file) != 0) {
            node = node->next;
        }
        if (node == 0) {
            file_id = 0;
        } else {
            file_id = node->tag;
        }
        msg_code = (short)code;
        line_val = linno;
        zero_val = 0;
        cat = code / 1000;
        if (cat >= 1 || (g_cmn_info->driver_flags & SHC_CMN_SHOW_INFO) != 0 ||
            g_cmn_info->message_all == 1) {
            // A record holds, in order:
            //   2 bytes  the code
            //   4 bytes  linno
            //   2 bytes  0
            //   2 bytes  the tag of file's entry in file_tags, or 0
            //   1 byte   extra's length with its NUL, cut as MSG_EXTRA_MAX
            //            says, or 0 for a null extra
            //   then that many bytes of extra
            fp = stock_fopen(g_cmn_info->msg_path, g_str_mode_ab);
            if (fp == 0) {
                report_message_file_error_and_exit(SHC_MSG_OPEN_FAILED);
            }
            if (write_cmn_bytes(fp, &msg_code, 2) == -1) {
                report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            if (write_cmn_bytes(fp, &line_val, 4) == -1) {
                report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            if (write_cmn_bytes(fp, &zero_val, 2) == -1) {
                report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            if (write_cmn_bytes(fp, &file_id, 2) == -1) {
                report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            if (extra != 0) {
                raw_len = (short)(strlen(extra) + 1);
                extra_len = MSG_EXTRA_MAX;
                if (raw_len < MSG_EXTRA_MAX) {
                    extra_len = (unsigned char)raw_len;
                }
                if (write_cmn_bytes(fp, &extra_len, 1) == -1) {
                    report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
                }
                if (write_cmn_bytes(fp, extra, (int)extra_len) == -1) {
                    report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
                }
            } else {
                extra_len = 0;
                if (write_cmn_bytes(fp, &extra_len, 1) == -1) {
                    report_message_file_error_and_exit(SHC_MSG_WRITE_FAILED);
                }
            }
            if (stock_fclose(fp) != 0) {
                report_message_file_error_and_exit(SHC_MSG_CLOSE_FAILED);
            }
            if (cat == 2 || cat == 6) {
                g_cmn_info->err_count++;
            } else if (cat == 1 || cat == 5) {
                g_cmn_info->warn_count++;
            } else if (cat == 0) {
                g_cmn_info->info_count++;
            }
        }
    }
    return 0;
}

void SHC_CDECL report_message_file_error_and_exit(int code)
{
    short status;
    int cat;

    status = SHC_STAGE_STATUS_INTERNAL;
    stock_sprintf(g_fatal_code_buf, g_fmt_pct_d, code);
    stock_fputs(g_str_nl_indent, &g_stdout_file);
    stock_fputs(g_cmn_info->src_file, &g_stdout_file);
    stock_fputs(g_str_line0_sep, &g_stdout_file);
    stock_fputs(g_fatal_code_buf, &g_stdout_file);
    stock_fputs(g_str_space_dbx, &g_stdout_file);
    cat = code / 1000;
    if (cat == 4) {
        stock_fputs(g_fatal_internal_msg, &g_stdout_file);
    } else if (cat == 3) {
#if !defined(_MSC_VER)
        // g_fatal_msg_table holds the messages for 3300 to 3303. The
        // original's symbol lies 300 pointers before them, so its
        // code - 3000 reaches them.
        if (code >= SHC_MSG_OPEN_FAILED && code <= SHC_MSG_WRITE_FAILED) {
            stock_fputs(g_fatal_msg_table[code - SHC_MSG_OPEN_FAILED],
                        &g_stdout_file);
        }
#else
        stock_fputs(g_fatal_msg_table[code - 3000], &g_stdout_file);
#endif
        status = SHC_STAGE_STATUS_FATAL;
    }
    status |= SHC_STAGE_MESSAGE_PRINTED;
    close_and_delete_temp_files();
    stock_exit(SHC_STAGE_EXIT_CODE(status));
}
#endif
