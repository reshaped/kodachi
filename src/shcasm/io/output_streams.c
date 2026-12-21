// The three output channels, and channel 0, the spool.

#include "shcasm_crt.h"
#include "shcasm_input.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_state.h"
#include "shcasm_sysrof.h"

// What a flushed line adds to its text: a newline and a NUL.
#define LINE_END_ROOM 2

// The columns of a listing line: the section, the location, the object code,
// the mark of a continued line and the assembly text.
#define LISTING_SECTION_COLUMN 0
#define LISTING_LOCATION_COLUMN 4
#define LISTING_CODE_COLUMN 13
#define LISTING_CONTINUATION_COLUMN 24
#define LISTING_TEXT_COLUMN 26

#define FILL_LINE_WITH_SPACES(ch)                                              \
    {                                                                          \
        pos = g_output_channels[ch].start;                                     \
        for (i = 0; i < g_output_channels[ch].buf_size; i++) {                 \
            *pos = ' ';                                                        \
            pos++;                                                             \
        }                                                                      \
    }

// Give both relocation buffers what a record holds besides its tag, its length
// and its checksum.
#define NEW_RELOCATION_BUFFER(buffer, cursor, end)                             \
    {                                                                          \
        (buffer) = (cursor) = (char *)stock_malloc(buffer_bytes);              \
        if ((buffer) == 0) {                                                   \
            report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0,    \
                                          0);                                  \
        }                                                                      \
        (end) = (cursor) + buffer_bytes;                                       \
    }

void SHC_CDECL open_output_stream(short ch)
{
    char *pos;
    char *path;
    int buffer_bytes;
    short i;

    g_output_channels[SHCASM_CHANNEL_LISTING].buf_size =
        (short)((g_request->list_width == 0 ? SHCASM_DEFAULT_LINE_WIDTH
                                            : g_request->list_width) +
                LINE_END_ROOM);
    path = get_output_stream_path(ch);
#if SHC_RELEASE >= 5101
    if (ch == SHCASM_CHANNEL_TEXT) {
        buffer_bytes =
            g_output_channels[ch].buf_size + SHCASM_LINE_DIRECTIVE_ROOM;
    } else {
        buffer_bytes = g_output_channels[ch].buf_size;
    }
    g_output_channels[ch].start = (char *)stock_malloc(buffer_bytes);
#else
    g_output_channels[ch].start =
        (char *)stock_malloc(g_output_channels[ch].buf_size);
#endif
    if (g_output_channels[ch].start == 0) {
        report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
    }
#if SHC_RELEASE >= 5103
    if (ch == SHCASM_CHANNEL_TEXT) {
        g_output_channels[ch].end = g_output_channels[ch].start + buffer_bytes -
                                    SHCASM_LINE_DIRECTIVE_ROOM;
    } else {
        g_output_channels[ch].end = g_output_channels[ch].start + buffer_bytes;
    }
#elif SHC_RELEASE == 5101
    g_output_channels[ch].end = g_output_channels[ch].start + buffer_bytes;
#else
    g_output_channels[ch].end =
        g_output_channels[ch].start + g_output_channels[ch].buf_size;
#endif
    SHCASM_OPEN_STREAM(g_output_channels[ch].fp,
                       stock_fopen(path, g_output_channels[ch].mode));
    g_output_channels[ch].spilled = 1;
    g_output_channels[ch].flags = 0;
    if (*g_output_channels[ch].mode == 'r') {
        g_output_channels[ch].cur = g_output_channels[ch].end;
    } else {
        g_output_channels[ch].cur = g_output_channels[ch].start;
    }
    if (ch == SHCASM_CHANNEL_OBJECT) {
        g_output_channels[ch].end--; // Room for a record's checksum.
        buffer_bytes =
            g_output_channels[ch].buf_size - (SHCASM_SYSROF_HEAD_BYTES + 1);
        NEW_RELOCATION_BUFFER(g_object_data_buffer, g_object_data_cursor,
                              g_object_data_end);
        NEW_RELOCATION_BUFFER(g_object_expr_buffer, g_object_expr_cursor,
                              g_object_expr_end);
    }
    if (ch == SHCASM_CHANNEL_TEXT) {
        g_output_channels[ch].end -= LINE_END_ROOM;
        FILL_LINE_WITH_SPACES(ch);
        g_column_starts[SHCASM_FIELD_LABEL] = g_output_channels[ch].start;
        g_column_starts[SHCASM_FIELD_MNEMONIC] =
            g_output_channels[ch].start + SHCASM_MNEMONIC_COLUMN;
        g_column_starts[SHCASM_FIELD_OPERAND] =
            g_output_channels[ch].start + SHCASM_OPERAND_COLUMN;
        g_column_starts[SHCASM_FIELD_COMMENT] =
            g_output_channels[ch].start + SHCASM_COMMENT_COLUMN;
    }
    if (ch == SHCASM_CHANNEL_LISTING) {
        g_output_channels[ch].end -= LINE_END_ROOM;
        FILL_LINE_WITH_SPACES(ch);
        g_listing_section_field =
            g_output_channels[SHCASM_CHANNEL_LISTING].start +
            LISTING_SECTION_COLUMN;
        g_listing_location_field =
            g_output_channels[SHCASM_CHANNEL_LISTING].start +
            LISTING_LOCATION_COLUMN;
        g_listing_code_field = g_output_channels[SHCASM_CHANNEL_LISTING].start +
                               LISTING_CODE_COLUMN;
        g_listing_continuation_mark =
            g_output_channels[SHCASM_CHANNEL_LISTING].start +
            LISTING_CONTINUATION_COLUMN;
        g_column_starts[SHCASM_FIELD_LABEL] =
            g_output_channels[SHCASM_CHANNEL_LISTING].start +
            LISTING_TEXT_COLUMN;
        g_column_starts[SHCASM_FIELD_MNEMONIC] =
            g_output_channels[SHCASM_CHANNEL_LISTING].start +
            LISTING_TEXT_COLUMN + SHCASM_MNEMONIC_COLUMN;
        g_column_starts[SHCASM_FIELD_OPERAND] =
            g_output_channels[SHCASM_CHANNEL_LISTING].start +
            LISTING_TEXT_COLUMN + SHCASM_OPERAND_COLUMN;
        g_column_starts[SHCASM_FIELD_COMMENT] =
            g_output_channels[SHCASM_CHANNEL_LISTING].start +
            LISTING_TEXT_COLUMN + SHCASM_COMMENT_COLUMN;
        // No object code is listed yet. Its next byte starts a row, and the
        // first line flushed starts a page.
        g_listing_code_row_last = -1;
        g_listing_code_row_next = 0;
        g_listing_code_column_pos = SHCASM_CODE_ROW_WIDTH;
        g_listing_page_number = 0;
        g_listing_page_line_count =
            (short)(g_request->list_length - SHCASM_PAGE_FOOT_LINES);
    }
}

