// SHCGEN's messages. report_message_by_code records one in the request's
// message file, which SHCTIL reads, and a failure of that file goes to stdout.
// The code generator reports through report_stage_message, which closes the
// stage's files before it ends the run. The SUA, OFA and literal writers report
// through report_compiler_message, which deletes the temporary files.
#include "shcgen_crt.h"
#include "shcgen_io.h"
#include "shcgen_request.h"

#include "shc_cmn_wire.h"

// The most bytes of a message's text that its record holds.
#define MSG_TEXT_MAX 0xff

// A message's number over this is its class: information, a warning, an error,
// a fatal error or an internal one, for 0 to 4. Classes 5 and 6 are the C++
// front end's warnings and errors.
#define MESSAGES_PER_CLASS 1000

short SHC_CDECL report_message_by_code(const char *file, int linno, int code,
                                       const char *extra)
{
    shcgen_cmn_file_tag *node;
    unsigned char extra_len;
    short msg_code;
    short sort_key;
    short file_tag;
    int line_val;
    shcgen_file *fp;
    int category;
    short raw_len;

    if (g_installed_cmn_info != 0) {
        node = g_installed_cmn_info->file_tags;
        while (node != 0 && file != 0 && strcmp(node->name, file) != 0) {
            node = node->next;
        }
        if (node == 0) {
            file_tag = 0;
        } else {
            file_tag = node->tag;
        }
        msg_code = (short)code;
        line_val = linno;
        // SHCTIL keeps the records with a key of 0 in the file's order.
        sort_key = 0;
        category = code / MESSAGES_PER_CLASS;
        if (category >= 1 ||
            (g_installed_cmn_info->driver_flags & SHC_CMN_SHOW_INFO) != 0 ||
            g_installed_cmn_info->message_all == 1) {
            fp = stock_fopen(g_installed_cmn_info->msg_path, g_str_mode_ab);
            if (fp == 0) {
                report_message_file_error_and_exit(SHCGEN_MSG_OPEN_FAILED);
            }
            if (write_file_bytes(fp, &msg_code, 2) == -1) {
                report_message_file_error_and_exit(SHCGEN_MSG_WRITE_FAILED);
            }
            if (write_file_bytes(fp, &line_val, 4) == -1) {
                report_message_file_error_and_exit(SHCGEN_MSG_WRITE_FAILED);
            }
            if (write_file_bytes(fp, &sort_key, 2) == -1) {
                report_message_file_error_and_exit(SHCGEN_MSG_WRITE_FAILED);
            }
            if (write_file_bytes(fp, &file_tag, 2) == -1) {
                report_message_file_error_and_exit(SHCGEN_MSG_WRITE_FAILED);
            }
            // The text's length counts its NUL. raw_len is a short, so a text
            // of 32767 bytes or more can wrap it below MSG_TEXT_MAX. The
            // record then takes raw_len's low byte as the length. A low byte
            // of 0 fails the write, and
            // report_message_file_error_and_exit reports
            // SHCGEN_MSG_WRITE_FAILED.
            if (extra != 0) {
                raw_len = (short)(strlen(extra) + 1U);
                extra_len = MSG_TEXT_MAX;
                if (raw_len < MSG_TEXT_MAX) {
                    extra_len = (unsigned char)raw_len;
                }
                if (write_file_bytes(fp, &extra_len, 1) == -1) {
                    report_message_file_error_and_exit(SHCGEN_MSG_WRITE_FAILED);
                }
                if (write_file_bytes(fp, extra, extra_len) == -1) {
                    report_message_file_error_and_exit(SHCGEN_MSG_WRITE_FAILED);
                }
            } else {
                extra_len = 0;
                if (write_file_bytes(fp, &extra_len, 1) == -1) {
                    report_message_file_error_and_exit(SHCGEN_MSG_WRITE_FAILED);
                }
            }
            if (stock_fclose(fp) != 0) {
                report_message_file_error_and_exit(SHCGEN_MSG_CLOSE_FAILED);
            }
            if (category == 2 || category == 6) {
                g_installed_cmn_info->err_count++;
            } else if (category == 1 || category == 5) {
                g_installed_cmn_info->warn_count++;
            } else if (category == 0) {
                g_installed_cmn_info->info_count++;
            }
        }
    }
    return 0;
}

