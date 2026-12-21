// The FSYMBOL file: an assembler source that exports each named section's
// symbols as equates.
#include "shc_release.h"
// R10's output_fsymbol matches only with g_string_table met before the
// headers' names. Without it, VC4.1 loads g_saved_output_id first and adds
// g_string_table to it for the file's path.
#if SHC_VC4
extern char *g_string_table;
#endif
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_listing.h"
#include "lnk_mangle.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// The longest line the FSYMBOL file holds.
#define FSYMBOL_LINE 255

void SHC_CDECL output_fsymbol(void)
{
    char base[16];
    char *path, *temp, *names, *name;
    int found = 0, written = 0;
    unsigned int used = 11, length;
    int *table, count, i, index, id;
    lnk_output_section *section;
    long now;
    lnk_time *date;
    void *file;

    // R26's original loads the offset before g_string_table. VC5.0 does so
    // only through id.
    id = g_saved_output_id;
    g_fsymbol = 0;
    path = g_string_table + id;
    // The FSYMBOL file must be writable or not yet exist.
    if (stock_access(path, FILE_WRITABLE) && g_access_status != FILE_MISSING) {
        report_error(LNK_CANNOT_OPEN, path, 0, 0);
        fatal_exit();
    }
    temp_basename(base, g_fsymbol_ext);
    id = temp_beside_output(base, g_saved_output_id);
    temp = g_string_table + id;
    file = stock_fopen(temp, g_elf_write_mode);
    if (!file) {
        report_error(LNK_CANNOT_OPEN, path, 0, 0);
        fatal_exit();
    }
    stock_fprintf(file, g_fsymbol_banner, g_fsymbol_title);
    stock_time(&now);
    date = stock_localtime(&now);
    stock_fprintf(file, g_length_format, date->year + 1900);
    stock_fprintf(file, g_fsymbol_dot);
    stock_fprintf(file, g_fsymbol_date, date->month + 1);
    stock_fprintf(file, g_fsymbol_dot);
    stock_fprintf(file, g_fsymbol_date, date->day);
    stock_fprintf(file, g_newline);
    stock_fprintf(file, g_fsymbol_label);

    // used counts bytes on the current line. It starts at 11 for ";fsymbol = ".
    // Each name but the last counts the ", " after it. A name that would take
    // the line past FSYMBOL_LINE goes on a new line after "; ".
    count = g_fsymbol_count;
    table = g_fsymbol_table;
    names = g_string_table;
    for (i = 0; i < count; ++i) {
        id = table[i];
        length = names[id] & 0xff;
        if (i == count - 1) {
            if (used + length > FSYMBOL_LINE) {
                stock_fprintf(file, g_fsymbol_wrap, names + id + 1);
            } else {
                stock_fprintf(file, g_log_text, names + id + 1);
            }
        } else {
            used += length;
            if (used > FSYMBOL_LINE - 2) {
                stock_fprintf(file, g_fsymbol_wrap, names + id + 1);
                used = length + 2;
            } else {
                stock_fprintf(file, g_log_text, names + id + 1);
            }
            stock_fprintf(file, g_fsymbol_comma);
            used += 2;
        }
    }
    stock_fprintf(file, g_fsymbol_break);
    for (i = 0; i < count; ++i) {
        index = find_output_section(table[i], 0, 0);
        if (index == -1) {
            // VC4.1 builds R10's report only with the name held in missing.
            // Without it, VC4.1 adds g_string_table to the offset in EAX and
            // increments it, where R10 forms the address with one LEA.
            // missing is also one of the names VC4.1 counts above
            // write_section_equates.
            char *missing = g_string_table + table[i];

            report_error(LNK_SECTION_NOT_FOUND, missing + 1, 0, 0);
        } else {
            found = 1;
            section = &g_output_sections[index];
            stock_fprintf(file, g_fsymbol_section);
            name = names + section->name;
            // Wrap long section names onto their own line.
            length = *name & 0xff;
            if (length > FSYMBOL_LINE - 16) {
                // name already holds names + section->name. With name + 1
                // here, VC5.0 forms name with ADD, where R26 has LEA.
                stock_fprintf(file, g_fsymbol_long, names + section->name + 1);
            } else {
                stock_fprintf(file, g_line_format, name + 1);
            }
            if (write_section_equates(file, section->first_input) == -1) {
                report_error(LNK_EXTERNAL_SYMBOL_ZERO,
                             names + section->name + 1, 0, 0);
            } else {
                written = 1;
            }
        }
        stock_fprintf(file, g_newline);
    }
    stock_fprintf(file, g_fsymbol_end);
    if (stock_fclose(file)) {
        report_error(LNK_CANNOT_CLOSE, path, 0, 0);
        fatal_exit();
    }
    if (found && written) {
        stock_unlink(path);
        if (stock_rename(temp, path)) {
            report_error(LNK_CANNOT_OPEN, path, 0, 0);
            fatal_exit();
        }
    } else {
        stock_unlink(temp);
    }
}

