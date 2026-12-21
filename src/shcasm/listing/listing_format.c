// Keep the listing's object code as rows of hex digits, and write labels,
// registers, numbers and suffixes into an output line.
#include "shcasm_crt.h"
#include "shcasm_listing.h"
#include "shcasm_state.h"

#define LAST_CODE_ROW (SHCASM_CODE_ROWS - 1)
// The characters of a section's name that the listing shows.
#define SECTION_FIELD_WIDTH 3

void SHC_CDECL list_object_code_byte(int value, short reloc_flag)
{
    append_listing_object_code((char)value, 1, reloc_flag);
}

void SHC_CDECL list_object_code_word(int value, short reloc_flag)
{
    append_listing_object_code((short)value, 2, reloc_flag);
}

void SHC_CDECL list_object_code_long(int value, short reloc_flag)
{
    append_listing_object_code(value, 4, reloc_flag);
}

void SHC_CDECL append_listing_object_code(int val, short nbytes, short reloc)
{
    int high_bytes;
    short room;

    // VC6 builds the originals of R04 to R13 only with nbytes on the left of
    // the two tests of what fits. VC4 builds the earlier releases' from
    // either.
    while (nbytes > 0) {
        if (reloc != 0) {
            // The brackets take a byte's two columns, and the space before them
            // one more.
            nbytes++;
            if (g_listing_code_column_pos != 0) {
                g_listing_code_column_pos++;
            }
            if (nbytes >
                (SHCASM_CODE_ROW_WIDTH - g_listing_code_column_pos) / 2) {
                g_listing_code_column_pos = SHCASM_CODE_ROW_WIDTH;
            }
        }
        if ((SHCASM_CODE_ROW_WIDTH - g_listing_code_column_pos) / 2 == 0) {
            if (g_listing_code_row_last >= LAST_CODE_ROW) {
                break;
            }
            g_listing_code_row_last++;
            for (g_listing_code_column_pos = 0;
                 g_listing_code_column_pos < SHCASM_CODE_ROW_WIDTH;
                 g_listing_code_column_pos++) {
                g_listing_code_rows[g_listing_code_row_last]
                                   [g_listing_code_column_pos] = ' ';
            }
            g_listing_code_column_pos = 0;
        }
        if (nbytes <= (SHCASM_CODE_ROW_WIDTH - g_listing_code_column_pos) / 2) {
            if (reloc != 0) {
                g_listing_code_rows[g_listing_code_row_last]
                                   [g_listing_code_column_pos] = '<';
                g_listing_code_column_pos++;
                nbytes--;
            }
            format_hex_digits(val, nbytes,
                              &g_listing_code_rows[g_listing_code_row_last]
                                                  [g_listing_code_column_pos]);
            g_listing_code_column_pos =
                (short)(g_listing_code_column_pos + nbytes * 2);
            nbytes = 0;
            if (reloc != 0) {
                g_listing_code_rows[g_listing_code_row_last]
                                   [g_listing_code_column_pos] = '>';
                // VC4.1's originals step past the '>' and then past the space.
                // With one step of 2, 14 bytes differ in R10 and R32 to R03.
                // R26 and R28 are 2 bytes longer.
                g_listing_code_column_pos++;
                g_listing_code_column_pos++;
            }
        } else {
            room = (short)((SHCASM_CODE_ROW_WIDTH - g_listing_code_column_pos) /
                           2);
            high_bytes = val >> ((nbytes - room) * 8);
            nbytes = (short)(nbytes - room);
            format_hex_digits(high_bytes, room,
                              &g_listing_code_rows[g_listing_code_row_last]
                                                  [g_listing_code_column_pos]);
            g_listing_code_column_pos =
                (short)(g_listing_code_column_pos + room * 2);
        }
    }
}

void SHC_CDECL list_object_code_value(const void *ptr, short size_kind,
                                      short reloc)
{
    switch (size_kind) {
    case SHC_SIZE_BYTE:
        list_object_code_byte(*(const char *)ptr, reloc);
        break;
    case SHC_SIZE_WORD:
        list_object_code_word(*(const short *)ptr, reloc);
        break;
    case SHC_SIZE_LONG:
        list_object_code_long(*(const int *)ptr, reloc);
        break;
    default:
        break;
    }
}

void SHC_CDECL format_listing_location(int loc)
{
    format_hex_digits(loc, 4, g_listing_location_field);
}

void SHC_CDECL format_listing_section_column(short sec_kind)
{
    int pos;
    int name_len;
    char spelling[SHCASM_SECTION_NAME_SIZE];

    name_len = build_section_name(spelling, g_current_section, sec_kind);
    for (pos = 0; pos < SECTION_FIELD_WIDTH && pos < name_len; pos++) {
        g_listing_section_field[pos] = spelling[pos];
    }
}

