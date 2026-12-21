// Write each output's S-records from the SYSROF input's load data.
#include "cnvs_sysrof.h"
#include <string.h>

// Flags in a load data record's first byte.
#define DATA_ADDRESS 0x80
#define DATA_REPEAT 0x40
// DATA_REPEAT's bit number: shifting by it turns the flag into 0 or 1.
#define DATA_REPEAT_SHIFT 6

int SHC_CDECL convert_sysrof(void)
{
    int replay = 0;

    for (g_output = &g_first_output; g_output; g_output = g_output->next) {
        if (replay) {
            rewind_sysrof();
        }
        replay = 1;
        open_output(g_output);
        if (g_error) {
            break;
        }
        emit_header_record();
        if (!g_error) {
            emit_sysrof_records();
            if (!g_error) {
                emit_sysrof_end();
                if (!g_error) {
                    emit_sysrof_extra_end();
                }
            }
        }
        close_output(g_output);
        if (g_error) {
            break;
        }
        if (g_output->range_kind && !g_output->has_prior_data) {
            report_error(CNVS_EMPTY_RANGE, g_output->path);
            if (remove(g_output->path) == -1) {
                report_error(CNVS_DELETE_ERROR, g_output->path);
            }
        }
    }
    // After an error, remove every output file that exists, the finished
    // ones included.
    if (g_error) {
        for (g_output = &g_first_output; g_output; g_output = g_output->next) {
            if (stock_access(g_output->path, CNVS_ACCESS_EXISTS) == 0 &&
                remove(g_output->path) == -1) {
                report_error(CNVS_DELETE_ERROR, g_output->path);
            }
        }
    }
    return 0;
}

int SHC_CDECL emit_sysrof_records(void)
{
    int saw_load_data;
    unsigned char *p;

    // The loop below starts only at a selection, which clears
    // saw_load_data before anything reads it. So the original, which
    // leaves it unset here, never reads it unset.
#if !defined(_MSC_VER)
    saw_load_data = 0;
#endif
    select_record(CNVS_SELECT_SECTION, CNVS_SEARCH, CNVS_SECTION_DEF);
    if (g_error) {
        return 0;
    }
    if (g_input.records.kind == CNVS_DEBUG_HEADER ||
        g_input.records.kind == CNVS_END_RECORD) {
        return 0;
    }
    // A selection passes the first two tests, so the third changes nothing.
    // Without it, VC4.0 emits 9 fewer bytes.
    while ((g_input.records.kind != CNVS_DEBUG_HEADER &&
            g_input.records.kind != CNVS_END_RECORD) ||
           g_input.records.kind == CNVS_SELECT_SECTION) {
        if (g_input.records.kind == CNVS_SELECT_SECTION) {
            // Each selection clears the flag, so only the last section must
            // have load data.
            saw_load_data = 0;
            if (g_segmented == 1) {
                p = g_record_data;
                select_width(2);
                if (!g_error) {
                    g_unit_index = (unsigned short)g_field_reader(p);
                    if (g_unit_index >= g_unit_count) {
                        report_error(CNVS_BAD_FORMAT, g_input.records.path);
                        return 0;
                    }
                    select_width(2);
                    if (!g_error) {
                        p += 2;
                        g_section_index = (unsigned short)g_field_reader(p);
                        if (g_section_index >=
                            g_units[g_unit_index].section_count) {
                            report_error(CNVS_BAD_FORMAT, g_input.records.path);
                            return 0;
                        }
                        g_section_segment =
                            g_units[g_unit_index]
                                .section_segments[g_section_index];
                    }
                }
            }
            g_require_address = 1;
            // Write consecutive load data records. The outer loop checks
            // the first record of any other kind.
            for (;;) {
                read_record(g_source, g_record_data);
                if (g_error) {
                    return 0;
                }
                // The next test stops at these kinds too. Without this one,
                // VC4.0 emits 26 fewer bytes.
                if (g_input.records.kind == CNVS_DEBUG_HEADER ||
                    g_input.records.kind == CNVS_END_RECORD) {
                    break;
                }
                if (g_input.records.kind != CNVS_LOAD_DATA) {
                    break;
                }
                read_data_record();
                if (g_error) {
                    return 0;
                }
                saw_load_data = 1;
                for (g_repeat_index = 1; g_repeat_index <= g_repeat_count;
                     g_repeat_index++) {
                    g_block_index = 0;
                    do {
                        write_sysrof_data();
                        if (g_error) {
                            return 0;
                        }
                    } while (g_block_index <= g_block_size);
                }
            }
        } else {
            report_error(CNVS_BAD_FORMAT, g_input.records.path);
            return 0;
        }
    }
    if (!saw_load_data) {
        report_error(CNVS_BAD_FORMAT, g_input.records.path);
    }
    return 0;
}