int SHC_CDECL write_section_equates(void *file, int index)
{
#if SHC_RELEASE == 5010
    int found = 0;
    lnk_module *module;
    const char *names, *p;
    lnk_symbol_info *info;
    int count, *first, length, i;
    lnk_symbol *symbol;
    lnk_input_section *input;
    unsigned short state;
#else
    unsigned short state;
    int found = 0;
    lnk_input_section *input;
    lnk_module *module;
    lnk_symbol *symbol;
    lnk_symbol_info *info;
    int count, first, i, length;
    const char *names, *p;
#endif

    while (index != -1) {
        input = &g_input_sections[index];
        module = &g_module_table[input->module];
        count = module->exports;
#if SHC_RELEASE == 5010
        first = g_export_table + module->first_export;
        for (i = 0; i < count; ++first, ++i) {
            info = &g_symbol_aux_table[*first];
            symbol = &g_symbol_table[*first];
#else
        // first counts g_export_table slots, and R26 uses that count as a
        // symbol index. It tests and writes the symbol with the slot's
        // number, not the symbol the slot holds.
        first = module->first_export;
        for (i = 0; i < count; ++i, ++first) {
            info = &g_symbol_aux_table[first];
            symbol = &g_symbol_table[first];
#endif
            if (info->kind != EXPORT_ENTRY && info->kind != EXPORT_DATA) {
                continue;
            }
            // The OR leaves state nonzero, so only the section test decides.
            // Both originals make the OR and test its result all the same.
            state = symbol->state | SYMBOL_DEFINED;
#if SHC_VC4
            // VC4.1 builds R10's length loop only by indexing the name, with a
            // jump back to the test. With R26's pointer walk or a while loop,
            // VC4.1 tests at the loop's foot. VC5.0 builds R26's loop only from
            // the walk and its break. With the index or a while loop, VC5.0
            // tests at the foot too.
            if (state && info->section == input->number) {
                names = g_string_table;
                length = 0;
                p = names + symbol->name;
                do {
                    if (p[length + 1] == 0) {
                        break;
                    }
                    ++length;
                } while (1);
#else
            if (state && input->number == info->section) {
                length = 0;
                names = g_string_table;
                p = names + symbol->name + 1;
                do {
                    if (*p) {
                        ++length;
                        ++p;
                    } else {
                        break;
                    }
                } while (1);
#endif
                // An equate adds ": .equ h'" and eight digits to the name.
                if (length > FSYMBOL_LINE - 17) {
                    report_error(LNK_FSYMBOL_TOO_LONG, 0, 0, 0);
                } else {
                    found = 1;
                    stock_fprintf(file, g_export_line,
                                  names + symbol->name + 1);
                    stock_fprintf(file, g_equate_line, names + symbol->name + 1,
                                  (unsigned long)(unsigned int)symbol->value);
                }
            }
        }
        index = input->next_in_output;
    }
    return found ? 0 : -1;
}
