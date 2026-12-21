// A statement's listing packet: staged and queued in the first pass, and
// read back in the second, with the packets of further messages.
#include "asmsh_listing.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"

#if defined(_MSC_VER)
// The listing's state from its 16th byte, the same block as
// g_render_state.
typedef struct asmsh_label_state {
    signed char reference_index;
    unsigned char row_flags;
    unsigned char field_002[531];
    char listing_flags, listing_label[3];
    short listing_count;
    unsigned char page_break_pending, listing_saved;
} asmsh_label_state;
extern asmsh_label_state g_label_state;
#define LABEL(member) g_label_state.member

// The staged packet's flags.
typedef struct asmsh_staged_state {
    unsigned char listing_staged, repeat_listing, eof_listing, listing_hold;
} asmsh_staged_state;
extern asmsh_staged_state g_staged_state;
#define STAGED(member) g_staged_state.member
#else
#define LABEL(member) g_##member
#define STAGED(member) g_##member
#endif

// The bytes of a listing packet that holds marks messages.
#define LISTING_RECORD_SIZE(marks)                                             \
    ((char *)&g_listing_record.mark[marks] - (char *)&g_listing_record.lines)

// Fill the listing packet from the statement's state, with expanded_flag
// as the packet's expanded.
#define FILL_LISTING_RECORD(expanded_flag)                                     \
    (g_listing_record.lines = STATEMENT(statement_lines),                      \
     g_listing_record.expanded = (expanded_flag),                              \
     g_listing_record.kind = STATEMENT(statement_kind),                        \
     g_listing_record.level = STATEMENT(statement_level),                      \
     g_listing_record.row_flags = LABEL(row_flags),                            \
     g_listing_record.flags = LABEL(listing_flags),                            \
     g_listing_record.label[0] = LABEL(listing_label)[0],                      \
     g_listing_record.label[1] = LABEL(listing_label)[1],                      \
     g_listing_record.label[2] = LABEL(listing_label)[2],                      \
     g_listing_record.count = LABEL(listing_count),                            \
     g_listing_record.saved = LABEL(listing_saved),                            \
     g_listing_record.marks = MARKS(line_mark_count))

void SHC_CDECL queue_listing_record(void)
{
    int size, skip, i;

    if ((signed char)STAGED(listing_hold) == 1) {
        STAGED(listing_hold) = 0;
        return;
    }
    ensure_packet_queue();
    if (!(signed char)STAGED(listing_staged)) {
        if (!(signed char)STAGED(repeat_listing)) {
            if (!(signed char)STAGED(eof_listing) ||
                (signed char)STAGED(eof_listing) == 2) {
                prepare_listing();
            }
            FILL_LISTING_RECORD(STATEMENT(line_expanded));
            if (MARKS(line_mark_count)) {
                for (i = 0; i < MARKS(line_mark_count); i++) {
                    g_listing_record.mark[i].code = g_line_marks[i].code;
                    g_listing_record.mark[i].first = g_line_marks[i].first;
                    g_listing_record.mark[i].last = g_line_marks[i].last;
                }
                size = LISTING_RECORD_SIZE(i);
            } else {
                size = LISTING_RECORD_SIZE(0);
            }
            MARKS(line_mark_count) = 0;
            skip = 0;
        } else {
            skip = 1;
        }
    } else {
        size = LISTING_RECORD_SIZE((int)g_listing_record.marks);
        skip = 0;
    }
    if (!skip) {
        write_packet(TAG_LISTING, &g_listing_record, size);
        g_listing_pending = 0;
    }
    STAGED(listing_staged) = 0;
    STAGED(repeat_listing) = 0;
    STAGED(eof_listing) = 0;
}

