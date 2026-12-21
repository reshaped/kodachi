// The listing's tables: DEFINE's, the edits', LIST M's input sections, and
// the output section map.
#include "shc_release.h"
// R26's list_output_map matches only with g_listing_outputs met before the
// headers' names. Without it, VC5.0 swaps the base and index of its loads
// through g_listing_outputs.
#if SHC_VC5
extern struct lnk_output_section *g_listing_outputs;
#endif
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_demangle.h"
#include "lnk_driver.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_listing.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"

void SHC_CDECL list_definitions(void *stream)
{
    int i, index;
    unsigned int value;
    char *name;
    const char *target, *text, *other;
    short status;

    g_symbol_modules = g_module_table;
    g_definitions = g_definition_table;
    g_list_page = 1;
    g_list_line = 0;
    for (i = 0; i < g_definition_count; i++) {
        if (g_definitions[i].resolved != DEFINE_APPLIED) {
            continue;
        }
        if (g_list_line % PAGE_LINES == 0) {
            list_page(stream, g_list_page, LISTING_PRINT);
            g_list_page++;
            stock_fprintf(stream, g_define_format, g_list_space,
                          g_define_title);
            stock_fprintf(stream, g_define_columns, LIST_NAME_FIELD,
                          LIST_NAME_FIELD, g_undefined_label, 33, 33,
                          g_defined_label, g_value_label);
            g_list_line = 9;
        }
#if !defined(_MSC_VER)
        // The switch below has no default. In the native build these values
        // keep a kind the switch lacks from printing unset locals.
        target = g_empty_name;
        value = 0;
        status = 1;
#endif
        name = g_string_table + g_definitions[i].name + 1;
        if (g_definitions[i].special == 1) {
            status = demangle_symbol(name, &text);
            if (!status) {
                name = stock_malloc(strlen(text) + 1);
                if (!name) {
                    report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                    fatal_exit();
                } else {
                    strcpy(name, text);
                }
            }
        }
        // A DEFINE has one of the three kinds, so the originals need no
        // default.
        switch (g_definitions[i].kind) {
        case DEFINITION_ADDRESS:
            target = g_empty_name;
            value = g_definitions[i].offset;
            break;
        case DEFINITION_BANK:
            target = g_empty_name;
            value = ((unsigned int)g_definitions[i].bank << g_bank_shift) +
                    g_definitions[i].offset;
            break;
        case DEFINITION_SYMBOL:
            index = g_definitions[i].index;
            target = g_string_table + g_definitions[i].target + 1;
            if (g_symbol_modules[g_symbols[index].module].language ==
                    LANGUAGE_CPP &&
                !demangle_symbol(target, &other)) {
                target = other;
            }
            switch (g_symbol_aux[index].kind) {
            case EXPORT_ENTRY:
            case EXPORT_DATA:
                if (g_symbols[index].state & SYMBOL_HAS_VALUE) {
                    value = g_symbols[index].value;
                } else {
                    value = g_symbol_aux[index].offset;
                }
                break;
            case EXPORT_CONSTANT:
                value = g_symbols[index].value;
                break;
            default:
                value = 0;
            }
            break;
        }
        if (strlen(name) <= LIST_NAME_WIDTH &&
            strlen(target) <= LIST_NAME_WIDTH) {
            stock_fprintf(stream, g_define_pair, LIST_NAME_FIELD,
                          LIST_NAME_FIELD, name, 33, 33, target);
        } else {
            if (strlen(name) > LIST_NAME_WIDTH) {
                stock_fprintf(stream, g_list_long, name, LIST_NAME_FIELD,
                              g_list_space);
            } else {
                stock_fprintf(stream, g_define_short, LIST_NAME_FIELD,
                              LIST_NAME_FIELD, name);
            }
            if (strlen(target) > LIST_NAME_WIDTH) {
                stock_fprintf(stream, g_list_long, target, 66, g_list_space);
            } else {
                stock_fprintf(stream, g_list_short, 33, 33, target);
            }
        }
        if (g_definitions[i].special == 1 && !status) {
            stock_free(name);
        }
        if (!g_banked_address) {
            stock_fprintf(stream, g_define_linear, g_list_space,
                          (unsigned long)value);
        } else {
            format_address(value, g_list_address);
            stock_fprintf(stream, g_define_banked, g_list_space,
                          g_list_address);
        }
        g_list_line++;
    }
}

