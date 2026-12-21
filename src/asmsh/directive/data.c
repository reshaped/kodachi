// The integer and string data directives, .DATA, .DATAB, .SDATA, .SDATAB,
// .SDATAC, .SDATAZ and .XDATA, and the reservations, .RES, .SRES, .SRESC
// and .SRESZ, in both passes. Handlers that differ in little share a body
// as a macro, since each original holds its own.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_number.h"
#include "asmsh_pass.h"
#include "asmsh_symbol.h"
#include "asmsh_sysrof.h"

// Begin a statement that stores data, as asmsh_directive.h says.
#define BEGIN_DATA()                                                           \
    ensure_current_section();                                                  \
    flush_pool_at_data();                                                      \
    open_line_entry(LINE_STATEMENT);                                           \
    define_directive_label();                                                  \
    track_loop_statement(&LOCATION, TRACK_DATA, 0)

// A size's code, the bytes of its item, for .W and .L.
#define SUFFIX_WORD 2
#define SUFFIX_LONG 4

// Report an item of 2 or 4 bytes at an address its size doesn't divide.
#define CHECK_ALIGNMENT(suffix)                                                \
    if ((signed char)(suffix)->code == SUFFIX_WORD) {                          \
        if (LOCATION.low & 1) {                                                \
            report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_816, NULL);           \
        }                                                                      \
    } else if ((signed char)(suffix)->code == SUFFIX_LONG &&                   \
               (LOCATION.low & 3)) {                                           \
        report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_816, NULL);               \
    }

#define CLEAR_SIZE()                                                           \
    g_statement_size.high = 0;                                                 \
    g_statement_size.low = 0

// .DATA's and .XDATA's body in the first pass. letter names the local for
// the size's letter, which lies at another place in each of R10's two
// frames: VC4.0 at /Od places a local by its name.
#define QUEUE_DATA(directive, letter)                                          \
    asmsh_expression *expression;                                              \
    const asmsh_suffix *size_entry;                                            \
    int bytes, unaligned, empty;                                               \
    char letter;                                                               \
                                                                               \
    BEGIN_DATA();                                                              \
    read_suffix(&bytes, &letter);                                              \
    g_statement_size.high = 0;                                                 \
    g_statement_size.low = bytes;                                              \
    g_row_flags = 0;                                                           \
    PACKET[0] = directive;                                                     \
    PACKET[1] = (unsigned char)bytes;                                          \
    queue_packet(TAG_DIRECTIVE, 2);                                            \
    unaligned = 0;                                                             \
    g_field_separator = ',';                                                   \
    while (g_field_separator == ',') {                                         \
        size_entry = g_suffix;                                                 \
        if ((signed char)size_entry->code == SUFFIX_WORD) {                    \
            if ((LOCATION.low & 1) && !unaligned) {                            \
                unaligned = 1;                                                 \
                report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_816, NULL);       \
            }                                                                  \
        } else if ((signed char)size_entry->code == SUFFIX_LONG &&             \
                   (LOCATION.low & 3) && !unaligned) {                         \
            unaligned = 1;                                                     \
            report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_816, NULL);           \
        }                                                                      \
        empty = read_integer_field(&expression, 4);                            \
        if (!empty) {                                                          \
            g_row_flags = ROW_DATA;                                            \
            emit_value_group(expression);                                      \
            advance_location();                                                \
        }                                                                      \
    }                                                                          \
    queue_packet(TAG_VALUE_END, 0);                                            \
    CLEAR_SIZE()

#if SHC_VC4
// R26's originals pass operand's address in EAX and result_words' in ECX.
// VC4.0 at /O2 exchanges the two, unless operand's load is volatile.
#define EXPRESSIONS (*(asmsh_expression *volatile *)&g_expressions)
#else
#define EXPRESSIONS g_expressions
#endif

