// Writes SUD, the static data, from INT's initializers. The constant and the
// writable objects are two streams, which append_sud_bytes holds in two
// buffers. bss_variables.c then places the objects without an initializer.
#include "shcgen_asa_writer.h"
#include "shcgen_data.h"
#include "shcgen_io.h"
#include "shcgen_sym_io.h"

#if SHC_VC6
// VC6 builds R04 to R13's write_sud_initialized_data only with these three
// defined in this file: it is 1127 bytes, not 1098, otherwise. Every other
// build defines them in shcgen_data.c.
short g_sud_const_section = 0;
short g_sud_data_section = 0;
short g_sud_symx = 0;
#endif

void SHC_CDECL allocate_static_variables_and_write_sud(void)
{
    g_sud_buffer_cursor = g_sud_buffer;
    g_sud_buffer_start = g_sud_buffer;
    write_sud_initialized_data();
    allocate_bss_variables_and_write_sud();
}

void SHC_CDECL write_sud_initialized_data(void)
{
    signed char const_tag = SHC_OP_CONST;
    signed char data_tag = SHC_OP_DATA;
    signed char saved_holds_data;
    signed char any_written;
    signed char in_gbr_section;
    unsigned char init_type;
    short saved_const_section;
    short saved_data_section;
    int nread;
    // VC4.1 builds R01's and R03's original only with extra_flags read through
    // sym, and attr through the table: R01's is 1011 bytes, not 1012, and R03's
    // 1042, not 1041, with neither.
    shcgen_sym_entry *sym;
    int symx;

    g_sud_hold_length = 0;
    any_written = 0;
    g_sud_const_section = 0;
    g_sud_data_section = 0;
    in_gbr_section = 0;
    SHCGEN_HOST_INIT(saved_const_section, 0);
    SHCGEN_HOST_INIT(saved_data_section, 0);
    SHCGEN_HOST_INIT(saved_holds_data, 0);
    do {
        g_int_nesting_depth = 0;
        nread = read_count_or_fail(&g_sud_symx, 2, g_int_file);
        if (nread == 0) {
            // VC6 builds R04 to R13's original only with continue here and the
            // test of nread below: 1137 bytes, not 1098, otherwise. VC4.1
            // builds R10 to R03's only with break.
#if SHC_VC6
            continue;
#else
            break;
#endif
        }
        g_sud_symx = (short)(g_sud_symx + SHCGEN_SYMBOL_BIAS);
        read_bytes_or_fail(&init_type, 1, g_int_file);
        while (init_type == SHCGEN_INT_OPEN) {
            g_int_nesting_depth++;
            read_bytes_or_fail(&init_type, 1, g_int_file);
        }
#if SHC_RELEASE >= 5103
        if (init_type == SHCGEN_INT_STRING) {
            g_symbol_table[g_sud_symx].extra_flags |= SHCGEN_EXTRA_STRING_INIT;
        }
#endif
        symx = (int)g_sud_symx;
        // An object in $G0 or $G1 takes the hold buffer. A run of them saves
        // the buffer roles and g_sud_buffer's section, and forgets the other
        // stream's section. The first object after the run restores both.
        if ((g_symbol_table[symx].attr & SHCGEN_ATTR_GBR_MASK) != 0) {
            if (in_gbr_section == 0) {
                in_gbr_section = 1;
                saved_holds_data = g_sud_buffer_holds_data;
                if (g_sud_buffer_holds_data != 0) {
                    g_sud_const_section = 0;
                    saved_data_section = g_sud_data_section;
                } else {
                    g_sud_data_section = 0;
                    saved_const_section = g_sud_const_section;
                }
            }
            if (!SHCGEN_SUD_IS_CONST(g_sud_symx)) {
                g_sud_buffer_holds_data = 0;
            } else {
                g_sud_buffer_holds_data = 1;
            }
        } else if (in_gbr_section != 0) {
            g_sud_buffer_holds_data = saved_holds_data;
            if (g_sud_buffer_holds_data != 0) {
                g_sud_data_section = saved_data_section;
            } else {
                g_sud_const_section = saved_const_section;
            }
            in_gbr_section = 0;
        }
        if (!SHCGEN_SUD_IS_CONST(g_sud_symx)) {
            if (g_sud_data_section == 0 ||
                g_sud_data_section != g_symbol_table[g_sud_symx].section_id) {
                append_sud_bytes((char *)&data_tag, 1, SHCGEN_SUD_PLAIN);
                g_current_section = find_section_record(
                    g_request, g_symbol_table[g_sud_symx].section_id);
                g_sud_data_section = g_current_section->id;
                append_sud_bytes((char *)&g_sud_data_section, 2,
                                 SHCGEN_SUD_PLAIN);
            } else if (g_current_section->id != g_sud_data_section) {
                g_current_section =
                    find_section_record(g_request, g_sud_data_section);
            }
            sym = &g_symbol_table[g_sud_symx];
            SHCGEN_RAISE_ALIGNMENT(g_current_section, SHCGEN_DATA_ALIGNMENT,
                                   sym->extra_flags,
                                   g_symbol_table[g_sud_symx].attr);
        } else {
            if (g_sud_const_section == 0 ||
                g_sud_const_section != g_symbol_table[g_sud_symx].section_id) {
                if (any_written == 0 && g_sud_buffer_holds_data == 0) {
                    g_sud_buffer_holds_data = 1;
                }
                append_sud_bytes((char *)&const_tag, 1, SHCGEN_SUD_PLAIN);
                g_current_section = find_section_record(
                    g_request, g_symbol_table[g_sud_symx].section_id);
                g_sud_const_section = g_current_section->id;
                append_sud_bytes((char *)&g_sud_const_section, 2,
                                 SHCGEN_SUD_PLAIN);
            } else if (g_current_section->id != g_sud_const_section) {
                g_current_section =
                    find_section_record(g_request, g_sud_const_section);
            }
            sym = &g_symbol_table[g_sud_symx];
            SHCGEN_RAISE_ALIGNMENT(g_current_section, SHCGEN_CONST_ALIGNMENT,
                                   sym->extra_flags,
                                   g_symbol_table[g_sud_symx].attr);
        }
        any_written = 1;
        write_sud_variable_initializer(init_type);
        g_symbol_table[g_sud_symx].flags |= SHCGEN_SYM_EMITTED;
        // VC6 builds the originals of R04 and later only with the test for 0
        // spelled out: without it, 1039 of 1098 bytes differ. VC4.1 builds the
        // earlier ones only without it.
#if SHC_VC6
    } while (nread != 0 && nread > 0);
#else
    } while (nread > 0);
