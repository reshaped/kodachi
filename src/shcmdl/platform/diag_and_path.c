// The request's messages: the banner before R01, report_cmn_message, and
// fatal_error_exit for a message file that can't be written. The path helpers
// and find_switch_offset are here too.
#include "shcmdl_request.h"

// The most bytes of a message's text that its record holds.
#define MSG_ARG_MAX 0xff

#if SHC_RELEASE < 5101
void SHC_CDECL print_banner(short phase)
{
    stock_fputs(g_phase_banners[phase], &g_stderr_file);
    // The original tests the phase, and writes a newline either way.
    if (phase == SHC_CMN_TIL) {
        stock_fputc('\n', &g_stderr_file);
    } else {
        stock_fputc('\n', &g_stderr_file);
    }
    stock_fflush(&g_stderr_file);
}
#endif

short SHC_CDECL report_cmn_message(const char *file, int linno, int code,
                                   const char *extra)
{
    // VC4.1 builds R10's original only with the locals in this order. In the
    // other releases' order file_node is in EDX, not ESI, and 30 of 610 bytes
    // differ.
#if SHC_RELEASE == 5010
    shc_cmn_file_tag *file_node;
    unsigned char extra_len;
    short code_val;
    short col_val;
    short file_id;
    int line_val;
    shc_file *fp;
    int cat;
    short raw_len;
#else
    shc_file *fp;
    int cat;
    int line_val;
    short file_id;
    short col_val;
    short code_val;
    unsigned char extra_len;
    short raw_len;
    shc_cmn_file_tag *file_node;
#endif

    if (g_installed_cmn_info != 0) {
        // The record names file by its tag in file_tags, or by 0 if it isn't
        // there. A null file takes the first entry's.
        file_node = g_installed_cmn_info->file_tags;
        while (file_node != 0 && file != 0 &&
               strcmp(file_node->name, file) != 0) {
            file_node = file_node->next;
        }
        if (file_node == 0) {
            file_id = 0;
        } else {
            file_id = file_node->tag;
        }
        // VC6 builds R04 to R13's original only with col_val stored last of
        // the three: 41 of 629 bytes differ with it first. VC4.1 builds R10 to
        // R03 either way.
        code_val = (short)code;
        line_val = linno;
        col_val = 0;
        cat = code / 1000;
        if (cat >= 1 ||
            (g_installed_cmn_info->driver_flags & SHC_CMN_SHOW_INFO) != 0 ||
            (signed char)g_installed_cmn_info->message_all == 1) {
            fp = stock_fopen(g_installed_cmn_info->msg_path, g_mode_ab);
            if (fp == 0) {
                fatal_error_exit(SHC_MSG_OPEN_FAILED);
            }
            if (write_cmn_bytes(fp, &code_val, 2) == -1) {
                fatal_error_exit(SHC_MSG_WRITE_FAILED);
            }
            if (write_cmn_bytes(fp, &line_val, 4) == -1) {
                fatal_error_exit(SHC_MSG_WRITE_FAILED);
            }
            if (write_cmn_bytes(fp, &col_val, 2) == -1) {
                fatal_error_exit(SHC_MSG_WRITE_FAILED);
            }
            if (write_cmn_bytes(fp, &file_id, 2) == -1) {
                fatal_error_exit(SHC_MSG_WRITE_FAILED);
            }
            // The text's length counts its NUL. A text of up to MSG_ARG_MAX
            // bytes with its NUL is written whole, and a longer one is cut to
            // its first MSG_ARG_MAX, without the NUL. raw_len is a short, so
            // a text of 32767 bytes or more can wrap it below MSG_ARG_MAX.
            // The record then takes raw_len's low byte as the length. A low
            // byte of 0 fails the write, and fatal_error_exit reports
            // SHC_MSG_WRITE_FAILED.
            if (extra != 0) {
                raw_len = (short)(strlen(extra) + 1U);
                extra_len = MSG_ARG_MAX;
                if (raw_len < MSG_ARG_MAX) {
                    extra_len = (unsigned char)raw_len;
                }
                if (write_cmn_bytes(fp, &extra_len, 1) == -1) {
                    fatal_error_exit(SHC_MSG_WRITE_FAILED);
                }
                if (write_cmn_bytes(fp, extra, extra_len) == -1) {
                    fatal_error_exit(SHC_MSG_WRITE_FAILED);
                }
            } else {
                extra_len = 0;
                if (write_cmn_bytes(fp, &extra_len, 1) == -1) {
                    fatal_error_exit(SHC_MSG_WRITE_FAILED);
                }
            }
            if (stock_fclose(fp) != 0) {
                fatal_error_exit(SHC_MSG_CLOSE_FAILED);
            }
            if (cat == 2 || cat == 6) {
                g_installed_cmn_info->err_count++;
            } else if (cat == 1 || cat == 5) {
                g_installed_cmn_info->warn_count++;
            } else if (cat == 0) {
                g_installed_cmn_info->info_count++;
            }
        }
    }
    return 0;
}

void SHC_CDECL fatal_error_exit(int code)
{
    short sev;
    int cat;

    sev = SHC_STAGE_STATUS_INTERNAL;
    stock_sprintf(g_fatal_code_buf, g_fmt_pct_d, code);
    stock_fputs(g_str_nl_indent, &g_stdout_file);
    stock_fputs(g_installed_cmn_info->src_file, &g_stdout_file);
    stock_fputs(g_str_line0_sep, &g_stdout_file);
    stock_fputs(g_fatal_code_buf, &g_stdout_file);
    stock_fputs(g_str_space, &g_stdout_file);
    cat = code / 1000;
    if (cat == 4) {
        stock_fputs(g_fatal_internal_msg, &g_stdout_file);
    } else if (cat == 3) {
        stock_fputs(g_fatal_msg_table[code - FATAL_TABLE_BASE], &g_stdout_file);
        sev = SHC_STAGE_STATUS_FATAL;
    }
    sev |= SHC_STAGE_MESSAGE_PRINTED;
    remove_temp_files();
    stock_exit(SHC_STAGE_EXIT_CODE(sev));
}

short SHC_CDECL copy_file_basename(char *dst, char *src)
{
    short off;
    short rc;

    rc = 0;
    if (src == 0 || dst == 0) {
        return -1;
    }
    off = (short)find_basename_offset(src);
    if (off == 0) {
        rc = 1;
    }
    copy_path_string(dst, src + off);
    return rc;
}

int SHC_CDECL find_basename_offset(const char *path)
{
    int i;

    for (i = 0; path[i] != '\0'; i++) {
    }
    while (i >= 0) {
        if (path[i] == '\\' || path[i] == ':' || path[i] == '/') {
            break;
        }
        i--;
    }
    return i + 1;
}

int SHC_CDECL copy_path_string(char *dst, char *src)
{
    short i;

    i = 0;
    while ((dst[i] = src[i]) != '\0') {
        i++;
    }
    // The loop has copied the NUL already. Without this store VC4.1 has 41
    // bytes, not 48, and 21 of VC6's 46 differ.
    dst[i] = '\0';
    return 0;
}

int SHC_CDECL find_switch_offset(shc_cmn_info *info, int key, int *out_val)
{
    shc_cmn_switch *node;
    int val;

    if (info == 0) {
        return 0;
    }
    node = info->switch_positions;
    val = 0;
    while (node != 0) {
        if (node->switch_id == key) {
            val = node->file_offset;
            break;
        }
        node = node->next;
    }
    if (node != 0) {
        *out_val = val;
        return 1;
    }
    return 0;
}
