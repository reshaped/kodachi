// Give each literal pool its literals, its size and its address, and write it
// out.

#include "shcasm_emit.h"
#include "shcasm_input.h"
#include "shcasm_iop.h"
#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_state.h"
#include "shcasm_sysrof.h"

// Whether both ends of a pool align to ALIGN32_BOUNDARY. R10 has no such
// option. align16 aligns the end alone, to ALIGN16_BOUNDARY.
#if SHC_RELEASE == 5010
#define ALIGNS_BOTH_ENDS 0
#else
#define ALIGNS_BOTH_ENDS (g_request->extra_assembler & SHCASM_CODE_ALIGN32)
#endif
#define ALIGN32_BOUNDARY 32
#define ALIGN16_BOUNDARY 16

// Where the pool after rec starts.
#define POOL_START(rec) ((rec)->size + (rec)->pc)

void SHC_CDECL add_literal_to_pool_table(int val, shcasm_label_ref *labels,
                                         int pass, int is_long)
{
    shcasm_literal_table *table;
    char number_be[2];

    if (pass == 1 && g_word_literal_table_pass1.count == 0 &&
        g_long_literal_table_pass1.count == 0) {
        SHCASM_TAKE_LABEL_NUMBER(g_literal_pool_label);
        create_symbol_entry(SHCASM_SYM_POOL_LABEL, 0, g_literal_pool_label)
            ->section.id = g_layout_section_pass1->kind;
        SHCASM_SPOOL_LABEL_NUMBER(g_literal_pool_label, number_be);
    }
    if (pass == 0) {
        if (is_long == 0) {
            table = &g_word_literal_table;
        } else {
            table = &g_long_literal_table;
        }
    } else {
        if (is_long == 0) {
            table = &g_word_literal_table_pass1;
        } else {
            table = &g_long_literal_table_pass1;
        }
    }
    if (!find_pool_literal(table, val,
                           labels SHCASM_LITERAL_MODE(SHCASM_LITERAL_VALUE))) {
        add_pool_literal(table, val,
                         labels SHCASM_LITERAL_MODE(SHCASM_LITERAL_VALUE));
    }
}

int SHC_CDECL find_literal_pool_index(shcasm_literal_table *tbl, int val,
                                      shcasm_label_ref *labels)
{
    shcasm_pool_literal *literal;
    int index;

    index = 1;
    for (literal = tbl->head; literal != 0; index++, literal = literal->next) {
        if (pool_literal_matches(literal, val, labels) == 1) {
            break;
        }
    }
    if (literal == 0) {
        report_message_at_source_line(0, 0, SHCASM_MSG_NO_POOL_LITERAL, 0, 0);
    }
    return index;
}

// Give the .iop file the site of literal, or with is_literal 0 that of the pad
// ahead of it.
#if SHC_RELEASE >= 5103
#define APPEND_IOP_LITERAL(literal, is_literal, is_long)                       \
    (append_iop_pool_entry(&g_iop_pool_entries,                                \
                           g_section_numbers[g_current_section_kind],          \
                           CURRENT_LOCATION, (is_literal), (is_long),          \
                           (literal)->reference_count),                        \
     resolve_iop_literal((literal)->literal_no, g_location_counter))
#define ADD_IOP_LITERAL(literal, is_long)                                      \
    do {                                                                       \
        if (g_request->iop_enabled) {                                          \
            APPEND_IOP_LITERAL(literal, 1, is_long);                           \
        }                                                                      \
    } while (0)
#else
#define ADD_IOP_LITERAL(literal, is_long) ((void)0)
#endif