char *SHC_CDECL get_output_stream_path(int stream_id)
{
    char *path;

    switch ((short)stream_id) {
    case SHCASM_CHANNEL_OBJECT:
    case SHCASM_CHANNEL_TEXT:
        path = g_request->output_path;
        break;
    case SHCASM_CHANNEL_LISTING:
        path = g_request->list_path;
        break;
    default:
#if !defined(_MSC_VER)
        // The original returns path unset for any other channel.
        path = 0;
#endif
        break;
    }
    return path;
}

void SHC_CDECL close_output_stream(short ch)
{
    stock_free(g_output_channels[ch].start);
    if (ch == SHCASM_CHANNEL_OBJECT) {
        stock_free(g_object_data_buffer);
        stock_free(g_object_expr_buffer);
    }
    SHCASM_CLOSE_STREAM(g_output_channels[ch].fp);
}

void SHC_CDECL allocate_spool_buffer(void)
{
    short ch;

    // The originals read the spool's number from a local. Without it R26 and
    // R28 are 109 bytes shorter, and 25 bytes of VC6's code differ.
    ch = SHCASM_CHANNEL_SPOOL;
    g_output_channels[ch].start = g_output_channels[ch].cur =
        (char *)stock_malloc(g_output_channels[ch].buf_size);
    if (g_output_channels[ch].start == 0) {
        report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
    }
    g_output_channels[ch].end =
        g_output_channels[ch].start + g_output_channels[ch].buf_size;
}

short SHC_CDECL read_spool_byte(void)
{
    short ch;
    short decision;

    // R26 and R28 read the spool's number from a local. Without it they are
    // 120 bytes shorter.
    ch = SHCASM_CHANNEL_SPOOL;
    if (g_output_channels[ch].cur >= g_output_channels[ch].end) {
        SHCASM_READ_BYTES(g_output_channels[ch].fp, g_output_channels[ch].start,
                          g_output_channels[ch].buf_size);
        g_output_channels[ch].cur = g_output_channels[ch].start;
    }
    decision = *g_output_channels[ch].cur;
    g_output_channels[ch].cur++;
    return decision;
}

// The spool's channel.
#define SPOOL g_output_channels[SHCASM_CHANNEL_SPOOL]

void SHC_CDECL record_size_decision_byte(int value)
{
    if (SPOOL.cur >= SPOOL.end) {
        if (SPOOL.spilled == 0) {
            SHCASM_OPEN_STREAM(SPOOL.fp, open_temp_file());
            SPOOL.spilled = 1;
        }
        SHCASM_WRITE_BYTES(SPOOL.fp, SPOOL.start, SPOOL.buf_size);
        SPOOL.cur = SPOOL.start;
    }
    *SPOOL.cur = (char)value;
    SPOOL.cur++;
}

void SHC_CDECL rewind_size_decision_stream(void)
{
    short used;

    if (SPOOL.spilled == 1) {
        used = (short)(SPOOL.cur - SPOOL.start);
        SHCASM_WRITE_BYTES(SPOOL.fp, SPOOL.start, used);
        // The first read finds the buffer used up, and refills it.
        SPOOL.cur = SPOOL.end;
        SHCASM_SEEK_STREAM(SPOOL.fp, 0);
    } else {
        SPOOL.cur = SPOOL.start;
    }
}

void SHC_CDECL free_size_decision_stream_buffer(void)
{
    short ch;

    // R26 and R28 read the spool's number from a local. Without it they are 46
    // bytes shorter.
    ch = SHCASM_CHANNEL_SPOOL;
    if (g_output_channels[ch].spilled == 1) {
        g_output_channels[ch].spilled = 0;
    }
    stock_free(g_output_channels[ch].start);
}
