// A debug file's .debug records listed in ranges, and its .line tables
// relocated into the output's.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_debug.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// A debug file's line entries are FILE_ENTRY_SIZE bytes. The output's .line
// keeps the first LINE_ENTRY_SIZE of each, and drops the last DROPPED_SIZE.
// An entry holds its address at ENTRY_ADDRESS_OFFSET.
#define FILE_ENTRY_SIZE 14
#define DROPPED_SIZE (FILE_ENTRY_SIZE - LINE_ENTRY_SIZE)
#define ENTRY_ADDRESS_OFFSET 6

unsigned int SHC_CDECL build_debug_ranges(lnk_debug_file *input)
{
    unsigned int count = 0, offset = 0;
    unsigned int size;
    const unsigned char *p = input->debug;
    unsigned int remaining = input->debug_size;
    lnk_range_block *block, *tail;
    int i;

    input->range_blocks = 1;
    block = alloc_block(LNK_RANGE_BLOCK);
    input->ranges = block;
    tail = block;
    while (remaining > 0) {
        for (i = 0; i < LNK_RANGE_ENTRIES; ++i) {
            size = read_be32(&p);
            block->entries[i].offset = offset;
            block->entries[i].output_offset = offset + input->debug_base;
            block->entries[i].size = size;
            block->entries[i].output_size = size;
            offset += size;
            ++count;
            // remaining - size is unsigned, so the first test passes whenever
            // the two differ. If size exceeds remaining, the read runs past the
            // section's end instead of reporting LNK_ILLEGAL_FILE_FORMAT.
            if (remaining - size > 0) {
                remaining -= size;
                p += size - 4;
            } else if (remaining - size == 0) {
                remaining = 0;
                break;
            } else {
                report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
                fatal_exit();
            }
        }
        if (remaining > 0) {
            block = alloc_block(LNK_RANGE_BLOCK);
            tail->next = block;
            tail = block;
            ++input->range_blocks;
        }
    }
    return count;
}

void SHC_CDECL relocate_line_records(lnk_debug_file *input)
{
    unsigned int size = measure_line_records(input);

    input->line_base += size;
    fix_line_records(input);
    output_line_records(input, size);
}

unsigned int SHC_CDECL measure_line_records(lnk_debug_file *input)
{
    lnk_line_reloc *r = input->line_relocs;
    unsigned int size;
    unsigned int total, removed = 0, i;
    const unsigned char *p;

    total = 0;
    for (i = 0; i < input->line_count; ++i) {
        p = input->line + r[i].source;
        size = read_be32(&p);
        r[i].size = size;
        r[i].removed =
            (r[i].size - LINE_HEADER_SIZE) / FILE_ENTRY_SIZE * DROPPED_SIZE;
        r[i].length = r[i].size - r[i].removed;
        r[i].target -= removed;
        removed += r[i].removed;
        total += r[i].length;
    }
    return total;
}

