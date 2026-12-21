// The inputs' debug records, copied into a SYSROF output with their modules
// renumbered and their sections pointed at ROM copies.
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// Count size bytes of the entry off remaining. Where fewer remain, write
// this record and read the next instead.
#define TAKE_FIELD(size)                                                       \
    do {                                                                       \
        if ((unsigned int)remaining >= (unsigned int)(size))                   \
            remaining -= (size);                                               \
        else                                                                   \
            advance_debug_record(&remaining, &p, name);                        \
    } while (0)

// Report code against the input's path, and exit. This and READ_DEBUG are
// macros because the originals have their code at each use.
#define DEBUG_ERROR(code)                                                      \
    do {                                                                       \
        report_error((code), path, 0, 0);                                      \
        fatal_exit();                                                          \
    } while (0)
#define READ_DEBUG()                                                           \
    do {                                                                       \
        error = read_record(g_library_data);                                   \
        if (error)                                                             \
            DEBUG_ERROR(error);                                                \
    } while (0)

// Mark kind i held in the kind table, through g_rof_output_header. VC4.1
// loads ROF_KIND_HELD sign-extended, as R10's original does, only through
// signed char.
#define MARK_DEBUG_KIND(i)                                                     \
    (((signed char *)g_rof_output_header)[i] = (signed char)ROF_KIND_HELD)

// Both version switches share the cases from DEBUG_SECTION_RECORD through
// LINE_RECORD. Each marks its byte in the kind table, 15 to 18.
//
// With ROM copies, a section, symbol or line record is remapped. complete
// takes the remapper's result. write_record keeps the record's checksum
// when complete is 1 and computes one when it is 0. For a symbol, any other
// result is an error code reported here.
//
// Each cast zero-extends a result, with MOVZX in R10 and AND 0xFFFF in R26,
// as the originals do. Widening directly from short gives MOVSX in both
// VC4.1 and VC5.0.
#define REMAP_DEBUG_RECORDS                                                    \
    case DEBUG_SECTION_RECORD:                                                 \
        MARK_DEBUG_KIND(15);                                                   \
        if (g_rom_count > 0)                                                   \
            complete = (unsigned short)remap_section(module);                  \
        break;                                                                 \
    case DEBUG_SYMBOL_RECORD:                                                  \
        MARK_DEBUG_KIND(16);                                                   \
        if (g_rom_count > 0)                                                   \
            complete = (unsigned short)remap_debug_symbol(module);             \
        if (complete != 0 && complete != 1)                                    \
            DEBUG_ERROR(complete);                                             \
        break;                                                                 \
    case 0x36:                                                                 \
        MARK_DEBUG_KIND(17);                                                   \
        break;                                                                 \
    case LINE_RECORD:                                                          \
        MARK_DEBUG_KIND(18);                                                   \
        if (g_rom_count > 0)                                                   \
            complete = (unsigned short)remap_debug_lines(module, path);        \
        break

// Types 0x40, 0x42 and so on to 0x56 mark the kind table's bytes first to first
// + 11. Type 0x55 marks none. DEBUG_KINDS also supplies the switch's default,
// which reports LNK_ILLEGAL_FILE_FORMAT for a type that no case names.
#define DEBUG_KINDS(first)                                                     \
    case 0x40:                                                                 \
        MARK_DEBUG_KIND(first);                                                \
        break;                                                                 \
    case 0x42:                                                                 \
        MARK_DEBUG_KIND((first) + 1);                                          \
        break;                                                                 \
    case 0x44:                                                                 \
        MARK_DEBUG_KIND((first) + 2);                                          \
        break;                                                                 \
    case 0x46:                                                                 \
        MARK_DEBUG_KIND((first) + 3);                                          \
        break;                                                                 \
    case 0x48:                                                                 \
        MARK_DEBUG_KIND((first) + 4);                                          \
        break;                                                                 \
    case 0x4a:                                                                 \
        MARK_DEBUG_KIND((first) + 5);                                          \
        break;                                                                 \
    case 0x4c:                                                                 \
        MARK_DEBUG_KIND((first) + 6);                                          \
        break;                                                                 \
    case 0x4e:                                                                 \
        MARK_DEBUG_KIND((first) + 7);                                          \
        break;                                                                 \
    case 0x50:                                                                 \
        MARK_DEBUG_KIND((first) + 8);                                          \
        break;                                                                 \
    case 0x52:                                                                 \
        MARK_DEBUG_KIND((first) + 9);                                          \
        break;                                                                 \
    case 0x54:                                                                 \
        MARK_DEBUG_KIND((first) + 10);                                         \
        break;                                                                 \
    case 0x56:                                                                 \
        MARK_DEBUG_KIND((first) + 11);                                         \
        break;                                                                 \
    case 0x55:                                                                 \
        break;                                                                 \
    default:                                                                   \
        DEBUG_ERROR(LNK_ILLEGAL_FILE_FORMAT);                                  \
        break