// .DATA's and .XDATA's body in the second pass.
// R10's original stores directive_byte, which nothing reads.
#define WRITE_DATA()                                                           \
    unsigned char direction;                                                   \
    unsigned char *low_bytes;                                                  \
    unsigned char output[8];                                                   \
    int directive_byte;                                                        \
    int result_words[2];                                                       \
    char first_bit;                                                            \
    int item_bytes;                                                            \
    asmsh_expression *operand;                                                 \
    int last;                                                                  \
    char relocation_width;                                                     \
    const asmsh_value *count;                                                  \
                                                                               \
    directive_byte = (char)PACKET[0];                                          \
    (void)directive_byte;                                                      \
    item_bytes = (char)PACKET[1];                                              \
    g_statement_size.high = 0;                                                 \
    g_statement_size.low = item_bytes;                                         \
    g_render_address.high = LOCATION.high;                                     \
    g_render_address.low = LOCATION.low;                                       \
    first_bit = 0;                                                             \
    relocation_width = (char)(item_bytes * 8);                                 \
    low_bytes = output + (8 - item_bytes);                                     \
    count = NULL;                                                              \
    direction = ORDER_REVERSED;                                                \
    last = 0;                                                                  \
    for (;;) {                                                                 \
        operand = EXPRESSIONS;                                                 \
        last = evaluate_value_packet(&operand, result_words, item_bytes);      \
        if (last) {                                                            \
            break;                                                             \
        }                                                                      \
        encode_words(result_words, output, 2);                                 \
        append_render_bytes(low_bytes, item_bytes);                            \
        emit_object_data(operand, first_bit, relocation_width, low_bytes,      \
                         item_bytes, count, &LOCATION, direction);             \
        advance_location();                                                    \
        g_render_address_set = 1;                                              \
    }                                                                          \
    CLEAR_SIZE()

void SHC_CDECL queue_data(void)
{
    QUEUE_DATA(DIRECTIVE_DATA, suffix);
}

void SHC_CDECL write_data(void)
{
    WRITE_DATA();
}

