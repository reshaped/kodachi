// Put text in the lines of the assembly text and the listing, write the lines
// out, and lay out the listing's pages.
#include "shcasm_crt.h"
#include "shcasm_listing.h"
#include "shcasm_state.h"

// Whether a code row waits to be listed. VC6 builds the originals of R04 to R13
// only with the first spelling, and VC4.1 R03's only with the second.
#if SHC_VC6
#define CODE_ROW_WAITS (g_listing_code_row_last >= g_listing_code_row_next)
#else
#define CODE_ROW_WAITS (g_listing_code_row_next <= g_listing_code_row_last)
#endif

void SHC_CDECL put_char_at_column(short chan, char ch, short col)
{
    char text[2];

    text[0] = ch;
    text[1] = '\0';
    put_text_at_column(chan, text, col);
}

void SHC_CDECL put_text_at_column(short chan, const char *text, short col)
{
    char *scan;
    // The text past a break, from excess_next up to excess_end.
    char excess[SHCASM_TEXT_LINE_SIZE];
    char *excess_end;
    char *excess_next;

    if (g_column_starts[col] > g_output_channels[chan].cur &&
        g_line_wrap_disabled == 0) {
        g_output_channels[chan].cur = g_column_starts[col];
    }
    while (*text != '\0') {
        // The empty branch is the extra jump of R26's and R28's unoptimized
        // originals.
#if SHC_VC4 && SHC_RELEASE == 5103
        // VC4.1 builds R03's original only with the line's end read first.
        scan = g_output_channels[chan].end;
        if (g_output_channels[chan].cur < scan) {
#else
        if (g_output_channels[chan].cur < g_output_channels[chan].end) {
#endif
        } else {
            if (g_line_wrap_disabled == 1) {
                *g_output_channels[chan].cur = '\0';
                if (stock_fputs(g_output_channels[chan].start,
                                g_output_channels[chan].fp) == -1) {
                    report_message_at_source_line(0, 0, SHC_MSG_WRITE_FAILED, 0,
                                                  0);
                } else {
                    g_output_channels[chan].cur = g_output_channels[chan].start;
                }
            } else if (g_line_wrap_disabled == 0) {
                excess_end = excess_next = excess;
                scan = g_output_channels[chan].end;
                while (*scan != ',' &&
                       scan >= g_column_starts[SHCASM_FIELD_OPERAND]) {
                    scan--;
                }
                if (*scan == ',') {
                    scan++;
                    g_output_channels[chan].cur = scan;
                    while (scan < g_output_channels[chan].end) {
                        *excess_end++ = *scan++;
                    }
                } else if (chan == SHCASM_CHANNEL_TEXT) {
                    report_message_at_source_line(
                        0, 0, SHCASM_MSG_UNBREAKABLE_LINE, 0, 0);
                }
                if (chan == SHCASM_CHANNEL_TEXT) {
                    flush_src_line();
                    *g_output_channels[chan].cur = '+';
                } else {
                    flush_listing_line();
                    *g_listing_continuation_mark = '+';
                }
                if (g_column_starts[col] > g_output_channels[chan].cur) {
                    g_output_channels[chan].cur = g_column_starts[col];
                }
                while (excess_next < excess_end) {
                    *g_output_channels[chan].cur++ = *excess_next++;
                }
            }
        }
        *g_output_channels[chan].cur++ = *text++;
    }
    // A label that reaches the comment field has the line to itself.
    if (col == SHCASM_FIELD_LABEL &&
        g_output_channels[chan].cur >= g_column_starts[SHCASM_FIELD_COMMENT]) {
        if (chan == SHCASM_CHANNEL_TEXT) {
            flush_src_line();
        } else {
            flush_listing_line();
        }
    }
}

void SHC_CDECL flush_output_line(short chan)
{
    if (chan == SHCASM_CHANNEL_TEXT) {
        flush_src_line();
    } else {
        flush_listing_entry();
    }
}

void SHC_CDECL flush_listing_line(void)
{
    short i;
    short listing;

    // R26's and R28's unoptimized originals read the channel's number from a
    // local. Without it they are 109 bytes shorter.
    listing = SHCASM_CHANNEL_LISTING;
    if (g_column_starts[SHCASM_FIELD_LABEL] < g_output_channels[listing].cur ||
        CODE_ROW_WAITS) {
        if (CODE_ROW_WAITS) {
            for (i = 0; i < SHCASM_CODE_ROW_WIDTH; i++) {
                g_listing_code_field[i] =
                    g_listing_code_rows[g_listing_code_row_next][i];
            }
            g_listing_code_row_next++;
        }
        *g_output_channels[listing].cur = '\n';
        *(g_output_channels[listing].cur + 1) = '\0';
        g_listing_page_line_count++;
        if (SHCASM_PAGE_IS_FULL(g_request)) {
            emit_listing_page_header();
        }
        if (stock_fputs(g_output_channels[listing].start,
                        g_output_channels[listing].fp) == -1) {
            report_message_at_source_line(0, 0, SHC_MSG_WRITE_FAILED, 0, 0);
        }
        g_output_channels[listing].cur = g_column_starts[SHCASM_FIELD_LABEL];
        for (i = 0; i < g_output_channels[listing].buf_size; i++) {
            g_output_channels[listing].start[i] = ' ';
        }
    }
}

void SHC_CDECL emit_listing_page_header(void)
{
    short line_len;
    // The blank lines written, then the characters taken of the source file's
    // name, name_len long.
    short taken;
    short name_len;
    char *line_end;

    g_listing_page_number++;
    if (g_listing_page_number > 1) {
        for (taken = 0; taken < SHCASM_PAGE_FOOT_LINES; taken++) {
            write_listing_line(g_listing_header_buffer,
                               g_listing_header_buffer);
        }
    }
    g_listing_page_line_count = 1;
    line_len = format_listing_page_header(g_listing_header_buffer,
                                          g_listing_page_number);
    line_end = g_listing_header_buffer + line_len;
    write_listing_line(g_listing_header_buffer, line_end);
    write_listing_line(g_listing_header_buffer, g_listing_header_buffer);
    if (g_listing_page_number == 1) {
        line_len = copy_string_count(g_str_obj_listing_banner,
                                     g_listing_header_buffer);
        line_end = g_listing_header_buffer + line_len;
        write_listing_line(g_listing_header_buffer, line_end);
        write_listing_line(g_listing_header_buffer, g_listing_header_buffer);
        if (g_program_size == 0) {
            line_len = copy_string_count(g_str_obj_prog_empty,
                                         g_listing_header_buffer);
            line_end = g_listing_header_buffer + line_len;
            write_listing_line(g_listing_header_buffer, line_end);
            write_listing_line(g_listing_header_buffer,
                               g_listing_header_buffer);
            // R26 and R28 subtract 1, where a decrement is 7 bytes shorter.
            g_listing_page_line_count = (short)(g_listing_page_line_count - 1);
        } else {
            line_len = copy_string_count(g_str_file_name_prefix,
                                         g_listing_header_buffer);
            line_end = g_listing_header_buffer + line_len;
            name_len = (short)SHCASM_STRLEN(g_request->src_file);
            line_len = copy_string_to_line_width(g_request->src_file, line_end,
                                                 line_len);
            taken = line_len;
            line_end += line_len;
            write_listing_line(g_listing_header_buffer, line_end);
            while (name_len > taken) {
                line_len = copy_string_to_line_width(
                    g_str_file_name_indent, g_listing_header_buffer, 0);
                line_end = g_listing_header_buffer + line_len;
                line_len = copy_string_to_line_width(
                    g_request->src_file + taken, line_end, line_len);
                taken = (short)(taken + line_len);
                line_end += line_len;
                write_listing_line(g_listing_header_buffer, line_end);
            }
        }
    }
    if (g_program_size != 0) {
        write_listing_line(g_listing_header_buffer, g_listing_header_buffer);
        line_len =
            copy_string_count(g_str_listing_cols_1, g_listing_header_buffer);
        line_end = g_listing_header_buffer + line_len;
        line_len = copy_string_count(g_str_listing_cols_2, line_end);
        line_end += line_len;
        write_listing_line(g_listing_header_buffer, line_end);
        write_listing_line(g_listing_header_buffer, g_listing_header_buffer);
    }
}

short SHC_CDECL copy_string_count(const char *src, char *dst)
{
    short count;

    count = 0;
    while (*src != '\0') {
        *dst++ = *src++;
        count++;
    }
    *dst = *src;
    return count;
}

short SHC_CDECL copy_string_to_line_width(const char *src, char *dst, short col)
{
    int width;
    short count;

    count = 0;
    if (g_request->list_width == 0) {
        width = SHCASM_DEFAULT_LINE_WIDTH;
    } else {
        width = g_request->list_width;
    }
    while (*src != '\0' && count < width - col) {
        *dst++ = *src++;
        count++;
    }
    *dst = *src;
    return count;
}

void SHC_CDECL pad_listing_page(void)
{
    short line;

    for (line = g_listing_page_line_count; line < g_request->list_length;
         line++) {
        write_listing_line(g_listing_blank_line, g_listing_blank_line);
    }
}

void SHC_CDECL write_listing_line(char *start, char *end)
{
    *end = '\n';
    *(end + 1) = '\0';
    if (stock_fputs(start, g_output_channels[SHCASM_CHANNEL_LISTING].fp) ==
        -1) {
        report_message_at_source_line(0, 0, SHC_MSG_WRITE_FAILED, 0, 0);
    }
    g_listing_page_line_count++;
}

void SHC_CDECL flush_listing_entry(void)
{
    while (g_output_channels[SHCASM_CHANNEL_LISTING].cur >
               g_column_starts[SHCASM_FIELD_LABEL] ||
           CODE_ROW_WAITS) {
        flush_listing_line();
    }
    g_listing_code_column_pos = SHCASM_CODE_ROW_WIDTH;
    g_listing_code_row_last = -1;
    g_listing_code_row_next = 0;
}

void SHC_CDECL flush_src_line(void)
{
    char *column;
    short text;

    // As in flush_listing_line, the originals read the channel's number from a
    // local. Without it R26 and R28 are 134 bytes shorter. R10 and R32 to R03
    // are 10 bytes shorter.
    text = SHCASM_CHANNEL_TEXT;
    if (g_output_channels[text].start < g_output_channels[text].cur) {
        *g_output_channels[text].cur = '\n';
        *(g_output_channels[text].cur + 1) = '\0';
        if (stock_fputs(g_output_channels[text].start,
                        g_output_channels[text].fp) == -1) {
            report_message_at_source_line(0, 0, SHC_MSG_WRITE_FAILED, 0, 0);
        } else {
            g_output_channels[text].cur = g_output_channels[text].start;
            column = g_output_channels[text].start;
            while (column != g_output_channels[text].end) {
                *column = ' ';
                column++;
            }
        }
    }
}
