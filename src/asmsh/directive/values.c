// A directive's values between the passes: the first pass queues each
// value's terms, and the second reads them back and evaluates them. And
// the words of a constant, as the packets and the object hold them.
#include "asmsh_diagnostic.h"
#include "asmsh_field.h"
#include "asmsh_number.h"
#include "asmsh_pass.h"

// A value's packets, laid over g_packet from its first byte. code is the
// directive's, which each packet repeats. The TAG_VALUE packet holds the
// count of the terms that follow, the high byte first, and the expression's
// width. Each TAG_VALUE_TERM packet holds a term, and one byte more that
// goes out as g_packet holds it.
typedef struct asmsh_value_head {
    unsigned char code, count_high, count_low, width;
} asmsh_value_head;
typedef struct asmsh_value_term {
    unsigned char code, flags, kind, mode;
    asmsh_value value;
} asmsh_value_term;
#define VALUE_HEAD ((asmsh_value_head *)&g_packet)

int SHC_CDECL read_value_packet(int code)
{
    short result;
    char header[2];
    int stop, size;

    result = next_record(PACKET, 2, &g_packet_queue);
    if (result == -1) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
    if (PACKET_TAG < TAG_DIRECTIVE || PACKET_TAG > TAG_VALUE_END) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
    header[0] = (char)g_packet.tag;
    header[1] = (char)g_packet.length;
    size = (char)g_packet.length & 0xff;
    if (header[1]) {
        result = read_record_bytes(PACKET, size, &g_packet_queue);
        if (result == -1) {
            report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
        }
        if ((char)g_packet.tag != code) {
            report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
        }
        stop = 0;
    } else {
        if (header[0] != TAG_VALUE_END) {
            report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
        }
        stop = 1;
    }
    return stop;
}

int SHC_CDECL evaluate_value_packet(asmsh_expression **out, int *words,
                                    int width)
{
    asmsh_expression *current;
    int limit, found, overflow;
    asmsh_field_result field;
    short kind, faults;

    current = *out;
    found = read_value_group(current);
    if (found == VALUES_ENDED) {
        return found;
    } else if (found == VALUE_EMPTY) {
        *out = NULL;
        *words++ = 0;
        *words = 0;
        return 0;
    }
    faults = evaluate_expression(current, EVALUATE_FINAL);
    kind = extract_operand_value(faults, current, words, NULL);
    if (kind == FIELD_ABSOLUTE) {
        *out = NULL;
        limit = width;
        overflow = narrow_signed((asmsh_value *)words, &field.integer, limit);
        if (overflow) {
            overflow =
                narrow_unsigned((asmsh_value *)words, &field.integer, limit);
            if (overflow) {
                report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_835, NULL);
            }
        }
    } else if (kind & (FIELD_IMPORTED | FIELD_RELOCATABLE)) {
        current->kind = EXPR_IMMEDIATE;
        *words++ = 0;
        *words = 0;
    } else {
        *out = NULL;
        *words++ = 0;
        *words = 0;
    }
    return 0;
}

void SHC_CDECL emit_value_group(const asmsh_expression *expression)
{
    int i, record_size, width;
    asmsh_value_term *record;
    const asmsh_term *term;

    if (expression) {
        VALUE_HEAD->count_high = (unsigned char)(expression->count >> 8);
        VALUE_HEAD->count_low = (unsigned char)expression->count;
        VALUE_HEAD->width = expression->width;
        queue_packet(TAG_VALUE, sizeof(asmsh_value_head));
        term = expression->first;
        record_size = sizeof(asmsh_value) + 4;
        width = record_size + 1;
        for (i = 0; i < expression->count; i++) {
            record = (asmsh_value_term *)&g_packet;
            record->flags = term->flags;
            record->kind = term->kind;
            record->mode = term->mode;
            record->value.high = term->value.high;
            record->value.low = term->value.low;
            queue_packet(TAG_VALUE_TERM, width);
            term = term->next;
        }
    } else {
        VALUE_HEAD->count_high = 0;
        VALUE_HEAD->count_low = 0;
        queue_packet(TAG_VALUE, 3);
    }
}

int SHC_CDECL read_value_group(asmsh_expression *expression)
{
    int lead_byte, n_terms, i, ended, size;
    const asmsh_value_term *record;
    asmsh_term *item;

    lead_byte = (char)g_packet.tag;
    ended = read_value_packet(lead_byte);
    if (ended) {
        return VALUES_ENDED;
    }
    n_terms = ((char)VALUE_HEAD->count_high & 0xff) << 8;
    n_terms |= (char)VALUE_HEAD->count_low & 0xff;
    if (!n_terms) {
        return VALUE_EMPTY;
    }
    expression->first = g_term_head;
    expression->count = (short)n_terms;
    expression->width = (char)VALUE_HEAD->width;
    item = expression->first;
    // R10's original sets size, a term packet's size, which nothing
    // reads.
    size = sizeof(asmsh_value) + 4;
    (void)size;
    for (i = 0; i < expression->count; i++) {
        read_value_packet(lead_byte);
        record = (const asmsh_value_term *)&g_packet;
        if (!(char)record->kind) {
            item->type = TERM_OPERATOR;
        } else {
            item->type = TERM_VALUE;
        }
        item->subtype = EXPRESSION_PLAIN;
        item->flags = record->flags;
        item->kind = record->kind;
        item->mode = record->mode;
        item->width = 4;
        item->value.high = record->value.high;
        item->value.low = record->value.low;
        item->tail.status = 0;
        item = item->next;
    }
    return 0;
}

void SHC_CDECL encode_words(const int *words, unsigned char *bytes, int count)
{
    int written;
    int i;

    for (written = 0; written < count; written++) {
        for (i = 0; i < 4; i++) {
            *bytes++ = (unsigned char)(*words >> (24 - i * 8));
        }
        words++;
    }
}

void SHC_CDECL decode_words(const unsigned char *bytes, unsigned int *words,
                            int count)
{
    int j;
    int i;

    for (i = 0; i < count; ++i) {
        *words = 0;
        for (j = 0; j < 4; j++) {
            *words |= ((unsigned int)(signed char)*bytes++ & 0xffU)
                      << (24 - j * 8);
        }
        words++;
    }
}

asmsh_term *SHC_CDECL new_constant_term(void)
{
    asmsh_term *term;

    term = malloc(sizeof(*term));
    if (term) {
        term->next = SAVED_END;
        term->type = TERM_VALUE;
        term->subtype = EXPRESSION_PLAIN;
        term->flags = 0;
        term->kind = ATOM_DECIMAL;
        term->mode = 0;
        term->width = 4;
        term->value.high = 0;
        term->value.low = 0;
        term->tail.status = 0;
    }
    return term;
}