#endif
    // A lone byte in g_sud_buffer is no record.
    if (g_sud_hold_length != 0) {
        write_bytes_or_fail(g_sud_hold_buffer, (unsigned int)g_sud_hold_length,
                            g_sud_file);
    }
    if (g_sud_buffer_cursor - g_sud_buffer_start > 1) {
        write_bytes_or_fail(
            g_sud_buffer_start,
            (unsigned int)(g_sud_buffer_cursor - g_sud_buffer_start),
            g_sud_file);
    }
}

void SHC_CDECL set_symbol_address_from_location_counter(void)
{
    if ((g_symbol_table[g_sud_symx].attr & SHCGEN_ATTR_GBR_BASE) != 0) {
        g_symbol_table[SHCGEN_ABS_INDEX((int)g_sud_symx)].section_offset =
            (int)g_current_section->data_loc;
    } else if ((g_symbol_table[g_sud_symx].attr & SHCGEN_ATTR_GBR_BASE1) != 0) {
        g_symbol_table[SHCGEN_ABS_INDEX((int)g_sud_symx)].section_offset =
            (int)g_current_section->data_loc;
    } else if (SHCGEN_SUD_IS_CONST(g_sud_symx)) {
        g_symbol_table[SHCGEN_ABS_INDEX((int)g_sud_symx)].section_offset =
            (int)g_current_section->const_loc;
    } else {
        g_symbol_table[SHCGEN_ABS_INDEX((int)g_sud_symx)].section_offset =
            (int)g_current_section->data_loc;
    }
}