void SHC_CDECL read_listing_record(void)
{
    int i;
    short bytes;

    bytes =
        read_record_bytes((unsigned char *)&g_listing_record,
                          (signed char)g_packet.length & 0xff, &g_packet_queue);
    // read_record_bytes never returns -1, so this report can't be made.
    if (bytes == -1) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
    STATEMENT(statement_lines) = g_listing_record.lines;
    STATEMENT(line_expanded) = g_listing_record.expanded;
    STATEMENT(statement_kind) = g_listing_record.kind;
    STATEMENT(statement_level) = g_listing_record.level;
    LABEL(row_flags) = g_listing_record.row_flags;
    LABEL(listing_flags) = g_listing_record.flags;
    LABEL(listing_label)[0] = g_listing_record.label[0];
    LABEL(listing_label)[1] = g_listing_record.label[1];
    LABEL(listing_label)[2] = g_listing_record.label[2];
    LABEL(listing_count) = g_listing_record.count;
    LABEL(listing_saved) = g_listing_record.saved;
    MARKS(read_mark_count) = g_listing_record.marks;
    if (MARKS(read_mark_count)) {
        MARKS(has_marks) = 1;
        for (i = 0; i < MARKS(read_mark_count); i++) {
            g_read_marks[i].code = g_listing_record.mark[i].code;
            g_read_marks[i].first = g_listing_record.mark[i].first;
            g_read_marks[i].last = g_listing_record.mark[i].last;
        }
    }
}

void SHC_CDECL stage_listing_record(void)
{
    int i, size;

    if ((signed char)STAGED(listing_staged) == 1) {
        ensure_packet_queue();
        size = LISTING_RECORD_SIZE((int)g_listing_record.marks);
        write_packet(TAG_LISTING, &g_listing_record, size);
    }
    prepare_listing();
    FILL_LISTING_RECORD(STATEMENT(from_expansion));
    for (i = 0; i < MARKS(line_mark_count); i++) {
        g_listing_record.mark[i].code = g_line_marks[i].code;
        g_listing_record.mark[i].first = g_line_marks[i].first;
        g_listing_record.mark[i].last = g_line_marks[i].last;
    }
    STAGED(listing_staged) = 1;
    MARKS(line_mark_count) = 0;
}

void SHC_CDECL collect_line_marks(void)
{
    int i;

    // R10's original leaves the loop through the break in the else.
    // Moving that exit test into the for shortens R10's code by 10 bytes.
    for (i = 0; i < MARKS(line_mark_count); i++) {
        if (g_listing_record.marks < MARK_LIMIT) {
            g_listing_record.mark[(int)g_listing_record.marks].code =
                g_line_marks[i].code;
            g_listing_record.mark[(int)g_listing_record.marks].first =
                g_line_marks[i].first;
            g_listing_record.mark[(int)g_listing_record.marks].last =
                g_line_marks[i].last;
            g_listing_record.marks++;
        } else {
            break;
        }
    }
    MARKS(line_mark_count) = 0;
}

void SHC_CDECL queue_line_marks(void)
{
    int i, size;

    ensure_packet_queue();
    g_mark_record.count = g_line_mark_count;
    for (i = 0; i < g_line_mark_count; i++) {
        g_mark_record.codes[i] = g_line_marks[i].code;
    }
    g_line_mark_count = 0;
    size = (int)((char *)&g_mark_record.codes[(int)g_mark_record.count] -
                 (char *)&g_mark_record);
    write_packet(TAG_MARKS, &g_mark_record, size);
}

void SHC_CDECL read_line_marks(void)
{
    int i;
    short bytes;

    bytes =
        read_record_bytes((unsigned char *)&g_mark_record,
                          (signed char)g_packet.length & 0xff, &g_packet_queue);
    // read_record_bytes never returns -1, so this report can't be made.
    if (bytes == -1) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
    // As in collect_line_marks, R10's original leaves the loop through
    // the break in the else. Moving that exit test into the for shortens
    // R10's code by 10 bytes.
    for (i = 0; i < g_mark_record.count; i++) {
        if (MARKS(read_mark_count) < MARK_LIMIT) {
            g_read_marks[(int)MARKS(read_mark_count)].code =
                g_mark_record.codes[i];
            MARKS(read_mark_count)++;
            MARKS(has_marks) = 1;
        } else {
            break;
        }
    }
}
