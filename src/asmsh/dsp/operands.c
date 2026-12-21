// A DSP statement's state and its tokens, its conditions, its immediate,
// which the second pass evaluates when the first can't, and its code's
// output in the second pass.
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_number.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_sysrof.h"

// A term's packet holds its flags, its kind and its mode in bytes 1 to 3,
// and its value's high word and low word in bytes 4 to 11, each in the
// host's order. The writers send byte 0 as they find it. Every packet of an
// immediate repeats it, which the reader checks.
#if !defined(_MSC_VER)
#define LOAD_TERM_VALUE(term, bytes)                                           \
    memcpy(&(term)->value, (bytes) + 4, sizeof(asmsh_value))
#define STORE_TERM_VALUE(term, bytes)                                          \
    memcpy((bytes) + 4, &(term)->value, sizeof(asmsh_value))
#else
#define LOAD_TERM_VALUE(term, bytes)                                           \
    ((term)->value.high = *(unsigned int *)((bytes) + 4),                      \
     (term)->value.low = *(unsigned int *)((bytes) + 8))
#define STORE_TERM_VALUE(term, bytes)                                          \
    (*(unsigned int *)((bytes) + 4) = (term)->value.high,                      \
     *(unsigned int *)((bytes) + 8) = (term)->value.low)
#endif

// Where an operation's immediate lies in its code: bits 4 to 10, which
// emit_object_data counts from the code's top bit.
#define IMMEDIATE_START 21
#define IMMEDIATE_BITS 7
#define IMMEDIATE_SHIFT 4

void SHC_CDECL reset_dsp_state(void)
{
    g_dsp_encoding.condition = 0;
    g_dsp_encoding.flags = 0;
    g_dsp_immediate_class = 0;
    g_dsp_operation_slots[0].shape[0] = 0;
    g_dsp_operation_slots[0].shape[1] = 0;
    g_dsp_operation_slots[0].shape[2] = 0;
    g_dsp_operation_slots[0].registers = 0;
    g_dsp_operation_slots[0].index = 0;
    g_dsp_operation_slots[0].opcode = 0;
    g_dsp_operation_slots[1].shape[0] = 0;
    g_dsp_operation_slots[1].shape[1] = 0;
    g_dsp_operation_slots[1].shape[2] = 0;
    g_dsp_operation_slots[1].registers = 0;
    g_dsp_operation_slots[1].index = 0;
    g_dsp_operation_slots[1].opcode = 0;
    g_dsp_transfer_slots[0].shape[0] = 0;
    g_dsp_transfer_slots[0].shape[1] = 0;
    g_dsp_transfer_slots[0].shape[2] = 0;
    g_dsp_transfer_slots[0].registers = 0;
    g_dsp_transfer_slots[0].index = 0;
    g_dsp_transfer_slots[0].opcode = 0;
    g_dsp_transfer_slots[1].shape[0] = 0;
    g_dsp_transfer_slots[1].shape[1] = 0;
    g_dsp_transfer_slots[1].shape[2] = 0;
    g_dsp_transfer_slots[1].registers = 0;
    g_dsp_transfer_slots[1].index = 0;
    g_dsp_transfer_slots[1].opcode = 0;
}

short SHC_CDECL find_dsp_condition(const char *name, short length)
{
    unsigned int middle;
    int row;
    const char *at = name;
    unsigned int last;
    unsigned int first;
    short id;
    char key[DSP_NAME_BYTES];

#if !defined(_MSC_VER)
    if (length < 0) {
        return 0;
    }
#endif
    for (row = 0; row < length && row < DSP_NAME_BYTES; row++) {
        if (*at >= 'a' && *at <= 'z') {
            key[row] = *at - ('a' - 'A');
        } else {
            key[row] = *at;
        }
        at++;
    }
    for (row = length; row < DSP_NAME_BYTES; row++) {
        key[row] = ' ';
    }
    at = key;
    DSP_NAME_WORD(first, at);
    DSP_NAME_WORD(middle, at);
    DSP_NAME_WORD(last, at);
    for (row = 0; row < DSP_CONDITION_ROWS; row++) {
        if (g_dsp_conditions[row].name[0] == first &&
            g_dsp_conditions[row].name[1] == middle &&
            g_dsp_conditions[row].name[2] == last) {
            id = g_dsp_conditions[row].id;
            return id;
        }
    }
    return 0;
}

