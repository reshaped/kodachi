// The listing's symbol lists: the defined symbols by name, and the undefined
// ones by the file, module and unit that import them.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_demangle.h"
#include "lnk_driver.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_listing.h"
#include "lnk_symbols.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// PRINT_SYMBOL() prints a symbol's line: name, value as an address in hex,
// and the kind g_listing_kind names. With banked addresses the address is a
// bank and an offset.
#define PRINT_SYMBOL()                                                         \
    if (!g_banked_address) {                                                   \
        PRINT_NAME();                                                          \
        stock_fprintf(stream, g_symbol_flat, (unsigned long)value,             \
                      g_list_space, 3, 3, g_symbol_kinds[g_listing_kind]);     \
    } else {                                                                   \
        format_address(value, g_symbol_address);                               \
        PRINT_NAME();                                                          \
        stock_fprintf(stream, g_symbol_banked, g_symbol_address, g_list_space, \
                      3, 3, g_symbol_kinds[g_listing_kind]);                   \
    }

// The list's headings. UNDEF_HEADING starts a page with the list's title.
// The others print the file, the module, the unit and the column heads. A
// new page repeats the headings above the line that comes next.
#define UNDEF_HEADING()                                                        \
    list_page(stream, g_symbol_page, mode);                                    \
    g_symbol_page++;                                                           \
    stock_fprintf(stream, g_undefined_titles[mode], g_list_space,              \
                  g_undefined_title)
#define UNDEF_FILE()                                                           \
    stock_fprintf(stream, g_undef_file, path);                                 \
    stock_fprintf(stream, g_undef_indent, g_list_space, 63, 63, g_list_space); \
    stock_fprintf(stream, g_map_gap)
#define UNDEF_MODULE()                                                         \
    if (strlen(module) > LIST_NAME_WIDTH)                                      \
        stock_fprintf(stream, g_module_long, module);                          \
    else                                                                       \
        stock_fprintf(stream, g_module_short, LIST_NAME_WIDTH,                 \
                      LIST_NAME_WIDTH, module)
#define UNDEF_UNIT()                                                           \
    if (strlen(unit) > LIST_NAME_WIDTH)                                        \
        stock_fprintf(stream, g_map_unit_long, unit);                          \
    else                                                                       \
        stock_fprintf(stream, g_map_unit_short, LIST_NAME_WIDTH,               \
                      LIST_NAME_WIDTH, unit)
#define UNDEF_COLUMNS()                                                        \
    stock_fprintf(stream, g_undef_columns, g_list_space, LIST_NAME_FIELD,      \
                  LIST_NAME_FIELD, g_symbol_label, g_kind_label)

// A symbol's line: its name, on a line of its own past LIST_NAME_WIDTH
// characters, and its kind.
#define UNDEF_NAME()                                                           \
    if (strlen(name) > LIST_NAME_WIDTH)                                        \
        stock_fprintf(stream, g_undef_long, g_list_space, name, 58,            \
                      g_list_space, g_symbol_kinds[g_listing_kind]);           \
    else                                                                       \
        stock_fprintf(stream, g_undef_short, g_list_space, 35, 35, name,       \
                      g_symbol_kinds[g_listing_kind])

// PRINT_NAME() prints name in a field of LIST_NAME_FIELD columns. A name
// longer than LIST_NAME_WIDTH characters gets a line of its own. The next line
// then starts LIST_NAME_FIELD columns in.
#define PRINT_NAME()                                                           \
    if (strlen(name) > LIST_NAME_WIDTH)                                        \
        stock_fprintf(stream, g_list_long, name, LIST_NAME_FIELD,              \
                      g_list_space);                                           \
    else                                                                       \
        stock_fprintf(stream, g_list_short, LIST_NAME_FIELD, LIST_NAME_FIELD,  \
                      name)

