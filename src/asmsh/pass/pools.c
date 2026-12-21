// A literal pool's packets: its start, each literal with its terms and the
// lines that use it, and its padding.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_pass.h"

void SHC_CDECL queue_pool_start(int index, int count, int size,
                                asmsh_section *section)
{
    prepare_listing();
    g_pool_start.count = (short)count;
    g_pool_start.branch = (signed char)LITERAL_POOL(index).branch;
    g_pool_start.label[0] = g_listing_label[0];
    g_pool_start.label[1] = g_listing_label[1];
    g_pool_start.label[2] = g_listing_label[2];
    g_pool_start.flags = g_listing_flags;
    g_pool_start.size = (short)size;
    g_pool_start.section = section;
    write_packet(TAG_POOL, &g_pool_start, sizeof(g_pool_start));
}

void SHC_CDECL queue_pool_literal(asmsh_literal *literal)
{
    asmsh_literal *node;
    int blocks, count;

    if ((signed char)literal->flags & VALUE_UNRESOLVED) {
        g_literal_record.count = literal->count;
    } else {
        g_literal_record.count = 0;
    }
    g_literal_record.value = literal->value;
    g_literal_record.is_long = literal->is_long;
    // blocks counts the records queue_literal_lines writes, LITERAL_LINES
    // lines to each. count starts again at 0, not 1, for the line that
    // opens a record, so each record after the first is counted as 63
    // lines.
    blocks = 1;
    count = 1;
    node = literal;
    while (node->next) {
        node = node->next;
        if (++count > LITERAL_LINES) {
            blocks++;
            count = 0;
        }
    }
    g_literal_record.blocks = (short)blocks;
    g_literal_record.source = literal->source;
    g_literal_record.width = literal->width;
    write_packet(TAG_LITERAL, &g_literal_record, sizeof(g_literal_record));
    queue_literal_terms(literal);
    queue_literal_lines(literal);
}

void SHC_CDECL queue_literal_terms(asmsh_literal *literal)
{
    int i;
    asmsh_term *entry;

    if ((signed char)literal->flags & VALUE_UNRESOLVED) {
        entry = literal->terms;
        for (i = 0; i < literal->count; i++) {
            g_term_record.flags = entry->flags;
            g_term_record.kind = entry->kind;
            g_term_record.mode = entry->mode;
            g_term_record.value.high = entry->value.high;
            g_term_record.value.low = entry->value.low;
            write_packet(TAG_LITERAL_TERM, &g_term_record,
                         sizeof(g_term_record));
            entry = entry->next;
        }
        free(literal->terms);
    }
}

// The bytes of a TAG_LITERAL_LINES record that holds count lines.
#define LINES_BYTES(count)                                                     \
    (sizeof(g_literal_lines) - (LITERAL_LINES - (count)) * sizeof(int))

void SHC_CDECL queue_literal_lines(asmsh_literal *first)
{
    asmsh_literal *literal;

    literal = first;
    g_literal_lines.count = 1;
    g_literal_lines.lines[0] = literal->line;
    while (literal->next) {
        literal = literal->next;
        g_literal_lines.count++;
        g_literal_lines.lines[g_literal_lines.count - 1] = literal->line;
        if (g_literal_lines.count >= LITERAL_LINES) {
            write_packet(TAG_LITERAL_LINES, &g_literal_lines,
                         LINES_BYTES(g_literal_lines.count));
            g_literal_lines.count = 0;
        }
    }
    if (g_literal_lines.count > 0) {
        write_packet(TAG_LITERAL_LINES, &g_literal_lines,
                     LINES_BYTES(g_literal_lines.count));
    }
}

void SHC_CDECL queue_pool_padding(void)
{
    g_pool_padding = 2;
    write_packet(TAG_POOL_PADDING, &g_pool_padding, sizeof(g_pool_padding));
}

// read_record_bytes returns 0 or the bytes it read, never -1: here and in
// read_pool_padding, the originals' test of -1 never reports.
void SHC_CDECL read_literal_record(short *count, int *value, char *is_long,
                                   short *blocks,
                                   struct asmsh_source_name **source,
                                   char *width)
{
    short received;

    received =
        read_record_bytes((unsigned char *)&g_literal_record,
                          (signed char)g_packet.length & 0xff, &g_packet_queue);
    if (received == -1) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
    *count = g_literal_record.count;
    *value = g_literal_record.value;
    *is_long = (char)g_literal_record.is_long;
    *blocks = g_literal_record.blocks;
    *source = g_literal_record.source;
    *width = g_literal_record.width;
}

void SHC_CDECL read_literal_terms(int count, char width)
{
    asmsh_term *item;
    int i;
    asmsh_expression *list;

    list = g_expressions;
    item = g_term_head;
    g_expression_count = 1;
    g_operand_number = 1;
    g_current_term = NULL;
    g_current_expression = list;
    for (i = 0; i < count; i++) {
        read_packet(TAG_LITERAL_TERM, &g_term_record);
        if (!(signed char)g_term_record.kind) {
            item->type = TERM_OPERATOR;
        } else {
            item->type = TERM_VALUE;
        }
        item->subtype = EXPRESSION_PLAIN;
        item->flags = g_term_record.flags;
        item->kind = g_term_record.kind;
        item->mode = g_term_record.mode;
        item->width = 4;
        item->value.high = g_term_record.value.high;
        item->value.low = g_term_record.value.low;
        item->tail.status = 0;
        g_previous_term = g_current_term;
        g_current_term = item;
        item = item->next;
    }
    list->count = (short)count;
    list->first = g_term_head;
    list->width = width;
    g_expression_count = 1;
    g_term_count = count;
    g_operand_number = 1;
}

void SHC_CDECL read_literal_lines(short blocks, int *lines, int *count)
{
    int i, j;

    *count = 0;
    for (i = 0; i < blocks; i++) {
        read_packet(TAG_LITERAL_LINES, &g_literal_lines);
        if (i < LITERAL_ROW_RECORDS) {
            for (j = 0; j < g_literal_lines.count; j++) {
                lines[*count] = g_literal_lines.lines[j];
                (*count)++;
            }
        }
    }
}

void SHC_CDECL read_pool_padding(void)
{
    short received;

    received =
        read_record_bytes((unsigned char *)&g_pool_padding,
                          (signed char)g_packet.length & 0xff, &g_packet_queue);
    if (received == -1) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
}
