// The second pass's encoder: each field of an instruction checked and put
// into its template in the order of their bits, the bits gathered into
// bytes, and the bytes written to the listing and the object.
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_listing.h"
#include "asmsh_operand.h"
#include "asmsh_sysrof.h"

// Report error unless result[1] fits n + 1 bits, signed.
#define CHECK_SIGNED_BITS(n)                                                   \
    do {                                                                       \
        if ((result[1] >> (n)) != 0 && (result[1] >> (n)) != -1) {             \
            report_error(error, NULL);                                         \
        }                                                                      \
    } while (0)

// Report a value that 1 << n doesn't divide, and divide it.
#define SCALE(n)                                                               \
    do {                                                                       \
        if (result[1] & ((1 << (n)) - 1)) {                                    \
            report_error(ASMSH_ILLEGAL_DISPLACEMENT_VALUE_870, NULL);          \
        }                                                                      \
        result[1] >>= (n);                                                     \
    } while (0)

// Lay the two words at words out in bytes, each high byte first.
#define PACK_WORDS(words)                                                      \
    do {                                                                       \
        for (w = 0; w < 2; w++) {                                              \
            for (j = 0; j < 4; j++) {                                          \
                bytes[w * 4 + j] =                                             \
                    (unsigned char)((words)[w] >> (24 - j * 8));               \
            }                                                                  \
        }                                                                      \
    } while (0)