void SHC_CDECL list_edits(void *stream)
{
#if SHC_VC4
    const char *label;
#endif
    int i, match, file;
#if SHC_VC4
    // R10's original loads unit again from its stack slot after printing the
    // newline, before it measures the label. VC4.1 does so only while unit is
    // volatile.
    const char *path, *volatile unit;
#else
    const char *path, *unit;
#endif

    g_edits = g_edit_table;
    g_edit_matches = g_edit_match_table;
    g_symbol_modules = g_module_table;
    path = unit = g_empty_name;
    g_list_page = 1;
    g_list_line = 0;
    for (i = 0; i < g_edit_count; i++) {
        for (match = g_edits[i].index; match != -1;
             match = g_edit_matches[match].next) {
            if (g_list_line % PAGE_LINES == 0) {
                list_page(stream, g_list_page, LISTING_PRINT);
                g_list_page++;
                stock_fprintf(stream, g_edit_title_format, g_list_space,
                              g_edit_title);
                g_list_line = 6;
                path = unit = g_empty_name;
            }
            file = input_for_index(g_edit_matches[match].index);
            if (strcmp(g_string_table + g_inputs[file].name, path)) {
                if (g_list_line > 49) {
                    list_page(stream, g_list_page, LISTING_PRINT);
                    g_list_page++;
                    stock_fprintf(stream, g_edit_title_format, g_list_space,
                                  g_edit_title);
                    g_list_line = 6;
                }
                path = g_string_table + g_inputs[file].name;
                stock_fprintf(stream, g_newline);
                stock_fprintf(stream, g_file_line, path);
                stock_fprintf(stream, g_edit_indent, g_list_space, 63, 63,
                              g_list_space);
                g_list_line += 3;
                unit = g_empty_name;
            }
            if (strcmp(g_string_table + g_edits[i].name, unit)) {
                if (g_list_line > 51) {
                    list_page(stream, g_list_page, LISTING_PRINT);
                    g_list_page++;
                    stock_fprintf(stream, g_edit_title_format, g_list_space,
                                  g_edit_title);
                    stock_fprintf(stream, g_newline);
                    stock_fprintf(stream, g_file_line, path);
                    stock_fprintf(stream, g_edit_indent, g_list_space, 63, 63,
                                  g_list_space);
                    g_list_line = 9;
#if SHC_VC4
                    // R10's original sets unit in each branch. In this one,
                    // the page header's calls make VC4.1 load g_string_table
                    // and g_edits again. Each branch scales i by an edit's
                    // size, and from there VC4.1 shares one tail for both.
                    unit = g_string_table + g_edits[i].name;
                } else {
                    unit = g_string_table + g_edits[i].name;
                }
#else
                }
                unit = g_string_table + g_edits[i].name;
#endif
                stock_fprintf(stream, g_newline);
#if SHC_VC4
                // VC4.1 builds R10's code only with unit + 1 held in label.
                // From unit + 1 at each use, it loads unit again and adds 1
                // in each branch.
                label = unit + 1;
                if (strlen(label) > LIST_NAME_WIDTH) {
                    stock_fprintf(stream, g_unit_long, label);
                } else {
                    stock_fprintf(stream, g_unit_line, LIST_NAME_WIDTH,
                                  LIST_NAME_WIDTH, label);
                }
#else
                if (strlen(unit + 1) > LIST_NAME_WIDTH) {
                    stock_fprintf(stream, g_unit_long, unit + 1);
                } else {
                    stock_fprintf(stream, g_unit_line, LIST_NAME_WIDTH,
                                  LIST_NAME_WIDTH, unit + 1);
                }
#endif
                stock_fprintf(stream, g_edit_heading, LIST_NAME_FIELD,
                              LIST_NAME_FIELD, g_from_label, 33, 33, g_to_label,
                              g_type_label);
                g_list_line += 5;
            }
            if (g_edits[i].operation == EDIT_RENAME) {
                list_rename(stream, i);
            } else {
                list_deletion(stream, i);
            }
            g_list_line++;
        }
    }
}