short SHC_CDECL read_dsp_token(short mode, short limit, char *out,
                               short *length, char *end)
{
    char *cursor = out;
    short chars;
    short outcome;
    int size;
    short begun;
    char sep;
    int i;
    char *token;
    int read_result;
    short comment_seen;

    chars = 0;
    outcome = 0;
    begun = 0;
    comment_seen = 0;
    for (;;) {
        if (!begun) {
            begun = 1;
            do {
                read_result =
                    read_statement_token(READ_OPERAND, &token, &size, &sep);
            } while (!size && (sep == ' ' || sep == '\t') && !read_result);
        } else {
            read_result =
                read_statement_token(READ_OPERAND, &token, &size, &sep);
        }
        if (read_result == READ_END) {
            sep = 0;
            break;
        }
        switch (mode) {
        case DSP_READ_OPERAND:
        case DSP_READ_MNEMONIC:
        case DSP_READ_IMMEDIATE:
            chars += size;
            if (chars > limit) {
                return 1;
            }
            for (i = 0; i < size; i++) {
                *cursor = *token;
                cursor++;
                token++;
            }
            break;
        }
        switch (mode) {
        case DSP_READ_OPERAND:
            if (!size) {
                if (sep == ';') {
                    read_result =
                        read_statement_token(READ_SKIP, &token, &size, &sep);
                    comment_seen = 1;
                } else if (sep == ',' || !sep) {
                    outcome = 1;
                }
            } else if (sep == ' ' || sep == '\t' || sep == ';' || !sep ||
                       sep == ',') {
                outcome = 1;
                if (sep == ';') {
                    read_result =
                        read_statement_token(READ_SKIP, &token, &size, &sep);
                }
            }
            break;
        case DSP_READ_MNEMONIC:
            if (!size) {
                if (sep == ';') {
                    read_result =
                        read_statement_token(READ_SKIP, &token, &size, &sep);
                    comment_seen = 1;
                } else if (sep == ',') {
                    outcome = 1;
                } else if (!sep) {
                    comment_seen = 1;
                }
            } else if (sep == ' ' || sep == '\t' || sep == ';' || !sep) {
                outcome = 1;
            }
            break;
        case DSP_READ_IMMEDIATE:
            if (sep == ';' || !sep || sep == ',') {
                outcome = 1;
            }
            break;
        case DSP_READ_PEEK:
            if (sep == ';' || !sep || sep == ',') {
                outcome = 1;
            }
            if (size >= 1) {
                outcome = 1;
                sep = *token;
                chars = 1;
            }
            break;
        }
        if (outcome == 1) {
            break;
        } else if (!comment_seen) {
            if (limit < ++chars) {
                return 1;
            }
            *cursor++ = sep;
        }
    }
    *length = chars;
    *end = sep;
    return 0;
}

short SHC_CDECL parse_dsp_immediate(const char *text, short length,
                                    unsigned int *out, const short *opcode)
{
    asmsh_value temp;
    asmsh_expression *expression;
    short code, eval_status, end_pos, checked_status;

    for (end_pos = length; end_pos > 0; end_pos--) {
        if (text[end_pos - 1] != ' ' && text[end_pos - 1] != '\t') {
            break;
        }
    }
    length = end_pos;
    if (!length) {
        return 2;
    }
    g_grammar_state = 0;
    g_prefix_position = 0;
    g_grammar_path = NULL;
    eval_status = parse_expression(PARSE_FIELD, text, length, &expression,
                                   DSP_VALUE_WIDTH);
    code = 0;
    if (!eval_status) {
        if (expression->kind == EXPR_VALUE) {
            if (!(expression->flags & ~VALUE_ABSOLUTE & 0xff)) {
                checked_status = (short)narrow_signed(&expression->value, &temp,
                                                      DSP_VALUE_WIDTH);
                *out = temp.low;
            } else {
                *out = 0;
                // A value that parses clean has a class of FIELD_ABSOLUTE
                // down to FIELD_IMPORTED, so neither test can hold.
                checked_status = extract_dsp_immediate(eval_status, expression,
                                                       &temp, g_field_text);
                if (checked_status & FIELD_FLOAT) {
                    expression = NULL;
                    report_dsp_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_350,
                                     NULL, *opcode, 0);
                    code = 2;
                } else if (checked_status == FIELD_FAILED) {
                    expression = NULL;
                    code = 2;
                }
                g_dsp_immediate_class = checked_status;
                g_dsp_immediate = expression;
            }
        } else {
            code = 1;
            *out = 0;
        }
    } else {
        code = 2;
        *out = 0;
    }
    return code;
}