void SHC_CDECL emit_literal_pool(void)
{
#if SHC_RELEASE >= 5026
    shcasm_sym_entry *pool_symbol;
#endif
    int padding_bytes;
    shcasm_pool_literal *literal;
    short channel;

    channel = 0;
#if SHC_RELEASE >= 5026
    // Fill the code up to the address that layout gave the pool.
    pool_symbol = find_symbol_by_id(g_literal_pool_label);
    if (g_current_section_kind == SHCASM_CODE &&
        pool_symbol->addr.value != CURRENT_LOCATION) {
        emit_alignment_fill(ALIGN32_BOUNDARY,
                            pool_symbol->addr.value - CURRENT_LOCATION);
    }
#endif
    // The label and the pad have lines in the listing, or in the assembly text
    // where there is no listing. With an object file alone they have none.
    if (g_request->code_mode != SHCASM_OUTPUT_OBJECT ||
        (g_request->list_flags & SHCASM_LIST_OBJECT)) {
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {
            format_listing_location(CURRENT_LOCATION);
            channel = SHCASM_CHANNEL_LISTING;
        } else {
            channel = SHCASM_CHANNEL_TEXT;
        }
        write_label_name(channel, g_literal_pool_label, SHCASM_FIELD_LABEL);
        put_text_at_column(channel, g_str_pool_sp, SHCASM_FIELD_COMMENT);
        flush_output_line(channel);
    }
    for (literal = g_word_literal_table.head; literal != 0;
         literal = literal->next) {
        ADD_IOP_LITERAL(literal, 0);
        emit_literal_pool_entry(literal->value, literal->labels, SHC_SIZE_WORD);
    }
    if (g_long_literal_table.head != 0 && (g_location_counter % 4) != 0) {
#if SHC_RELEASE >= 5103
        if (g_request->iop_enabled) {
            literal = g_long_literal_table.head;
            APPEND_IOP_LITERAL(literal, 0, 0);
        }
#endif
        if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
            if (g_request->list_flags & SHCASM_LIST_OBJECT) {
                format_listing_location(CURRENT_LOCATION);
            }
            // The pad isn't written, so the next data record starts past it.
            g_object_record_break = 1;
            CURRENT_LOCATION += SHCASM_LONG_ALIGN_PAD;
            if (g_request->list_flags & SHCASM_LIST_OBJECT) {
                padding_bytes = SHCASM_LONG_ALIGN_PAD;
                list_object_code_value(&padding_bytes, SHC_SIZE_LONG, 0);
            }
            g_section_object_offsets[g_current_section_kind] +=
                SHCASM_LONG_ALIGN_PAD;
        } else {
            CURRENT_LOCATION += SHCASM_LONG_ALIGN_PAD;
        }
        if (channel != 0) {
            put_text_at_column(channel, g_str_dot_res, SHCASM_FIELD_MNEMONIC);
            write_size_suffix(channel, SHC_SIZE_WORD, SHCASM_FIELD_MNEMONIC);
            write_decimal(channel, 1, SHCASM_FIELD_OPERAND);
            flush_output_line(channel);
        }
    }
    for (literal = g_long_literal_table.head; literal != 0;
         literal = literal->next) {
        ADD_IOP_LITERAL(literal, 1);
        emit_literal_pool_entry(literal->value, literal->labels, SHC_SIZE_LONG);
    }
    clear_pool_literal_table(&g_word_literal_table);
    clear_pool_literal_table(&g_long_literal_table);
}

// Append value's word or longword to the section's data, in the target's byte
// order.
#define APPEND_LITERAL_DATA(value, size_kind)                                  \
    do {                                                                       \
        if ((char)g_request->little_endian == 0) {                             \
            append_sized_value_to_data_record(&(value), (size_kind));          \
        } else {                                                               \
            byte_swap_value(&swapped_word, &(value), (size_kind));             \
            append_sized_value_to_data_record(&swapped_word, (size_kind));     \
        }                                                                      \
    } while (0)

// Write value as H'0000 or H'00000000 to channel.
#define WRITE_HEX_LITERAL(channel, prefix, value, size_kind)                   \
    do {                                                                       \
        put_text_at_column((channel), (prefix), SHCASM_FIELD_OPERAND);         \
        if ((size_kind) == SHC_SIZE_LONG) {                                    \
            write_hex_long((channel), (value), SHCASM_FIELD_OPERAND);          \
        } else {                                                               \
            write_hex_word((channel), (value), SHCASM_FIELD_OPERAND);          \
        }                                                                      \
    } while (0)