int SHC_CDECL read_data_record(void)
{
    const unsigned char *src;
    unsigned char block_bytes;
    short i;

    if ((g_payload[0] & DATA_ADDRESS) == 0) {
        g_explicit_address = 0;
    } else {
        g_explicit_address = 1;
    }
    if (g_require_address) {
        if (g_explicit_address != 1) {
            report_error(CNVS_BAD_FORMAT, g_input.records.path);
            return 0;
        }
        g_require_address = 0;
    }
    // The payload holds the flags, then an address and a repeat count where
    // the flags say. The size and the block follow. Both optional fields
    // are g_sysrof_address_bytes wide.
    g_has_repeat = (g_payload[0] & DATA_REPEAT) >> DATA_REPEAT_SHIFT;
    src = g_payload + 1;
    block_bytes = g_input.records.payload_bytes - 2;
    if (g_explicit_address == 1) {
        select_width(g_sysrof_address_bytes);
        if (!g_error) {
            g_load_address = g_field_reader(src);
            block_bytes -= g_sysrof_address_bytes;
            src += g_sysrof_address_bytes;
        }
    }
    g_repeat_count = 1;
    g_repeat_index = 0;
    if (g_has_repeat == 1) {
        select_width(g_sysrof_address_bytes);
        if (!g_error) {
            g_repeat_count = g_field_reader(src);
            block_bytes -= g_sysrof_address_bytes;
            src += g_sysrof_address_bytes;
        }
    }
    g_block_size = *src++;
    if (g_block_size != block_bytes || g_block_size > CNVS_BLOCK_LIMIT) {
        report_error(CNVS_BAD_FORMAT, g_input.records.path);
        return 0;
    }
    // The cast changes nothing, since i never passes g_block_size, an
    // unsigned char. Without it, VC4.0 also saves EDI, and emits 7 more
    // bytes.
    for (i = 0; (unsigned char)i < g_block_size; i++) {
        g_block[i] = *src++;
    }
    g_block[i] = 0;
    g_block_index = 0;
    return 0;
}

