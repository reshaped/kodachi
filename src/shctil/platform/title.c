// Print a phase's banner, and write a listing page's title.
#include "shctil_listing.h"
#include "shctil_request.h"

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

// The length of "PAGE ", and the columns a page number is right-aligned
// in.
#define SHCTIL_PAGE_LABEL_LEN 5
#define SHCTIL_PAGE_DIGITS 4
// The columns a title's time, two spaces, "PAGE " and page number take,
// and the columns the compiler's title is padded to without a list_width.
#define SHCTIL_TITLE_TAIL_WIDTH 31
#define SHCTIL_TITLE_DEFAULT_WIDTH 97

short SHC_CDECL format_listing_title(char *buf, short page_no)
{
    char *title;
    int width;
    int i;
    int digits;

    if (page_no < 0) {
        report_fatal_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_INTERNAL);
    }
#if SHC_RELEASE >= 5031
    title = g_c_title_str;
#else
    if (g_cmn_info != 0 && g_cmn_info->cpp_info != 0) {
        title = g_cpp_title_str;
    } else {
        title = g_c_title_str;
    }
#endif
    // The original tests each copy's result, though strcpy and strcat
    // never return null.
    if (strcpy(buf, title) == 0) {
        report_fatal_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_INTERNAL);
    }
    if (g_cmn_info->list_width != 0) {
        width = g_cmn_info->list_width - SHCTIL_TITLE_TAIL_WIDTH;
    } else {
        width = SHCTIL_TITLE_DEFAULT_WIDTH;
    }
    for (i = 0; buf[i] != '\0'; i++) {
    }
    // The original finds the last column with a DEC. A MOVSX then
    // sign-extends its low 16 bits. With i < width, VC4.1 and VC6 drop both
    // instructions in every release.
    for (; i <= (short)(width - 1); i++) {
        buf[i] = ' ';
    }
    buf[i] = '\0';
    if (strcat(buf, g_cmn_info->timestamp) == 0) {
        report_fatal_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_INTERNAL);
    }
    if (strcat(buf, g_str_two_spaces) == 0) {
        report_fatal_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_INTERNAL);
    }
    digits = format_page_number(page_no);
    if (digits == -1) {
        report_fatal_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_INTERNAL);
    }
    for (i = SHCTIL_PAGE_DIGITS - digits; i > 0; i--) {
        if (strcat(g_page_label_buf, g_str_space) == 0) {
            report_fatal_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
            stock_exit(SHCTIL_EXIT_INTERNAL);
        }
    }
    if (strcat(buf, g_page_label_buf) == 0) {
        report_fatal_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_INTERNAL);
    }
    if (strcat(buf, g_page_num_buf) == 0) {
        report_fatal_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_INTERNAL);
    }
    if (strcat(buf, g_str_newline) == 0) {
        report_fatal_message(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_INTERNAL);
    }
    g_page_label_buf[SHCTIL_PAGE_LABEL_LEN] = '\0';
    return (short)(strlen(buf) - 1);
}

short SHC_CDECL format_page_number(int val)
{
    int quot;

    g_page_num_len = 0;
    quot = val / 10;
    if (quot != 0) {
        format_page_number(quot);
    }
    if (val < 0) {
        val = -val;
        if (quot == 0) {
            g_page_num_buf[g_page_num_len++] = '-';
        }
    }
    g_page_num_buf[g_page_num_len++] = (char)(val % 10 + '0');
    g_page_num_buf[g_page_num_len] = '\0';
    if (g_page_num_len < SHCTIL_PAGE_NUM_LIMIT) {
        return g_page_num_len;
    }
    return -1;
}