void SHC_CDECL encode_operands(void)
{
    int error;
    int w, j;
    short field_kind, count, length;
    unsigned char bytes[12];
    int result[2];

    g_generated_length = 0;
    g_generated_position = 0;
    g_render_remaining = 0;
    g_render_cursor = RENDER(render_bytes);
    g_generated_flags = 0;
    g_render_address.high = g_location.high;
    g_render_address.low = g_location.low;
    g_generated_index = 0;
    g_generated_text[0] = 0;
    g_instruction_size = (short)g_statement_size.low;
    g_instruction_count = 0;
    g_collecting_fragments = 0;
    g_instruction_buffer[0] = 0;
    g_fragment_length = 0;
    if (!g_operand_nodes) {
        for (w = 0; w < g_operand_text[0]; w++) {
            *(char *)g_render_cursor++ = TEMPLATE_BYTE(w);
        }
        g_render_remaining += g_operand_text[0];
        emit_object_data(NULL, 0, 0, (unsigned char *)g_operand_text + 1,
                         g_operand_text[0], NULL, &RENDER(render_address),
                         ORDER_REVERSED);
    } else {
        order_operand_records();
        g_active_operand = &g_operand_nodes->record;
        for (;;) {
            if (g_active_operand->flags & OPERAND_KNOWN) {
#if defined(_MSC_VER)
                // The record's high word and its data are its value's two
                // words.
                PACK_WORDS(&g_active_operand->high);
#else
                result[0] = g_active_operand->high;
                result[1] = g_active_operand->data.low;
                PACK_WORDS(result);
#endif
            } else {
                g_active_expression = g_active_operand->data.expression;
                // R10's original masks the flags as an unsigned int and
                // narrows the kind to a short, and R26's narrows it to a
                // char. VC4.0 builds each release's code only from its own
                // spelling.
#if SHC_VC4 && SHC_RELEASE == 5010
                field_kind = (short)((g_active_operand->flags &
                                      (unsigned int)OPERAND_CHECK_MASK) >>
                                     OPERAND_CHECK_SHIFT);
#else
                field_kind =
                    (char)((g_active_operand->flags & OPERAND_CHECK_MASK) >>
                           OPERAND_CHECK_SHIFT);
#endif
                if (field_kind != CHECK_PC_LOAD &&
                    field_kind != CHECK_REPEAT_LABEL) {
                    evaluate_expression(g_active_expression, EVALUATE_FINAL);
                } else {
                    evaluate_expression(g_active_expression,
                                        EVALUATE_QUIET_FINAL);
                }
                result[0] = g_active_expression->value.high;
                result[1] = g_active_expression->value.low;
                if (g_active_operand->type & INSERT_STRICT) {
                    error = ASMSH_ILLEGAL_VALUE_IN_OPERAND_402;
                } else {
                    error = ASMSH_ILLEGAL_VALUE_IN_OPERAND_835;
                }
                count = g_active_operand->width;
                if (!(g_active_expression->flags & VALUE_RELATIVE)) {
                    switch (field_kind) {
                    case CHECK_SIGNED:
                        CHECK_SIGNED_BITS(count - 1);
                        break;
                    case CHECK_UNSIGNED:
                        if (result[1] >> count) {
                            report_error(error, NULL);
                        }
                        break;
                    case CHECK_POSITIVE:
                        if ((result[1] >> count) || !result[1]) {
                            report_error(error, NULL);
                        }
                        break;
                    case CHECK_EITHER:
                        if ((result[1] >> count) &&
                            (result[1] >> (count - 1)) != -1) {
                            report_error(error, NULL);
                        }
                        break;
                    case CHECK_BYTE_DISPLACEMENT:
                        if (result[1] < 0) {
                            report_error(ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450,
                                         NULL);
                        } else if (result[1] >> count) {
                            report_error(error, NULL);
                        }
                        break;
                    case CHECK_WORD_DISPLACEMENT:
                        if (result[1] < 0) {
                            report_error(ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450,
                                         NULL);
                        } else if (result[1] >> (count + 1)) {
                            report_error(error, NULL);
                        }
                        SCALE(1);
                        break;
                    case CHECK_LONG_DISPLACEMENT:
                        if (result[1] < 0) {
                            report_error(ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450,
                                         NULL);
                        } else if (result[1] >> (count + 2)) {
                            report_error(error, NULL);
                        }
                        SCALE(2);
                        break;
                    case CHECK_REPEAT_DISPLACEMENT:
                        CHECK_SIGNED_BITS(count);
                        SCALE(1);
                        break;
                    case CHECK_BRANCH:
                        CHECK_SIGNED_BITS(count);
                        SCALE(1);
                        break;
                    case CHECK_PC_LOAD:
                        encode_absolute_load(g_active_expression, bytes);
                        goto insert;
                    case CHECK_REPEAT_LABEL:
                        encode_absolute_branch(g_active_expression, bytes);
                        goto insert;
                    }
                    PACK_WORDS(result);
                } else {
                    switch (field_kind) {
                    case CHECK_SIGNED:
                        g_active_expression->kind = EXPR_VALUE;
                        break;
                    case CHECK_UNSIGNED:
                        g_active_expression->kind = EXPR_UNSIGNED;
                        break;
                    case CHECK_EITHER:
                        g_active_expression->kind = EXPR_IMMEDIATE;
                        break;
                    case CHECK_BYTE_DISPLACEMENT:
                        g_active_expression->kind = EXPR_UNSIGNED;
                        break;
                    case CHECK_WORD_DISPLACEMENT:
                        g_active_expression->kind = EXPR_UNSIGNED_HALVED;
                        break;
                    case CHECK_LONG_DISPLACEMENT:
                        g_active_expression->kind = EXPR_UNSIGNED_QUARTERED;
                        break;
                    case CHECK_BRANCH:
                        g_active_expression->kind = EXPR_SIGNED_HALVED;
                        break;
                    case CHECK_PC_LOAD:
                        encode_relocatable_load(g_active_expression, bytes);
                        goto insert;
                    case CHECK_REPEAT_DISPLACEMENT:
                        g_active_expression->kind = EXPR_SIGNED_HALVED;
                        break;
                    case CHECK_REPEAT_LABEL:
                        encode_relocatable_branch(g_active_expression, bytes);
                        goto insert;
                    case CHECK_POSITIVE:
                        g_active_expression->kind = EXPR_UNSIGNED;
                        break;
                    }
                    for (w = 0; w < 2; w++) {
                        for (j = 0; j < 4; j++) {
                            bytes[w * 4 + j] = 0;
                        }
                    }
                    g_relocation_offset = 0;
                    if ((g_generated_flags & GENERATED_RELOCATION) ==
                        GENERATED_RELOCATION) {
                        report_error(ASMSH_INTERNAL_ERROR_925, NULL);
                    }
                    g_generated_flags =
                        (signed char)g_generated_flags | GENERATED_RELOCATION;
                }
            }
        insert:
            if (g_active_operand->type & INSERT_REPLACE) {
                insert_field(g_active_operand->position,
                             g_active_operand->width, bytes, 0);
            } else {
                insert_field_overlay(g_active_operand->position,
                                     g_active_operand->width, bytes, 0);
                g_generated_index += g_active_operand->width;
            }
            if (!((asmsh_operand_node *)g_active_operand)->ordered) {
                if (g_generated_position > g_operand_text[0] * 8) {
                    report_error(ASMSH_INTERNAL_ERROR_920, NULL);
                }
                if (g_generated_position < g_operand_text[0] * 8) {
                    length = append_field_bits(
                        g_generated_position,
                        (short)(g_operand_text[0] * 8) - g_generated_position,
                        (unsigned char *)g_operand_text + 1);
                    g_generated_length = length;
                    g_generated_position = 0;
                    length = flush_field_bits(g_generated_length);
                    g_generated_length = length;
                }
                break;
            } else {
                g_active_operand =
                    &((asmsh_operand_node *)g_active_operand)->ordered->record;
            }
        }
    }
    if (g_generated_length) {
        report_error(ASMSH_INTERNAL_ERROR_921, NULL);
    }
}

