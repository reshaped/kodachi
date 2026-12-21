// Write the title line of a listing page, and the page number in it.
#include "shcasm_crt.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_request.h"

// The length of "PAGE ", and the columns a page number is right-aligned in.
#define PAGE_LABEL_LEN 5
#define PAGE_DIGITS 4
// The columns that a title's time, two spaces, "PAGE " and page number take,
// and the columns the compiler's title is padded to without a list_width.
#define TITLE_TAIL_WIDTH 31
#define TITLE_DEFAULT_WIDTH 97

short SHC_CDECL format_listing_page_header(char *buf, int page_no)
{
    char *title;
    int width;
    int i;
    int digits;

    if ((short)page_no < 0) {
        report_message_by_code(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCASM_EXIT_INTERNAL);
    }
#if SHC_RELEASE >= 5031
    title = g_c_title_str;
#else
    if (g_common_info != 0 && g_common_info->cpp_info != 0) {
        title = g_cpp_title_str;
    } else {
        title = g_c_title_str;
    }
#endif
    // The original tests each copy's result, though strcpy and strcat never
    // return null.
    if (strcpy(buf, title) == 0) {
        report_message_by_code(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCASM_EXIT_INTERNAL);
    }
    if (g_common_info->list_width != 0) {
        width = g_common_info->list_width - TITLE_TAIL_WIDTH;
    } else {
        width = TITLE_DEFAULT_WIDTH;
    }
    for (i = 0; buf[i] != '\0'; i++) {
    }
    for (; i <= (short)(width - 1); i++) {
        buf[i] = ' ';
    }
    buf[i] = '\0';
    if (strcat(buf, g_common_info->timestamp) == 0) {
        report_message_by_code(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCASM_EXIT_INTERNAL);
    }
    if (strcat(buf, g_str_two_spaces) == 0) {
        report_message_by_code(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCASM_EXIT_INTERNAL);
    }
    digits = format_page_number((short)page_no);
    if (digits == -1) {
        report_message_by_code(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCASM_EXIT_INTERNAL);
    }
    for (i = PAGE_DIGITS - digits; i > 0; i--) {
        if (strcat(g_page_label_buf, g_str_space) == 0) {
            report_message_by_code(0, 0, SHC_MSG_TITLE_FAILED, 0);
            stock_exit(SHCASM_EXIT_INTERNAL);
        }
    }
    if (strcat(buf, g_page_label_buf) == 0) {
        report_message_by_code(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCASM_EXIT_INTERNAL);
    }
    if (strcat(buf, g_page_num_buf) == 0) {
        report_message_by_code(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCASM_EXIT_INTERNAL);
    }
    if (strcat(buf, g_str_newline) == 0) {
        report_message_by_code(0, 0, SHC_MSG_TITLE_FAILED, 0);
        stock_exit(SHCASM_EXIT_INTERNAL);
    }
    g_page_label_buf[PAGE_LABEL_LEN] = '\0';
    return (short)(strlen(buf) - 1);
}

short SHC_CDECL format_page_number(int val)
{
    int rest;

    g_page_num_len = 0;
    rest = val / 10;
    if (rest != 0) {
        format_page_number(rest);
    }
    if (val < 0) {
        val = -val;
        if (rest == 0) {
            g_page_num_buf[g_page_num_len++] = '-';
        }
    }
    g_page_num_buf[g_page_num_len++] = (char)(val % 10 + '0');
    g_page_num_buf[g_page_num_len] = '\0';
    if (g_page_num_len < SHCASM_PAGE_NUM_LIMIT) {
        return g_page_num_len;
    }
    return -1;
}