void SHC_CDECL report_message_file_error_and_exit(int code)
{
    short severity;
    int category;

    severity = SHC_STAGE_STATUS_INTERNAL;
    stock_sprintf(g_fatal_code_buf, g_fmt_pct_d, code);
    stock_fputs(g_str_nl_indent, &g_stdout_file);
    stock_fputs(g_installed_cmn_info->src_file, &g_stdout_file);
    stock_fputs(g_str_line0_sep, &g_stdout_file);
    stock_fputs(g_fatal_code_buf, &g_stdout_file);
    stock_fputs(g_str_space, &g_stdout_file);
    category = code / MESSAGES_PER_CLASS;
    if (category == 4) {
        stock_fputs(g_fatal_internal_msg, &g_stdout_file);
    } else if (category == 3) {
        stock_fputs(g_fatal_msg_table[code - SHCGEN_FIRST_FATAL_MESSAGE],
                    &g_stdout_file);
        severity = SHC_STAGE_STATUS_FATAL;
    }
    severity |= SHC_STAGE_MESSAGE_PRINTED;
    close_and_delete_temp_files();
    stock_exit(SHC_STAGE_EXIT_CODE(severity));
}

// The classes' ranges. shcgen_main exits with SHC_STAGE_EXIT_CODE of the run's
// greatest severity. Information gets severity 1, which no
// SHC_STAGE_STATUS_ value names.
#define FIRST_INFORMATION_MESSAGE 1
#define LAST_INFORMATION_MESSAGE 999
#define FIRST_WARNING_MESSAGE 1000
#define LAST_WARNING_MESSAGE 1999
#define FIRST_ERROR_MESSAGE 2000
#define LAST_ERROR_MESSAGE 2999
#define LAST_FATAL_MESSAGE 3999
#define LAST_INTERNAL_MESSAGE 4999
#define INFORMATION_SEVERITY 1

#define RAISE_SEVERITY(severity)                                               \
    (g_message_severity =                                                      \
         (g_message_severity > (severity)) ? g_message_severity : (severity))

void SHC_CDECL report_stage_message(int msgno, short filno,
                                    unsigned short linno, short listno,
                                    char *text)
{
    signed char found;
    const char *file_name;
    const shcgen_cmn_file_tag *src_file;

    (void)listno;
    file_name = g_request->src_file;
    found = 0;
    src_file = g_request->file_tags;
    while (src_file != 0 && !found) {
        if (src_file->tag == filno) {
            found = 1;
            file_name = src_file->name;
        }
        src_file = src_file->next;
    }
    report_message_by_code(file_name, (int)linno, msgno, text);
    if (msgno >= SHCGEN_FIRST_FATAL_MESSAGE) {
        // close_stage_files reports a failed close through here with
        // g_close_status -1, and that report mustn't close the files again.
        if (g_close_status == 0) {
            close_stage_files();
        }
        // The first test repeats the one above, as in the originals. Without
        // it, VC4.1's function has 248 bytes, not 256.
        if (msgno >= SHCGEN_FIRST_FATAL_MESSAGE &&
            msgno <= LAST_FATAL_MESSAGE) {
            stock_exit(SHCGEN_EXIT_FATAL);
        }
    }
    if (msgno >= SHCGEN_FIRST_INTERNAL_MESSAGE &&
        msgno <= LAST_INTERNAL_MESSAGE) {
        stock_exit(SHCGEN_EXIT_INTERNAL);
    }
    if (msgno >= FIRST_ERROR_MESSAGE && msgno <= LAST_ERROR_MESSAGE) {
        RAISE_SEVERITY(SHC_STAGE_STATUS_ERROR);
    }
    if (msgno >= FIRST_WARNING_MESSAGE && msgno <= LAST_WARNING_MESSAGE) {
        RAISE_SEVERITY(SHC_STAGE_STATUS_WARNING);
    }
    if (msgno >= FIRST_INFORMATION_MESSAGE &&
        msgno <= LAST_INFORMATION_MESSAGE) {
        RAISE_SEVERITY(INFORMATION_SEVERITY);
    }
}

void SHC_CDECL report_compiler_message(short filno, unsigned int linno,
                                       short msgno, const char *text,
                                       int context)
{
    shcgen_cmn_file_tag *src_file;
    const char *file_name;

    (void)context;
    file_name = 0;
    if (g_installed_cmn_info != 0) {
        src_file = g_installed_cmn_info->file_tags;
        while (src_file != 0) {
            if (filno == src_file->tag) {
                break;
            }
            src_file = src_file->next;
        }
        if (src_file != 0) {
            file_name = src_file->name;
        }
    }
    report_message_by_code(file_name, (int)(linno & 0xffffU), (int)msgno, text);
    if (msgno >= SHCGEN_FIRST_FATAL_MESSAGE) {
        close_and_delete_temp_files();
        if (msgno >= SHCGEN_FIRST_INTERNAL_MESSAGE) {
            stock_exit(SHCGEN_EXIT_INTERNAL);
        } else {
            stock_exit(SHCGEN_EXIT_FATAL);
        }
    }
}