void SHC_CDECL write_sud_symbol_label(void)
{
    char rec[7];
    int stack_adjustment;
    int kind;
    short i;

    stack_adjustment = 0;
    if (SHCGEN_SUD_IS_CONST(g_sud_symx)) {
        g_sud_const_dc_count_field = 0;
        g_sud_const_dc_count = 0;
        kind = SHC_AS_CONST_LABEL;
    } else {
        g_sud_data_dc_count_field = 0;
        g_sud_data_dc_count = 0;
        kind = SHC_AS_DATA_LABEL;
    }
    write_asa_record((short)kind, g_sud_symx);
    rec[0] = SHC_OP_LABEL;
    rec[1] = ((char *)&g_sud_symx)[0];
    rec[2] = ((char *)&g_sud_symx)[1];
    for (i = 0; (unsigned int)i < sizeof stack_adjustment; i++) {
        rec[3 + i] = ((char *)&stack_adjustment)[i];
    }
    append_sud_bytes(rec, sizeof rec, SHCGEN_SUD_PLAIN);
}

short SHC_CDECL dc_size_code_of_type(short type)
{
    short code;

    if (SHCGEN_ALIGN_IS_1(type)) {
        code = SHCGEN_SUD_BYTE;
    } else if (SHCGEN_ALIGN_IS_2(type)) {
        code = SHCGEN_SUD_WORD;
    } else {
        code = SHCGEN_SUD_LONG;
    }
    return code;
}

void SHC_CDECL skip_int_close_marker(void)
{
    signed char marker;

    read_bytes_or_fail(&marker, 1, g_int_file);
    if (marker == (signed char)SHCGEN_INT_CLOSE) {
        g_int_nesting_depth--;
    }
}

int SHC_CDECL write_sud_aggregate_initializer(short elem_type)
{
    char gap_tag;
    char gap_width;
    unsigned char next_type;
    int gap_size;
    int init_result;
    short i;

    init_result = 0;
    g_sud_dc_elem_type = elem_type;
    g_sud_dc_run_closed = 0;
    align_sud_location_counter();
    set_symbol_address_from_location_counter();
    write_sud_symbol_label();
    // A string literal's INT holds its one string inside one SHCGEN_INT_OPEN
    // and SHCGEN_INT_CLOSE.
    // An array initialized with a string can hold more.
    if (g_symbol_table[g_sud_symx].sclass == SHCGEN_SCLASS_STRING) {
        init_result = write_sud_scalar_initializer(elem_type);
        skip_int_close_marker();
    } else {
        if (elem_type != SHCGEN_INT_GAP) {
            begin_sud_dc_run(elem_type);
        }
        while (g_int_nesting_depth > 0) {
            switch (elem_type) {
            case SHCGEN_INT_OPEN:
                while (elem_type == SHCGEN_INT_OPEN) {
                    g_int_nesting_depth++;
                    read_bytes_or_fail(&next_type, 1, g_int_file);
                    elem_type = (short)next_type;
                }
                break;
            case SHCGEN_INT_CLOSE:
                while (elem_type == SHCGEN_INT_CLOSE) {
                    g_int_nesting_depth--;
                    if (g_int_nesting_depth <= 0) {
                        break;
                    }
                    read_bytes_or_fail(&next_type, 1, g_int_file);
                    elem_type = (short)next_type;
                }
                break;
            case SHCGEN_INT_STRING:
                g_sud_dc_elem_type = elem_type;
                init_result = write_sud_scalar_initializer(elem_type);
                read_bytes_or_fail(&next_type, 1, g_int_file);
                elem_type = (short)next_type;
                break;
            case SHCGEN_INT_GAP:
#if SHC_RELEASE >= 5108
                // From R08 the gap first ends the stream's DC run. A flush
                // while the gap goes out then no longer moves the run's
                // record.
                if (SHCGEN_SUD_IS_CONST(g_sud_symx)) {
                    g_sud_const_dc_count_field = 0;
                    g_sud_const_dc_count = 0;
                } else {
                    g_sud_data_dc_count_field = 0;
                    g_sud_data_dc_count = 0;
                }
#endif
                read_bytes_or_fail(&gap_size, 4, g_int_file);
                gap_tag = SHC_OP_DZ;
                gap_width = SHCGEN_SUD_BYTE;
                append_sud_bytes(&gap_tag, 1, SHCGEN_SUD_PLAIN);
                append_sud_bytes(&gap_width, 1, SHCGEN_SUD_PLAIN);
                append_sud_bytes((char *)&gap_size, 4, SHCGEN_SUD_PLAIN);
                advance_sud_location_counter(gap_size);
                if (SHCGEN_SUD_IS_CONST(g_sud_symx)) {
                    g_sud_const_dc_count = 0;
                } else {
                    g_sud_data_dc_count = 0;
                }
                read_bytes_or_fail(&next_type, 1, g_int_file);
                g_sud_dc_run_closed = 1;
                elem_type = (short)next_type;
                break;
            default:
                if (elem_type == g_sud_dc_elem_type &&
                    g_sud_dc_run_closed != 1) {
                    // Where the run has no room left, a new one starts, and
                    // the loop takes the same value again.
                    if (SHCGEN_SUD_IS_CONST(g_sud_symx)) {
                        if (g_sud_dc_unit + g_sud_const_dc_count >
                            SHCGEN_SUD_MAX_DC_UNITS) {
                            begin_sud_dc_run(elem_type);
                            break;
                        }
                        g_sud_const_dc_count =
                            g_sud_dc_unit + g_sud_const_dc_count;
                        for (i = 0; (unsigned int)i < sizeof(int); i++) {
                            g_sud_const_dc_count_field[i] =
                                ((char *)&g_sud_const_dc_count)[i];
                        }
                    } else {
                        if (g_sud_dc_unit + g_sud_data_dc_count >
                            SHCGEN_SUD_MAX_DC_UNITS) {
                            begin_sud_dc_run(elem_type);
                            break;
                        }
                        g_sud_data_dc_count =
                            g_sud_dc_unit + g_sud_data_dc_count;
                        for (i = 0; (unsigned int)i < sizeof(int); i++) {
                            g_sud_data_dc_count_field[i] =
                                ((char *)&g_sud_data_dc_count)[i];
                        }
                    }
                    if (g_int_nesting_depth <= 0) {
                        break;
                    }
                    init_result = write_sud_scalar_initializer(elem_type);
                    read_bytes_or_fail(&next_type, 1, g_int_file);
                    elem_type = (short)next_type;
                } else {
                    g_sud_dc_run_closed = 0;
                    g_sud_dc_elem_type = elem_type;
                    begin_sud_dc_run(elem_type);
                }
                break;
            }
        }
    }
    return init_result;
}