void SHC_CDECL list_rename(void *stream, int index)
{
    int kind;
    short status;
    char *name;
    const char *replacement, *text, *other;

#if !defined(_MSC_VER)
    // The cleanup below tests status for a unit too. A unit's name is never
    // copied, and the originals leave status unset for it.
    status = 1;
#endif
    g_edit_matches = g_edit_match_table;
    g_symbol_modules = g_module_table;
    if (g_edits[index].selector == SELECT_UNIT) {
        name = g_string_table + g_edits[index].name + 1;
        kind = 0;
    } else {
        if (g_edits[index].selector == SELECT_EXPORT) {
            kind = 1;
        } else {
            kind = 2;
        }
        name = g_string_table + g_edits[index].qualifier + 1;
        if (g_symbol_modules[g_edit_matches[g_edits[index].index].index]
                .language == LANGUAGE_CPP) {
            status = demangle_symbol(name, &text);
            if (!status) {
                name = stock_malloc(strlen(text) + 1);
                if (!name) {
                    report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                    fatal_exit();
                } else {
                    strcpy(name, text);
                }
            }
        }
    }
    replacement = g_string_table + g_edits[index].replacement + 1;
    if (g_symbol_modules[g_edit_matches[g_edits[index].index].index].language ==
            LANGUAGE_CPP &&
        !demangle_symbol(replacement, &other)) {
        replacement = other;
    }
    if (strlen(name) > LIST_NAME_WIDTH) {
        stock_fprintf(stream, g_list_long, name, LIST_NAME_FIELD, g_list_space);
    } else {
        stock_fprintf(stream, g_list_short, LIST_NAME_FIELD, LIST_NAME_FIELD,
                      name);
    }
    if (strlen(replacement) > LIST_NAME_WIDTH) {
        stock_fprintf(stream, g_list_long, replacement, 67, g_list_space);
    } else {
        stock_fprintf(stream, g_list_short, 33, 33, replacement);
    }
    stock_fprintf(stream, g_list_kind, g_list_space, g_edit_kinds[kind]);
    stock_fprintf(stream, g_list_operation, g_rename_label);
    if (g_symbol_modules[g_edit_matches[g_edits[index].index].index].language ==
            LANGUAGE_CPP &&
        !status) {
        stock_free(name);
    }
}

void SHC_CDECL list_deletion(void *stream, int index)
{
    int kind, module;
    const char *name, *text;

    g_edit_matches = g_edit_match_table;
    g_symbol_modules = g_module_table;
    if (g_edits[index].selector == SELECT_UNIT) {
        name = g_string_table + g_edits[index].name + 1;
        kind = 0;
    } else {
        name = g_string_table + g_edits[index].qualifier + 1;
        module = g_edit_matches[g_edits[index].index].index;
        if (MODULE_LANGUAGE(g_symbol_modules[module]) == LANGUAGE_CPP &&
            !demangle_symbol(name, &text)) {
            name = text;
        }
        kind = 1;
    }
    if (strlen(name) > LIST_NAME_WIDTH) {
        stock_fprintf(stream, g_line_format, name);
        stock_fprintf(stream, g_long_edit, 2 * LIST_NAME_FIELD,
                      2 * LIST_NAME_FIELD, g_list_space, g_edit_kinds[kind],
                      g_delete_label);
    } else {
        stock_fprintf(stream, g_short_edit, LIST_NAME_FIELD, LIST_NAME_FIELD,
                      name, LIST_NAME_FIELD, LIST_NAME_FIELD, g_list_space,
                      g_edit_kinds[kind], g_delete_label);
    }
}

