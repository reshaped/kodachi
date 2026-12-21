// Pagination, page title and column ruler headers, padded integer formatters,
// and tab-stop column calculations for .lst source listings.
#include "shcfrt_io.h"
#include "shcfrt_macro.h"

#define LIST_RULER_WIDTH 0x84
#define LIST_FIRST_TAB 0x22
#define LIST_TAB_WIDTH 8
#define LIST_TITLE_LIMIT 0x85
#define MSG_TITLE_TOO_LONG 4428

// The originals of R04 and later place g_list_line_no with this file's data,
// so the VC6 builds define it here.
#if SHC_VC6
short g_list_line_no = 0;
#endif

void SHC_CDECL start_listing_page(void)
{
    if (g_list_page_no != 0) {
        flush_listing_page();
    }
    g_list_line_no = 1;
    g_list_page_no++;
    write_listing_title_line();
    if (g_list_page_no == 1) {
        write_listing_header();
    }
    write_listing_col_banner();
}

void SHC_CDECL write_listing_title_line(void)
{
    char title_buf[136];
    short len;

    len = (short)(format_listing_title(title_buf, g_list_page_no) + 1);
    if (len > LIST_TITLE_LIMIT) {
        report_cmn_message(g_cmn_info->src_file, 0, MSG_TITLE_TOO_LONG, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        return;
    }
    if (write_cmn_bytes(g_lst_stream->fp, title_buf, len) == -1) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    if (write_cmn_bytes(g_lst_stream->fp, g_str_newline, 1) == -1) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    g_list_line_no += 2;
}

void SHC_CDECL write_listing_header(void)
{
    int label_len;
    short rem;
    short chunk;
    char *p;

    if (write_cmn_bytes(g_lst_stream->fp, g_list_title_banner,
                        (short)c_strlen_local(g_list_title_banner)) == -1) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    g_list_line_no += 2;
    label_len = (short)c_strlen_local(g_list_filename_label);
    if (write_cmn_bytes(g_lst_stream->fp, g_list_filename_label, label_len) ==
        -1) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    p = g_cmn_info->src_file;
    rem = (short)c_strlen_local(p);
    if (g_cmn_info->list_width == 0) {
        if (write_cmn_bytes(g_lst_stream->fp, p, rem) == -1) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        if (write_cmn_bytes(g_lst_stream->fp, g_str_newline, 1) == -1) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        g_list_line_no++;
    } else {
        do {
            int avail;

            if (p != g_cmn_info->src_file) {
                if (write_cmn_bytes(g_lst_stream->fp, g_list_indent_spaces,
                                    label_len) == -1) {
                    report_cmn_message(g_cmn_info->src_file, 0,
                                       SHC_MSG_WRITE_FAILED, 0);
                    fatal_exit(SHC_STAGE_STATUS_FATAL);
                }
            }
            avail = g_cmn_info->list_width - label_len;
            chunk = (short)(rem < avail ? rem : avail);
            if (write_cmn_bytes(g_lst_stream->fp, p, chunk) == -1) {
                report_cmn_message(g_cmn_info->src_file, 0,
                                   SHC_MSG_WRITE_FAILED, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            if (write_cmn_bytes(g_lst_stream->fp, g_str_newline, 1) == -1) {
                report_cmn_message(g_cmn_info->src_file, 0,
                                   SHC_MSG_WRITE_FAILED, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            g_list_line_no++;
            p += chunk;
            rem = (short)(rem - chunk);
        } while (rem != 0);
    }
    if (write_cmn_bytes(g_lst_stream->fp, g_str_newline, 1) == -1) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    g_list_line_no++;
}

void SHC_CDECL write_listing_col_banner(void)
{
    short width;

    width = (short)(g_cmn_info->list_width != 0 ? g_cmn_info->list_width
                                                : LIST_RULER_WIDTH);
    if (write_cmn_bytes(g_lst_stream->fp, g_list_col_ruler, width) == -1) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    if (write_cmn_bytes(g_lst_stream->fp, g_str_newline, 1) == -1) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    g_list_line_no++;
}

void SHC_CDECL format_int_padded(int val, char *buf, int width)
{
    int orig;
    int i;

    orig = val;
    i = 0;
    do {
        int digit = val % 10;

        // VC6 builds the originals of R04 and later only with the magnitude
        // written out: from abs, 97 of 126 bytes differ.
        buf[i++] = (char)((digit < 0 ? -digit : digit) + '0');
        val /= 10;
    } while (val != 0);
    if (orig < 0) {
        buf[i++] = '-';
    }
    while (i < width) {
        buf[i++] = ' ';
    }
    buf[i] = '\0';
    reverse_string(buf);
}

void SHC_CDECL format_uint_padded_trunc(unsigned int val, char *dst, int width)
{
    int i;

    i = 0;
    do {
        // VC4.1 builds its originals only with abs around the remainder,
        // which gives CDQ, XOR and SUB: without it, 101 bytes for 107. VC6
        // builds the originals of R04 and later only without it: with it,
        // 132 bytes for 122.
#if SHC_VC4
        dst[i++] = (char)(abs((int)(val % 10U)) + '0');
#else
        dst[i++] = (char)((val % 10U) + '0');
#endif
        val /= 10U;
    } while (val != 0 && i < width);
    while (i < width) {
        dst[i++] = ' ';
    }
    dst[i] = '\0';
    reverse_string(dst);
}

void SHC_CDECL reverse_string(char *s)
{
    // VC4.1 builds R10's, R26's and R28's originals only with j declared
    // first. With i first, R10's tests CMP EAX,EDI and JG, where the original
    // has CMP EDI,EAX and JL.
#if SHC_VC4 && SHC_RELEASE < 5031
    int j;
    int i;
#else
    int i;
    int j;
#endif
    int tmp;

    for (i = 0, j = c_strlen_local(s) - 1; i < j; i++, j--) {
        tmp = s[i];
        s[i] = s[j];
        s[j] = (char)tmp;
    }
}

int SHC_CDECL c_strlen_local(const char *s)
{
    const char *p;

    p = s;
    while (*p != '\0') {
        p++;
    }
    return (int)(p - s);
}

void SHC_CDECL flush_listing_page(void)
{
    short i;

    if ((g_cmn_info->list_flags & SHC_LIST_OBJECT) == 0 && g_list_line_no > 0) {
        // VC6 builds the originals of R04 and later only from a do-while under
        // a test. With a for loop, 1 of the function's 113 bytes differs.
        // VC4.1 builds either.
        i = g_list_line_no;
        if (g_list_line_no > g_cmn_info->list_length) {
            return;
        }
        do {
            if (write_cmn_bytes(g_lst_stream->fp, g_str_newline, 1) == -1) {
                report_cmn_message(g_cmn_info->src_file, 0,
                                   SHC_MSG_WRITE_FAILED, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
        } while (++i <= g_cmn_info->list_length);
    }
}

int SHC_CDECL calc_tab_spaces(int col)
{
    short tab;
    int spaces;

    tab = 1;
    while (1) {
        spaces = tab * LIST_TAB_WIDTH + SHCFRT_LIST_TEXT_COLUMN - col;
        if (spaces > 0) {
            break;
        }
        tab++;
    }
    return spaces;
}
