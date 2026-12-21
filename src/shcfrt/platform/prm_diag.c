// Binary diagnostic record serialization to the request's .msg file for
// SHCTIL.
#include "shcfrt_io.h"
#include "shcfrt_request.h"

#define MSG_ARG_MAX 0xff

short SHC_CDECL report_cmn_message(const char *file_name, int line_no,
                                   int msg_id, const char *arg)
{
    // VC4.1 builds R10's original only with node declared first. Declared
    // after line_val, node is in EDX and file_name in ESI, where the original
    // has ESI and EDX, and 10 of 610 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5010
    shc_cmn_file_tag *node;
#endif
    unsigned char arg_len;
    short msg_code;
    short zero_pad;
    short file_id;
    int line_val;
#if !(SHC_VC4 && SHC_RELEASE == 5010)
    shc_cmn_file_tag *node;
#endif
    shc_file *fp;
    int severity;
    short slen;

    if (g_installed_cmn_info != 0) {
        node = g_installed_cmn_info->file_tags;
        while (node != 0 && file_name != 0 &&
               strcmp(node->name, file_name) != 0) {
            node = node->next;
        }
        if (node == 0) {
            file_id = 0;
        } else {
            file_id = node->tag;
        }
        msg_code = (short)msg_id;
        line_val = line_no;
        zero_pad = 0;
        severity = msg_id / 1000;
        if (severity >= 1 ||
            (g_installed_cmn_info->driver_flags & SHC_CMN_SHOW_INFO) != 0 ||
            g_installed_cmn_info->message_all == 1) {
            fp = stock_fopen(g_installed_cmn_info->msg_path, "ab");
            if (fp == 0) {
                report_fatal_io_error(SHC_MSG_OPEN_FAILED);
            }
            if (write_cmn_bytes(fp, &msg_code, 2) == -1) {
                report_fatal_io_error(SHC_MSG_WRITE_FAILED);
            }
            if (write_cmn_bytes(fp, &line_val, 4) == -1) {
                report_fatal_io_error(SHC_MSG_WRITE_FAILED);
            }
            if (write_cmn_bytes(fp, &zero_pad, 2) == -1) {
                report_fatal_io_error(SHC_MSG_WRITE_FAILED);
            }
            if (write_cmn_bytes(fp, &file_id, 2) == -1) {
                report_fatal_io_error(SHC_MSG_WRITE_FAILED);
            }
            if (arg != 0) {
                slen = (short)(strlen(arg) + 1);
                if (slen >= MSG_ARG_MAX) {
                    arg_len = MSG_ARG_MAX;
                } else {
                    arg_len = (unsigned char)slen;
                }
                if (write_cmn_bytes(fp, &arg_len, 1) == -1) {
                    report_fatal_io_error(SHC_MSG_WRITE_FAILED);
                }
                if (write_cmn_bytes(fp, arg, (int)arg_len) == -1) {
                    report_fatal_io_error(SHC_MSG_WRITE_FAILED);
                }
            } else {
                arg_len = 0;
                if (write_cmn_bytes(fp, &arg_len, 1) == -1) {
                    report_fatal_io_error(SHC_MSG_WRITE_FAILED);
                }
            }
            if (stock_fclose(fp) != 0) {
                report_fatal_io_error(SHC_MSG_CLOSE_FAILED);
            }
            if (severity == 2 || severity == 6) {
                g_installed_cmn_info->err_count++;
            } else if (severity == 1 || severity == 5) {
                g_installed_cmn_info->warn_count++;
            } else if (severity == 0) {
                g_installed_cmn_info->info_count++;
            }
        }
    }
    return 0;
}
