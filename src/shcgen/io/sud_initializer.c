// Writes one object's initializer from INT to SUD: a scalar whole, each value
// of an aggregate, and the header of the DC run that holds them.
#include "shcgen_crt.h"
#include "shcgen_data.h"
#include "shcgen_io.h"

int SHC_CDECL write_sud_variable_initializer(short first_type)
{
    char close_marker;
    short symbol_type;
    int result;

    symbol_type =
        (unsigned char)g_symbol_table[SHCGEN_ABS_INDEX((int)g_sud_symx)].type;
    if ((symbol_type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_STRUCT &&
        (symbol_type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_ARRAY) {
        align_sud_location_counter();
        set_symbol_address_from_location_counter();
        write_sud_symbol_label();
        g_sud_dc_header[0] = SHC_OP_DC;
        g_sud_dc_header[1] = (unsigned char)dc_size_code_of_type(first_type);
        switch (g_sud_dc_header[1]) {
        case SHCGEN_SUD_BYTE:
        case SHCGEN_SUD_WORD:
            g_sud_dc_unit = 1;
            break;
        case SHCGEN_SUD_LONG:
            if ((first_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE ||
                (first_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_LONG_DOUBLE) {
                g_sud_dc_unit = 2;
            } else {
                g_sud_dc_unit = 1;
            }
            break;
        }
        append_sud_bytes((const char *)g_sud_dc_header, sizeof g_sud_dc_header,
                         SHCGEN_SUD_PLAIN);
        append_sud_bytes((const char *)&g_sud_dc_unit, sizeof g_sud_dc_unit,
                         SHCGEN_SUD_PLAIN);
        result = write_sud_scalar_initializer(first_type);
        read_bytes_or_fail(&close_marker, 1, g_int_file);
    } else {
        result = write_sud_aggregate_initializer(first_type);
    }
    return result;
}

// The table index of a pointer initializer's symbol, which is unsigned. VC4.1
// builds R10 to R03's original only with an abs() here, which does nothing:
// write_sud_scalar_initializer is 12 bytes short without it.
#if SHC_VC4
#define SUD_REF_INDEX(index) abs((int)(index))
#else
#define SUD_REF_INDEX(index) (index)
#endif

// Copy INT's string to SUD, with its length in four bytes for INT's two. The
// length counts embedded NULs. SHCFRT leaves out the final NUL where the array
// bound has no room for it, and the padding to the bound comes as a gap.
#define WRITE_SUD_STRING()                                                     \
    do {                                                                       \
        string_tag = SHC_OP_DSTR;                                              \
        append_sud_bytes(&string_tag, 1, SHCGEN_SUD_PLAIN);                    \
        read_bytes_or_fail(&int_string_length, 2, g_int_file);                 \
        sud_string_length = (unsigned int)int_string_length;                   \
        append_sud_bytes((const char *)&sud_string_length, 4,                  \
                         SHCGEN_SUD_PLAIN);                                    \
        read_bytes_or_fail(g_sud_string_buffer, sud_string_length,             \
                           g_int_file);                                        \
        append_sud_bytes(g_sud_string_buffer, (int)sud_string_length,          \
                         SHCGEN_SUD_PLAIN);                                    \
        advance_sud_location_counter(sud_string_length);                       \
    } while (0)

// Append one DC unit, the bytes of field, and refs, the count of its
// relocations. SHCASM reads a count after every unit, each half of a double
// included.
#define WRITE_DC_UNIT(field, refs)                                             \
    do {                                                                       \
        append_sud_bytes((const char *)&(field), sizeof(field),                \
                         SHCGEN_SUD_PLAIN);                                    \
        append_sud_bytes((const char *)&(refs), 4, SHCGEN_SUD_PLAIN);          \
    } while (0)

int SHC_CDECL write_sud_scalar_initializer(short elem_type)
{
    char double_words[2][4];
    unsigned int sud_string_length;
    int value;
    int symbol_count;
    unsigned short ref_symx;
    unsigned short int_string_length;
    unsigned short word_value;
    char string_tag;
    unsigned char byte_value;

    sud_string_length = 0;
    symbol_count = 0;
    switch (elem_type & SHCGEN_TY_BASE_MASK) {
    // INT gives an integer or a float in four bytes. A char or a short keeps
    // the low one or two.
    case SHCGEN_TY_CHAR:
        read_bytes_or_fail(&value, 4, g_int_file);
        byte_value = (unsigned char)value;
        WRITE_DC_UNIT(byte_value, symbol_count);
        advance_sud_location_counter(1);
        break;
    case SHCGEN_TY_SHORT:
        read_bytes_or_fail(&value, 4, g_int_file);
        word_value = (unsigned short)value;
        WRITE_DC_UNIT(word_value, symbol_count);
        advance_sud_location_counter(2);
        break;
    case SHCGEN_TY_INT:
    case SHCGEN_TY_LONG:
    case SHCGEN_TY_FLOAT:
        read_bytes_or_fail(&value, 4, g_int_file);
        WRITE_DC_UNIT(value, symbol_count);
        advance_sud_location_counter(4);
        break;
    case SHCGEN_INT_STRING:
#if SHC_RELEASE >= 5108
        // For a string, begin_sud_dc_run only closes the run. R04 and earlier
        // releases leave it open.
        begin_sud_dc_run(elem_type);
#endif
        WRITE_SUD_STRING();
        break;
    case SHCGEN_TY_DOUBLE:
    case SHCGEN_TY_LONG_DOUBLE:
        // INT gives a double's high word first. SHCASM orders the bytes in
        // each word for the target. A little-endian target then needs only
        // the two words swapped here.
        read_bytes_or_fail(double_words, sizeof double_words, g_int_file);
        if (g_request->little_endian == 0) {
            WRITE_DC_UNIT(double_words[0], symbol_count);
            WRITE_DC_UNIT(double_words[1], symbol_count);
        } else {
            WRITE_DC_UNIT(double_words[1], symbol_count);
            WRITE_DC_UNIT(double_words[0], symbol_count);
        }
        advance_sud_location_counter(8);
        break;
    case SHCGEN_TY_POINTER:
        // INT gives a pointer's symbol, then its offset.
        read_bytes_or_fail(&ref_symx, 2, g_int_file);
        ref_symx = (unsigned short)(ref_symx + SHCGEN_SYMBOL_BIAS);
        if ((g_symbol_table[SUD_REF_INDEX(ref_symx)].type &
             SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FUNCTION) {
            g_symbol_table[SUD_REF_INDEX(ref_symx)].attr &=
                (unsigned char)~SHCGEN_ATTR_SKIP_BODY;
        }
#if SHC_RELEASE >= 5103
        g_symbol_table[SUD_REF_INDEX(ref_symx)].extra_flags |=
            SHCGEN_EXTRA_ASA_REFERENCE;
#endif
        if ((g_symbol_table[SUD_REF_INDEX(ref_symx)].flags &
             SHCGEN_SYM_BUILTIN) != 0) {
            report_stage_message(SHCGEN_MSG_RESERVED_NAME, 1, 0, 0,
                                 g_symbol_table[SUD_REF_INDEX(ref_symx)].name);
        }
        read_bytes_or_fail(&value, 4, g_int_file);
        symbol_count = 1;
        WRITE_DC_UNIT(value, symbol_count);
        append_sud_bytes((const char *)&ref_symx, 2, SHCGEN_SUD_PLAIN);
        g_symbol_table[ref_symx].flags |= SHCGEN_SYM_REFERENCED;
        advance_sud_location_counter(4);
        break;
    }
    return 0;
}

#undef WRITE_DC_UNIT
#undef WRITE_SUD_STRING
#undef SUD_REF_INDEX

void SHC_CDECL begin_sud_dc_run(unsigned short elem_type)
{
    char rec[SHCGEN_SUD_DC_HEADER_SIZE + SHCGEN_SUD_DC_COUNT_SIZE];
    short i;

    if (!SHCGEN_SUD_IS_CONST(g_sud_symx)) {
        g_sud_data_dc_count_field = 0;
        g_sud_data_dc_count = 0;
    } else {
        g_sud_const_dc_count_field = 0;
        g_sud_const_dc_count = 0;
    }
    if (elem_type != SHCGEN_INT_STRING) {
        g_sud_dc_header[0] = SHC_OP_DC;
        g_sud_dc_header[1] =
            (unsigned char)dc_size_code_of_type((short)elem_type);
        switch (g_sud_dc_header[1]) {
        case SHCGEN_SUD_BYTE:
        case SHCGEN_SUD_WORD:
            g_sud_dc_unit = 1;
            break;
        case SHCGEN_SUD_LONG:
            if ((elem_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE ||
                (elem_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_LONG_DOUBLE) {
                g_sud_dc_unit = 2;
            } else {
                g_sud_dc_unit = 1;
            }
            break;
        }
        rec[0] = g_sud_dc_header[0];
        rec[1] = g_sud_dc_header[1];
        for (i = 0; (unsigned int)i < sizeof(g_sud_dc_unit); i++) {
            rec[i + SHCGEN_SUD_DC_HEADER_SIZE] = ((char *)&g_sud_dc_unit)[i];
        }
        append_sud_bytes(rec, (int)sizeof rec, SHCGEN_SUD_OPENS_DC_RUN);
    }
}
