// The .DWF file's writer, and the count of the line records' runs that
// its line tables are made from.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"

int SHC_CDECL write_elf_output(void)
{
    unsigned char section_headers;
    UNUSED_LOCAL(int unused);
    int status;

    status = classify_elf_symbols();
    if (status) {
        return status;
    }
    status = open_elf_output();
    if (status) {
        return status;
    }
    status = write_elf_header(&section_headers);
    if (status) {
        return status;
    }
    status = reserve_elf_sections((signed char)section_headers);
    if (status) {
        return status;
    }
    status = write_elf_debug();
    if (status) {
        return status;
    }
    status = write_elf_lines();
    if (status) {
        return status;
    }
    status = write_debug_relocs();
    if (status) {
        return status;
    }
    status = write_line_relocs();
    if (status) {
        return status;
    }
    status = write_debug_strings();
    if (status) {
        return status;
    }
    status = write_section_names();
    if (status) {
        return status;
    }
    status = write_elf_comment();
    if (status) {
        return status;
    }
    status = finish_elf_output();
    if (status) {
        return status;
    }
    return 0;
}

int SHC_CDECL count_line_run(int file, int section)
{
    asmsh_line_table *appended, *table;

    if (!g_elf_line_head) {
        g_last_elf_line = NULL;
    } else if (g_last_elf_line->file == (unsigned int)file &&
               g_last_elf_line->section == (unsigned int)section) {
        return 0;
    }
    table = g_elf_line_head;
    while (table) {
        if (table->file == (unsigned int)file &&
            table->section == (unsigned int)section) {
            table->runs++;
            g_last_elf_line = table;
            return 0;
        }
        table = table->next;
    }
    appended = malloc(sizeof(*appended));
    if (!appended) {
        report_error(ASMSH_INTERNAL_ERROR_961, NULL);
        return 2;
    }
    if (g_last_elf_line) {
        while (g_last_elf_line) {
            table = g_last_elf_line;
            g_last_elf_line = g_last_elf_line->next;
        }
        table->next = appended;
    } else {
        g_elf_line_head = appended;
    }
    g_last_elf_line = appended;
    g_last_elf_line->file = file;
    g_last_elf_line->section = section;
    g_last_elf_line->next = NULL;
    g_last_elf_line->sibling_at = 0;
    g_last_elf_line->sibling = 0;
    g_last_elf_line->table_at = 0;
    g_last_elf_line->table = 0;
    g_last_elf_line->size_at = 0;
    g_last_elf_line->size = 0;
    g_last_elf_line->runs = 1;
    return 0;
}