void SHC_CDECL output_rof_debug_records(void)
{
    char version, type;
#if SHC_VC4
    // VC4.1 builds R10's code only with module and count declared before
    // input. R26's order makes it swap EDI and EBP, which hold path and
    // module, through the whole function. VC5.0 builds R26's code only from
    // the other order. This one makes it store input before the first i < n
    // test, and n after it.
    lnk_module *module;
    int j, k, error, skip, complete;
    int count;
    lnk_input *input = g_input_table;
    int base = 0, shared = 0;
    int n = g_input_count, i = 0;
    const char *path;
#else
    const char *path;
    int j, k, error, shared = 0, base = 0, skip, complete;
    int n = g_input_count, i = 0;
    lnk_input *input = g_input_table;
    lnk_module *module;
    int count;
#endif
    lnk_input_section *section;
    lnk_cursor cursor;
    int old;

#if !defined(_MSC_VER)
    // The first input opens its file, which sets path. The native compiler
    // can't see that, and would warn of an unset value.
    path = NULL;
#endif
    for (; i < n; ++i, ++input) {
        if (input->kind == INPUT_FILE ||
            (input->kind == INPUT_MODULE && !shared)) {
            // VC5.0 needs the sum written again for stock_fopen, as in
            // build.c's read_programs.
            path = g_string_table + input->name;
            g_record_file =
                stock_fopen(g_string_table + input->name, g_elf_read_mode);
            if (!g_record_file) {
                DEBUG_ERROR(LNK_CANNOT_OPEN);
            }
        }
        if (input->kind == INPUT_MODULE && input->index != -1) {
            shared = 1;
        } else {
            shared = 0;
        }
        if (input->position != -1) {
            if (stock_fseek(g_record_file, input->position, FILE_START)) {
                DEBUG_ERROR(LNK_CANNOT_READ);
            }
            READ_DEBUG();
            if ((g_library_data[0] & RECORD_TYPE) != DEBUG_MODULE_RECORD) {
                DEBUG_ERROR(LNK_ILLEGAL_FILE_FORMAT);
            }
            MARK_DEBUG_KIND(ROF_KIND_DEBUG);
            while ((g_library_data[0] & RECORD_TYPE) == DEBUG_MODULE_RECORD) {
                cursor.dest = g_library_data + RECORD_DATA_OFFSET + 1;
                j = base + read_be16(&cursor.src);
                module = &g_module_table[j];
                if (!module->state) {
                    skip = 0;
                    cursor.dest = g_library_data + RECORD_DATA_OFFSET;
                    *cursor.dest++ &= 0x38;
                    write_be16(&cursor.dest, module->number);
                    count = module->section_count;
                    old = read_be16(&cursor.src);
                    cursor.dest -= 2;
                    write_be16(&cursor.dest, count);
                    // Both originals store old only where it differs. From a
                    // plain store, VC4.1 makes the function 12 bytes shorter,
                    // and VC5.0 changes 1,279 of its bytes.
                    if (count != old) {
                        count = old;
                    }
                    for (j = 0; j < count; ++j) {
                        write_be16(&cursor.dest, j);
                        advance_rof_record(&cursor.dest, path);
                        section = &g_input_sections[module->first_section];
                        for (k = 0; k < j; ++k) {
                            section = &g_input_sections[section->next];
                        }
                        // VC4.1 and VC5.0 build the originals only with the
                        // last advance in each branch. With one advance after
                        // them, 2 of R10's bytes differ, and R26's function is
                        // 40 bytes longer.
                        if (g_banked_address == 1) {
                            *cursor.dest++ =
                                (unsigned char)(section->address >> BANK_SHIFT);
                            advance_rof_record(&cursor.dest, path);
                            write_be16(&cursor.dest,
                                       section->address & OFFSET_MASK);
                            advance_rof_record(&cursor.dest, path);
                        } else {
                            write_field(&cursor.dest, section->address);
                            advance_rof_record(&cursor.dest, path);
                        }
                        write_field(&cursor.dest, section->size);
                        advance_rof_record(&cursor.dest, path);
                    }
                    // Both originals compare count's low 16 bits. Without the
                    // cast, VC4.1 and VC5.0 compare all 32 bits.
                    if ((unsigned short)count < module->section_count) {
                        insert_sections(cursor.dest, count,
                                        module->section_count - count, module);
                    }
                    write_record(g_library_data, 0);
                } else {
                    skip = 1;
                }
                READ_DEBUG();
                type = (char)(g_library_data[0] & RECORD_TYPE);
                // A second DEBUG_MODULE_RECORD right after goes out as read,
                // even for a dropped module.
                if (type == DEBUG_MODULE_RECORD) {
                    write_record(g_library_data, 0);
                    READ_DEBUG();
                    type = (char)(g_library_data[0] & RECORD_TYPE);
                }
                while (type > DEBUG_MODULE_RECORD && type < END_RECORD) {
                    if (!skip) {
#if SHC_VC4
                        // R10 reads g_rof_version before it sets complete.
                        // VC4.1 does so only through the volatile read.
                        version = (char)(*(volatile int *)&g_rof_version >> 16);
#else
                        version = (char)(g_rof_version >> 16);
#endif
                        complete = 1;
                        if (version == '1') {
                            switch (type) {
                                REMAP_DEBUG_RECORDS;
                                DEBUG_KINDS(19);
                            }
                        } else {
                            // Here type 0x3a marks byte 19, and types 0x40
                            // to 0x56 the bytes from 20.
                            switch (type) {
                                REMAP_DEBUG_RECORDS;
                            case 0x3a:
                                MARK_DEBUG_KIND(19);
                                break;
                                DEBUG_KINDS(20);
                            }
                        }
                        write_record(g_library_data, (short)complete);
                    }
                    READ_DEBUG();
                    type = (char)(g_library_data[0] & RECORD_TYPE);
                }
            }
            if ((g_library_data[0] & RECORD_TYPE) != END_RECORD) {
                DEBUG_ERROR(LNK_ILLEGAL_FILE_FORMAT);
            }
        }
        if (!shared && stock_fclose(g_record_file)) {
            DEBUG_ERROR(LNK_CANNOT_CLOSE);
        }
        base += input->module_count;
    }
}

