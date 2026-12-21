// The listing: pages with a title and column heads, and the source lines.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_io.h"
#include "shcprep_output.h"
#include "shcprep_request.h"
#include "shcprep_source.h"

// A failed text write reports through emit_diag_by_file_name. A failed write
// of the two binary fields of an object listing reports straight to the
// message file, through append_message.
#define LISTING_WRITE_FAILED()                                                 \
    do {                                                                       \
        emit_diag_by_file_name(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED,  \
                               0);                                             \
        finish_and_exit(SHC_STAGE_STATUS_FATAL);                               \
    } while (0)

#define WRITE_LISTING(text, bytes)                                             \
    do {                                                                       \
        if (write_cmn_bytes(g_list_stream->fp, (text), (bytes)) == -1) {       \
            LISTING_WRITE_FAILED();                                            \
        }                                                                      \
    } while (0)

void SHC_CDECL format_int_padded(int val, char *buf, int width)
{
    int number;
    int used;

    number = val;
    used = 0;
    // Take the absolute value of each remainder. The magnitude of the
    // most negative line number need not fit in a signed int.
    do {
        int digit = val % 10;
        buf[used++] = (char)('0' + (digit < 0 ? -digit : digit));
        val /= 10;
    } while (val != 0);
    if (number < 0) {
        buf[used++] = '-';
    }
    while (used < width) {
        buf[used++] = ' ';
    }
    buf[used] = '\0';
    reverse_string(buf);
}

void SHC_CDECL format_uint_padded_trunc(unsigned int val, char *dst, int width)
{
    int used;

    used = 0;
    do {
#if SHC_VC4
        // The remainder of an unsigned division is never negative, so abs
        // changes nothing. VC4.1 builds R26 to R03 only with abs, which it
        // computes with CDQ, XOR and SUB before it adds '0' in AL. Without
        // abs, VC4.1 adds '0' to DL directly. VC6 builds R04 to R13 only
        // without abs. With it, VC6 adds the CDQ, XOR and SUB.
        dst[used++] = (char)('0' + abs((int)(val % 10)));
#else
        dst[used++] = (char)('0' + val % 10);
#endif
        val /= 10;
    } while (val != 0 && used < width);
    while (used < width) {
        dst[used++] = ' ';
    }
    dst[used] = '\0';
    reverse_string(dst);
}

void SHC_CDECL reverse_string(char *s)
{
    int left;
    int right;
    int ch;

    for (left = 0, right = c_strlen(s) - 1; left < right; ++left, --right) {
        // VC6 builds R04 to R13 only with ch an int. It then loads this byte
        // with MOVSX before the other one. VC4.1 builds either.
        ch = s[left];
        s[left] = s[right];
        s[right] = (char)ch;
    }
}

int SHC_CDECL c_strlen(const char *s)
{
    const char *end;

    end = s;
    while (*end != '\0') {
        ++end;
    }
    return (int)(end - s);
}

int SHC_CDECL calc_tab_spaces(int col)
{
    short tab;
    int spaces;

    tab = 1;
#if SHC_VC4
    // VC4.1 builds R26 to R03 only with this while loop, which computes
    // spaces and tests it once before the loop. With the do loop, VC4.1
    // drops that test. VC6 builds R04 to R13 only with the do loop. With
    // this one, VC6 adds the test.
    spaces = SHCPREP_LIST_TEXT_COL + SHCPREP_LIST_TAB_WIDTH - col;
    while (spaces <= 0) {
        ++tab;
        spaces = SHCPREP_LIST_TEXT_COL + SHCPREP_LIST_TAB_WIDTH * tab - col;
    }
#else
    do {
        spaces = SHCPREP_LIST_TEXT_COL + SHCPREP_LIST_TAB_WIDTH * tab - col;
        if (spaces <= 0) {
            ++tab;
        }
    } while (spaces <= 0);
#endif
    return spaces;
}

void SHC_CDECL format_padded_filename(const char *path, char *out_buf,
                                      int width)
{
    char name[256];
    char *p;
    short length;
    short spaces;
    short i;

    p = name;
    if (copy_file_name(name, path) == -1) {
        emit_diag_by_file_name(g_cmn_info->src_file, 0,
                               SHCPREP_MSG_BAD_LISTING_PATH, 0);
        finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
    }
    length = (short)c_strlen(name);
    spaces = (short)(width - (length < width ? length : width));
    for (i = 0; i < spaces; ++i) {
        *out_buf++ = ' ';
    }
    for (; i < width; ++i) {
        *out_buf++ = *p++;
    }
}

