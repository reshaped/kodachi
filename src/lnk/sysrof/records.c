// The SYSROF output that output_sysrof builds from its programs, and the record
// writers every SYSROF output shares.
#include "shc_release.h"
// R10's write_record matches only with g_string_table met before the headers'
// names. Without it, VC4.1 loads g_output_id first and adds g_string_table to
// it for the output's name.
#if SHC_VC4
extern char *g_string_table;
#endif
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// The checksum makes the record's record[1] bytes sum to 0xff mod 256.
void SHC_CDECL write_record(unsigned char *record, short complete)
{
    // VC4.1 builds R10's code only from the short sum and the name local.
    // From the plain spelling, it widens each byte into EDX, where R10 adds
    // it to SI with MOVZX. It also holds record in ECX, where R10 has EDX.
    // VC5.0 builds R26's code only with g_output_id read into id. From the
    // plain spelling, it loads g_output_id into EDX, where R26 has EAX.
#if SHC_VC4
    int i, last;
    unsigned short sum;
#elif SHC_VC5
    int last, i, id;
    unsigned int sum;
#else
    int last, i;
    unsigned int sum;
#endif

    last = record[1] - 1;
    if (!complete) {
        sum = 0;
        for (i = 0; i < last; ++i) {
            // VC5.0 builds R26's sum only from the masked char. With the
            // unsigned byte, the function is 3 bytes shorter.
            sum += (char)record[i] & 255;
        }
        sum = 65535 - sum;
        record[last] = (unsigned char)sum;
    }
    if (stock_fwrite(record, 1, last + 1, g_object_file) !=
        (unsigned int)(last + 1)) {
#if SHC_VC4
        const char *name = g_string_table + g_output_id;

        report_error(LNK_CANNOT_WRITE, name, 0, 0);
#elif SHC_VC5
        id = g_output_id;
        report_error(LNK_CANNOT_WRITE, g_string_table + id, 0, 0);
#else
        report_error(LNK_CANNOT_WRITE, g_string_table + g_output_id, 0, 0);
#endif
        fatal_exit();
    }
}

void SHC_CDECL write_field(unsigned char **p, int value)
{
    if (g_field_width == 2) {
        write_be16(p, value);
    } else {
        write_be32(p, value);
    }
}

void SHC_CDECL fill_record_chunk(const lnk_rof_piece *piece,
                                 lnk_data_block *block, lnk_chunk_list *range)
{
    // VC4.1 builds R10's copy only from this arm, with the cursor in ESI and
    // the index in EDI. R26's arm swaps the two. VC5.0 builds R26's code only
    // from the other arm. This one makes it read the count through a cursor in
    // ECX, where R26 reads it at record + 1 and keeps the cursor in ESI.
#if SHC_VC4
    const unsigned char *src;
    int i;
    unsigned char count;

    src = piece->record + 1;
    count = (unsigned char)(*src - 1);
    for (i = 0; i < count; i++)
#else
    int i;
    const unsigned char *src = piece->record;
    unsigned char count = (unsigned char)(src[1] - 1);

    ++src;
    for (i = 0; i < count; ++i)
#endif
        block->data[block->length + i] = *src++;
    range->length += piece->length;
    block->length += count;
}

void SHC_CDECL emit_rof_headers(void)
{
    int i, count;
    lnk_input *input;

    emit_module_header();
    emit_rof_attributes();
    for (i = 0, input = g_input_table; i < g_input_count; ++i, ++input) {
        int module;

        if (input->exchange) {
            continue;
        }
        module = input->first_module;
        if (module != -1) {
            emit_rof_module(&g_module_table[module]);
            break;
        }
    }
    count = g_output_section_count;
    for (i = 0; i < count; ++i) {
        emit_rof_section(&g_output_sections[i]);
    }
}

void SHC_CDECL emit_module_header(void)
{
    unsigned char record[35];
    int version;
    // VC4.1 builds R10's stores of 0x80 only through signed char, as MOV
    // EAX,0xFFFFFF80. Through unsigned char it loads 0x80. VC5.0 builds
    // R26's code alike from either.
    signed char *p = (signed char *)record;

    memset(record, 0, sizeof(record));
    p[0] = (signed char)(KIND_TABLE_RECORD | RECORD_LAST);
    version = g_rof_version >> 16;
    if ((char)version == '1') {
        p[1] = 32;
    } else {
        p[1] = 33;
    }
    p[ROF_KIND_ATTRIBUTES] = (signed char)ROF_KIND_HELD;
    p[ROF_KIND_MODULE] = (signed char)ROF_KIND_HELD;
    p[ROF_KIND_SECTIONS] = (signed char)ROF_KIND_HELD;
    if (g_chunk_count) {
        p[ROF_KIND_SELECTIONS] = (signed char)ROF_KIND_HELD;
        p[ROF_KIND_DATA] = (signed char)ROF_KIND_HELD;
    }
    write_record(record, 0);
}