void SHC_CDECL emit_literal_pool_entry(int val, shcasm_label_ref *labels,
                                       int size_kind)
{
    shcasm_label_ref *node;
    unsigned int swapped_word;
    int relocated;
    short needs_plus;
    short longword_size;

    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {
            format_listing_location(CURRENT_LOCATION);
            put_text_at_column(SHCASM_CHANNEL_LISTING, g_str_dot_data_obj,
                               SHCASM_FIELD_MNEMONIC);
            write_size_suffix(SHCASM_CHANNEL_LISTING, size_kind,
                              SHCASM_FIELD_MNEMONIC);
        }
        // R26 and R28 pass the size from a local. Without the local they are 9
        // bytes shorter.
        longword_size = SHC_SIZE_LONG;
        FLUSH_LONG_SECTION_DATA();
        switch (size_kind) {
        case SHC_SIZE_WORD:
        case SHC_SIZE_LONG:
            if (labels == 0) {
                APPEND_LITERAL_DATA(val, size_kind);
                if (g_request->list_flags & SHCASM_LIST_OBJECT) {
                    list_object_code_value(&val, size_kind, 0);
                    WRITE_HEX_LITERAL(SHCASM_CHANNEL_LISTING,
                                      g_str_hex_prefix_1, val, size_kind);
                }
            } else {
                relocated = emit_relocation_expression(
                    labels, val, CURRENT_LOCATION,
                    size_kind == SHC_SIZE_LONG ? 32 : 16, 0, 1);
                APPEND_LITERAL_DATA(relocated, size_kind);
                if (g_request->list_flags & SHCASM_LIST_OBJECT) {
                    // The listing shows a longword for a word as well.
                    relocated = val;
                    list_object_code_value(&relocated, longword_size, 1);
                    needs_plus = 0;
                    if (val != 0) {
                        put_text_at_column(SHCASM_CHANNEL_LISTING,
                                           g_str_hex_prefix_2,
                                           SHCASM_FIELD_OPERAND);
                        write_hex_long(SHCASM_CHANNEL_LISTING, val,
                                       SHCASM_FIELD_OPERAND);
                        needs_plus = 1;
                    }
                    print_label_ref_expression_to_listing(labels, needs_plus);
                }
            }
            g_location_counter += (size_kind == SHC_SIZE_LONG ? 4 : 2);
            break;
        default:
            report_message_at_source_line(0, 0, SHCASM_MSG_BAD_POOL_SIZE_KIND,
                                          0, 0);
            break;
        }
        if (g_request->list_flags & SHCASM_LIST_OBJECT) {
            flush_output_line(SHCASM_CHANNEL_LISTING);
        }
    } else {
        put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_dot_data_src,
                           SHCASM_FIELD_MNEMONIC);
        write_size_suffix(SHCASM_CHANNEL_TEXT, size_kind,
                          SHCASM_FIELD_MNEMONIC);
        switch (size_kind) {
        case SHC_SIZE_WORD:
        case SHC_SIZE_LONG:
            if (labels == 0) {
                WRITE_HEX_LITERAL(SHCASM_CHANNEL_TEXT, g_str_hex_prefix_3, val,
                                  size_kind);
            } else {
                // A subtracted term brings its own sign. Any other takes a '+'
                // after the value or a term.
                needs_plus = 0;
                if (val != 0) {
                    put_text_at_column(SHCASM_CHANNEL_TEXT, g_str_hex_prefix_4,
                                       SHCASM_FIELD_OPERAND);
                    write_hex_long(SHCASM_CHANNEL_TEXT, val,
                                   SHCASM_FIELD_OPERAND);
                    needs_plus = 1;
                }
                for (node = labels; node != 0; node = node->next) {
                    if (needs_plus == 1 && node->sym1 > 0) {
                        put_char_at_column(SHCASM_CHANNEL_TEXT, '+',
                                           SHCASM_FIELD_OPERAND);
                    }
                    write_label_name(SHCASM_CHANNEL_TEXT, node->sym1,
                                     SHCASM_FIELD_OPERAND);
                    needs_plus = 1;
                    if (node->sym2 != 0) {
                        if (node->sym2 > 0) {
                            put_char_at_column(SHCASM_CHANNEL_TEXT, '+',
                                               SHCASM_FIELD_OPERAND);
                        }
                        write_label_name(SHCASM_CHANNEL_TEXT, node->sym2,
                                         SHCASM_FIELD_OPERAND);
                        needs_plus = 1;
                    }
                }
            }
            g_location_counter += (size_kind == SHC_SIZE_LONG ? 4 : 2);
            break;
        default:
            report_message_at_source_line(0, 0, SHCASM_MSG_BAD_POOL_SIZE_KIND,
                                          0, 0);
            break;
        }
        flush_output_line(SHCASM_CHANNEL_TEXT);
    }
}