void SHC_CDECL queue_datab(void)
{
    char specifier;
    int empty;
    asmsh_field_result times;
    asmsh_value bytes_each;
    int refused;
    asmsh_expression *operand;
    const asmsh_suffix *suffix_row;

    BEGIN_DATA();
    bytes_each.high = 0;
    read_suffix((int *)&bytes_each.low, &specifier);
    g_row_flags = 0;
    refused = read_scaled_field(&times, bytes_each.low, 0);
    if (!refused) {
        suffix_row = g_suffix;
        CHECK_ALIGNMENT(suffix_row);
        PACKET[0] = DIRECTIVE_DATAB;
        PACKET[1] = (unsigned char)bytes_each.low;
        encode_words(times.words, PACKET + 2, 2);
        queue_packet(TAG_DIRECTIVE, 1 + VALUE_PACKET_BYTES);
    }
    if (g_field_separator == ',') {
        empty = read_integer_field(&operand, 4);
        if (!empty && !refused) {
            emit_value_group(operand);
            value_multiply(&bytes_each, &times.integer, &g_statement_size);
            g_row_flags = ROW_DATA;
        }
        if (g_field_separator) {
            check_field_end();
        }
    } else if (refused != SCALED_MISSING) {
        g_field_text = NULL;
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    if (!refused) {
        queue_packet(TAG_VALUE_END, 0);
    }
}

void SHC_CDECL write_datab(void)
{
    unsigned char direction;
    unsigned char *low_bytes;
    unsigned char output[8];
    int words[2];
    int directive_byte;
    char first_bit;
    asmsh_value copies;
    asmsh_value item_bytes;
    asmsh_expression *operand;
    int last;
    char relocation_width;

    directive_byte = (char)PACKET[0];
    item_bytes.high = 0;
    item_bytes.low = (char)PACKET[1];
    decode_words(PACKET + 2, (unsigned int *)&copies, 2);
    operand = g_expressions;
    last = evaluate_value_packet(&operand, words, item_bytes.low);
    if (!last) {
        encode_words(words, output, 2);
        first_bit = 0;
        relocation_width = (char)(item_bytes.low * 8);
        direction = ORDER_REVERSED;
        low_bytes = output + (8 - item_bytes.low);
        append_render_bytes(low_bytes, item_bytes.low);
        emit_object_data(operand, first_bit, relocation_width, low_bytes,
                         item_bytes.low, &copies, &LOCATION, direction);
        value_multiply(&item_bytes, &copies, &g_statement_size);
        read_value_packet(directive_byte);
    }
}

// .SDATA's, .SDATAC's and .SDATAZ's body in the first pass. extra is the
// byte that .SDATAC's length or .SDATAZ's 0 adds, and accepted tests
// read_string_field's result, code.
#define QUEUE_STRING(directive, extra, accepted)                               \
    int size, length, code;                                                    \
                                                                               \
    BEGIN_DATA();                                                              \
    g_row_flags = 0;                                                           \
    PACKET[0] = directive;                                                     \
    g_field_separator = ',';                                                   \
    while (g_field_separator == ',') {                                         \
        code = read_string_field(&length);                                     \
        if (accepted) {                                                        \
            g_row_flags = ROW_DATA;                                            \
            size = length + 2;                                                 \
            queue_packet(TAG_DIRECTIVE, size);                                 \
            g_statement_size.high = 0;                                         \
            g_statement_size.low = length + (extra);                           \
            advance_location();                                                \
        }                                                                      \
    }                                                                          \
    if ((signed char)g_row_flags == ROW_DATA) {                                \
        queue_packet(TAG_VALUE_END, 0);                                        \
    }                                                                          \
    CLEAR_SIZE()

// .SDATA's, .SDATAC's and .SDATAZ's body in the second pass. Each string is
// written from the packet's byte first: .SDATAC's from its length. prepare
// makes a string's length the bytes written, and finish runs before the
// size's low word is cleared.
#define PLAIN(n)
#define LENGTH_FIRST(n) ++(n)
#define ZERO_AFTER(n)                                                          \
    ++(n);                                                                     \
    PACKET[1 + (n)] = 0
// .SDATA's and .SDATAC's originals clear the high word again, and
// .SDATAZ's doesn't.
#define CLEAR_HIGH() g_statement_size.high = 0
#define KEEP_HIGH()
#define WRITE_STRING(first, prepare, finish)                                   \
    unsigned char direction;                                                   \
    int lead_byte;                                                             \
    char bit_from;                                                             \
    int bytes;                                                                 \
    void *entry;                                                               \
    int done;                                                                  \
    char relocation_width;                                                     \
    const asmsh_value *count;                                                  \
                                                                               \
    lead_byte = (char)PACKET[0];                                               \
    g_render_address.high = LOCATION.high;                                     \
    g_render_address.low = LOCATION.low;                                       \
    entry = NULL;                                                              \
    bit_from = 0;                                                              \
    relocation_width = 0;                                                      \
    count = NULL;                                                              \
    direction = ORDER_KEPT;                                                    \
    done = 0;                                                                  \
    while (!done) {                                                            \
        bytes = (char)PACKET[1];                                               \
        bytes &= 0xff;                                                         \
        prepare(bytes);                                                        \
        append_render_bytes(PACKET + (first), bytes);                          \
        emit_object_data(entry, bit_from, relocation_width, PACKET + (first),  \
                         bytes, count, &LOCATION, direction);                  \
        g_statement_size.high = 0;                                             \
        g_statement_size.low = bytes;                                          \
        advance_location();                                                    \
        g_render_address_set = 1;                                              \
        done = read_value_packet(lead_byte);                                   \
    }                                                                          \
    finish();                                                                  \
    g_statement_size.low = 0

void SHC_CDECL queue_sdata(void)
{
    QUEUE_STRING(DIRECTIVE_SDATA, 0, !code);
}

void SHC_CDECL write_sdata(void)
{
    WRITE_STRING(2, PLAIN, CLEAR_HIGH);
}

void SHC_CDECL queue_sdatab(void)
{
    char *count_operand;
    int status;
    asmsh_value string_len;
    int packet_length;
    asmsh_field_result copies;
    int failed, invalid;

    BEGIN_DATA();
    string_len.high = 0;
    string_len.low = 1;
    g_row_flags = 0;
    failed = read_scaled_field(&copies, string_len.low, 0);
    if (!failed) {
        PACKET[0] = DIRECTIVE_SDATAB;
        encode_words(copies.words, PACKET + 1, 2);
        queue_packet(TAG_DIRECTIVE, VALUE_PACKET_BYTES);
        count_operand = g_field_text;
    }
#if !defined(_MSC_VER)
    // The originals leave count_operand unset for a count that was refused,
    // and read it only for one that wasn't.
    else {
        count_operand = NULL;
    }
#endif
    if (g_field_separator == ',') {
        invalid = read_string_field((int *)&string_len.low);
        if (!invalid && !failed) {
            status = check_scaled_value(&copies.integer, string_len.low,
                                        count_operand, 0);
            if (!status) {
                packet_length = string_len.low + 2;
                queue_packet(TAG_STRING, packet_length);
                value_multiply(&string_len, &copies.integer, &g_statement_size);
                g_row_flags = ROW_DATA;
            }
        }
        if (g_field_separator) {
            check_field_end();
        }
    } else if (failed != SCALED_MISSING) {
        g_field_text = NULL;
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    if (!failed) {
        queue_packet(TAG_VALUE_END, 0);
    }
}

void SHC_CDECL write_sdatab(void)
{
    unsigned char direction;
    int lead_byte;
    char bit_from;
    asmsh_value bytes;
    asmsh_value times;
    void *entry;
    int done;
    char relocation_width;

    lead_byte = (char)PACKET[0];
    decode_words(PACKET + 1, (unsigned int *)&times, 2);
    done = read_value_packet(lead_byte);
    if (!done) {
        bytes.high = 0;
        bytes.low = (char)PACKET[1];
        bytes.low &= 0xff;
        entry = NULL;
        bit_from = 0;
        relocation_width = 0;
        direction = ORDER_KEPT;
        append_render_bytes(PACKET + 2, bytes.low);
        emit_object_data(entry, bit_from, relocation_width, PACKET + 2,
                         bytes.low, &times, &LOCATION, direction);
        value_multiply(&bytes, &times, &g_statement_size);
        read_value_packet(lead_byte);
    }
}

void SHC_CDECL queue_res(void)
{
    asmsh_field_result reserved_items;
    char specifier;
    asmsh_value bytes_each;
    int refused;
    const asmsh_suffix *suffix_row;

    BEGIN_DATA();
    bytes_each.high = 0;
    read_suffix((int *)&bytes_each.low, &specifier);
    g_row_flags = 0;
    refused = read_scaled_field(&reserved_items, bytes_each.low, 0);
    if (!refused) {
        suffix_row = g_suffix;
        CHECK_ALIGNMENT(suffix_row);
        g_row_flags = ROW_DATA;
        value_multiply(&reserved_items.integer, &bytes_each, &g_statement_size);
        PACKET[0] = DIRECTIVE_RES;
        encode_words((const int *)&g_statement_size, PACKET + 1, 2);
        queue_packet(TAG_DIRECTIVE, VALUE_PACKET_BYTES);
    }
    if (g_field_separator) {
        check_field_end();
    }
}

void SHC_CDECL read_res(void)
{
    const unsigned char *low_bytes;
    int length;

    decode_words(PACKET + 1, (unsigned int *)&g_statement_size, 2);
    low_bytes = PACKET + VALUE_PACKET_LOW;
    length = 4;
    append_render_bytes(low_bytes, length);
}

void SHC_CDECL queue_sres(void)
{
    asmsh_field_result size;
    int unit, refused;

    BEGIN_DATA();
    unit = 1;
    g_row_flags = 0;
    PACKET[0] = DIRECTIVE_SRES;
    // R26's original stores the separator first of the three. VC4.0 at /O2
    // stores a plain one last.
    FIELD_SEPARATOR = ',';
    while (g_field_separator == ',') {
        refused = read_scaled_field(&size, unit, 0);
        if (!refused) {
            encode_words(size.words, PACKET + 1, 2);
            queue_packet(TAG_DIRECTIVE, VALUE_PACKET_BYTES);
            g_statement_size.high = size.words[0];
            g_statement_size.low = size.words[1];
            advance_location();
            g_row_flags = ROW_DATA;
        }
    }
    if ((signed char)g_row_flags == ROW_DATA) {
        queue_packet(TAG_VALUE_END, 0);
    }
    CLEAR_SIZE();
}

// .SRES's, .SRESC's and .SRESZ's body in the second pass.
#define WRITE_RESERVATION()                                                    \
    const unsigned char *low_bytes;                                            \
    unsigned char image[8];                                                    \
    int directive_byte;                                                        \
    int finished;                                                              \
    asmsh_value total;                                                         \
    int length;                                                                \
                                                                               \
    directive_byte = (char)PACKET[0];                                          \
    g_render_address.high = g_location.high;                                   \
    g_render_address.low = g_location.low;                                     \
    total.high = 0;                                                            \
    total.low = 0;                                                             \
    finished = 0;                                                              \
    while (!finished) {                                                        \
        decode_words(PACKET + 1, (unsigned int *)&g_statement_size, 2);        \
        advance_location();                                                    \
        SET_RENDER_ADDRESS();                                                  \
        add_location(&total, &g_statement_size);                               \
        finished = read_value_packet(directive_byte);                          \
    }                                                                          \
    if ((signed char)g_render_address_set == 1) {                              \
        encode_words((const int *)&total, image, 2);                           \
        low_bytes = image + 4;                                                 \
        length = 4;                                                            \
        append_render_bytes(low_bytes, length);                                \
    }                                                                          \
    CLEAR_SIZE()

void SHC_CDECL write_sres(void)
{
    WRITE_RESERVATION();
}

void SHC_CDECL queue_sdatac(void)
{
    QUEUE_STRING(DIRECTIVE_SDATAC, 1, !code || code == STRING_EMPTY);
}

void SHC_CDECL write_sdatac(void)
{
    WRITE_STRING(1, LENGTH_FIRST, CLEAR_HIGH);
}

void SHC_CDECL queue_sdataz(void)
{
    QUEUE_STRING(DIRECTIVE_SDATAZ, 1, !code || code == STRING_EMPTY);
}

void SHC_CDECL write_sdataz(void)
{
    WRITE_STRING(2, ZERO_AFTER, KEEP_HIGH);
}

// The longest string that .SRESC and .SRESZ reserve bytes for.
#define STRING_MOST 255

// .SRESC's and .SRESZ's body in the first pass.
#define QUEUE_RESERVATION(directive)                                           \
    asmsh_value size;                                                          \
    short status;                                                              \
    asmsh_expression *operand;                                                 \
                                                                               \
    BEGIN_DATA();                                                              \
    g_row_flags = 0;                                                           \
    PACKET[0] = directive;                                                     \
    g_field_separator = ',';                                                   \
    while (g_field_separator == ',') {                                         \
        read_operand_field(1);                                                 \
        if (!g_field_status && g_field_length) {                               \
            status = (short)parse_expression(PARSE_EXPRESSION, g_field_text,   \
                                             g_field_length, &operand, 4);     \
            if (!status) {                                                     \
                if (operand->kind == EXPR_VALUE) {                             \
                    if (!(operand->flags & VALUE_NOT_PLAIN)) {                 \
                        size.high = 0;                                         \
                        size.low = operand->value.low;                         \
                        if (size.low & ~(unsigned int)STRING_MOST) {           \
                            size.low = STRING_MOST;                            \
                            report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_508,   \
                                         NULL);                                \
                        }                                                      \
                        size.low++;                                            \
                        encode_words((const int *)&size, PACKET + 1, 2);       \
                        queue_packet(TAG_DIRECTIVE, VALUE_PACKET_BYTES);       \
                        g_statement_size.high = size.high;                     \
                        g_statement_size.low = size.low;                       \
                        advance_location();                                    \
                        g_row_flags = ROW_DATA;                                \
                    } else {                                                   \
                        report_error(ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502,      \
                                     g_field_text);                            \
                    }                                                          \
                } else {                                                       \
                    report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);     \
                }                                                              \
            }                                                                  \
        } else {                                                               \
            report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);       \
        }                                                                      \
        if (g_field_status) {                                                  \
            break;                                                             \
        }                                                                      \
    }                                                                          \
    if ((signed char)g_row_flags == ROW_DATA) {                                \
        queue_packet(TAG_VALUE_END, 0);                                        \
    }                                                                          \
    CLEAR_SIZE()

void SHC_CDECL queue_sresc(void)
{
    QUEUE_RESERVATION(DIRECTIVE_SRESC);
}

void SHC_CDECL write_sresc(void)
{
    WRITE_RESERVATION();
}

void SHC_CDECL queue_sresz(void)
{
    QUEUE_RESERVATION(DIRECTIVE_SRESZ);
}

void SHC_CDECL write_sresz(void)
{
    WRITE_RESERVATION();
}

void SHC_CDECL queue_xdata(void)
{
    QUEUE_DATA(DIRECTIVE_XDATA, specifier);
}

void SHC_CDECL write_xdata(void)
{
    WRITE_DATA();
}
