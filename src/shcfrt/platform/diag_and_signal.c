// Fallback stdout fatal I/O diagnostics, listing page headings, basename
// extraction, signal handlers, stderr phase banners before R01, and temporary
// file cleanup.
#include "shcfrt_io.h"
#include "shcfrt_request.h"

#define FATAL_TABLE_BASE 3000
#define LISTING_STAMP_WIDTH 31
#define DEFAULT_LISTING_WIDTH 128
#define PAGE_NUM_COLUMNS 4
#define PAGE_PREFIX_LEN 5

void SHC_CDECL report_fatal_io_error(int code)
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
    close_and_delete_temp_files();
    stock_exit(SHC_STAGE_EXIT_CODE(sev));
}

short SHC_CDECL format_listing_title(char *buf, short page_no)
{
    const char *title;
    int width;
    short target;
    int i;
    int digits;
    int pad;

    if (page_no < 0) {
        report_cmn_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_INTERNAL);
    }
#if SHC_RELEASE >= 5031
    title = g_title_shared;
#else
    if (g_installed_cmn_info != 0 && SHC_CMN_IS_CPP(g_installed_cmn_info)) {
        title = g_title_cpp;
    } else {
        title = g_title_c;
    }
#endif
    // strcpy and strcat return their destination unconditionally, though the
    // original tests every call against null.
    if (strcpy(buf, title) == 0) {
        report_cmn_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_INTERNAL);
    }
    if (g_installed_cmn_info->list_width != 0) {
        width = g_installed_cmn_info->list_width - LISTING_STAMP_WIDTH;
    } else {
        width = DEFAULT_LISTING_WIDTH - LISTING_STAMP_WIDTH;
    }
    for (i = 0; buf[i] != '\0'; i++) {
    }
    target = (short)(width - 1);
    for (; i <= target; i++) {
        buf[i] = ' ';
    }
    buf[i] = '\0';
    if (strcat(buf, g_installed_cmn_info->timestamp) == 0) {
        report_cmn_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_INTERNAL);
    }
    if (strcat(buf, g_str_two_spaces) == 0) {
        report_cmn_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_INTERNAL);
    }
    digits = format_decimal_recursive(page_no);
    if (digits == -1) {
        report_cmn_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_INTERNAL);
    }
    for (pad = PAGE_NUM_COLUMNS - digits; pad > 0; pad--) {
        if (strcat(g_page_prefix, g_str_space) == 0) {
            report_cmn_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
            stock_exit(SHCFRT_EXIT_INTERNAL);
        }
    }
    if (strcat(buf, g_page_prefix) == 0) {
        report_cmn_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_INTERNAL);
    }
    if (strcat(buf, g_page_num_buf) == 0) {
        report_cmn_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_INTERNAL);
    }
    if (strcat(buf, g_str_newline) == 0) {
        report_cmn_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_INTERNAL);
    }
    g_page_prefix[PAGE_PREFIX_LEN] = '\0';
    return (short)(strlen(buf) - 1U);
}

short SHC_CDECL copy_file_name(char *dst, const char *src)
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

void SHC_CDECL install_signal_handlers(int disable)
{
    if (disable != 1) {
        stock_signal(SHC_SIGINT, handle_interrupt_signal);
        stock_signal(SHC_SIGBREAK, handle_crash_signal);
        stock_signal(SHC_SIGILL, handle_crash_signal);
        stock_signal(SHC_SIGABRT, handle_crash_signal);
        stock_signal(SHC_SIGSEGV, handle_crash_signal);
    }
}

void SHC_CDECL handle_interrupt_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
    stock_exit(SHCFRT_EXIT_INTERRUPT);
}

void SHC_CDECL handle_crash_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
#if SHC_RELEASE >= 5026
    if (g_installed_cmn_info != 0 && SHC_CMN_IS_CPP(g_installed_cmn_info) &&
        g_installed_cmn_info->phase_mode == SHC_CMN_FRT &&
        g_installed_cmn_info->err_count > 0 &&
        (g_installed_cmn_info->driver_flags & SHC_CMN_STAGE_TIMES) == 0) {
        write_cmn_file(SHC_CMN_FRT, g_cmn_path);
        stock_exit(SHCFRT_EXIT_ERROR);
    }
#endif
    stock_exit(SHCFRT_EXIT_FATAL_SIGNAL);
}

#if SHC_RELEASE < 5101
void SHC_CDECL print_banner(short phase_id)
{
    stock_fputs(g_phase_banner_table[phase_id], &g_stderr_file);
    // Both arms print a newline, but the originals test phase_id. With one
    // stock_fputc, VC4.1 emits 55 bytes instead of 64.
    if (phase_id == SHC_CMN_TIL) {
        stock_fputc('\n', &g_stderr_file);
    } else {
        stock_fputc('\n', &g_stderr_file);
    }
    stock_fflush(&g_stderr_file);
}
#endif

void SHC_CDECL close_and_delete_temp_files(void)
{
    int i;

    // The loop makes this test too, and the originals make it twice. Without
    // it here, VC4.1 emits 157 bytes instead of 158, and 140 of VC6's 153
    // bytes differ.
    if (g_temp_file_count > 0) {
        for (i = 0; i < g_temp_file_count; i++) {
            if (stock_fclose(g_temp_files[i].fp) != 0) {
                report_cmn_message(0, 0, SHC_MSG_CLOSE_FAILED, 0);
                stock_exit(SHCFRT_EXIT_FATAL);
            }
            if (stock_remove(g_temp_files[i].path) != 0) {
                report_cmn_message(0, 0, SHC_MSG_DELETE_FAILED, 0);
                stock_exit(SHCFRT_EXIT_FATAL);
            }
            if (g_temp_files[i].path != 0) {
                stock_free(g_temp_files[i].path);
            }
            g_temp_files[i].fp = 0;
        }
        g_temp_file_count = 0;
    }
}