void SHC_CDECL emit_dsp_code(void)
{
    asmsh_value immediate;
    int had_immediate;
    unsigned char field_bytes[4];
    signed char imm_start;
    unsigned char data[4];
    asmsh_expression *for_linker;
    signed char field_bits;
    int byte_count;
    int found;
    const asmsh_value *repeat_by;
    unsigned char out_order;
#if SHC_VC4 && SHC_RELEASE == 5010
    int first_byte;

    // R10's original keeps the packet's first byte, always 0, which nothing
    // reads.
    first_byte = (signed char)g_packet.tag;
    (void)first_byte;
#else
    unsigned char lower, upper;
#endif

    byte_count = (signed char)g_packet.length;
#if !defined(_MSC_VER)
    if (byte_count != 2 && byte_count != 4) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
        return;
    }
#endif
    g_statement_size.high = 0;
    g_statement_size.low = byte_count;
    g_render_address.high = LOCATION.high;
    g_render_address.low = LOCATION.low;
    had_immediate = 0;
    for_linker = g_expressions;
    imm_start = 0;
    field_bits = 0;
    data[0] = g_packet.data[0];
    data[1] = g_packet.data[1];
    if (byte_count == 4) {
        data[2] = g_packet.data[2];
        data[3] = g_packet.data[3];
    }
    repeat_by = NULL;
    out_order = ORDER_HALFWORDS;
    // R10's original stores the cursor before the first two bytes, and R26's
    // after them. VC4.0 at /O2 keeps the stores as written: from R10's order
    // R26's code is 2 bytes longer.
#if SHC_VC4 && SHC_RELEASE == 5010
    g_render_cursor = RENDER(render_bytes);
#endif
    RENDER(render_bytes)[0] = g_packet.data[0];
    RENDER(render_bytes)[1] = g_packet.data[1];
#if !(SHC_VC4 && SHC_RELEASE == 5010)
    g_render_cursor = RENDER(render_bytes);
#endif
    if (byte_count == 4) {
        RENDER(render_bytes)[2] = g_packet.data[2];
        RENDER(render_bytes)[3] = g_packet.data[3];
    }
    g_render_remaining = byte_count;
    // evaluate_dsp_immediate returns 2 for the immediate, and 1 at the end
    // packet. The code goes out after the immediate, or alone when the
    // packets end at once.
    for (;;) {
        found = evaluate_dsp_immediate(&for_linker, &immediate, byte_count);
        if (found == 1 && had_immediate == 1) {
            break;
        }
        if (found == 2) {
#if !defined(_MSC_VER)
            if (byte_count != 4) {
                report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
                break;
            }
#endif
            had_immediate = 1;
            imm_start = IMMEDIATE_START;
            field_bits = IMMEDIATE_BITS;
            immediate.low <<= IMMEDIATE_SHIFT;
            encode_words((const int *)&immediate.low, field_bytes, 1);
            // R10's original masks each byte where it ORs it in, and reads it
            // signed. R26's masks the two once, into upper and lower. VC4.0
            // builds each release's code only from its own spelling.
#if SHC_VC4 && SHC_RELEASE == 5010
            RENDER(render_bytes)[2] |= (signed char)field_bytes[2] & 7;
            RENDER(render_bytes)[3] |= (signed char)field_bytes[3] & 0xf0;
            data[2] |= (signed char)field_bytes[2] & 7;
            data[3] |= (signed char)field_bytes[3] & 0xf0;
#else
            upper = field_bytes[2] & 7;
            lower = field_bytes[3] & 0xf0;
            RENDER(render_bytes)[2] |= upper;
            RENDER(render_bytes)[3] |= lower;
            data[2] |= upper;
            data[3] |= lower;
#endif
        } else {
            for_linker = NULL;
        }
        emit_object_data(for_linker, imm_start, field_bits, data, byte_count,
                         repeat_by, &LOCATION, out_order);
        advance_location();
        g_render_address_set = 1;
        if (found == 1) {
            break;
        }
    }
    g_statement_size.high = 0;
    g_statement_size.low = 0;
}