// The (signed char) casts in write_sysrof_data change no value.
// pending_bytes and range_bytes stay at most CNVS_LINE_BYTES, and
// g_forced_record_type at most 3. Without the casts, VC4.0 zero-extends
// each value that the original sign-extends. It also tests pending_bytes
// with JAE in place of JGE, and emits 1 more byte.
int SHC_CDECL write_sysrof_data(void)
{
    unsigned char width;
    unsigned char index;
    unsigned short address_bytes;

    // Write out a full line. A block that brings its own address also ends
    // an open line, even at a contiguous address.
    if (g_output->range_kind && g_output->range_bytes) {
        // The outer test already establishes range_bytes != 0. Without the
        // repeated test, VC4.0 emits 12 more bytes.
        if ((g_explicit_address == 1 && g_output->range_bytes != 0) ||
            g_output->range_bytes == CNVS_LINE_BYTES) {
            finish_srecord(g_line_address_bytes,
                           (signed char)g_output->range_bytes,
                           g_output->record);
            write_srecord();
            if (g_error) {
                return 0;
            }
            g_output->range_bytes = 0;
            g_output->pending_bytes = 0;
            g_output->has_prior_data = 1;
        }
    } else if (!g_output->range_kind) {
        if ((g_explicit_address == 1 && g_output->pending_bytes != 0) ||
            g_output->pending_bytes == CNVS_LINE_BYTES) {
            finish_srecord(g_line_address_bytes,
                           (signed char)g_output->pending_bytes,
                           g_output->record);
            write_srecord();
            if (g_error) {
                return 0;
            }
            g_output->pending_bytes = 0;
        }
    }
    // Until a line holds a byte, each call starts it again. So a ranged
    // line starts at the first byte it accepts.
    if (g_output->pending_bytes == 0) {
        if (g_segmented == 1 && (g_load_address >> g_segment_shift) == 0) {
            g_load_address += g_section_segment << g_segment_shift;
        }
        // Widen the address so that a full line's last byte, 15 past it,
        // still fits.
        width = srecord_address_width(&g_load_address);
        if (width == 2 && g_load_address > CNVS_S1_LAST_START) {
            width = 3;
        } else if (width == 3 && g_load_address > CNVS_S2_LAST_START) {
            width = 4;
        }
        if (g_forced_record_type) {
            if ((signed char)g_forced_record_type + 1 < width &&
                !g_output->range_kind) {
                report_error(CNVS_ADDRESS_OVERFLOW, NULL);
                return 0;
            }
            width = g_forced_record_type + 1;
        }
        address_bytes = width;
        g_line_address_bytes = address_bytes;
        strcpy((char *)g_output->record, g_sysrof_data_types[address_bytes]);
        // VC4.0 matches the original with both range_kind tests. Without the
        // second test, VC4.0 emits 6 more bytes.
        if (!g_output->range_kind ||
            (g_output->range_kind && g_output->first < g_load_address)) {
            write_srecord_address(width, &g_load_address);
        } else {
            write_srecord_address(width, &g_output->first);
        }
        g_srecord_cursor =
            (unsigned char *)(g_output->record + address_bytes + 2);
        g_explicit_address = 0;
    }
    if (g_block_index < g_block_size &&
        (signed char)g_output->pending_bytes < CNVS_LINE_BYTES) {
        // A byte outside a ranged output's bounds takes no record word,
        // but the load address still advances.
        index = g_block_index++;
        if (g_output->range_kind) {
            if (g_output->first <= g_load_address &&
                g_output->last >= g_load_address) {
                write_hex_byte(g_block[index], g_srecord_cursor);
                g_output->range_bytes++;
                g_srecord_cursor += 2;
                g_output->pending_bytes++;
                g_load_address++;
                return 0;
            }
        } else {
            write_hex_byte(g_block[index], g_srecord_cursor);
            g_srecord_cursor += 2;
            g_output->pending_bytes++;
        }
        g_load_address++;
        return 0;
    }
    if (g_block_index == g_block_size) {
        g_block_index++;
    }
    if (!g_input.records.last_in_group) {
        return 0;
    }
    if (!g_output->pending_bytes) {
        return 0;
    }
    if (g_output->pending_bytes == CNVS_LINE_BYTES ||
        g_repeat_index == g_repeat_count) {
        if (g_output->range_kind && g_output->range_bytes) {
            finish_srecord(g_line_address_bytes,
                           (signed char)g_output->range_bytes,
                           g_output->record);
            write_srecord();
            g_output->range_bytes = 0;
            g_output->has_prior_data = 1;
        } else if (!g_output->range_kind) {
            finish_srecord(g_line_address_bytes,
                           (signed char)g_output->pending_bytes,
                           g_output->record);
            write_srecord();
        }
        g_output->pending_bytes = 0;
    }
    return 0;
}

int SHC_CDECL emit_sysrof_end(void)
{
    unsigned char width;
    unsigned short address_bytes;

    width = srecord_address_width(&g_entry);
    address_bytes = width;
    strcpy((char *)g_output->record, g_sysrof_ends[address_bytes]);
    write_srecord_address(width, &g_entry);
    finish_srecord(0, address_bytes, g_output->record);
    write_srecord();
    return 0;
}

int SHC_CDECL emit_sysrof_extra_end(void)
{
    unsigned int zero = 0;

    if (!g_append_s9) {
        return 0;
    }
    if (srecord_address_width(&g_entry) == 2) {
        return 0;
    }
    strcpy((char *)g_output->record, g_sysrof_s9);
    write_srecord_address(2, &zero);
    finish_srecord(0, 2, g_output->record);
    write_srecord();
    return g_error != 0;
}
