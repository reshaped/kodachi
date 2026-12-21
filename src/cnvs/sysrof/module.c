// Read the SYSROF input's headers: the module header, then each unit's
// header and section definitions.
#include "cnvs_sysrof.h"
#include <stdlib.h>
#include <string.h>

// The module header's fields, which LNK writes in emit_rof_attributes.
// The struct is no image of the header: the code copies each field from
// its offset in g_record_data. The unit count stays big-endian for
// g_field_reader.
typedef struct module_header {
    unsigned int reserved0;
    unsigned char timestamp[12];
    unsigned char unit_count[2];
    unsigned char revision;
    unsigned char version[4];
    unsigned char reserved1;
    unsigned char cpu_code;
    unsigned int reserved2;
    unsigned char address_bits;
    unsigned char segment_bits;
    unsigned char segment_shift;
    unsigned char reserved3;
    unsigned char has_entry;
} module_header;

// Byte 21 holds the address width in bytes at bits 3 to 6.
#define ADDRESS_WIDTH_MASK 0x78
#define ADDRESS_WIDTH_SHIFT 3
// The x86 shift instructions use only these bits of a count.
#define SHIFT_COUNT_MASK 31

void SHC_CDECL rewind_sysrof(void)
{
    unsigned short unit, sections;

    g_page_cursor = -1;
    g_input.records.page_offset =
        stock_seek(g_input.records.descriptor, 0, SEEK_SET);
    select_record(CNVS_KIND_TABLE, CNVS_NEXT, CNVS_NO_STOP);
    select_record(CNVS_MODULE_HEADER, CNVS_NEXT, CNVS_NO_STOP);
    for (unit = 0; unit < g_unit_count; unit++) {
        select_record(CNVS_UNIT_HEADER, CNVS_SEARCH, CNVS_SECTION_DEF);
        sections = section_count();
        while (!g_source->last_in_group) {
            select_record(CNVS_UNIT_HEADER, CNVS_NEXT, CNVS_NO_STOP);
        }
        // Each section definition can span several physical records.
        while (sections) {
            select_record(CNVS_SECTION_DEF, CNVS_NEXT, CNVS_UNIT_HEADER);
            while (!g_source->last_in_group) {
                select_record(CNVS_SECTION_DEF, CNVS_NEXT, CNVS_NO_STOP);
            }
            sections--;
        }
    }
}

int SHC_CDECL read_sysrof_header(void)
{
    unsigned short unit, section, count;

    open_input(&g_input.records);
    // The original's first four exits jump to done. VC4.0 builds those
    // jumps only from these gotos. Written as return 0, each exit gets its
    // own copy of the epilogue.
    if (g_error) {
        goto done;
    }
    select_record(CNVS_KIND_TABLE, CNVS_NEXT, CNVS_NO_STOP);
    if (g_error) {
        goto done;
    }
    select_record(CNVS_MODULE_HEADER, CNVS_NEXT, CNVS_NO_STOP);
    if (g_error) {
        goto done;
    }
    parse_module_header();
    if (g_error) {
        goto done;
    }
    for (unit = 0; unit < g_unit_count; unit++) {
        select_record(CNVS_UNIT_HEADER, CNVS_SEARCH, CNVS_SECTION_DEF);
        if (g_error) {
            return 0;
        }
        prepare_unit(unit, &count);
        while (!g_source->last_in_group) {
            select_record(CNVS_UNIT_HEADER, CNVS_NEXT, CNVS_NO_STOP);
            if (g_error) {
                return 0;
            }
        }
        // The loop below would run zero times anyway. Without this test,
        // VC4.0 emits 8 fewer bytes.
        if (count == 0) {
            continue;
        }
        for (section = 0; section < count; section++) {
            select_record(CNVS_SECTION_DEF, CNVS_NEXT, CNVS_UNIT_HEADER);
            if (g_error) {
                return 0;
            }
            if (g_segmented == 1) {
                select_width(g_segment_bytes);
                if (!g_error) {
                    // The original takes the slot's address before it
                    // calls the reader. Assigned in one statement, VC4.0
                    // takes it after the call.
                    unsigned char *field = g_record_data + 1;
                    unsigned int *slot =
                        &g_units[unit].section_segments[section];
                    *slot = g_field_reader(field);
                }
            }
            while (!g_source->last_in_group) {
                select_record(CNVS_SECTION_DEF, CNVS_NEXT, CNVS_NO_STOP);
                if (g_error) {
                    return 0;
                }
            }
        }
    }
done:
    return 0;
}