// TRAILER_BYTES(p) counts the bytes from p up to the checksum, the last byte
// of the record in g_library_data. The record's second byte is its length.
#define TRAILER_BYTES(p) ((int)(g_library_data + g_library_data[1] - (p) - 1))

void SHC_CDECL insert_sections(unsigned char *p, int index, int count,
                               const lnk_module *module)
{
#if !defined(_MSC_VER)
    // In the originals tail holds 52 bytes. The trailer can overrun it on its
    // own or when joined with the next record's data. The native tail holds as
    // much data as a record can carry. The native record has room for the most
    // that read_record stores: three parts of a record, joined.
    unsigned char record[1024], tail[RECORD_LIMIT - RECORD_OVERHEAD];
    int separate = 0;
#else
    unsigned char record[256], tail[52];
#endif
    int bytes, length, n, i, j, k;
    unsigned char *dest;
    lnk_input_section *section;

    if (!count) {
        return;
    }
    bytes = TRAILER_BYTES(p);
    i = 0;
    if (bytes > 0) {
        // i is 0 here. VC5.0 builds R26's code only with dest formed from it.
        // With memcpy(tail, ...), 459 of the function's 523 bytes differ.
        dest = tail + i;
        // The count is spelled TRAILER_BYTES(p) again, not the equal local
        // bytes. VC4.1 then inlines the copy with its own count of the bytes
        // past the whole words.
        memcpy(dest, p, TRAILER_BYTES(p));
        i = bytes;
    }
    g_library_data[1] -= (unsigned char)bytes;
    if (bytes <= 10) {
        n = read_record(record);
#if !defined(_MSC_VER)
        // The originals ignore a failed read, and join whatever record holds.
        // The native build reports the failure and exits.
        if (n) {
            report_error(n, "", 0, 0);
            fatal_exit();
        }
#endif
        n = record[1] - RECORD_OVERHEAD;
#if !defined(_MSC_VER)
        // The trailer and the next record's data can pass what one record
        // carries. The native build then writes the next record whole, after
        // this one. In the originals the length byte wraps.
        if (bytes + n > RECORD_LIMIT - RECORD_OVERHEAD) {
            separate = 1;
            n = 0;
        }
#endif
        if (n > 0) {
            // n holds record[1] - RECORD_OVERHEAD. With n as the copy's count,
            // VC5.0 changes 374 of the function's 523 bytes.
            dest = tail + i;
            memcpy(dest, record + RECORD_DATA_OFFSET,
                   record[1] - RECORD_OVERHEAD);
            bytes += n;
        }
    }
    length = (g_banked_address == 1 ? 3 : g_field_width) + g_field_width + 2;
    for (k = 0; k < count; ++k) {
        if (g_library_data[1] + length > RECORD_LIMIT) {
            write_continuation();
            p = g_library_data + RECORD_DATA_OFFSET;
            g_library_data[1] = RECORD_OVERHEAD;
        }
        g_library_data[1] += (unsigned char)length;
        write_be16(&p, index);
        section = &g_input_sections[module->first_section];
        for (j = 0; j < index; ++j) {
            section = &g_input_sections[section->next];
        }
        if (g_banked_address == 1) {
            *p++ = (unsigned char)(section->address >> BANK_SHIFT);
            write_be16(&p, section->address & OFFSET_MASK);
        } else {
            write_field(&p, section->address);
        }
        write_field(&p, section->size);
        ++index;
    }
    if (g_library_data[1] + bytes > RECORD_LIMIT) {
        write_continuation();
        p = g_library_data + RECORD_DATA_OFFSET;
        g_library_data[1] = RECORD_OVERHEAD;
    }
    g_library_data[1] += (unsigned char)bytes;
    i = 0;
    while (i < bytes) {
        *p = tail[i++];
        ++p;
    }
#if !defined(_MSC_VER)
    if (separate) {
        write_continuation();
        memcpy(g_library_data, record, record[1]);
    }
#endif
}