void SHC_CDECL fix_line_records(lnk_debug_file *input)
{
    unsigned int address = (unsigned int)-1;
    unsigned int i, info;
    lnk_input_section *section;
    int index, j;
    const char *name;
    unsigned char *line = input->line, *p, *src, *dest;
    unsigned int offset, source;
    lnk_line_reloc *r = input->line_relocs;

    for (i = 0; i < input->line_count; ++i) {
        source = r[i].source;
        offset = source;
        p = source + line;
        write_be32(&p, r[i].length);
        info = r[i].info;
        if (info) {
            name = input->strings.text + info;
            for (index = input->module->first_section; index != -1;
                 index = section->next) {
                section = g_input_sections + index;
                if (!strcmp(name, g_string_table + section->name + 1)) {
                    if (section->rom_copy != NO_ROM_COPY &&
                        section->rom_copy != IS_ROM_COPY) {
                        section = g_input_sections + section->rom_copy;
                    }
                    address = section->address;
                    break;
                }
            }
            if (address == (unsigned int)-1) {
                report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
                fatal_exit();
            } else {
                write_be32(&p, address);
            }
        }
#if !defined(_MSC_VER)
        // A table of no entries has no last entry. The originals copy 4
        // bytes from 10 before the table over its size word.
        if (r[i].size < FILE_ENTRY_SIZE + DROPPED_SIZE) {
            continue;
        }
#endif
        // The last entry's address takes the 4 bytes just before the entry.
        // Those are the previous entry's last 4, which the output drops. In a
        // table of one entry, they are the header's address.
        // Both originals reload input->line here. Without the second store
        // to line, neither VC4.1 nor VC5.0 emits that reload. VC4.1 makes
        // the frame 4 bytes larger, and VC5.0 makes the function 9 bytes
        // longer.
#if SHC_VC4
        // VC4.1 builds R10's code only by computing offset from source. It
        // then keeps input in EBP. Stepping offset makes it hold input in
        // EDI. VC5.0 builds R26's code only by stepping offset. Computing it
        // from source makes it hold its pointer into r in EDI, where R26 has
        // ESI.
        line = input->line;
        offset = source + r[i].size - (FILE_ENTRY_SIZE + DROPPED_SIZE);
        src = line + offset;
        dest = line + offset + DROPPED_SIZE + ENTRY_ADDRESS_OFFSET;
#else
        offset += r[i].size - (FILE_ENTRY_SIZE + DROPPED_SIZE);
        line = input->line;
        src = line + offset;
        offset += DROPPED_SIZE + ENTRY_ADDRESS_OFFSET;
        dest = line + offset;
#endif
        for (j = 0; j < 4; ++j) {
            dest[j] = src[j];
        }
    }
}

void SHC_CDECL output_line_records(lnk_debug_file *input, unsigned int size)
{
    unsigned char direct = 0;
    const unsigned char *src = input->line;
    lnk_line_reloc *r = input->line_relocs;
    unsigned char *dest;
    char name[16];
    const char *dir;
    int id;
    unsigned int j, length, i;

    if (size + g_line_spool.used > LNK_SPOOL_CAPACITY && g_line_spool.used) {
        flush_debug_spool(&g_line_spool, LNK_LINE_SPOOL);
    }
    if (size > LNK_SPOOL_CAPACITY) {
        direct = 1;
        // Both originals test the opened stream in each branch. Both also add
        // size to total in each branch below. VC4.1 and VC5.0 emit each test
        // and addition where it is written. One stream test after the branches
        // makes the function 12 bytes shorter in R10 and 8 in R26.
        if (!g_line_spool.file) {
            temp_basename(name, g_line_spool_ext);
            dir = stock_getenv(g_temp_env);
            if (dir) {
                id = temp_in_directory(dir, name);
            } else {
                id = temp_beside_output(name, g_output_id);
            }
            g_line_spool.name = g_string_table + id;
            g_line_spool.file =
                stock_fopen(g_line_spool.name, g_elf_write_mode);
            if (!g_line_spool.file) {
                report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
                fatal_exit();
            }
        } else {
            g_line_spool.file = stock_fopen(g_line_spool.name, g_append_mode);
            if (!g_line_spool.file) {
                report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
                fatal_exit();
            }
        }
    }

    if (direct == 1) {
        for (i = 0; i < input->line_count; ++i) {
            length = r[i].length;
            write_debug_bytes(&src, LINE_HEADER_SIZE, g_line_spool.file);
            length -= LINE_HEADER_SIZE;
            for (j = 0; j < length; j += LINE_ENTRY_SIZE) {
                write_debug_bytes(&src, LINE_ENTRY_SIZE, g_line_spool.file);
                src += DROPPED_SIZE;
            }
        }
        g_line_spool.stored += size;
        g_line_spool.total += size;
    } else {
        dest = g_line_spool.data + g_line_spool.used;
        for (i = 0; i < input->line_count; ++i) {
            length = r[i].length;
            copy_debug_bytes(&dest, &src, LINE_HEADER_SIZE);
            length -= LINE_HEADER_SIZE;
            for (j = 0; j < length; j += LINE_ENTRY_SIZE) {
                copy_debug_bytes(&dest, &src, LINE_ENTRY_SIZE);
                src += DROPPED_SIZE;
            }
        }
        g_line_spool.used += size;
        g_line_spool.total += size;
    }
    if (direct == 1 && stock_fclose(g_line_spool.file)) {
        report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);
        fatal_exit();
    }
}