// R26's originals read the position and the template from memory where
// they pass the template's bits before the field, as VC4.0 at /O2 does
// only for volatile objects.
#if SHC_VC4 && SHC_RELEASE != 5010
#define GENERATED_POSITION (*(volatile short *)&g_generated_position)
#define OPERAND_TEXT (*(char *volatile *)&g_operand_text)
#else
#define GENERATED_POSITION g_generated_position
#define OPERAND_TEXT g_operand_text
#endif

// Append the template's bits from g_generated_position up to position.
#define APPEND_TEMPLATE_TO(position)                                           \
    do {                                                                       \
        if (position < g_generated_position) {                                 \
            report_error(ASMSH_INTERNAL_ERROR_922, NULL);                      \
        } else if (g_generated_position < position) {                          \
            short gap;                                                         \
                                                                               \
            gap = position - g_generated_position;                             \
            length =                                                           \
                append_field_bits(GENERATED_POSITION, gap,                     \
                                  (const unsigned char *)OPERAND_TEXT + 1);    \
            g_generated_length = length;                                       \
            g_generated_position = position;                                   \
        }                                                                      \
    } while (0)

// The bit after the last of the field's bytes: 8 of them, or 12 if wide is
// set.
#define FIELD_END 64
#define WIDE_FIELD_END 96

void SHC_CDECL insert_field(short position, short width,
                            const unsigned char *bytes, int wide)
{
    short length;

    APPEND_TEMPLATE_TO(position);
    if (wide == 0) {
        length = append_field_bits(FIELD_END - width, width, bytes);
    } else {
        length = append_field_bits(WIDE_FIELD_END - width, width, bytes);
    }
    g_generated_length = length;
    g_generated_position += width;
    length = flush_field_bits(g_generated_length);
    g_generated_length = length;
}

void SHC_CDECL insert_field_overlay(short position, short width,
                                    const unsigned char *bytes, int wide)
{
    short length;

    APPEND_TEMPLATE_TO(position);
    if (wide == 0) {
        length = append_field_bits(FIELD_END - width, width, bytes);
    } else {
        length = append_field_bits(WIDE_FIELD_END - width, width, bytes);
    }
    g_generated_length = length;
    length = flush_field_bits(g_generated_length);
    g_generated_length = length;
}

// A byte of the field's source as R10's original reads it: signed, then
// masked. VC4.0 at /Od loads it so only from the cast and the mask.
#if SHC_VC4 && SHC_RELEASE == 5010
#define SOURCE_BITS(b) ((unsigned int)(signed char)(b) & 255U)
#else
#define SOURCE_BITS(b) (b)
#endif