#undef TRAILER_BYTES

void SHC_CDECL write_continuation(void)
{
    g_library_data[0] &= RECORD_TYPE;
    write_record(g_library_data, 0);
    g_library_data[0] |= RECORD_LAST;
}

short SHC_CDECL remap_section(const lnk_module *module)
{
    const unsigned char *p = g_library_data + RECORD_DATA_OFFSET + 1;
    int n, i, ordinal, version, copy;
    lnk_input_section *section;

    if (p[-1] & 0x80) {
        return 1;
    }
    version = g_rof_version >> 16;
    if ((char)version != '1') {
        ++p;
    }
    n = read_be16(&p);
    i = module->first_section;
    section = &g_input_sections[i];
    for (; n > 0; --n) {
        section = &g_input_sections[section->next];
    }
    copy = section->rom_copy;
    if (copy >= 0) {
        p -= 2;
        i = module->first_section;
        ordinal = 0;
        while (i != copy) {
            section = &g_input_sections[i];
            i = section->next;
            ++ordinal;
        }
        write_be16((unsigned char **)&p, (unsigned short)ordinal);
        return 0;
    }
    return 1;
}

short SHC_CDECL remap_debug_symbol(const lnk_module *module)
{
#if SHC_VC4
    // VC4.1 compiles the four copy loops to REP MOVS, as R10 does, only
    // with unsigned buffers. The advance past each part must read length,
    // a copy of the part's length, not the loop's bound.
    int original, length;
    unsigned int offset;
    unsigned char data[1280];
#elif SHC_VC5
    // VC5.0 stores original on the stack before the search, as R26 does,
    // only while it is volatile.
    volatile int original;
    char data[1280];
#else
    int original;
    char data[1280];
#endif
    unsigned char lengths[3] = {0, 0, 0};
#if !defined(_MSC_VER)
    // A continuation of type 4, 6 or 8 makes read_record join up to three
    // parts. Those can pass the originals' 260 bytes.
    unsigned char record[1024];
#else
    unsigned char record[260];
#endif
    unsigned char last;
    int bytes, parts, i, j, version, copy, name;
    int n, ordinal, index, error;
    lnk_cursor p;
    lnk_input_section *section;

    parts = 0;
    last = g_library_data[0] & RECORD_LAST;
    bytes = g_library_data[1];
#if !defined(_MSC_VER)
    if (bytes < RECORD_OVERHEAD) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
#endif
#if SHC_VC4
    // VC4.1 builds R10's remap_debug_symbol only from this arm and the two
    // R10 arms below it. R26's spellings make VC4.1 count the copy in EAX
    // instead of EBP. They also make it reread the length byte for each
    // continuation.
    for (offset = 0; offset < (unsigned int)(g_library_data[1] - 1); ++offset) {
        data[offset] = g_library_data[offset];
    }
#else
    // R26's original tests the size before each copy. VC5.0 does so only from
    // this if and the one below.
    if ((unsigned int)(bytes - 1) > 0) {
        memcpy(data, g_library_data, bytes - 1);
    }
#endif
    while (!last) {
#if !defined(_MSC_VER)
        // The originals store a fourth continuation's length past lengths.
        if (parts == 3) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
#endif
        error = read_record(record);
        if (error) {
            return (short)error;
        }
#if SHC_VC4
        last = record[0] & RECORD_LAST;
        lengths[parts] = record[1];
        length = record[1];
        for (i = 0; i < record[1] - RECORD_OVERHEAD; ++i) {
            data[bytes + i - 1] = record[i + RECORD_DATA_OFFSET];
        }
        ++parts;
        bytes += length - RECORD_OVERHEAD;
#else
        lengths[parts] = record[1];
        last = record[0] & RECORD_LAST;
        for (i = 0; i < record[1] - RECORD_OVERHEAD; ++i) {
            data[bytes - 1 + i] = record[RECORD_DATA_OFFSET + i];
        }
        ++parts;
        bytes += record[1] - RECORD_OVERHEAD;
#endif
    }

    // Returning 1 leaves g_library_data as it was read. For a record in
    // parts that is the first part alone, and the continuations are lost.
#if !defined(_MSC_VER)
    if (bytes < 7) {
        return 1;
    }
#endif
    p.dest = (unsigned char *)data + RECORD_DATA_OFFSET;
    version = g_rof_version >> 16;
    if (!(*p.src & 1)) {
        return 1;
    }
    p.dest += 3;
    p.dest += *p.src + 1;
    if ((char)version != '1') {
        p.dest += 2;
    }
#if !defined(_MSC_VER)
    if (p.src >= (const unsigned char *)data + bytes - 1) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
#endif
    if (*p.src == 2 || *p.src == 4 || *p.src == 5) {
        p.dest += g_field_width + 1;
#if !defined(_MSC_VER)
        if (p.src + 2 > (const unsigned char *)data + bytes - 1) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
#endif
        n = read_be16(&p.src);
        index = module->first_section;
#if !defined(_MSC_VER)
        if (index < 0) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
#endif
        section = &g_input_sections[index];
        for (i = 0; i < n; ++i) {
#if !defined(_MSC_VER)
            if (section->next < 0) {
                return LNK_ILLEGAL_FILE_FORMAT;
            }
#endif
            section = &g_input_sections[section->next];
        }
        original = i;
        copy = section->rom_copy;
        if (copy >= 0) {
            name = section->name;
            p.dest -= 2;
            index = module->first_section;
            ordinal = 0;
            while (index != copy) {
#if !defined(_MSC_VER)
                if (index < 0) {
                    return LNK_ILLEGAL_FILE_FORMAT;
                }
#endif
                section = &g_input_sections[index];
                index = section->next;
                ++ordinal;
            }
            if (matches_name((const char *)data + 5, name, copy)) {
                ordinal = original;
            }
            write_be16(&p.dest, (unsigned short)ordinal);
        }
    }

    bytes = g_library_data[1];
#if SHC_VC4
    j = 0;
    for (offset = 0; offset < (unsigned int)(bytes - 1); ++offset) {
        g_library_data[offset] = data[offset];
    }
    if (parts > 0) {
        do {
            write_record(g_library_data, 0);
            g_library_data[0] = DEBUG_SYMBOL_RECORD;
            g_library_data[1] = lengths[j];
            length = lengths[j];
            for (i = 0; i < lengths[j] - RECORD_OVERHEAD; ++i) {
                g_library_data[i + RECORD_DATA_OFFSET] = data[bytes + i - 1];
            }
            bytes += length - RECORD_OVERHEAD;
            ++j;
        } while (--parts);
    }
#else
    if ((unsigned int)(bytes - 1) > 0) {
        memcpy(g_library_data, data, bytes - 1);
    }
    for (j = 0; parts > 0; --parts, ++j) {
        write_record(g_library_data, 0);
        g_library_data[0] = DEBUG_SYMBOL_RECORD;
        g_library_data[1] = lengths[j];
        for (i = 0; i < lengths[j] - RECORD_OVERHEAD; ++i) {
            g_library_data[i + RECORD_DATA_OFFSET] = data[bytes - 1 + i];
        }
        bytes += lengths[j] - RECORD_OVERHEAD;
    }
#endif
    g_library_data[0] |= RECORD_LAST;
    return 0;
}