short SHC_CDECL format_decimal_recursive(int val)
{
    int prefix;

    g_page_num_len = 0;
    prefix = val / 10;
    if (prefix != 0) {
        format_decimal_recursive(prefix);
    }
    if (val < 0) {
        val = -val;
        if (prefix == 0) {
            g_page_num_buf[g_page_num_len++] = '-';
        }
    }
    g_page_num_buf[g_page_num_len++] = (char)('0' + val % 10);
    g_page_num_buf[g_page_num_len] = '\0';
    if (g_page_num_len < SHCPREP_PAGE_NUM_LIMIT) {
        return g_page_num_len;
    }
    return -1;
}

// The date and time take 20 columns. Two spaces, "PAGE " and the page
// number fill the remaining eleven.
#define STAMP_WIDTH 31
#define DEFAULT_WIDTH 128
#define PAGE_DIGITS 4
#define PREFIX_LEN 5

#define TITLE_FAILED()                                                         \
    do {                                                                       \
        append_message(0, 0, SHC_MSG_TITLE_FAILED, 0);                         \
        stock_exit(SHCPREP_EXIT_INTERNAL);                                     \
    } while (0)

short SHC_CDECL format_listing_title(char *buf, short page_no)
{
    const char *title;
    int width;
    short last;
    int column;
    int digits;
    int spaces;

    if (page_no < 0) {
        TITLE_FAILED();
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
    // The original tests each copy, although strcpy and strcat always
    // return the destination.
    if (strcpy(buf, title) == 0) {
        TITLE_FAILED();
    }
    if (g_installed_cmn_info->list_width != 0) {
        width = g_installed_cmn_info->list_width - STAMP_WIDTH;
    } else {
        width = DEFAULT_WIDTH - STAMP_WIDTH;
    }
    for (column = 0; buf[column] != '\0'; ++column) {
    }
    // The originals cut the last column to a short. With column < width, VC4.1
    // and VC6 drop the DEC and the MOVSX that do it.
    last = (short)(width - 1);
    for (; column <= last; ++column) {
        buf[column] = ' ';
    }
    buf[column] = '\0';
    if (strcat(buf, g_installed_cmn_info->timestamp) == 0) {
        TITLE_FAILED();
    }
    if (strcat(buf, g_str_two_spaces) == 0) {
        TITLE_FAILED();
    }
    digits = format_decimal_recursive(page_no);
    if (digits == -1) {
        TITLE_FAILED();
    }
    for (spaces = PAGE_DIGITS - digits; spaces > 0; --spaces) {
        if (strcat(g_page_prefix, g_str_space) == 0) {
            TITLE_FAILED();
        }
    }
    if (strcat(buf, g_page_prefix) == 0) {
        TITLE_FAILED();
    }
    if (strcat(buf, g_page_num_buf) == 0) {
        TITLE_FAILED();
    }
    if (strcat(buf, g_str_newline) == 0) {
        TITLE_FAILED();
    }
    g_page_prefix[PREFIX_LEN] = '\0';
    return (short)(strlen(buf) - 1);
}

void SHC_CDECL write_listing_title_line(void)
{
    char title[136];
    short length;

    length = (short)(format_listing_title(title, g_list_page_no) + 1);
    if (length > SHCPREP_LIST_TITLE_LIMIT) {
        emit_diag_by_file_name(g_cmn_info->src_file, 0,
                               SHCPREP_MSG_TITLE_TOO_LONG, 0);
        finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
        return;
    }
    WRITE_LISTING(title, length);
    WRITE_LISTING(g_str_newline, 1);
    SHCPREP_LIST_LINE += 2;
}

void SHC_CDECL write_listing_header(void)
{
    int label_width;
    short remaining;
    short length;
    const char *name;
    int room;

    WRITE_LISTING(g_list_title_banner, (short)c_strlen(g_list_title_banner));
    SHCPREP_LIST_LINE += 2;

    label_width = (short)c_strlen(g_list_filename_label);
    WRITE_LISTING(g_list_filename_label, label_width);
    name = g_cmn_info->src_file;
    remaining = (short)c_strlen(name);
    if (g_cmn_info->list_width == 0) {
        WRITE_LISTING(name, remaining);
        WRITE_LISTING(g_str_newline, 1);
        ++SHCPREP_LIST_LINE;
    } else {
        do {
            if (name != g_cmn_info->src_file) {
                WRITE_LISTING(g_list_indent_spaces, label_width);
            }
            room = g_cmn_info->list_width - label_width;
            length = (short)(remaining < room ? remaining : room);
            WRITE_LISTING(name, length);
            WRITE_LISTING(g_str_newline, 1);
            ++SHCPREP_LIST_LINE;
            name += length;
            remaining -= length;
        } while (remaining != 0);
    }
    WRITE_LISTING(g_str_newline, 1);
    ++SHCPREP_LIST_LINE;
}

void SHC_CDECL write_listing_ruler(void)
{
    short width;

    width = (short)(g_cmn_info->list_width != 0 ? g_cmn_info->list_width
                                                : SHCPREP_LIST_RULER_WIDTH);
    WRITE_LISTING(g_list_col_ruler, width);
    WRITE_LISTING(g_str_newline, 1);
    ++SHCPREP_LIST_LINE;
}

void SHC_CDECL start_listing_page(void)
{
    if (g_list_page_no != 0) {
        flush_listing_page();
    }
    SHCPREP_LIST_LINE = 1;
    ++g_list_page_no;
    write_listing_title_line();
    if (g_list_page_no == 1) {
        write_listing_header();
    }
    write_listing_ruler();
}

void SHC_CDECL flush_listing_page(void)
{
    short line;
    short next;

    // VC6 builds R04 to R13 only with the line held in next. VC6 extends next
    // from AX for the first compare. With line started from SHCPREP_LIST_LINE,
    // VC6 extends SI. VC4.1 builds either.
    if ((g_cmn_info->list_flags & SHC_LIST_OBJECT) == 0 &&
        (next = SHCPREP_LIST_LINE) > 0) {
        for (line = next; line <= g_cmn_info->list_length; ++line) {
            WRITE_LISTING(g_str_newline, 1);
        }
    }
}

#define SEQUENCE_COLUMNS 5
#define NAME_COLUMNS 10
#define NUMBER_COLUMNS 6
#define MARK_COLUMNS 4
#define MARK_START (SEQUENCE_COLUMNS + 1 + NAME_COLUMNS + NUMBER_COLUMNS)
#define FOOTER_LINES 4

// SHCASM needs a location on every row, including continuations.
#define WRITE_LOCATION(field, size)                                            \
    do {                                                                       \
        if (write_cmn_bytes(g_list_stream->fp, &(field), (size)) == -1) {      \
            append_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);  \
            finish_and_exit(SHC_STAGE_STATUS_FATAL);                           \
        }                                                                      \
    } while (0)