void SHC_CDECL write_label_name(short chan, short sym_id, short col)
{
    shcasm_sym_entry *symbol;

    if (sym_id < 0) {
        put_char_at_column(chan, '-', col);
        sym_id = (short)-sym_id;
    }
    if (sym_id != SHC_LABEL_GBR_BASE) {
        symbol = find_symbol_by_id(sym_id);
        if (symbol->scope_flags & SHC_AS_EXTERN_LINKAGE) {
            put_char_at_column(chan, '_', col);
            SHCASM_STRCPY(g_label_name_buffer, symbol->name);
            if (col == SHCASM_FIELD_LABEL) {
                SHCASM_STRCAT(g_label_name_buffer, g_str_colon);
            }
            put_text_at_column(chan, g_label_name_buffer, col);
        } else {
            put_char_at_column(chan, 'L', col);
            write_decimal(chan, sym_id, col);
            if (col == SHCASM_FIELD_LABEL) {
                put_char_at_column(chan, ':', col);
                g_new_symbol_count++;
            }
        }
    } else {
        put_text_at_column(chan, g_str_startof, col);
        put_text_at_column(chan, g_str_g0_label, col);
        put_text_at_column(chan, g_str_rparen_label, col);
    }
}

void SHC_CDECL write_operand_offset(short chan, int off, short need_plus)
{
    if (off != 0) {
        if (need_plus == 1 && off > 0) {
            put_char_at_column(chan, '+', SHCASM_FIELD_OPERAND);
        }
        write_decimal(chan, off, SHCASM_FIELD_OPERAND);
    } else if (need_plus == 0) {
        write_decimal(chan, off, SHCASM_FIELD_OPERAND);
    }
}

void SHC_CDECL write_at_decimal(short chan, int val)
{
    put_char_at_column(chan, '@', SHCASM_FIELD_OPERAND);
    write_decimal(chan, val, SHCASM_FIELD_OPERAND);
}

void SHC_CDECL write_register_name(short chan, short reg)
{
    put_text_at_column(chan, g_register_names[reg], SHCASM_FIELD_OPERAND);
}

void SHC_CDECL write_immediate_with_size(short chan, const int *val_ptr,
                                         int size_kind)
{
    put_char_at_column(chan, '#', SHCASM_FIELD_OPERAND);
    write_decimal(chan, *val_ptr, SHCASM_FIELD_OPERAND);
    write_size_suffix(chan, size_kind, SHCASM_FIELD_OPERAND);
}

void SHC_CDECL write_size_suffix(short chan, short size_kind, short col)
{
    put_text_at_column(chan, g_size_suffixes[size_kind], col);
}

void SHC_CDECL write_displacement_width_suffix(short chan, short kind)
{
    switch (kind) {
    case SHC_SIZE_BYTE:
        put_text_at_column(chan, g_str_disp_8, SHCASM_FIELD_OPERAND);
        break;
    case SHC_SIZE_WORD:
        put_text_at_column(chan, g_str_disp_16, SHCASM_FIELD_OPERAND);
        break;
    case SHC_SIZE_LONG:
        put_text_at_column(chan, g_str_disp_32, SHCASM_FIELD_OPERAND);
        break;
    case SHCASM_DISP4_KIND:
        put_text_at_column(chan, g_str_disp_4, SHCASM_FIELD_OPERAND);
        break;
    default:
        break;
    }
}

void SHC_CDECL write_decimal(short chan, int val, short col)
{
    int rest;

    if (val == (-2147483647 - 1)) {
        put_text_at_column(chan, g_str_int_min, col);
    } else {
        if (val < 0) {
            put_char_at_column(chan, '-', col);
            val = -val;
        }
        if ((rest = val / 10) != 0) {
            write_decimal(chan, rest, col);
        }
        put_char_at_column(chan, (char)((val % 10) + '0'), col);
    }
}

void SHC_CDECL write_hex_byte(short chan, int val, short col)
{
    char digits[2 + 1];

    format_hex_digits(val, 1, digits);
    digits[2] = '\0';
    put_text_at_column(chan, digits, col);
}

void SHC_CDECL write_hex_word(short chan, int val, short col)
{
    char digits[4 + 1];

    format_hex_digits(val, 2, digits);
    digits[4] = '\0';
    put_text_at_column(chan, digits, col);
}

void SHC_CDECL write_hex_long(short chan, int val, short col)
{
    char digits[8 + 1];

    format_hex_digits(val, 4, digits);
    digits[8] = '\0';
    put_text_at_column(chan, digits, col);
}

void SHC_CDECL format_hex_digits(int val, short nbytes, char *out)
{
    short column;
    short digit;

    nbytes = (short)(nbytes * 2);
    for (column = (short)(nbytes - 1); column >= 0; column--) {
        digit = (short)(val & 0x0f);
        out[column] = g_hex_digits[digit];
        val >>= 4;
    }
}