int SHC_CDECL matches_name(const char *name, int index, int copy)
{
    const char *other = g_string_table + index;
    unsigned int i, length;

    (void)copy;
    if (*name == *other) {
#if !defined(_MSC_VER)
        // The originals widen the length byte with its sign. A name of 128
        // characters or more then compares on past both names until they
        // differ, and fails to match. The native build reads the byte
        // unsigned.
        length = (unsigned char)*name++;
#else
        length = *name++;
#endif
        ++other;
        i = 0;
        for (; i < length && *name == *other; ++i) {
            ++name;
            ++other;
        }
        if (i == length) {
            return 1;
        }
    }
    return 0;
}

short SHC_CDECL remap_debug_lines(const lnk_module *module, const char *name)
{
#if SHC_VC4
    // VC4.1 builds R10's remap_debug_lines only from this arm and the three
    // R10 arms below it. R26's arms make it keep count in a stack slot, where
    // R10 has EBP, and the constant 2 in EBP. They also grow its frame from
    // 0x10 bytes to 0x14. VC5.0 builds R26's code only from its own arms.
    // R10's make it clear EAX before it loads the length byte, and multiply
    // span in ESI instead of EAX.
    int count, index, ordinal, copy, unchanged;
    int remaining;
    int n, line;
#else
    int remaining, count, index, copy, ordinal, unchanged;
    int n;
#endif
    unsigned int span;
    unsigned char *p;
    char version;
    lnk_input_section *section;

    unchanged = 1;
#if SHC_VC4
    p = g_library_data;
    remaining = p[1] - RECORD_OVERHEAD;
    p += RECORD_DATA_OFFSET;
#else
    // R26 reads the length with MOV and AND 0xFF. VC5.0 does so only from the
    // masked char. With the unsigned byte, it clears EAX first.
    remaining =
        ((unsigned int)(char)g_library_data[1] & 255U) - RECORD_OVERHEAD;
    p = g_library_data + RECORD_DATA_OFFSET;
#endif
    count = read_be16((const unsigned char **)&p);
    if (count == LINE_TABLE_END && remaining == 2) {
        return 1;
    }
    remaining -= 2;
    version = (char)(g_rof_version >> 16);
#if SHC_VC4
    for (line = 0; line < count; ++line) {
#else
    for (; count > 0; --count) {
#endif
        // An entry is two 2-byte fields, a third under version '1', then
        // its 2-byte section number and address. Other versions follow
        // the address with a second one, a 2-byte count, and that many
        // addresses.
        if (!remaining) {
            advance_debug_record(&remaining, &p, name);
        }
        TAKE_FIELD(2);
        p += 2;
        TAKE_FIELD(2);
        p += 2;
        if (version == '1') {
            TAKE_FIELD(2);
            p += 2;
        }
        if (remaining == 1) {
            n = *p << 8;
            remaining = 0;
            advance_debug_record(&remaining, &p, name);
            n += *p++;
            --remaining;
        } else {
            TAKE_FIELD(2);
            n = read_be16((const unsigned char **)&p);
        }
        index = module->first_section;
        section = &g_input_sections[index];
        for (; n > 0; --n) {
            section = &g_input_sections[section->next];
        }
        copy = section->rom_copy;
        if (copy >= 0) {
            p -= 2;
            index = module->first_section;
            ordinal = 0;
            while (index != copy) {
                section = &g_input_sections[index];
                index = section->next;
                ++ordinal;
            }
            write_be16(&p, (unsigned short)ordinal);
            unchanged = 0;
        }
        TAKE_FIELD(g_field_width);
        p += g_field_width;
        if (version != '1') {
            TAKE_FIELD(g_field_width);
            p += g_field_width;
            TAKE_FIELD(2);
#if SHC_VC4
            span = g_field_width * read_be16((const unsigned char **)&p);
#else
            span = read_be16((const unsigned char **)&p);
            span *= g_field_width;
#endif
            while (1) {
                // remaining is compared as unsigned through its address. A
                // cast of its value makes VC4.1 load it into a register of
                // its own. R10's original doesn't.
                if (*(const unsigned int *)&remaining >= span) {
                    remaining -= span;
                    p += span;
                    break;
                }
                span -= remaining;
                remaining = 0;
                advance_debug_record(&remaining, &p, name);
            }
        }
    }
    return (short)unchanged;
}

void SHC_CDECL advance_debug_record(int *remaining, unsigned char **cursor,
                                    const char *name)
{
    int count = *remaining;
    int error;

    write_record(g_library_data, 0);
    error = read_record(g_library_data);
    if (error) {
        report_error(error, name, 0, 0);
        fatal_exit();
    }
    if ((g_library_data[0] & RECORD_TYPE) != LINE_RECORD) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, name, 0, 0);
        fatal_exit();
    }
    // The masked char is for VC5.0, as in remap_debug_lines.
    *remaining = ((unsigned int)(char)g_library_data[1] & 255U) - count -
                 RECORD_OVERHEAD;
    *cursor = g_library_data + RECORD_DATA_OFFSET + count;
}
