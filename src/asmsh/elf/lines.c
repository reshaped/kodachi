// .line: the line tables, each written from the line queue's records for
// its file and section, and the empty tables open_elf_output adds.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_pass.h"
#include "asmsh_sysrof.h"

// A table's header is a size word and a section word, and each line of it
// LINE_BYTES. The line queue's entry is read in two parts: the
// LINE_OPEN_BYTES queued when the line opens, then the rest.
#define LINE_HEADER_BYTES 8
#define LINE_BYTES 14

int SHC_CDECL write_elf_lines(void)
{
    int runs_to_go, current_section, complete, n;
    short ret;
    asmsh_line_table *prev;
    int k;
    short actual;
    int section_key;
    unsigned char line_input[256];
    asmsh_line_table *entry;
    int header, written_bytes, record_file, total_size;
    unsigned char values[256];
    int reuse, file_number;

    header = 0;
    complete = 1;
    reuse = 0;
    prev = NULL;
    total_size = 0;
    written_bytes = 0;
    g_elf_line_size = 0;
    g_elf_line_start = ftell(g_elf_file);
    g_line_stream = open_record_queue(&LINE_QUEUE, "r");
    if (!g_line_stream) {
        report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
    }
    g_file_flags = (signed char)g_file_flags | FILE_LINES;
    entry = g_elf_line_head;
    if (!entry) {
        return 0;
    }
    runs_to_go = entry->runs;
    file_number = entry->file;
    current_section = entry->section;
    n = 0;
    while (entry) {
        if (current_section == (int)LINE_TABLE_EMPTY) {
            // Of the two writes, the originals test only the second.
            ret = write_elf_bytes(g_elf_file, g_elf_empty_header,
                                  LINE_HEADER_BYTES);
            ret = write_elf_bytes(g_elf_file, g_elf_empty_line, LINE_BYTES);
            if (ret) {
                return ret;
            }
            // The relocation is of the header's second word, the section.
            g_elf_line_size += 4;
            ret = add_elf_relocation(ELF_LINE, 0);
            if (ret) {
                return ret;
            }
            total_size = LINE_HEADER_BYTES + LINE_BYTES;
            written_bytes += LINE_HEADER_BYTES + LINE_BYTES;
            g_elf_line_size += LINE_HEADER_BYTES + LINE_BYTES - 4;
            prev = entry;
            entry = entry->next;
            if (entry) {
                ret = begin_line_table(total_size, entry, prev);
                if (ret) {
                    return ret;
                }
                runs_to_go = entry->runs;
                file_number = entry->file;
                current_section = entry->section;
            }
            continue;
        }
        while (runs_to_go > 0) {
            if (!reuse) {
                if (n >= g_line_count) {
                    g_line_stream = open_record_queue(&LINE_QUEUE, "r");
                    if (!g_line_stream) {
                        report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
                    }
                    n = 0;
                }
                actual = next_record(line_input, LINE_OPEN_BYTES, &LINE_QUEUE);
                if (actual != LINE_OPEN_BYTES) {
                    report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
                    break;
                }
                actual = next_record(line_input + LINE_OPEN_BYTES,
                                     LINE_CLOSE_BYTES, &LINE_QUEUE);
                if (actual != LINE_CLOSE_BYTES) {
                    report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
                    break;
                }
                for (k = 0; k < 6; k++) {
                    values[k] = line_input[k];
                }
                // R10's original builds each number in two statements.
                // In one, its code is 20 bytes shorter.
                record_file = values[0] << 8;
                record_file |= (unsigned int)values[1];
                section_key = values[4] << 8;
                section_key |= (unsigned int)values[5];
                n++;
            }
            if (current_section != section_key || file_number != record_file) {
                if (!complete && n > 1) {
                    complete = 1;
                    runs_to_go--;
                }
                reuse = 0;
            } else {
                complete = 0;
                if (!header) {
                    ret = write_elf_line_header(section_key);
                    if (ret) {
                        return ret;
                    }
                    total_size = LINE_HEADER_BYTES;
                    written_bytes += LINE_HEADER_BYTES;
                    header = 1;
                }
                ret = write_elf_line(line_input, values);
                if (ret) {
                    return ret;
                }
                total_size += LINE_BYTES;
                written_bytes += LINE_BYTES;
                reuse = 0;
            }
            if (n >= g_line_count && !complete) {
                runs_to_go--;
                complete = 1;
                reuse = 0;
            }
        }
        ret = write_elf_bytes(g_elf_file, g_elf_empty_line, LINE_BYTES);
        if (ret) {
            return ret;
        }
        total_size += LINE_BYTES;
        written_bytes += LINE_BYTES;
        g_elf_line_size += LINE_BYTES;
        prev = entry;
        entry = entry->next;
        if (entry) {
            ret = begin_line_table(total_size, entry, prev);
            if (ret) {
                return ret;
            }
            runs_to_go = entry->runs;
            file_number = entry->file;
            current_section = entry->section;
            if (n >= g_line_count) {
                reuse = 0;
            } else {
                reuse = 1;
            }
            header = 0;
        }
    }
    prev->size = total_size;
    ret = write_elf_section_header(ELF_LINE, g_elf_line_start, written_bytes);
    if (ret) {
        return ret;
    }
    if (g_line_relocs.spill) {
        fclose(g_line_relocs.spill);
    }
    return 0;
}

