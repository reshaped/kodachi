// The library search, which follows the link's undefined references into its
// libraries, and the reports of duplicate and undefined symbols and of
// edits.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_demangle.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_symbols.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"

void SHC_CDECL collect_references(void)
{
    int i, flags;

    for (i = 0; i < g_symbol_count; i++) {
        flags = g_symbols[i].state;
        if ((flags & SYMBOL_REFERENCED) &&
            !(flags & (SYMBOL_DEFINED | SYMBOL_SEARCHED))) {
            if (g_exclude != LNK_OPTION_ON || (flags & SYMBOL_IMPORT_USED)) {
                append_ref(i);
            }
        }
    }
}

void SHC_CDECL mark_imports(void)
{
    int i, j, pos, found;
    unsigned int k;

    g_symbol_modules = g_module_table;
    for (i = 0; i < g_symbol_count; i++) {
        if ((g_symbols[i].state & SYMBOL_REFERENCED) &&
            !(g_symbols[i].state & SYMBOL_DEFINED)) {
            g_symbols[i].state &= ~SYMBOL_IMPORT_USED;
            found = 0;
            for (j = 0; j < g_module_count; j++) {
                if (!g_symbol_modules[j].state) {
                    pos = g_symbol_modules[j].first_import;
                    // k is compared as in remove_module_symbols.
                    for (k = 0; (unsigned short)k < g_symbol_modules[j].imports;
                         ++k, ++pos) {
                        if (g_imports[pos].symbol == i) {
                            if (g_imports[pos].used == 1) {
                                found = 1;
                                g_symbols[i].state |= SYMBOL_IMPORT_USED;
                            }
                            break;
                        }
                    }
                    if (found == 1) {
                        break;
                    }
                }
            }
        }
    }
}

void SHC_CDECL check_duplicates(void)
{
    int i, j, k, pos, index, count, end;

    if (g_symbol_count == 0) {
        return;
    }
    g_symbol_modules = g_module_table;
    g_inputs = g_input_table;
    end = g_input_count;
    for (i = 0; i < end; i++) {
        for (j = g_inputs[i].first_module; j != -1;
             j = g_symbol_modules[j].next) {
            if (g_symbol_modules[j].state) {
                continue;
            }
            count = g_symbol_modules[j].exports;
            if (!count) {
                continue;
            }
            pos = g_symbol_modules[j].first_export;
            for (k = 0; k < count; k++, pos++) {
                index = g_exports[pos];
                if ((g_symbols[index].state & SYMBOL_DEFINED) &&
                    g_symbols[index].first != -1) {
                    if (g_symbols[index].state & SYMBOL_EXPORT_SEEN) {
                        symbol_error(LNK_DUPLICATE_SYMBOL,
                                     g_string_table + g_symbols[index].name + 1,
                                     0, 0, g_symbol_modules[j].language);
                    } else {
                        g_symbols[index].state |= SYMBOL_EXPORT_SEEN;
                    }
                }
            }
        }
    }
}

int SHC_CDECL library_lookup(const char *name)
{
    int i, j, first, last, mid, cmp;

    for (i = 0; i < LIBRARY_LISTS; i++) {
        for (j = g_library_heads[i]; j != -1; j = g_library_nodes[j].next) {
            first = g_library_nodes[j].first_symbol;
            last = first + g_library_nodes[j].symbols - 1;
            while (first <= last) {
                mid = (first + last) >> 1;
                cmp = strcmp(name,
                             g_string_table + g_library_entries[mid].name + 1);
                if (cmp > 0) {
                    first = mid + 1;
                } else if (!cmp) {
                    return mid;
                } else {
                    last = mid - 1;
                }
            }
        }
    }
    return -1;
}

void SHC_CDECL select_modules(void)
{
#if SHC_VC4
    // VC4.1 builds R10's module index only from an unsigned short, in EDX.
    // An int makes it use ECX. VC5.0 builds R26's only from an int, which it
    // loads by clearing EAX and then loading AX. A short makes it load AX and
    // then mask EAX with 0xFFFF.
    int i, entry;
    unsigned short module;
#else
    int i, entry, module;
#endif

    for (i = g_ref_head; i != -1; i = g_refs[i].next) {
        char *name = g_string_table + g_symbols[g_refs[i].index].name + 1;
        entry = library_lookup(name);
        if (entry != -1) {
            module = g_library_entries[entry].module;
            if (g_library_modules[module].flags != MODULE_LOADED) {
                g_library_modules[module].flags |= MODULE_SELECTED;
                continue;
            }
        }
        g_symbols[g_refs[i].index].state |= SYMBOL_SEARCHED;
    }
    g_ref_head = -1;
    resize_table(LNK_REF_TABLE, -g_ref_count);
}