void SHC_CDECL list_map(void)
{
    int i, title, file, module;
    const char *path;

    g_inputs = g_input_table;
    g_symbol_modules = g_module_table;
    g_listing_sections = g_input_sections;
    module = file = title = 0;
    for (i = 0; i < g_input_count; i++) {
        if (!g_inputs[i].exchange) {
            path = g_string_table + g_inputs[i].name;
            if (g_inputs[i].kind == INPUT_FILE) {
                g_map_module_name = g_string_table + g_inputs[i].unit + 1;
            } else {
                g_map_module_name = g_string_table + g_inputs[i].member + 1;
            }
            for (g_map_module = g_inputs[i].first_module; g_map_module != -1;
                 g_map_module = g_symbol_modules[g_map_module].next) {
                if (g_symbol_modules[g_map_module].state ||
                    g_symbol_modules[g_map_module].first_section == -1) {
                    continue;
                }
                if (!title) {
                    list_page(g_stock_stdout, 1, LISTING_CONSOLE);
                    stock_printf(g_map_banner, g_list_space, g_map_subtitle);
                    title = 1;
                }
                if (!file) {
                    stock_printf(g_file_line, path);
                    stock_printf(g_map_gap);
                    file = 1;
                }
                if (!module) {
                    if (strlen(g_map_module_name) > LIST_NAME_WIDTH) {
                        stock_printf(g_module_long, g_map_module_name);
                    } else {
                        stock_printf(g_module_short, LIST_NAME_WIDTH,
                                     LIST_NAME_WIDTH, g_map_module_name);
                    }
                    module = 1;
                }
                g_map_unit_name =
                    g_string_table + g_symbol_modules[g_map_module].name + 1;
                if (strlen(g_map_unit_name) > LIST_NAME_WIDTH) {
                    stock_printf(g_map_unit_long, g_map_unit_name);
                } else {
                    stock_printf(g_map_unit_short, LIST_NAME_WIDTH,
                                 LIST_NAME_WIDTH, g_map_unit_name);
                }
                stock_printf(g_map_fields, LIST_NAME_FIELD, LIST_NAME_FIELD,
                             g_section_label, g_attributes_label);
                stock_printf(g_map_range, 37, 37, g_list_space, g_start_label,
                             g_list_space, g_end_label, g_length_label);
                for (g_map_section =
                         g_symbol_modules[g_map_module].first_section;
                     g_map_section != -1;
                     g_map_section = g_listing_sections[g_map_section].next) {
                    g_map_section_name =
                        g_string_table +
                        g_listing_sections[g_map_section].name + 1;
                    g_map_type = g_map_types
                        [(g_listing_sections[g_map_section].attributes >> 20) &
                         15];
                    g_map_access = g_map_accesses
                        [(g_listing_sections[g_map_section].attributes >> 16) &
                         15];
                    g_map_start = g_listing_sections[g_map_section].address;
                    g_map_length = g_listing_sections[g_map_section].size;
                    if (!g_map_length) {
                        g_map_end = g_map_start;
                    } else {
                        g_map_end = g_map_start + g_map_length - 1;
                    }
                    if (strlen(g_map_section_name) > LIST_NAME_WIDTH) {
                        stock_printf(g_section_long, g_map_section_name,
                                     LIST_NAME_FIELD, g_list_space,
                                     g_type_names[g_map_type],
                                     g_access_names[g_map_access]);
                    } else {
                        stock_printf(g_section_short, LIST_NAME_FIELD,
                                     LIST_NAME_FIELD, g_map_section_name,
                                     g_type_names[g_map_type],
                                     g_access_names[g_map_access]);
                    }
                    if (!g_banked_address) {
                        stock_printf(g_map_flat, LIST_NAME_FIELD,
                                     LIST_NAME_FIELD, g_list_space,
                                     (unsigned long)g_map_start,
                                     (unsigned long)g_map_end,
                                     (unsigned long)g_map_length);
                    } else {
                        format_address(g_map_start, g_map_low);
                        format_address(g_map_end, g_map_high);
                        stock_printf(g_map_banked, LIST_NAME_FIELD,
                                     LIST_NAME_FIELD, g_list_space, g_map_low,
                                     g_map_high, (unsigned long)g_map_length);
                    }
                }
            }
        }
        if (g_inputs[i].kind == INPUT_FILE || g_inputs[i].index == -1) {
            file = 0;
        }
        module = 0;
    }
}