// An open DC run's count field must stay writable, so a flush keeps the run.
// CLOSED_BYTES counts the bytes from start up to the run's header, which go
// out. The run moves to the start of g_sud_hold_buffer, where its count field
// is HELD_DC_COUNT_FIELD.
#define HELD_DC_COUNT_FIELD (&g_sud_hold_buffer[SHCGEN_SUD_DC_HEADER_SIZE])
#define CLOSED_BYTES(start, field)                                             \
    ((unsigned long)(field) - (unsigned long)(start) -                         \
     SHCGEN_SUD_DC_HEADER_SIZE)

void SHC_CDECL append_sud_bytes(const char *bytes, int count, signed char mode)
{
    short i;

    if (SHCGEN_SUD_IS_CONST(g_sud_symx)) {
        if (g_sud_buffer_holds_data == 1) {
            if (g_sud_hold_length + count <= SHCGEN_SUD_BUFFER_BYTES) {
                if (mode == SHCGEN_SUD_OPENS_DC_RUN) {
                    g_sud_const_dc_count_field =
                        HELD_DC_COUNT_FIELD + g_sud_hold_length;
                }
                for (i = 0; i < count; i++) {
                    g_sud_hold_buffer[g_sud_hold_length + i] = *bytes++;
                }
                g_sud_hold_length += count;
                return;
            }
            if (g_sud_const_dc_count_field != 0) {
                write_bytes_or_fail(
                    g_sud_hold_buffer,
                    (unsigned int)CLOSED_BYTES(g_sud_hold_buffer,
                                               g_sud_const_dc_count_field),
                    g_sud_file);
                g_sud_hold_length -= (int)CLOSED_BYTES(
                    g_sud_hold_buffer, g_sud_const_dc_count_field);
                g_sud_const_dc_count_field -= SHCGEN_SUD_DC_HEADER_SIZE;
                for (i = 0; i < g_sud_hold_length; i++) {
                    g_sud_hold_buffer[i] = g_sud_const_dc_count_field[i];
                }
                for (i = 0; i < count; i++) {
                    g_sud_hold_buffer[g_sud_hold_length + i] = *bytes++;
                }
                g_sud_const_dc_count_field = HELD_DC_COUNT_FIELD;
                g_sud_hold_length += count;
                return;
            }
            write_bytes_or_fail(g_sud_hold_buffer,
                                (unsigned int)g_sud_hold_length, g_sud_file);
            g_sud_hold_length = 0;
            if (mode == SHCGEN_SUD_PLAIN) {
                write_bytes_or_fail(bytes, (unsigned int)count, g_sud_file);
                return;
            }
            for (i = 0; i < count; i++) {
                g_sud_hold_buffer[i] = *bytes++;
            }
            if (mode == SHCGEN_SUD_OPENS_DC_RUN) {
                g_sud_const_dc_count_field = HELD_DC_COUNT_FIELD;
            }
            g_sud_hold_length = count;
            return;
        }
        if ((long)g_sud_buffer_cursor + count <=
            (long)g_sud_buffer_start + SHCGEN_SUD_BUFFER_BYTES) {
            if (mode == SHCGEN_SUD_OPENS_DC_RUN) {
                g_sud_const_dc_count_field =
                    g_sud_buffer_cursor + SHCGEN_SUD_DC_HEADER_SIZE;
            }
            for (i = 0; i < count; i++) {
                *g_sud_buffer_cursor++ = *bytes++;
            }
            return;
        }
        if (g_sud_hold_length != 0) {
            write_bytes_or_fail(g_sud_hold_buffer,
                                (unsigned int)g_sud_hold_length, g_sud_file);
            g_sud_hold_length = 0;
        }
        if (g_sud_const_dc_count_field != 0) {
            write_bytes_or_fail(
                g_sud_buffer_start,
                (unsigned int)CLOSED_BYTES(g_sud_buffer_start,
                                           g_sud_const_dc_count_field),
                g_sud_file);
            g_sud_hold_length =
                (int)(g_sud_buffer_cursor - g_sud_const_dc_count_field) +
                SHCGEN_SUD_DC_HEADER_SIZE;
            g_sud_const_dc_count_field -= SHCGEN_SUD_DC_HEADER_SIZE;
            for (i = 0; i < g_sud_hold_length; i++) {
                g_sud_hold_buffer[i] = g_sud_const_dc_count_field[i];
            }
            for (i = 0; i < count; i++) {
                g_sud_hold_buffer[g_sud_hold_length + i] = *bytes++;
            }
            g_sud_const_dc_count_field = HELD_DC_COUNT_FIELD;
            g_sud_hold_length += count;
        } else {
            write_bytes_or_fail(
                g_sud_buffer_start,
                (unsigned int)(g_sud_buffer_cursor - g_sud_buffer_start),
                g_sud_file);
            if (mode == SHCGEN_SUD_PLAIN) {
                write_bytes_or_fail(bytes, (unsigned int)count, g_sud_file);
            } else {
                for (i = 0; i < count; i++) {
                    g_sud_hold_buffer[i] = *bytes++;
                }
                g_sud_hold_length = count;
                g_sud_const_dc_count_field = HELD_DC_COUNT_FIELD;
            }
        }
        g_sud_buffer_cursor = g_sud_buffer_start;
        g_sud_buffer_holds_data = 1;
        g_sud_data_section = 0;
    } else {
        if (g_sud_buffer_holds_data == 1) {
            if ((long)g_sud_buffer_cursor + count <=
                (long)g_sud_buffer_start + SHCGEN_SUD_BUFFER_BYTES) {
                if (mode == SHCGEN_SUD_OPENS_DC_RUN) {
                    g_sud_data_dc_count_field =
                        g_sud_buffer_cursor + SHCGEN_SUD_DC_HEADER_SIZE;
                }
                for (i = 0; i < count; i++) {
                    *g_sud_buffer_cursor++ = *bytes++;
                }
                return;
            }
            if (g_sud_hold_length != 0) {
                write_bytes_or_fail(g_sud_hold_buffer,
                                    (unsigned int)g_sud_hold_length,
                                    g_sud_file);
                g_sud_hold_length = 0;
            }
            if (g_sud_data_dc_count_field != 0) {
                write_bytes_or_fail(
                    g_sud_buffer_start,
                    (unsigned int)CLOSED_BYTES(g_sud_buffer_start,
                                               g_sud_data_dc_count_field),
                    g_sud_file);
                g_sud_hold_length =
                    (int)(g_sud_buffer_cursor - g_sud_data_dc_count_field) +
                    SHCGEN_SUD_DC_HEADER_SIZE;
                g_sud_data_dc_count_field -= SHCGEN_SUD_DC_HEADER_SIZE;
                for (i = 0; i < g_sud_hold_length; i++) {
                    g_sud_hold_buffer[i] = g_sud_data_dc_count_field[i];
                }
                for (i = 0; i < count; i++) {
                    g_sud_hold_buffer[g_sud_hold_length + i] = *bytes++;
                }
                g_sud_data_dc_count_field = HELD_DC_COUNT_FIELD;
                g_sud_hold_length += count;
            } else {
                write_bytes_or_fail(
                    g_sud_buffer_start,
                    (unsigned int)(g_sud_buffer_cursor - g_sud_buffer_start),
                    g_sud_file);
                if (mode == SHCGEN_SUD_PLAIN) {
                    write_bytes_or_fail(bytes, (unsigned int)count, g_sud_file);
                } else {
                    for (i = 0; i < count; i++) {
                        g_sud_hold_buffer[i] = *bytes++;
                    }
                    g_sud_hold_length = count;
                    g_sud_data_dc_count_field = HELD_DC_COUNT_FIELD;
                }
            }
            g_sud_buffer_cursor = g_sud_buffer_start;
            g_sud_const_section = 0;
            g_sud_buffer_holds_data = 0;
        } else {
            if (g_sud_hold_length + count <= SHCGEN_SUD_BUFFER_BYTES) {
                if (mode == SHCGEN_SUD_OPENS_DC_RUN) {
                    g_sud_data_dc_count_field =
                        HELD_DC_COUNT_FIELD + g_sud_hold_length;
                }
                for (i = 0; i < count; i++) {
                    g_sud_hold_buffer[g_sud_hold_length + i] = *bytes++;
                }
                g_sud_hold_length += count;
                return;
            }
            if (g_sud_data_dc_count_field != 0) {
                write_bytes_or_fail(
                    g_sud_hold_buffer,
                    (unsigned int)CLOSED_BYTES(g_sud_hold_buffer,
                                               g_sud_data_dc_count_field),
                    g_sud_file);
                g_sud_hold_length -= (int)CLOSED_BYTES(
                    g_sud_hold_buffer, g_sud_data_dc_count_field);
                g_sud_data_dc_count_field -= SHCGEN_SUD_DC_HEADER_SIZE;
                for (i = 0; i < g_sud_hold_length; i++) {
                    g_sud_hold_buffer[i] = g_sud_data_dc_count_field[i];
                }
                for (i = 0; i < count; i++) {
                    g_sud_hold_buffer[g_sud_hold_length + i] = *bytes++;
                }
                g_sud_data_dc_count_field = HELD_DC_COUNT_FIELD;
                g_sud_hold_length += count;
                return;
            }
            write_bytes_or_fail(g_sud_hold_buffer,
                                (unsigned int)g_sud_hold_length, g_sud_file);
            g_sud_hold_length = 0;
            if (mode == SHCGEN_SUD_PLAIN) {
                write_bytes_or_fail(bytes, (unsigned int)count, g_sud_file);
                return;
            }
            for (i = 0; i < count; i++) {
                g_sud_hold_buffer[i] = *bytes++;
            }
            if (mode == SHCGEN_SUD_OPENS_DC_RUN) {
                g_sud_data_dc_count_field = HELD_DC_COUNT_FIELD;
            }
            g_sud_hold_length = count;
        }
    }
}