short SHC_CDECL extract_dsp_immediate(short status,
                                      const asmsh_expression *expression,
                                      asmsh_value *value, const char *detail)
{
    short result_code;
    char value_flags;
    UNUSED_LOCAL(int unused);
    UNUSED_LOCAL(int idle);

    (void)detail;
    if (!(status & STATUS_FAULTS)) {
        if (expression->kind == EXPR_VALUE) {
            value_flags = expression->flags;
            value->high = expression->value.high;
#if SHC_VC4 && SHC_RELEASE == 5010
            // R10's original moves value to its low word, then stores
            // there. VC4.0 at /Od makes that move only from an assignment
            // of the pointer.
            value = (asmsh_value *)&value->low;
            *(unsigned int *)value = expression->value.low;
#else
            value->low = expression->value.low;
#endif
            if (!(value_flags & VALUE_UNRESOLVED)) {
                result_code = FIELD_ABSOLUTE;
            } else if (!(value_flags & (VALUE_EXTERNAL | VALUE_UNDEFINED))) {
                result_code = FIELD_RELOCATABLE;
            } else if (value_flags & VALUE_UNDEFINED) {
                result_code = FIELD_UNDEFINED;
            } else {
                result_code = FIELD_IMPORTED;
            }
        } else {
            result_code = FIELD_FAILED;
        }
    } else {
        result_code = FIELD_FAILED;
    }
    return result_code;
}

void SHC_CDECL queue_dsp_immediate(void)
{
    int i, record_size, width;
    unsigned char *packet_data;
    const asmsh_term *term;
    const asmsh_expression *expression = g_dsp_immediate;

    if (g_dsp_immediate_class) {
        PACKET[1] = (unsigned char)(expression->count >> 8);
        PACKET[2] = (unsigned char)expression->count;
        PACKET[3] = expression->width;
        PACKET[4] = (unsigned char)(g_dsp_operation_slots[0].opcode >> 8);
        PACKET[5] = (unsigned char)g_dsp_operation_slots[0].opcode;
        queue_dsp_packet(TAG_DSP_VALUE, 6);
        term = expression->first;
        record_size = sizeof(asmsh_value) + 4;
        width = record_size + 1;
        for (i = 0; i < expression->count; i++) {
            packet_data = PACKET;
            packet_data[1] = term->flags;
            packet_data[2] = term->kind;
            packet_data[3] = term->mode;
            STORE_TERM_VALUE(term, packet_data);
            queue_dsp_packet(TAG_DSP_TERM, width);
            term = term->next;
        }
    }
}

#if SHC_VC4 && SHC_RELEASE == 5010
// R10's original clears a value a word at a time, through a pointer it
// steps. VC4.0 at /Od makes that step only from an assignment of the
// pointer.
#define CLEAR_VALUE(value)                                                     \
    do {                                                                       \
        *(unsigned int *)(value) = 0;                                          \
        (value) = (asmsh_value *)((unsigned int *)(value) + 1);                \
        *(unsigned int *)(value) = 0;                                          \
    } while (0)
#elif SHC_VC4
// R26's original clears the high word first. VC4.0 at /O2 keeps that order
// only for volatile stores.
#define CLEAR_VALUE(value)                                                     \
    do {                                                                       \
        *(volatile unsigned int *)&(value)->high = 0;                          \
        *(volatile unsigned int *)&(value)->low = 0;                           \
    } while (0)
#else
#define CLEAR_VALUE(value)                                                     \
    do {                                                                       \
        (value)->high = 0;                                                     \
        (value)->low = 0;                                                      \
    } while (0)
#endif