void SHC_CDECL emit_source_listing_line(char *buf, int len, int line_no,
                                        int mode, int list_no)
{
    short overflow;
    int saved_debug;
    short continuation;
    short tab_spaces;
    char field[12];
    short i;
    short column;
    int width;

    i = 0;
    continuation = 0;
    overflow = 0;
    if (mode > 0) {
        g_list_mark_mode = mode;
    }
    if (g_list_phys_line == 0) {
        g_list_phys_line = line_no;
    }
    saved_debug = g_debug_flags;
    g_debug_flags = 0;

    if (len <= 0) {
        goto done;
    }
    while (i < len) {
        if (g_list_buf_ptr - g_list_line_buf > SHCPREP_LINE_ROOM - 1) {
            emit_diag_by_file_name(g_cur_file_ctx->file_node->name,
                                   g_list_phys_line, SHCPREP_MSG_LINE_TOO_LONG,
                                   0);
            overflow = 1;
            g_list_buf_ptr[-1] = '\n';
            break;
        }
        *g_list_buf_ptr++ = buf[i++];
    }
    if (g_list_buf_ptr[-1] != '\n') {
        goto done;
    }

    if (g_cmn_info->list_enabled == 1 &&
        ((g_cmn_info->list_flags & SHC_LIST_INCLUDE) != 0 ||
         (g_cmn_info->list_flags & SHC_LIST_OBJECT) != 0 ||
         g_cur_file_ctx == g_file_stack)) {
        --g_list_buf_ptr;
        buf = g_list_line_buf;
        tab_spaces = 0;
        do {
            if (g_cmn_info->list_flags & SHC_LIST_OBJECT) {
                WRITE_LOCATION(g_cur_file_ctx->file_node->tag, 2);
                WRITE_LOCATION(g_list_phys_line, 4);
            }
            if ((g_list_page_no == 0 ||
                 (g_cmn_info->list_length != 0 &&
                  SHCPREP_LIST_LINE >
                      g_cmn_info->list_length - FOOTER_LINES)) &&
                (g_cmn_info->list_flags & SHC_LIST_OBJECT) == 0) {
                start_listing_page();
            }

            if (continuation == 0) {
                int written;

                continuation = 1;
                if (g_cmn_info->list_flags & SHC_LIST_OBJECT) {
                    written = write_cmn_bytes(g_list_stream->fp, "     ",
                                              SEQUENCE_COLUMNS);
                } else {
                    format_uint_padded_trunc((unsigned int)list_no, field,
                                             SEQUENCE_COLUMNS);
                    written = write_cmn_bytes(g_list_stream->fp, field,
                                              SEQUENCE_COLUMNS);
                }
                if (written == -1) {
                    LISTING_WRITE_FAILED();
                }
                field[0] = ' ';
                format_padded_filename(g_cur_file_ctx->file_node->name,
                                       field + 1, NAME_COLUMNS);
                WRITE_LISTING(field, NAME_COLUMNS + 1);
                format_int_padded(g_list_phys_line, field, NUMBER_COLUMNS);
                WRITE_LISTING(field, NUMBER_COLUMNS);

                // VC4.1 builds R26 to R03 only with width set in each arm. Set
                // once above them, width leaves VC4.1 5 bytes short. VC6
                // builds either.
                if (g_list_mark_mode == SHCPREP_LIST_SKIPPED) {
                    width = MARK_COLUMNS;
                    WRITE_LISTING(" X  ", width);
                } else if (g_list_mark_mode == SHCPREP_LIST_EXPANDED) {
                    width = MARK_COLUMNS;
                    WRITE_LISTING("  E ", width);
                } else {
                    width = MARK_COLUMNS;
                    WRITE_LISTING("    ", width);
                }
                column = (short)(MARK_START + width);
            } else {
                WRITE_LISTING("                         +",
                              SHCPREP_LIST_TEXT_COL);
                column = SHCPREP_LIST_TEXT_COL;
                // The next tab clears this remainder. A third row still
                // repeats the spaces left over from the first.
                if (tab_spaces != 0) {
                    width = tab_spaces;
                    WRITE_LISTING(g_list_spaces, width);
                    column += (short)width;
                }
            }

            while (buf < g_list_buf_ptr && (g_cmn_info->list_width == 0 ||
                                            column < g_cmn_info->list_width)) {
                if (is_mb_lead_char(*buf)) {
                    width = get_mb_char_columns(buf);
                    if (g_cmn_info->list_width != 0 &&
                        column + width > g_cmn_info->list_width) {
                        break;
                    }
                    WRITE_LISTING(buf, get_mb_char_bytes(*buf));
                    column += (short)width;
                    buf += get_mb_char_bytes(*buf);
                } else {
                    if (*buf == '\t') {
                        tab_spaces = (short)calc_tab_spaces(column);
                        if (g_cmn_info->list_width != 0) {
                            int left = g_cmn_info->list_width - column;
                            width = tab_spaces < left ? tab_spaces : left;
                        } else {
                            width = tab_spaces;
                        }
                        WRITE_LISTING(g_list_spaces, width);
                        tab_spaces -= (short)width;
                    } else if (*buf == '\v' || *buf == '\f') {
                        width = 1;
                        WRITE_LISTING(g_list_spaces, width);
                    } else {
                        width = 1;
                        WRITE_LISTING(buf, width);
                    }
                    ++buf;
                    column += (short)width;
                }
            }
            WRITE_LISTING("\n", 1);
            ++SHCPREP_LIST_LINE;
        } while (buf < g_list_buf_ptr);
    }
    g_list_buf_ptr = g_list_line_buf;
    g_list_mark_mode = 0;
    g_list_phys_line = 0;

done:
    g_debug_flags = saved_debug;
    if (overflow) {
        g_cur_line_buf += c_strlen(g_cur_line_buf);
        finish_and_exit(SHC_STAGE_STATUS_FATAL);
    }
}