void SHC_CDECL list_output_map(void *stream)
{
    int i, file, page, line, shown, attributes, named;

    g_inputs = g_input_table;
    g_symbol_modules = g_module_table;
    g_listing_sections = g_input_sections;
    g_listing_outputs = g_output_sections;
    named = 0;
    attributes = 0;
    page = 1;
    line = 0;
    for (i = 0; i < g_output_section_count; i++) {
        if (g_listing_outputs[i].first_input != -1) {
            g_map_type =
                g_map_types[(g_listing_outputs[i].attributes >> 4) & 15];
            g_map_access = g_map_accesses[g_listing_outputs[i].attributes & 15];
            switch (g_listing_outputs[i].rom_copy) {
            case IS_ROM_COPY:
                g_map_rom = 1;
                break;
            case NO_ROM_COPY:
                g_map_rom = 2;
                break;
            default:
                g_map_rom = 0;
                break;
            }
            g_map_section = g_listing_outputs[i].first_input;
            shown = 0;
            for (; g_map_section != -1;
                 g_map_section =
                     g_listing_sections[g_map_section].next_in_output) {
                g_map_module = g_listing_sections[g_map_section].module;
                if (g_symbol_modules[g_map_module].state) {
                    continue;
                }
                shown = 1;
                g_map_unit_name =
                    g_string_table + g_symbol_modules[g_map_module].name + 1;
                file = input_for_index(g_map_module);
                if (g_inputs[file].kind == INPUT_FILE) {
                    g_map_module_name =
                        g_string_table + g_inputs[file].unit + 1;
                } else {
                    g_map_module_name =
                        g_string_table + g_inputs[file].member + 1;
                }
                g_map_start = g_listing_sections[g_map_section].address;
                g_map_length = g_listing_sections[g_map_section].size;
                // The label of each type up to 4 sits at the type's own
                // index.
                if (g_map_type == TYPE_DUMMY >> 4) {
                    g_map_end = 0;
                } else if (!g_map_length) {
                    g_map_end = g_map_start;
                } else {
                    g_map_end = g_map_start + g_map_length - 1;
                }
                if (!line) {
                    list_page(stream, page, LISTING_PRINT);
                    page++;
                    list_map_heading(stream);
                    line = 10;
                }
                if (!attributes) {
                    if (line > 54) {
                        list_page(stream, page, LISTING_PRINT);
                        page++;
                        list_map_heading(stream);
                        line = 10;
                    }
                    stock_fprintf(stream, g_attr_format, g_attr_label,
                                  g_type_names[g_map_type],
                                  g_access_names[g_map_access],
                                  g_rom_labels[g_map_rom]);
                    line += 4;
                    attributes = 1;
                }
                if (line > 58) {
                    list_page(stream, page, LISTING_PRINT);
                    page++;
                    list_map_heading(stream);
                    stock_fprintf(stream, g_attr_format, g_attr_label,
                                  g_type_names[g_map_type],
                                  g_access_names[g_map_access],
                                  g_rom_labels[g_map_rom]);
                    named = 0;
                    line = 14;
                }
                if (!named) {
                    g_map_section_name =
                        g_string_table + g_listing_outputs[i].name + 1;
                    named = 1;
                } else {
                    g_map_section_name = g_empty_name;
                }
                if (strlen(g_map_section_name) > LIST_NAME_WIDTH) {
                    stock_fprintf(stream, g_list_long, g_map_section_name,
                                  LIST_NAME_FIELD, g_list_space);
                } else {
                    stock_fprintf(stream, g_list_short, LIST_NAME_FIELD,
                                  LIST_NAME_FIELD, g_map_section_name);
                }
                if (!g_banked_address) {
                    stock_fprintf(
                        stream, g_out_flat, (unsigned long)g_map_start,
                        (unsigned long)g_map_end, (unsigned long)g_map_length);
                } else {
                    format_address(g_map_start, g_map_low);
                    format_address(g_map_end, g_map_high);
                    stock_fprintf(stream, g_out_banked, g_map_low, g_map_high,
                                  (unsigned long)g_map_length);
                }
                stock_fprintf(stream, g_unit_indent, g_list_space);
                if (strlen(g_map_unit_name) > LIST_NAME_WIDTH) {
                    stock_fprintf(stream, g_list_long, g_map_unit_name, 47,
                                  g_list_space);
                } else {
                    stock_fprintf(stream, g_list_short, 33, 33,
                                  g_map_unit_name);
                }
                if (strlen(g_map_module_name) > LIST_NAME_WIDTH) {
                    stock_fprintf(stream, g_line_format, g_map_module_name);
                } else {
                    stock_fprintf(stream, g_short_module, LIST_NAME_WIDTH,
                                  LIST_NAME_WIDTH, g_map_module_name);
                }
                line += 2;
            }
            if (shown == 1) {
                if (line > 58) {
                    list_page(stream, page, LISTING_PRINT);
                    page++;
                    list_map_heading(stream);
                    line = 10;
                }
                stock_fprintf(stream, g_total_format, LIST_NAME_FIELD,
                              LIST_NAME_FIELD, g_total_label);
                if (!g_banked_address) {
                    stock_fprintf(stream, g_out_flat,
                                  (unsigned long)g_listing_outputs[i].address,
                                  (unsigned long)g_listing_outputs[i].limit,
                                  (unsigned long)g_listing_outputs[i].size);
                } else {
                    format_address(g_listing_outputs[i].address, g_map_low);
                    format_address(g_listing_outputs[i].limit, g_map_high);
                    stock_fprintf(stream, g_out_banked, g_map_low, g_map_high,
                                  (unsigned long)g_listing_outputs[i].size);
                }
                line += 2;
            }
        }
        attributes = named = 0;
    }
}