int SHC_CDECL evaluate_dsp_immediate(asmsh_expression **out, asmsh_value *value,
                                     int width)
{
    asmsh_field_result signed_value;
    unsigned char pair[2];
    short shift_id = 0;
    asmsh_expression *current = *out;
    int found, limit, overflow;
    short result_class, faults;

    found = read_dsp_immediate(current, pair);
    if (found == 1) {
        return 1;
    } else if (found == 2) {
        *out = NULL;
        CLEAR_VALUE(value);
        return 0;
    }
    faults = evaluate_expression(current, EVALUATE_FINAL);
    result_class = extract_dsp_immediate(faults, current, value, NULL);
    if (result_class == FIELD_ABSOLUTE) {
        *out = NULL;
        limit = width;
        // R10's original keeps narrow_signed's result, which nothing
        // reads.
        overflow = narrow_signed(value, &signed_value.integer, limit);
        (void)overflow;
        shift_id = (short)(((unsigned int)(signed char)pair[0] << 8) & 0xff00);
        shift_id = (short)(((signed char)pair[1] & 0xff) | shift_id);
        check_shift_range((int)signed_value.integer.low, shift_id);
    } else if (result_class & (FIELD_IMPORTED | FIELD_RELOCATABLE)) {
        current->kind = EXPR_EITHER_HALVED;
        CLEAR_VALUE(value);
    } else {
        *out = NULL;
        CLEAR_VALUE(value);
    }
    return 2;
}

int SHC_CDECL read_dsp_immediate(asmsh_expression *expression,
                                 unsigned char *opcode)
{
    int first_byte, entry_count, i, ended, record_size;
    const unsigned char *packet_data;
    asmsh_term *cursor;

    // first_byte is byte 0 of the packet read last, which each packet of
    // the immediate repeats.
    first_byte = (char)g_packet.tag;
    ended = read_dsp_packet(first_byte);
    if (ended) {
        return 1;
    }
    entry_count = ((char)PACKET[1] & 0xff) << 8;
    entry_count |= (char)PACKET[2] & 0xff;
    if (!entry_count) {
        return 2;
    }
    expression->first = g_term_head;
    expression->count = (short)entry_count;
    expression->width = (char)PACKET[3];
    opcode[0] = PACKET[4];
    opcode[1] = PACKET[5];
    cursor = expression->first;
    // R10's original stores a term packet's size here, which this
    // reader doesn't need.
    record_size = sizeof(asmsh_value) + 4;
    (void)record_size;
    for (i = 0; i < expression->count; i++) {
        read_dsp_packet(first_byte);
        packet_data = PACKET;
        if (!(char)packet_data[2]) {
            cursor->type = TERM_OPERATOR;
        } else {
            cursor->type = TERM_VALUE;
        }
        cursor->subtype = EXPRESSION_PLAIN;
        cursor->flags = packet_data[1];
        cursor->kind = packet_data[2];
        cursor->mode = packet_data[3];
        cursor->width = sizeof(int);
        LOAD_TERM_VALUE(cursor, packet_data);
        cursor->tail.status = 0;
        cursor = cursor->next;
    }
    return 0;
}

int SHC_CDECL read_dsp_packet(int tag)
{
    short result;
    char header[2];
    int stop, size;

    // Neither reader ever returns -1, so neither report below can be
    // made.
    result = next_record(PACKET, 2, &g_packet_queue);
    if (result == -1) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
    if (PACKET_TAG < TAG_DSP || PACKET_TAG > TAG_DSP_END) {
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
        // The data now lies over the tag, so this tests its first byte.
        if ((char)g_packet.tag != tag) {
            report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
        }
        stop = 0;
    } else {
        if (header[0] != TAG_DSP_END) {
            report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
        }
        stop = 1;
    }
    return stop;
}

void SHC_CDECL report_dsp_error(int code, const char *detail, short first,
                                short second)
{
    int current_line, column;
    const char *text;

    if ((signed char)g_pass == 1) {
        if (!(signed char)g_previous_line) {
            current_line = g_source_line;
        } else {
            current_line = g_source_line - 1;
        }
        if (detail != NULL) {
            text = g_source_text;
            // As in report_error, R26's original subtracts the line's
            // address and then adds 1. VC4.0 at /O2 keeps the two steps
            // only when the subtraction has integer operands.
            column = (int)((size_t)detail - (size_t)text + 1);
        } else {
            column = 0;
        }
    } else {
        current_line = 0;
        column = 0;
    }
    emit_diagnostic(code, current_line, column, first, second);
}
