// EXCHANGE's replacements, made before the library search. command_exchange
// reads each EXCHANGE file into the inputs. It removes unselected modules from
// the link.
#include "lnk_command.h"
#include "lnk_io.h"
#include "lnk_listing.h"
#include "lnk_symbols.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// report_exchanges's own copy of g_selection_table, apart from g_selections.
extern lnk_selection *g_replacement_selections;

void SHC_CDECL report_exchanges(void)
{
    lnk_exchange *ex;
    lnk_module *mods;
    int j;
#if SHC_VC5
    // R26's original keeps n in memory across the calls below. VC5.0 does so
    // only with volatile.
    volatile int n;
#else
    int n;
#endif
    int k, input, next, replacement, i, old, name, count;

#if !defined(_MSC_VER)
    // next is read only after the pass for j == 0 sets it. The native
    // compiler can't see that, and would warn of an unset value.
    next = -1;
#endif
    g_names = g_string_table;
    g_exchanges = g_exchange_table;
    g_replacement_selections = g_selection_table;
    g_inputs = g_input_table;
    g_modules = g_module_table;
    for (i = 0; i < g_exchange_count; i++) {
        count = g_exchanges[i].count;
        n = count == -1 ? g_inputs[g_exchanges[i].input].module_count : count;
        for (j = 0; j < n; j++) {
            // Without selections, replacement steps along the file's chain.
            // replacement moves to another chain below, so next takes its
            // successor first. VC4.1 builds R10's code only with g_exchanges
            // read through ex, here and for the report below. With g_exchanges
            // itself, the function is 6 bytes longer.
            ex = g_exchanges;
            if (ex[i].count == -1) {
                // VC4.1 builds R10's code only with the module in current and
                // mods. With replacement alone, 608 of the function's 941
                // bytes differ. VC5.0 builds R26's code from either.
                int current;
                if (j == 0) {
                    current = g_inputs[ex[i].input].first_module;
                } else {
                    current = next;
                }
                mods = &g_modules[current];
                replacement = current;
                name = mods->name;
                next = mods->next;
            } else {
                name = g_replacement_selections[ex[i].first + j].name;
                replacement = g_replacement_selections[ex[i].first + j].module;
            }
            if (g_modules[replacement].state) {
                continue;
            }
            old = find_module(name);
            if (old == -1) {
                g_names = g_string_table;
                report_error(LNK_CANNOT_REPLACE, g_names + name + 1, 0, 0);
                // Both originals store the immediate 0xFFFF here and twice
                // below, for the modules left at the end. With state = -1,
                // VC5.0 stores -1 from a register at all three. VC4.1 does so
                // only in the while loop at the end.
                *(unsigned short *)&g_modules[replacement].state = 0xffff;
                remove_module_symbols(replacement);
                remove_module_references(replacement);
            } else if (old == replacement) {
                g_names = g_string_table;
                report_error(LNK_CANNOT_REPLACE, g_names + name + 1, 0, 0);
            } else {
                input = input_for_module(old);
                k = g_inputs[input].first_module;
                if (old == k) {
                    g_inputs[input].first_module = replacement;
                } else {
                    while (old != g_modules[k].next) {
                        k = g_modules[k].next;
                    }
                    g_modules[k].next = replacement;
                }
                input = g_exchanges[i].input;
                k = g_inputs[input].first_module;
                if (replacement == k) {
                    g_inputs[input].first_module = g_modules[replacement].next;
                } else {
                    while (replacement != g_modules[k].next) {
                        k = g_modules[k].next;
                    }
                    g_modules[k].next = g_modules[replacement].next;
                }
                g_modules[replacement].next = g_modules[old].next;
                g_modules[old].state = -1;
                remove_module_references(old);
                remove_module_symbols(old);
                g_names = g_string_table;
                ex = g_exchanges;
                report_error(LNK_REPLACED, g_names + name + 1,
                             g_names + name + 1,
                             g_names + g_inputs[ex[i].input].name);
            }
        }
        // The modules still in the file's chain leave the link, and the
        // chain is emptied.
        if (g_inputs[g_exchanges[i].input].first_module != -1) {
            k = g_inputs[g_exchanges[i].input].first_module;
            while (g_modules[k].next != -1) {
                *(unsigned short *)&g_modules[k].state = 0xffff;
                k = g_modules[k].next;
            }
            *(unsigned short *)&g_modules[k].state = 0xffff;
            g_inputs[g_exchanges[i].input].first_module = -1;
        }
    }
}

int SHC_CDECL find_module(int name)
{
    int input, module, len;
    int p, q;

    g_inputs = g_input_table;
    g_modules = g_module_table;
    for (input = 0; input < g_input_count; input++) {
        if (g_inputs[input].exchange) {
            continue;
        }
        module = g_inputs[input].first_module;
        do {
            if (g_modules[module].state == 0) {
                p = g_modules[module].name;
                q = name;
                g_names = g_string_table;
                if (g_names[p] == g_names[q]) {
                    len = (unsigned char)g_names[p];
                    while (len > 0 && g_names[++p] == g_names[++q]) {
                        len--;
                    }
                    if (len == 0) {
                        return module;
                    }
                }
            }
            module = g_modules[module].next;
        } while (module != -1);
    }
    return -1;
}