int SHC_CDECL begin_line_table(unsigned int size, asmsh_line_table *current,
                               asmsh_line_table *previous)
{
    if (previous) {
        previous->size = size;
    }
    current->table = g_elf_line_size;
    current->size_at = g_elf_line_size;
    return 0;
}

int SHC_CDECL write_elf_line(const unsigned char *record, unsigned char *row)
{
    int rc, i;
    signed char bytes[LINE_BYTES];

    for (i = 6; i < 10; i++) {
        row[i] = record[i + 4];
    }
    for (i = 10; i < 14; i++) {
        row[i] = record[i + 8];
    }
    bytes[0] = 0;
    bytes[1] = 0;
    bytes[2] = row[2];
    bytes[3] = row[3];
    bytes[4] = -1;
    bytes[5] = -1;
    bytes[6] = row[6];
    bytes[7] = row[7];
    bytes[8] = row[8];
    bytes[9] = row[9];
    bytes[10] = row[10];
    bytes[11] = row[11];
    bytes[12] = row[12];
    bytes[13] = row[13];
    rc = write_elf_bytes(g_elf_file, (const unsigned char *)bytes, LINE_BYTES);
    g_elf_line_size += LINE_BYTES;
    return rc;
}

int SHC_CDECL write_elf_line_header(int id)
{
    int rc, target, i;
    unsigned char bytes[4];
    asmsh_section *section;

    for (i = 0; i < 4; ++i) {
        bytes[i] = 0;
    }
    rc = write_elf_bytes(g_elf_file, bytes, 4);
    if (rc) {
        return rc;
    }
    g_elf_line_size += 4;
    ELF_WORD(bytes, 0, id);
    rc = write_elf_bytes(g_elf_file, bytes, 4);
    if (rc) {
        return rc;
    }
    target = 0;
    section = g_sections;
    while (section) {
        if ((short)section->id == id) {
            target = section->name_offset;
            break;
        }
        section = section->next;
    }
    rc = add_elf_relocation(ELF_LINE, target);
    if (rc) {
        return rc;
    }
    g_elf_line_size += 4;
    return 0;
}

int SHC_CDECL append_line_table(unsigned int file, asmsh_line_table *previous)
{
    asmsh_line_table *table;

    table = malloc(sizeof(*table));
    if (!table) {
        report_error(ASMSH_INTERNAL_ERROR_961, NULL);
        return 2;
    }
    if (!g_elf_line_head) {
        g_elf_line_head = table;
    } else {
        previous->next = table;
    }
    table->file = file;
    table->section = LINE_TABLE_EMPTY;
    table->next = NULL;
    table->sibling_at = 0;
    table->sibling = 0;
    table->table_at = 0;
    table->table = 0;
    table->size_at = 0;
    table->size = 0;
    table->runs = 0;
    return 0;
}
