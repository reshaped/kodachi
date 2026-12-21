// A module taken out of the link: its definitions, which the next ones in
// their names' chains take over, and the references only it made.
#include "lnk_library.h"
#include "lnk_symbols.h"
#include "lnk_tables.h"

void SHC_CDECL remove_module_symbols(int module)
{
    int *at;
    unsigned short state;
    int j, index, k, symbol, next, i, pos, prev;

    g_symbol_modules = g_module_table;
    pos = g_symbol_modules[module].first_export;
    // The originals count i and k in full ints and compare their low halves.
    // From plain ints, VC4.1 and VC5.0 widen the module's count and compare all
    // 32 bits. From unsigned shorts, VC4.1 counts in 16 bits too.
    for (i = 0; (unsigned short)i < g_symbol_modules[module].exports;
         i++, pos++) {
        symbol = g_exports[pos];
        if (g_symbols[symbol].module == module) {
            g_symbols[symbol].state &= ~(SYMBOL_DEFINED | SYMBOL_HAS_VALUE);
            next = g_symbols[symbol].first;
            if (next == -1) {
                continue;
            }
            g_symbols[next].state |= SYMBOL_DEFINED;
            g_symbols[next].name = g_symbols[symbol].name;
            state = g_symbols[symbol].state;
            if (state & SYMBOL_REFERENCED) {
                g_symbols[symbol].state = state & ~SYMBOL_REFERENCED;
                g_symbols[next].state |= SYMBOL_REFERENCED;
                g_symbols[next].attributes = g_symbols[symbol].attributes;
            }
            for (j = 0; j < g_module_count; j++) {
                if (!g_symbol_modules[j].state) {
                    index = g_symbol_modules[j].first_export;
                    for (k = 0; (unsigned short)k < g_symbol_modules[j].exports;
                         k++, index++) {
                        at = &g_exports[index];
                        if (*at == symbol) {
                            *at = next;
                        }
                    }
                    index = g_symbol_modules[j].first_import;
                    for (k = 0; (unsigned short)k < g_symbol_modules[j].imports;
                         k++, index++) {
                        at = &g_imports[index].symbol;
                        if (*at == symbol) {
                            *at = next;
                        }
                    }
                }
            }
        } else {
            // The chain's first entry, symbol, belongs to another module. So
            // the loop's first pass sets prev before an unlink reads it. The
            // native compiler can't see that, and would warn of an unset
            // value.
#if !defined(_MSC_VER)
            prev = symbol;
#endif
            while (symbol != -1) {
                if (g_symbols[symbol].module == module) {
                    g_symbols[prev].first = g_symbols[symbol].first;
                }
                prev = symbol;
                symbol = g_symbols[symbol].first;
            }
        }
    }
}

void SHC_CDECL remove_module_references(int module)
{
    int j, k, index, symbol, found, i, pos;

    g_symbol_modules = g_module_table;
    pos = g_symbol_modules[module].first_import;
    // i and k are compared as in remove_module_symbols.
    for (i = 0; (unsigned short)i < g_symbol_modules[module].imports;
         i++, pos++) {
        symbol = g_imports[pos].symbol;
        found = 0;
        for (j = 0; j < g_module_count; j++) {
            if (!g_symbol_modules[j].state) {
                index = g_symbol_modules[j].first_import;
                for (k = 0; (unsigned short)k < g_symbol_modules[j].imports;
                     k++, index++) {
                    if (g_imports[index].symbol == symbol) {
                        found = 1;
                        break;
                    }
                }
                if (found == 1) {
                    break;
                }
            }
        }
        if (!found) {
            g_symbols[symbol].state &= ~SYMBOL_REFERENCED;
        }
    }
}