short SHC_CDECL append_field_bits(short first, short width,
                                  const unsigned char *bytes)
{
    unsigned int src_partial;
    const unsigned char *work_p;
    unsigned char src_scratch[256];
    short low_width;
    short last;
    short bit_shift;
    short field_index;
    int field_amount;
    int bit_number;
    short src_original_offset;
    short dst_bit;
    const unsigned char *src_read_byte;
    short src_size;
    short chunk_index;
    const unsigned char *align_source_start;
    short src_offset_gap;
    int unprocessed;
    char available_bits;
    short head_bit;
    unsigned char data_byte;
    unsigned char include_mask;
    unsigned char excluded;
    unsigned char value;

    src_original_offset = first % 8;
    align_source_start = bytes + first / 8;
    dst_bit = g_generated_length % 8;
    field_index = g_generated_length / 8;
    if (src_original_offset == dst_bit) {
        head_bit = src_original_offset;
        src_read_byte = align_source_start;
    } else if (src_original_offset > dst_bit) {
        src_scratch[0] = 0;
        bit_shift = src_original_offset - dst_bit;
        available_bits = 8 - src_original_offset;
        src_offset_gap = available_bits + dst_bit;
        unprocessed = width;
        work_p = align_source_start;
        chunk_index = 0;
        src_scratch[chunk_index] = (unsigned int)(signed char)*work_p
                                   << bit_shift;
        unprocessed -= available_bits;
        while (unprocessed > 0) {
            work_p++;
            data_byte = 0;
            src_partial = SOURCE_BITS(*work_p) >> src_offset_gap;
            data_byte = src_partial;
            src_scratch[chunk_index] =
                (signed char)src_scratch[chunk_index] | data_byte;
            unprocessed -= 8 - src_offset_gap;
            chunk_index++;
            if (unprocessed > 0) {
                src_scratch[chunk_index] = (unsigned int)(signed char)*work_p
                                           << bit_shift;
                if (available_bits == src_offset_gap) {
                    unprocessed -= available_bits;
                } else {
                    unprocessed -= 8 - src_offset_gap;
                }
            }
        }
        head_bit = dst_bit;
        src_read_byte = src_scratch;
    } else if (src_original_offset < dst_bit) {
        // Both originals test this arm's condition, which the two preceding
        // tests have settled. A plain else shortens R10's code by 19 bytes
        // and R26's by 31.
        src_scratch[0] = 0;
        head_bit = dst_bit;
        bit_shift = dst_bit - src_original_offset;
        unprocessed = width;
        work_p = align_source_start;
        chunk_index = 0;
        while (unprocessed > 0) {
            low_width = 8 - dst_bit;
            field_amount = low_width + src_original_offset;
            src_partial = SOURCE_BITS(*work_p) >> bit_shift;
            src_scratch[chunk_index] =
                (signed char)src_scratch[chunk_index] | src_partial;
            unprocessed -= low_width;
            if (unprocessed > 0) {
                data_byte = 0;
                chunk_index++;
                data_byte = (unsigned int)(signed char)*work_p << field_amount;
                src_scratch[chunk_index] = data_byte;
                unprocessed -= 8 - field_amount;
                work_p++;
            }
        }
        head_bit = dst_bit;
        src_read_byte = src_scratch;
    }
    unprocessed = width;
    while (unprocessed > 0) {
        last = head_bit + unprocessed;
        if (last >= 8) {
            last = 8;
        }
        value = 0;
        excluded = 0;
        include_mask = 1;
        data_byte = *src_read_byte;
        // Both originals test head_bit again, though the loop test settles
        // the result. Without the second test, R10's code is 19 bytes
        // shorter and R26's 52.
        for (bit_number = 7; head_bit <= bit_number; bit_number--) {
            if (head_bit <= bit_number && last > bit_number) {
                value = ((signed char)include_mask & (signed char)data_byte) |
                        value;
            } else {
                value =
                    ((signed char)excluded & (signed char)data_byte) | value;
            }
            include_mask <<= 1;
        }
        g_generated_text[field_index] =
            (signed char)g_generated_text[field_index] | value;
        unprocessed -= last - head_bit;
        if (unprocessed > 0) {
            head_bit = 0;
            field_index++;
            g_generated_text[field_index] = 0;
            src_read_byte++;
        } else {
            g_generated_text[field_index + 1] = 0;
        }
    }
    src_size = g_generated_length + width;
    return src_size;
}