unsigned long SHC_CDECL parse_module_header(void)
{
    const unsigned char *p;
    module_header hdr;
    // What the original's return register holds at each step. That is the
    // table's address, the segment width, select_width's result, the entry
    // or the entry segment's base.
    unsigned long result;

    // Nothing reads hdr's timestamp, revision, version, cpu_code or
    // address_bits. VC4.0 emits each store, and the original has them.
    hdr.timestamp[0] = g_record_data[1];
    hdr.timestamp[1] = g_record_data[2];
    hdr.timestamp[2] = g_record_data[3];
    hdr.timestamp[3] = g_record_data[4];
    hdr.timestamp[4] = g_record_data[5];
    hdr.timestamp[5] = g_record_data[6];
    hdr.timestamp[6] = g_record_data[7];
    hdr.timestamp[7] = g_record_data[8];
    hdr.timestamp[8] = g_record_data[9];
    hdr.timestamp[9] = g_record_data[10];
    hdr.timestamp[10] = g_record_data[11];
    hdr.timestamp[11] = g_record_data[12];
    memcpy(hdr.unit_count, g_record_data + 13, sizeof(hdr.unit_count));
    hdr.revision = g_record_data[15];
    hdr.version[0] = g_record_data[16];
    hdr.version[1] = g_record_data[17];
    hdr.version[2] = g_record_data[18];
    hdr.version[3] = g_record_data[19];
    hdr.cpu_code = g_record_data[20];
    hdr.address_bits = g_record_data[22];
    hdr.segment_bits = g_record_data[23];
    hdr.segment_shift = g_record_data[24];
    hdr.has_entry = g_record_data[25];
    // This cast and the one in g_segmented's assignment change no value.
    // Each mask drops the bits that sign extension fills. Without a cast,
    // VC4.0 leaves out that line's AND, which the original has.
    g_module_kind = ((signed char)g_record_data[0] >> 4) & 15;
    if (g_module_kind) {
        report_error(CNVS_BAD_FORMAT, g_input.records.path);
        return 0;
    }
    select_width(2);
    if (!g_error) {
        g_unit_count = (unsigned short)g_field_reader(hdr.unit_count);
    }
    if (!g_unit_count) {
        report_error(CNVS_BAD_FORMAT, g_input.records.path);
        return 0;
    }
    p = g_record_data + 21;
    g_segmented = ((signed char)*p >> 7) & 1;
    g_sysrof_address_bytes = (*p & ADDRESS_WIDTH_MASK) >> ADDRESS_WIDTH_SHIFT;
    g_has_entry = hdr.has_entry;
    g_units = malloc(g_unit_count * sizeof(cnvs_unit));
    result = (unsigned long)g_units;
    if (!g_units) {
        report_error(CNVS_OUT_OF_MEMORY, NULL);
        return 0;
    }
    if (g_segmented == 1) {
        // The header gives the segment width in bits, but select_width
        // takes bytes.
        g_segment_bytes = (unsigned char)(result = (hdr.segment_bits + 7) / 8);
#if !defined(_MSC_VER)
        // Masking the count once gives every shift by g_segment_shift
        // the original's result.
        g_segment_shift = hdr.segment_shift & SHIFT_COUNT_MASK;
#else
        g_segment_shift = hdr.segment_shift;
#endif
    }
    if (g_has_entry != 1) {
        g_entry = 0;
    } else {
        p = g_record_data + 26;
        if (!g_segmented) {
            result = select_width(g_sysrof_address_bytes);
            if (!g_error) {
                result = g_entry = g_field_reader(p);
            }
        } else {
            result = select_width(g_segment_bytes);
            if (!g_error) {
                g_entry_segment = g_field_reader(p);
                result = select_width(g_sysrof_address_bytes);
                if (!g_error) {
                    g_entry = g_field_reader(p + g_segment_bytes);
                    result = g_entry_segment << g_segment_shift;
                    g_entry += result;
                }
            }
        }
    }
    return result;
}

unsigned long SHC_CDECL prepare_unit(unsigned short index,
                                     unsigned short *count)
{
    cnvs_unit *unit;
    unsigned short n;
    // What the original's return register holds at each step. That is
    // select_width's result, the count read, the table's address or
    // report_error's 0.
    unsigned long result;

    result = select_width(2);
    if (!g_error) {
        result = g_field_reader(g_record_data + 1);
        n = *count = (unsigned short)result;
        if (!n) {
            return 0;
        }
        unit = &g_units[index];
        unit->section_count = n;
        if (g_segmented == 1) {
            unit->section_segments = malloc(n * sizeof(unsigned int));
            result = (unsigned long)unit->section_segments;
            if (!unit->section_segments) {
                result = report_error(CNVS_OUT_OF_MEMORY, NULL);
            }
        }
    }
    return result;
}
