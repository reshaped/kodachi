// The DEFINE subcommand's symbols: each one defined once the library search
// is done, and those it could not define reported.
#include "lnk_command.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_symbols.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"

int SHC_CDECL resolve_definitions(void)
{
    int count, i, symbol, target;

    g_definitions = g_definition_table;
    count = g_definition_count;
    for (i = 0; i < count; i++) {
        symbol = defined_symbol(g_string_table + g_definitions[i].name);
        if (symbol != -1 && (g_symbols[symbol].state & SYMBOL_REFERENCED) &&
            g_exclude == LNK_OPTION_ON &&
            !(g_symbols[symbol].state & SYMBOL_IMPORT_USED)) {
            g_definitions[i].resolved = DEFINE_EXCLUDED;
            continue;
        }
        if (g_definitions[i].kind == DEFINITION_SYMBOL) {
            target = defined_symbol(g_string_table + g_definitions[i].target);
            if (target != -1 && (g_symbols[target].state & SYMBOL_DEFINED)) {
                g_definitions[i].index = target;
            } else {
                g_definitions[i].resolved = DEFINE_NO_TARGET;
                continue;
            }
        } else if (!g_banked_address) {
            if (g_definitions[i].kind == DEFINITION_BANK) {
                report_error(LNK_PAGE_WITHOUT_PAGES, 0, 0, 0);
                symbol_error(LNK_CANNOT_DEFINE,
                             g_string_table + g_definitions[i].name + 1, 0, 0,
                             g_definitions[i].special);
                return LNK_FAILURE_REPORTED;
            }
            if (g_address_width != 32 &&
                (unsigned int)g_definitions[i].offset >
                    g_address_limits[g_address_width >> 3]) {
                report_error(LNK_ADDRESS_OVERFLOW, 0, 0, 0);
                symbol_error(LNK_CANNOT_DEFINE,
                             g_string_table + g_definitions[i].name + 1, 0, 0,
                             g_definitions[i].special);
                return LNK_FAILURE_REPORTED;
            }
        } else if ((unsigned int)g_definitions[i].offset >
                   g_address_limits[2]) {
            report_error(LNK_ADDRESS_OVERFLOW, 0, 0, 0);
            symbol_error(LNK_CANNOT_DEFINE,
                         g_string_table + g_definitions[i].name + 1, 0, 0,
                         g_definitions[i].special);
            return LNK_FAILURE_REPORTED;
        }
        if (symbol != -1 && (g_symbols[symbol].state & SYMBOL_REFERENCED)) {
            if (!(g_symbols[symbol].state &
                  (SYMBOL_DEFINED | SYMBOL_DEFINE_APPLIED))) {
                g_symbols[symbol].definition = (unsigned short)i;
                g_symbols[symbol].state |= SYMBOL_DEFINE_APPLIED;
                g_definitions[i].resolved = DEFINE_APPLIED;
            } else if (g_symbols[symbol].state & SYMBOL_DEFINED) {
                symbol_error(LNK_REDEFINED_SYMBOL,
                             g_string_table + g_definitions[i].name + 1, 0, 0,
                             g_definitions[i].special);
                g_definitions[i].resolved = DEFINE_REDEFINED;
            } else {
                g_definitions[i].resolved = DEFINE_UNUSED;
            }
        } else {
            g_definitions[i].resolved = DEFINE_UNUSED;
        }
    }
    return 0;
}

void SHC_CDECL report_definitions(void)
{
    int i, end;

    end = g_definition_count;
    g_definitions = g_definition_table;
    for (i = 0; i < end; i++) {
        switch (g_definitions[i].resolved) {
        case DEFINE_APPLIED:
        case DEFINE_REDEFINED:
        case DEFINE_EXCLUDED:
            break;
        default:
            symbol_error(LNK_CANNOT_DEFINE,
                         g_string_table + g_definitions[i].name + 1, 0, 0,
                         g_definitions[i].special);
        }
    }
}
