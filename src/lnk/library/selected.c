// The modules a library search selected, added as inputs. load_selected has
// a file of its own because VC4.1 builds R10's original in search.c only
// with names above lnk_tables.h, which move read_library's code too. Without
// them, VC4.1 swaps the base and index registers where it reads the name,
// indexed, date and next of a node in g_library_nodes.
#include "lnk_input.h"
#include "lnk_library.h"
#include "lnk_symbols.h"
#include "lnk_tables.h"
#include "lnk_types.h"

void SHC_CDECL load_selected(void)
{
    int old_count;
    int added;
    int i, j, end, k, last, input, n;

    added = 0;
    old_count = g_input_count;

    for (i = 0; i < LIBRARY_LISTS; i++) {
        for (j = g_library_heads[i]; j != -1; j = g_library_nodes[j].next) {
            last = -1;
            end = g_library_nodes[j].first_module + g_library_nodes[j].modules;
            for (k = g_library_nodes[j].first_module; k < end; k++) {
                if (g_library_modules[g_module_order[k]].flags !=
                    MODULE_SELECTED) {
                    continue;
                }
                input = resize_table(LNK_INPUT_TABLE, 1);
                g_inputs = g_input_table;
                g_inputs[input].kind = INPUT_MODULE;
                g_inputs[input].name = g_library_nodes[j].name;
                g_inputs[input].index = -1;
                if (last != -1) {
                    g_inputs[last].index = input;
                }
                last = input;
                g_inputs[input].member =
                    g_library_modules[g_module_order[k]].name;
                g_inputs[input].position =
                    g_library_modules[g_module_order[k]].block << BLOCK_SHIFT;
                g_inputs[input].exchange = 0;
                g_inputs[input].indexed = g_library_nodes[j].indexed;
                for (n = 0; n < DATE_SIZE; n++) {
                    g_inputs[input].date[n] = g_library_nodes[j].date[n];
                }
                g_library_modules[g_module_order[k]].flags = MODULE_LOADED;
                added++;
            }
        }
    }
    if (added) {
        process_inputs(old_count, added);
    }
}