void SHC_CDECL layout_literal_pool(shcasm_relax_record *rec, int pass)
{
    int long_padding;
    int new_size;
    char keep_flag;
    int start_padding;

    if (rec->switch_or_pool_size == 0) {
        // A pool that reserves nothing still has a .lit byte.
        if (pass == 0 && (rec->flags & SHCASM_RELAX_NO_LIT_BYTE) == 0) {
            SHCASM_READ_BYTES(g_lit_input, &keep_flag, 1);
        }
        return;
    }
    if (pass == 0) {
#if !defined(_MSC_VER)
        // Without optimization, layout can read past the end of .lit. The
        // original then tests whatever the byte held.
        keep_flag = 0;
#endif
        SHCASM_READ_BYTES(g_lit_input, &keep_flag, 1);
        if (keep_flag == 1) {
            new_size = g_word_literal_table.count * 2 +
                       g_long_literal_table.count * 4 + SHCASM_LONG_ALIGN_PAD;
            if (ALIGNS_BOTH_ENDS) {
                new_size += SHCASM_POOL_ALIGN32_PAD;
            } else if ((char)g_request->align16 != 0) {
                new_size += SHCASM_POOL_ALIGN16_PAD;
            }
            g_layout_shrink_pass0 += rec->switch_or_pool_size - new_size;
        } else {
            if ((char)g_request->align16 == 0) {
                g_layout_shrink_pass0 += rec->switch_or_pool_size;
                rec->switch_or_pool_size = 0;
            } else {
                g_layout_shrink_pass0 +=
                    rec->switch_or_pool_size - SHCASM_POOL_ALIGN16_PAD;
                rec->switch_or_pool_size = SHCASM_POOL_ALIGN16_PAD;
            }
            return;
        }
    } else if (ALIGNS_BOTH_ENDS &&
               rec->switch_or_pool_size ==
                   SHCASM_POOL_ALIGN32_PAD + SHCASM_LONG_ALIGN_PAD) {
        // R26 and R28 work out the shrink from new_size. With 0 in its place,
        // they are 11 bytes shorter.
        new_size = 0;
        g_layout_shrink_pass1 += rec->switch_or_pool_size - new_size;
        rec->switch_or_pool_size = (short)new_size;
        return;
    } else if ((char)g_request->align16 != 0 &&
               rec->switch_or_pool_size == SHCASM_POOL_ALIGN16_PAD) {
        new_size = 0;
        if (POOL_START(rec) % ALIGN16_BOUNDARY != 0) {
            new_size = ALIGN16_BOUNDARY - (POOL_START(rec) % ALIGN16_BOUNDARY);
        }
        g_layout_shrink_pass1 += rec->switch_or_pool_size - new_size;
        rec->switch_or_pool_size = (short)new_size;
        return;
    } else {
        // A pool that starts on ALIGN32_BOUNDARY has its longwords out of line
        // after an odd count of words.
        if (ALIGNS_BOTH_ENDS) {
            if (g_word_literal_table_pass1.count % 2 != 0) {
                long_padding = SHCASM_LONG_ALIGN_PAD;
            } else {
                long_padding = 0;
            }
        } else if (g_long_literal_table_pass1.count != 0 &&
                   (rec->size + g_word_literal_table_pass1.count * 2 +
                    rec->pc) %
                           4 !=
                       0) {
            long_padding = SHCASM_LONG_ALIGN_PAD;
        } else {
            long_padding = 0;
        }
        start_padding = 0;
        if (ALIGNS_BOTH_ENDS) {
            if (POOL_START(rec) % ALIGN32_BOUNDARY != 0) {
                start_padding =
                    ALIGN32_BOUNDARY - (POOL_START(rec) % ALIGN32_BOUNDARY);
            }
        }
        new_size = g_word_literal_table_pass1.count * 2 +
                   g_long_literal_table_pass1.count * 4 + start_padding +
                   long_padding;
        if (ALIGNS_BOTH_ENDS) {
            if ((POOL_START(rec) + new_size) % ALIGN32_BOUNDARY != 0) {
                new_size += ALIGN32_BOUNDARY -
                            ((POOL_START(rec) + new_size) % ALIGN32_BOUNDARY);
            }
        } else if ((char)g_request->align16 != 0) {
            if ((POOL_START(rec) + new_size) % ALIGN16_BOUNDARY != 0) {
                new_size += ALIGN16_BOUNDARY -
                            ((POOL_START(rec) + new_size) % ALIGN16_BOUNDARY);
            }
        }
        if (g_word_literal_table_pass1.count != 0 ||
            g_long_literal_table_pass1.count != 0) {
            find_symbol_by_id(g_literal_pool_label)->addr.value =
                POOL_START(rec) + start_padding;
            find_symbol_by_id(g_literal_pool_label)->u24.long_pool_addr =
                find_symbol_by_id(g_literal_pool_label)->addr.value +
                g_word_literal_table_pass1.count * 2 + long_padding;
        }
        g_layout_shrink_pass1 += rec->switch_or_pool_size - new_size;
    }
    rec->switch_or_pool_size = (short)new_size;
    if (pass == 0) {
        clear_pool_literal_table(&g_word_literal_table);
        clear_pool_literal_table(&g_long_literal_table);
    } else {
        clear_pool_literal_table(&g_word_literal_table_pass1);
        clear_pool_literal_table(&g_long_literal_table_pass1);
    }
}