void SHC_CDECL search_libraries(void)
{
    g_libraries_open = 0;
    if (g_exclude == LNK_OPTION_ON) {
        mark_imports();
    }
    collect_references();
    while (g_ref_head != -1 && g_library_mode != LNK_OPTION_OFF) {
        if (!g_libraries_open) {
            if (open_libraries() == LNK_FAILURE_REPORTED) {
                fatal_exit();
            }
            g_libraries_open = 1;
        }
        select_modules();
        load_selected();
        if (g_exclude == LNK_OPTION_ON) {
            mark_imports();
        }
        collect_references();
    }
    if (g_definition_count && resolve_definitions() == LNK_FAILURE_REPORTED) {
        fatal_exit();
    }
}

void SHC_CDECL report_imports(void)
{
    int i, j, k, pos, count, end;
    const char *result;

    if (g_symbol_count == 0) {
        return;
    }
    g_symbol_modules = g_module_table;
    g_inputs = g_input_table;
    end = g_input_count;
    for (i = 0; i < end; i++) {
        for (j = g_inputs[i].first_module; j != -1;
             j = g_symbol_modules[j].next) {
            if (g_symbol_modules[j].state) {
                continue;
            }
            count = g_symbol_modules[j].imports;
            if (!count) {
                continue;
            }
            pos = g_symbol_modules[j].first_import;
            for (k = 0; k < count; k++, pos++) {
                if (g_symbols[g_imports[pos].symbol].state &
                    (SYMBOL_DEFINED | SYMBOL_DEFINE_APPLIED)) {
                    continue;
                }
                if (g_exclude == LNK_OPTION_ON &&
                    !(g_symbols[g_imports[pos].symbol].state &
                      SYMBOL_IMPORT_USED)) {
                    continue;
                }
                if (MODULE_LANGUAGE(g_symbol_modules[j]) == LANGUAGE_CPP) {
                    if (!demangle_symbol(
                            g_string_table +
                                g_symbols[g_imports[pos].symbol].name + 1,
                            &result)) {
                        report_error(LNK_UNDEFINED_SYMBOL,
                                     g_string_table + g_symbol_modules[j].name +
                                         1,
                                     result, 0);
                    } else {
                        report_error(
                            LNK_UNDEFINED_SYMBOL,
                            g_string_table + g_symbol_modules[j].name + 1,
                            g_string_table +
                                g_symbols[g_imports[pos].symbol].name + 1,
                            0);
                    }
                } else {
                    report_error(LNK_UNDEFINED_SYMBOL,
                                 g_string_table + g_symbol_modules[j].name + 1,
                                 g_string_table +
                                     g_symbols[g_imports[pos].symbol].name + 1,
                                 0);
                }
                g_unresolved = 1;
            }
        }
    }
}

void SHC_CDECL report_edits(void)
{
    int i, module, j;
    const char *name, *other;

    g_edits = g_edit_table;
    g_symbol_modules = g_module_table;
    g_edit_matches = g_edit_match_table;
    for (i = 0; i < g_edit_count; i++) {
        if (g_edits[i].selector == SELECT_UNIT) {
            name = g_string_table + g_edits[i].name + 1;
        } else {
            name = g_string_table + g_edits[i].qualifier + 1;
        }
        if (g_edits[i].operation == EDIT_RENAME) {
            if (g_edits[i].resolved) {
                other = g_string_table + g_edits[i].replacement + 1;
                // j is compared as in remove_module_symbols, here and below.
                for (j = 0; (unsigned short)j < g_edits[i].resolved; j++) {
                    module = g_edit_matches[g_edits[i].index].index;
                    symbol_pair_error(LNK_RENAMED, name, other, 0,
                                      g_symbol_modules[module].language);
                }
            } else {
                symbol_error(LNK_CANNOT_RENAME, name, 0, 0, 1);
            }
        } else {
            if (g_edits[i].resolved) {
                for (j = 0; (unsigned short)j < g_edits[i].resolved; j++) {
                    module = g_edit_matches[g_edits[i].index].index;
                    symbol_error(LNK_DELETED, name, 0, 0,
                                 g_symbol_modules[module].language);
                }
            } else {
                symbol_error(LNK_CANNOT_DELETE, name, 0, 0, 1);
            }
        }
    }
}