// The originals load and store each of these globals at every use, as
// VC4.0 at /O2 does only for volatile objects. R10's code is the same
// either way.
#if SHC_VC4
#define FIELD_SHORT(x) (*(volatile short *)&(x))
#define FIELD_BYTES(x) ((volatile unsigned char *)(x))
#else
#define FIELD_SHORT(x) (x)
#define FIELD_BYTES(x) (x)
#endif

short SHC_CDECL flush_field_bits(short length)
{
    short count, remainder, pos, first_bit, total;
    asmsh_value step;

    count = length / 8;
    remainder = length % 8;
    if (((signed char)g_generated_flags & GENERATED_RELOCATION) && remainder) {
        if (!g_relocation_offset) {
            g_relocation_offset = length;
            return length;
        } else if (g_relocation_offset / 8 >= length / 8) {
            return length;
        } else {
            g_relocation_offset = 0;
        }
    }
    if (count > 0) {
        for (pos = 0; pos < count; pos++) {
            *(char *)g_render_cursor++ =
                (char)FIELD_BYTES(g_generated_text)[pos];
        }
        g_render_remaining += count;
        FIELD_SHORT(g_instruction_count) += count;
        if (g_instruction_size > count) {
            g_collecting_fragments = 1;
            for (pos = 0; pos < count; pos++) {
                FIELD_BYTES(g_instruction_buffer)
                [g_fragment_length] = FIELD_BYTES(g_generated_text)[pos];
                ++FIELD_SHORT(g_fragment_length);
            }
            if (g_instruction_size < g_fragment_length) {
                report_error(ASMSH_INTERNAL_ERROR_949, NULL);
            }
        }
        if (FIELD_SHORT(g_instruction_size) == g_instruction_count) {
            if ((signed char)g_collecting_fragments == 1) {
                for (pos = 0; pos < FIELD_SHORT(g_fragment_length); pos++) {
                    FIELD_BYTES(g_generated_text)
                    [pos] = g_instruction_buffer[pos];
                }
                count = g_fragment_length;
                g_fragment_length = 0;
                g_collecting_fragments = 0;
            }
            FIELD_SHORT(g_instruction_count) = 0;
            if ((signed char)g_generated_flags & GENERATED_RELOCATION) {
                first_bit = g_active_operand->position + g_generated_index;
                emit_object_data(g_active_expression, first_bit,
                                 g_active_operand->width, g_generated_text,
                                 count, NULL, &RENDER(render_address),
                                 ORDER_REVERSED);
                g_generated_flags =
                    (signed char)g_generated_flags & ~GENERATED_RELOCATION;
            } else {
                emit_object_data(NULL, 0, 0, g_generated_text, count, NULL,
                                 &RENDER(render_address), ORDER_REVERSED);
            }
            step.high = 0;
            step.low = count;
            // Nothing reads this total. R10's original stores it, and VC4.0
            // at /Od builds the store only while it is written.
            total = (short)add_location(&RENDER(render_address), &step);
        } else {
            if ((signed char)g_generated_flags & GENERATED_RELOCATION) {
                report_error(ASMSH_INTERNAL_ERROR_949, NULL);
            }
            if (g_instruction_count > g_instruction_size) {
                report_error(ASMSH_INTERNAL_ERROR_949, NULL);
            }
        }
        g_generated_text[0] = FIELD_BYTES(g_generated_text)[count];
        FIELD_SHORT(g_generated_length) = remainder;
        total = g_generated_length;
    } else {
        total = length;
    }
    return total;
}

