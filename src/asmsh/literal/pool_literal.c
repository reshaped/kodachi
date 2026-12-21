// The row of a literal of a pool in the second pass, and its bytes.
#include "asmsh/text.h"
#include "asmsh_code_row.h"
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"

#if SHC_VC4 && SHC_RELEASE == 5010
// R10 addresses both fields through their containing block.
#define RENDERED_ADDRESS RENDER(render_address)
#define RENDERED_BYTES RENDER(render_bytes)
#else
#define RENDERED_ADDRESS g_render_address
#define RENDERED_BYTES g_render_bytes
#endif

// First column of the source line numbers.
#define LINES_COLUMN (TEXT_COLUMN + 21)

// Write the literal's two words to bytes, list its 2 or 4 bytes, and write
// them to the object with entry as their relocation.
#define WRITE_LITERAL(entry)                                                   \
    do {                                                                       \
        encode_words(result, bytes, 2);                                        \
        g_render_cursor = RENDERED_BYTES;                                      \
        RENDERED_BYTES[0] = data[0];                                           \
        RENDERED_BYTES[1] = data[1];                                           \
        if (!literal_is_long) {                                                \
            g_render_remaining = 2;                                            \
        } else {                                                               \
            RENDERED_BYTES[2] = data[2];                                       \
            RENDERED_BYTES[3] = data[3];                                       \
            g_render_remaining = 4;                                            \
        }                                                                      \
        emit_object_data(entry, from_bit, field_bits, data, literal_size,      \
                         NULL, &NAMED_LOCATION, byte_order);                   \
    } while (0)

// A word literal's range.
#define WORD_MIN (-32768)
#define WORD_MAX 65535

void SHC_CDECL emit_pool_literal(void)
{
    int uses[LITERAL_ROW_LINES];
    unsigned char bytes[8];
    asmsh_source_name *source;
    int uses_read;
    short status_bits;
    UNUSED_LOCAL(int idle_word);
    int i;
    int result[2];
    short queued_terms;
    short blocks;
    char literal_is_long;
    char expression_width;
    unsigned char *data;
    asmsh_expression *literal;
    int literal_size;
    short field_bits;
    int print_row;
    UNUSED_LOCAL(int unused_triple[3]);
    char *text_out;
    UNUSED_LOCAL(int unused_tail[3]);
    int record_value;
    unsigned char byte_order;
    short extracted;
    short from_bit;
    UNUSED_LOCAL(int unused[2]);

    g_source_line++;
    RENDERED_ADDRESS.high = NAMED_LOCATION.high;
    RENDERED_ADDRESS.low = NAMED_LOCATION.low;
    read_literal_record(&queued_terms, &record_value, &literal_is_long, &blocks,
                        &source, &expression_width);
    literal = g_expressions;
    g_diagnostic_path = source->path;
    from_bit = 0;
    field_bits = (short)(literal_is_long * 16 + 16);
    literal_size = field_bits / 8;
    byte_order = ORDER_REVERSED;
    data = &bytes[8 - literal_size];
    g_statement_size.high = 0;
    g_statement_size.low = literal_size;
    if (queued_terms) {
        read_literal_terms(queued_terms, expression_width);
        status_bits = evaluate_expression(literal, EVALUATE_FINAL);
        extracted = extract_operand_value(status_bits, literal, result, NULL);
        if (extracted == FIELD_ABSOLUTE) {
            literal = NULL;
            if (!literal_is_long &&
                (result[1] < WORD_MIN || result[1] > WORD_MAX)) {
                report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_835, NULL);
            }
        } else if (extracted & (FIELD_IMPORTED | FIELD_RELOCATABLE)) {
            literal->kind = EXPR_IMMEDIATE;
            result[0] = 0;
            result[1] = 0;
        } else {
            literal = NULL;
            result[0] = 0;
            result[1] = 0;
        }
        WRITE_LITERAL(literal);
    } else {
        if (!literal_is_long &&
            (record_value < WORD_MIN || record_value > WORD_MAX)) {
            report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_835, NULL);
        }
        result[0] = 0;
        result[1] = record_value;
        WRITE_LITERAL(NULL);
    }
    read_literal_lines(blocks, uses, &uses_read);
    g_file_line = uses[0];
#if SHC_VC4 && SHC_RELEASE == 5010
    for (i = 0; i < g_page_width; i++) {
        g_listing_buffer_line[i] = ' ';
    }
#else
    if (g_page_width > 0) {
        memset(g_listing_buffer_line, ' ', g_page_width);
    }
#endif
    decimal_field(g_source_line, NUMBER_WIDTH, (char *)g_listing_buffer_line);
    hex_field((const int *)&RENDERED_ADDRESS, ADDRESS_WIDTH,
              (char *)g_listing_buffer_line + ADDRESS_COLUMN);
    format_object_bytes(g_listing_buffer_line + BYTES_COLUMN,
                        g_render_remaining);
    g_render_remaining = 0;
    COPY_LABEL();
    ROW_TEXT(TEXT_COLUMN, TEXT_POOL_SOURCE, 21);
    print_row = listing_visible();
    if (print_row) {
        text_out = (char *)g_listing_buffer_line + LINES_COLUMN;
        sprintf(text_out, "%ld", (long)uses[0]);
        text_out += strlen(text_out);
        for (i = 1; uses_read > i; i++) {
            // R10's original loads the width ahead of the difference. VC4.0 at
            // /Od does so only for a product.
            if (text_out - (char *)g_listing_buffer_line >
                g_page_width * (int)sizeof(char)) {
                break;
            }
            sprintf(text_out, ",%ld", (long)uses[i]);
            text_out += strlen(text_out);
        }
        PRINT_ROW();
    }
    advance_location();
    print_listing_diagnostics();
    g_render_remaining = 0;
    clear_listing_marks();
    g_statement_size.high = 0;
    g_statement_size.low = 0;
}