void SHC_CDECL emit_rof_module(const lnk_module *module)
{
    unsigned char *p;
    const char *name;

    LNK_START_ROF(p, MODULE_RECORD | RECORD_LAST);
    *p++ = 0;
    write_be16(&p, g_output_section_count);
    write_be16(&p, 0);
    write_be16(&p, 0);
    name = g_string_table + module->name;
    if (ROF_RECORD_BYTES(p) + ROF_NAME_BYTES(name) > RECORD_LIMIT) {
        g_library_data[0] = MODULE_RECORD;
        g_library_data[1] = (unsigned char)(p - g_library_data + 1);
        write_record(g_library_data, 0);
        LNK_START_ROF(p, MODULE_RECORD | RECORD_LAST);
    }
    copy_block(name, p, ROF_NAME_BYTES(name));
    p += ROF_NAME_BYTES(name);
    name = g_string_table + module->producer;
    if (ROF_RECORD_BYTES(p) + ROF_NAME_BYTES(name) + MODULE_TRAILER_SIZE >
        RECORD_LIMIT) {
        g_library_data[0] = MODULE_RECORD;
        g_library_data[1] = (unsigned char)(p - g_library_data + 1);
        write_record(g_library_data, 0);
        LNK_START_ROF(p, MODULE_RECORD | RECORD_LAST);
    }
    // Both originals take the producer's length byte as unsigned. With
    // ROF_NAME_BYTES, VC4.1 and VC5.0 make the function 8 bytes longer in R10
    // and 7 in R26.
    copy_block(name, p, (unsigned char)*name + 1);
    p += (unsigned char)*name + 1;
    copy_block(module->date, p, DATE_SIZE);
    p += DATE_SIZE;
    *p++ = LINKER_NAME_SIZE;
    copy_block(g_linker_name, p, LINKER_NAME_SIZE);
    p += LINKER_NAME_SIZE;
    copy_block(g_linker_date, p, DATE_SIZE);
    p += DATE_SIZE;
    g_library_data[1] = (unsigned char)(p - g_library_data + 1);
    write_record(g_library_data, 0);
}

void SHC_CDECL emit_rof_section(const lnk_output_section *section)
{
    unsigned char *p;
    int address;
    const char *name;

    LNK_START_ROF(p, SECTION_HEADER_RECORD | RECORD_LAST);
    if (g_form != LNK_FORM_RELOCATABLE &&
        (section->attributes & TYPE_MASK) != TYPE_DUMMY) {
        *p++ = 0;
    } else {
        *p++ = (unsigned char)(section->number >> 8);
    }
    address = section->address;
    if (g_banked_address == 1) {
        *p++ = (unsigned char)(address >> BANK_SHIFT);
        address &= OFFSET_MASK;
    }
    write_field(&p, address);
    write_field(&p, section->size);
    write_field(&p, section->alignment);
    *p++ = (unsigned char)section->attributes;
    *p++ = (unsigned char)section->permissions;
    *p++ = (unsigned char)section->flags;
    name = g_string_table + section->name;
    if (ROF_RECORD_BYTES(p) + ROF_NAME_BYTES(name) > RECORD_LIMIT) {
        g_library_data[0] = SECTION_HEADER_RECORD;
        g_library_data[1] = (unsigned char)(p - g_library_data + 1);
        write_record(g_library_data, 0);
        LNK_START_ROF(p, SECTION_HEADER_RECORD | RECORD_LAST);
    }
    copy_block(name, p, ROF_NAME_BYTES(name));
    p += ROF_NAME_BYTES(name);
    g_library_data[1] = (unsigned char)(p - g_library_data + 1);
    write_record(g_library_data, 0);
}

void SHC_CDECL emit_record_sections(void)
{
    int count = g_output_section_count;
    lnk_output_section *section;
    int i;

    for (i = 0; i < count; ++i) {
        section = &g_output_sections[i];
        if (section->program) {
            emit_section_number(i);
            emit_section_records(section);
        }
    }
}

void SHC_CDECL emit_section_number(int index)
{
    unsigned char record[8];
    unsigned char *p;

    p = record;
    *p++ = SELECTION_RECORD | RECORD_LAST;
    *p++ = SELECTION_RECORD_BYTES;
    *p++ = 0;
    *p++ = 0;
    write_be16(&p, index);
    write_record(record, 0);
}

void SHC_CDECL emit_section_records(const lnk_output_section *section)
{
    int count;
    lnk_data_block *block;
    unsigned char record[260];
    unsigned char length;
    unsigned int left;
    unsigned int pos;
    int i;
    lnk_chunk_list *range;

    for (range = section->program->ranges; range; range = range->next_range) {
        for (block = range->first; block; block = block->next) {
            length = block->data[0];
            left = block->length;
            pos = 0;
            while (left > 0) {
#if !defined(_MSC_VER)
                // The originals trust each record's length, even one under
                // RECORD_OVERHEAD or one that runs past the block's data.
                // The native build stops at either. It also reads the next
                // length only while the block holds more.
                if (length < RECORD_OVERHEAD ||
                    (unsigned int)(length - 1) > left) {
                    return;
                }
#endif
                record[0] = DATA_RECORD | RECORD_LAST;
                record[1] = length;
                count = length - RECORD_OVERHEAD;
                for (i = 0; i < count; ++i) {
                    record[i + RECORD_DATA_OFFSET] = block->data[pos + 1 + i];
                }
                pos += length - 1;
                left -= length - 1;
#if !defined(_MSC_VER)
                if (left)
#endif
                    length = block->data[pos];
                write_record(record, 0);
            }
        }
    }
}