void SHC_CDECL list_crossref(void *stream, int mode)
{
#if SHC_VC4
    // VC4.1 builds R10's list_crossref only from this arm and the three R10
    // arms below it. R26's arms make VC4.1 test g_symbol_count in memory and
    // load it again, and count j as a short. R10 compares the low half of a
    // full int, as remove_module_symbols does. VC5.0 builds R26's code only
    // from R26's own arms. R10's arms make VC5.0 store 0 and then 1 to
    // g_listing_kind on a branch, where R26 uses SETNE.
    int count, i, pos;
    int j;
    unsigned int value;
    unsigned short kind;
#else
    int i, pos;
    unsigned short j;
    unsigned int value;
#endif
    const char *name, *text;

    g_listing_outputs = g_output_sections;
    if (mode == LISTING_PRINT && !g_output_section_count) {
        return;
    }
#if SHC_VC4
    count = g_symbol_count;
    if (!count) {
        return;
    }
    g_symbol_order = stock_malloc(count * sizeof(int));
#else
    if (!g_symbol_count) {
        return;
    }
    g_symbol_order = stock_malloc(g_symbol_count * sizeof(int));
#endif
    if (!g_symbol_order) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    g_symbol_page = 1;
    g_symbol_lines = 0;
    for (i = 0; i < g_symbol_count; i++) {
        g_symbols[i].state &= ~SYMBOL_LISTED;
    }
    g_listed_symbols = 0;
    for (i = 0; i < g_input_count; i++) {
        if (mode != LISTING_PRINT && g_inputs[i].exchange) {
            continue;
        }
        for (g_listing_module = g_inputs[i].first_module;
             g_listing_module != -1;
             g_listing_module = g_symbol_modules[g_listing_module].next) {
            if (g_symbol_modules[g_listing_module].state) {
                continue;
            }
            pos = g_symbol_modules[g_listing_module].first_export;
            for (j = 0;
                 (unsigned short)j < g_symbol_modules[g_listing_module].exports;
                 pos++, j++) {
                if ((g_symbols[g_exports[pos]].state & SYMBOL_DEFINED) &&
                    !(g_symbols[g_exports[pos]].state & SYMBOL_LISTED)) {
                    g_symbol_order[g_listed_symbols] = g_exports[pos];
                    g_symbols[g_exports[pos]].state |= SYMBOL_LISTED;
                    g_listed_symbols++;
                }
            }
        }
    }
    if (g_listed_symbols) {
        sort_symbol_names(g_symbol_order, 0, g_listed_symbols - 1);
        for (i = 0; i < g_listed_symbols; i++) {
            if (g_symbol_lines % PAGE_LINES == 0) {
                list_page(stream, g_symbol_page, mode);
                g_symbol_page++;
                stock_fprintf(stream, g_symbol_titles[mode], g_list_space,
                              g_defined_title);
                stock_fprintf(stream, g_symbol_columns[mode], 37, 37,
                              g_symbol_label, g_address_label, g_kind_label);
                g_symbol_lines = 9;
            }
            name = g_string_table + g_symbols[g_symbol_order[i]].name + 1;
            if (g_symbol_modules[g_symbols[g_symbol_order[i]].module]
                        .language == LANGUAGE_CPP &&
                !demangle_symbol(name, &text)) {
                name = text;
            }
#if SHC_VC4
            kind = g_symbol_aux[g_symbol_order[i]].kind;
            switch (kind) {
#else
            switch (g_symbol_aux[g_symbol_order[i]].kind) {
#endif
            case EXPORT_ENTRY:
            case EXPORT_DATA:
#if SHC_VC4
                g_listing_kind = 0;
                if (kind != EXPORT_ENTRY) {
                    g_listing_kind = 1;
                }
#else
                g_listing_kind =
                    g_symbol_aux[g_symbol_order[i]].kind == EXPORT_ENTRY ? 0
                                                                         : 1;
#endif
                if (g_symbols[g_symbol_order[i]].state & SYMBOL_HAS_VALUE) {
                    value = g_symbols[g_symbol_order[i]].value;
                } else {
                    value = g_symbol_aux[g_symbol_order[i]].offset;
                }
                break;
            case EXPORT_CONSTANT:
                g_listing_kind = 2;
                value = g_symbols[g_symbol_order[i]].value;
                break;
            default:
                g_listing_kind = 3;
                value = 0;
            }
            // Both branches print the same line. R26's original still tests
            // mode here, so the test stays.
            if (mode == LISTING_CONSOLE) {
                PRINT_SYMBOL();
                g_symbol_lines++;
            } else {
                PRINT_SYMBOL();
                g_symbol_lines++;
            }
        }
    }
    stock_free(g_symbol_order);
}

void SHC_CDECL list_undefined(void *stream, int mode)
{
#if SHC_VC5
    // VC5.0 builds R26's list_undefined only from this arm and the R26 arms
    // below it. R10's arms make it load g_inputs before the loop and jump into
    // it. VC4.1 builds R10's code only from the R10 arms. R26's make it test
    // g_symbol_count in memory and load it again, form the row before the
    // mode test, and count j as a short.
    int i, pos, last, file, file_shown, module_shown, k;
    unsigned char *inputs;
    lnk_input *row;
    unsigned int offset;
    unsigned short j;
#else
    int i, pos, file, last, file_shown, module_shown, k;
    int count;
    lnk_input *row;
    int j;
#endif
    const char *saved, *path, *module, *unit, *name, *text;

    g_listing_outputs = g_output_sections;
    if (mode == LISTING_PRINT && !g_output_section_count) {
        return;
    }
    g_inputs = g_input_table;
    g_symbol_modules = g_module_table;
#if SHC_VC5
    if (!g_symbol_count) {
        return;
    }
    g_symbol_order = stock_malloc(g_symbol_count * sizeof(int));
#else
    count = g_symbol_count;
    if (!count) {
        return;
    }
    g_symbol_order = stock_malloc(count * sizeof(int));
#endif
    if (!g_symbol_order) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    if (g_exclude == LNK_OPTION_ON) {
        mark_imports();
    }
    g_symbol_page = 1;
    g_symbol_lines = 0;
#if !defined(_MSC_VER)
    // The first listed module clears file_shown and module_shown before
    // either is read. The native compiler can't see that, and would warn of
    // an unset value.
    file_shown = module_shown = 0;
#endif
    last = -1;
    saved = g_empty_name;
    i = 0;
    // VC5.0 builds R26's code only from this test and the do loop. With a for
    // loop, it clears i before the test, and the function is 1 byte longer.
    if (g_input_count > 0) {
#if SHC_VC5
        offset = 0;
        do {
            // R26's original steps through the inputs by a byte offset. One
            // load of g_inputs serves exchange and kind, and later reads
            // load it again.
            inputs = (unsigned char *)*(lnk_input *volatile *)&g_inputs;
            row = (lnk_input *)(inputs + offset);
            if (mode == LISTING_PRINT || !row->exchange) {
#else
        do {
            if (mode == LISTING_PRINT || !g_inputs[i].exchange) {
                row = &g_inputs[i];
#endif
                if (row->kind == INPUT_FILE) {
                    module = g_string_table + row->unit + 1;
                } else {
                    module = g_string_table + row->member + 1;
                }
#if SHC_VC5
                for (g_listing_module =
                         ((lnk_input *)((unsigned char *)g_inputs + offset))
                             ->first_module;
#else
                for (g_listing_module = row->first_module;
#endif
                     g_listing_module != -1;
                     g_listing_module =
                         g_symbol_modules[g_listing_module].next) {
                    if (g_symbol_modules[g_listing_module].state) {
                        continue;
                    }
                    unit = g_string_table +
                           g_symbol_modules[g_listing_module].name + 1;
                    pos = g_symbol_modules[g_listing_module].first_import;
                    j = 0;
                    g_listed_symbols = 0;
                    for (; (unsigned short)j <
                           g_symbol_modules[g_listing_module].imports;
                         pos++, j++) {
                        if (!(g_symbols[g_imports[pos].symbol].state &
                              (SYMBOL_DEFINED | SYMBOL_DEFINE_APPLIED)) &&
                            ((g_symbols[g_imports[pos].symbol].state &
                              SYMBOL_IMPORT_USED) ||
                             g_exclude != LNK_OPTION_ON)) {
                            g_symbol_order[g_listed_symbols] =
                                g_imports[pos].symbol;
                            g_listed_symbols++;
                        }
                    }
                    if (g_listed_symbols) {
#if SHC_VC5
                        path =
                            g_string_table +
                            ((lnk_input *)((unsigned char *)g_inputs + offset))
                                ->name;
#else
                        path = g_string_table + g_inputs[i].name;
#endif
                        if (strcmp(path, saved)) {
                            file_shown = 0;
                            saved = path;
                        }
                        file = input_for_index(g_listing_module);
                        if (last != file) {
                            last = file;
                            module_shown = 0;
                            if (g_inputs[file].kind == INPUT_FILE) {
                                module =
                                    g_string_table + g_inputs[file].unit + 1;
                            } else {
                                module =
                                    g_string_table + g_inputs[file].member + 1;
                            }
                        }
                        sort_symbol_names(g_symbol_order, 0,
                                          g_listed_symbols - 1);
                        if (!g_symbol_lines) {
                            UNDEF_HEADING();
                            g_symbol_lines = 6;
                            file_shown = 0;
                            module_shown = 0;
                        }
                        if (!file_shown) {
                            if (g_symbol_lines > 50) {
                                UNDEF_HEADING();
                                if (mode == LISTING_PRINT) {
                                    g_symbol_lines = 6;
                                }
                                module_shown = 0;
                            }
                            UNDEF_FILE();
                            file_shown = 1;
                            if (mode == LISTING_PRINT) {
                                g_symbol_lines += 4;
                            }
                        }
                        if (!module_shown) {
                            if (g_symbol_lines > 54) {
                                UNDEF_HEADING();
                                UNDEF_FILE();
                                if (mode == LISTING_PRINT) {
                                    g_symbol_lines = 10;
                                }
                            }
                            UNDEF_MODULE();
                            if (mode == LISTING_PRINT) {
                                g_symbol_lines++;
                            }
                            module_shown = 1;
                        }
                        if (g_symbol_lines > 55) {
                            UNDEF_HEADING();
                            UNDEF_FILE();
                            UNDEF_MODULE();
                            if (mode == LISTING_PRINT) {
                                g_symbol_lines = 11;
                            }
                        }
                        UNDEF_UNIT();
                        // Both branches print the columns, as both print the
                        // name below. The originals test mode around each, so
                        // the tests stay.
                        if (mode == LISTING_PRINT) {
                            UNDEF_COLUMNS();
                            g_symbol_lines += 4;
                        } else {
                            UNDEF_COLUMNS();
                        }
                        for (k = 0; k < g_listed_symbols; k++) {
                            if (g_symbol_lines == PAGE_LINES) {
                                UNDEF_HEADING();
                                UNDEF_FILE();
                                UNDEF_MODULE();
                                UNDEF_UNIT();
                                UNDEF_COLUMNS();
                                g_symbol_lines = 15;
                            }
                            name = g_string_table +
                                   g_symbols[g_symbol_order[k]].name + 1;
                            if (g_symbol_modules[g_listing_module].language ==
                                    LANGUAGE_CPP &&
                                !demangle_symbol(name, &text)) {
                                name = text;
                            }
                            switch (g_symbols[g_symbol_order[k]].attributes) {
                            case IMPORT_ENTRY:
                                g_listing_kind = 0;
                                break;
                            case IMPORT_DATA:
                                g_listing_kind = 1;
                                break;
                            default:
                                g_listing_kind = 3;
                            }
                            if (mode == LISTING_PRINT) {
                                UNDEF_NAME();
                            } else {
                                UNDEF_NAME();
                            }
                            if (mode == LISTING_PRINT) {
                                g_symbol_lines++;
                            }
                        }
                    }
                }
            }
            module_shown = 0;
            i++;
#if SHC_VC5
            offset += sizeof(lnk_input);
#endif
        } while (i < g_input_count);
    }
    stock_free(g_symbol_order);
}