void SHC_CDECL order_operand_records(void)
{
    int has_equal;
    int replacing_found;
    asmsh_operand_node *before_node;
    asmsh_operand_node *central;
    asmsh_operand_node *before_group;
    asmsh_operand_node *group_replacement;
    asmsh_operand_node *item;
    int order_started;
    int group_has_right;
    asmsh_operand_node *head;
    asmsh_operand_node *current_last;
    int advanced_group;
    asmsh_operand_node *following_field;
    asmsh_operand_node *start_node;
    asmsh_operand_node *this_field;
    int start_bit;
    int group_has_left;
    int dead_value;

    item = g_operand_nodes;
    if ((item->record.flags & OPERAND_LAST) == OPERAND_LAST) {
        item->ordered = NULL;
        return;
    }
    start_bit = item->record.position;
    if ((item->record.type & INSERT_REPLACE) == INSERT_REPLACE) {
        replacing_found = 1;
        group_replacement = item;
    } else {
        replacing_found = 0;
    }
    this_field = item;
    head = item;
    current_last = item;
    central = item;
    following_field = item;
    before_node = item;
    item = item->next;
    has_equal = 0;
    // Nothing reads dead_value. R10's original stores it, and VC4.0 at /Od
    // builds the store only while it is written.
    dead_value = 0;
    (void)dead_value;
    advanced_group = 0;
    group_has_right = 0;
    group_has_left = 0;
    order_started = 0;
    // Both originals test has_equal, group_has_left and group_has_right
    // before setting each to 1 below. Without those tests, R10's code is
    // 30 bytes shorter and R26's 25.
    for (;;) {
        if (item->record.position < start_bit) {
            report_error(ASMSH_INTERNAL_ERROR_923, NULL);
        } else if (item->record.position != start_bit) {
            if (has_equal == 1) {
                if (!order_started) {
                    start_node = head;
                    order_started = 1;
                } else {
                    before_group->ordered = head;
                }
                if (replacing_found == 1) {
                    current_last->ordered = group_replacement;
                    this_field = group_replacement;
                } else {
                    this_field = current_last;
                }
            } else if (!order_started) {
                start_node = this_field;
                order_started = 1;
            }
            has_equal = 0;
            advanced_group = 1;
            before_group = this_field;
            this_field->ordered = item;
            this_field = item;
            if ((item->record.type & INSERT_REPLACE) == INSERT_REPLACE) {
                replacing_found = 1;
            } else {
                replacing_found = 0;
            }
        } else if ((item->record.type & INSERT_REPLACE) == INSERT_REPLACE) {
            if (replacing_found == 1) {
                report_error(ASMSH_INTERNAL_ERROR_923, NULL);
            } else {
                replacing_found = 1;
                group_replacement = item;
                if (!has_equal) {
                    has_equal = 1;
                }
            }
        } else if (!has_equal) {
            if (replacing_found == 1) {
                group_replacement = this_field;
                head = item;
                current_last = item;
                central = item;
                following_field = current_last;
                before_node = head;
                head->ordered = group_replacement;
            } else if ((item->record.type & INSERT_EARLY) == INSERT_EARLY) {
                head = item;
                current_last = this_field;
                central = item;
                following_field = current_last;
                before_node = head;
                head->ordered = current_last;
                group_has_left = 1;
                group_has_right = 0;
            } else {
                head = this_field;
                current_last = item;
                central = item;
                following_field = current_last;
                before_node = head;
                head->ordered = current_last;
                group_has_left = 0;
                group_has_right = 1;
            }
            has_equal = 1;
        } else if ((item->record.type & INSERT_EARLY) == INSERT_EARLY) {
            if (!group_has_right) {
                head = item;
            }
            if (!group_has_left) {
                group_has_left = 1;
            }
            central->ordered = following_field;
            item->ordered = central;
            if (group_has_right == 1) {
                before_node->ordered = item;
            } else {
                before_node = item;
            }
            following_field = central;
            central = item;
        } else {
            if (!group_has_left) {
                current_last = item;
            }
            if (!group_has_right) {
                group_has_right = 1;
            }
            before_node->ordered = central;
            central->ordered = item;
            item->ordered = following_field;
            before_node = central;
            central = item;
        }
        if ((item->record.flags & OPERAND_LAST) == OPERAND_LAST) {
            break;
        } else {
            item = item->next;
        }
    }
    if (has_equal == 1) {
        if (!order_started) {
            start_node = head;
            order_started = 1;
        } else if (advanced_group == 1) {
            before_group->ordered = head;
        }
        if (replacing_found == 1) {
            current_last->ordered = group_replacement;
            this_field = group_replacement;
        } else {
            this_field = current_last;
        }
    } else if (!order_started) {
        start_node = this_field;
        order_started = 1;
    }
    g_operand_nodes = start_node;
    this_field->ordered = NULL;
}
