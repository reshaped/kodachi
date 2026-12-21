// The libraries a search may take modules from. open_libraries reads each
// LIBRARY path, then each HLNK_LIBRARYn file. read_library reads one library's
// modules and symbol entries into the tables. sort_modules orders a library's
// modules by their place in the file.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_symbols.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// HLNK_LIBRARY1 to HLNK_LIBRARY3 may each name a library. VARIABLE_DIGIT
// indexes the digit in g_library_variable.
#define LIBRARY_VARIABLES 3
#define VARIABLE_DIGIT 12

void SHC_CDECL sort_modules(int first, int last)
{
    int gap = last - first;
    int changed, i, left, right;
    int next;

    if (gap > 1) {
        gap >>= 1;
    }
    while (gap >= 1) {
        int limit = last - gap;
        do {
            changed = 0;
            for (i = first; i <= limit; i++) {
                next = i + gap;
                right = g_module_order[next];
                if (g_library_modules[g_module_order[i]].block >
                    g_library_modules[right].block) {
                    left = g_module_order[i];
                    g_module_order[i] = right;
                    g_module_order[next] = left;
                    changed = 1;
                }
            }
        } while (changed);
        gap >>= 1;
    }
}

// Node's entry in g_library_nodes, found afresh at each use. VC4.1 builds
// R10's read_library only from a byte offset computed once. From the index,
// it swaps the base and index registers of each address in the node.
#if SHC_VC4
#define LIBRARY_NODE                                                           \
    ((lnk_library_node *)((char *)g_library_nodes + displacement))
#else
#define LIBRARY_NODE (&g_library_nodes[node])
#endif

int SHC_CDECL read_library(int requested, int node, int *indexed)
{
    int ordinal;
#if SHC_VC4
    unsigned long displacement = node * sizeof(lnk_library_node);
#endif
    int type, i, j, index, first, sym, error, record, k;
    int number;
    int len;
    unsigned char *p;
    int modules, symbols;
    const char *path = g_string_table + LIBRARY_NODE->name;

    g_record_file = stock_fopen(path, g_elf_read_mode);
    if (!g_record_file) {
        return LNK_CANNOT_OPEN;
    }
    g_library_pos = 0;
    g_library_end = 0;
    error = library_header(&p);
    if (error) {
        return error;
    }
    type = p[0] & (LIBRARY_REFUSED | LIBRARY_LIST_1);
    if (type & LIBRARY_REFUSED) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
    // Both originals shift the flags as a signed byte, with MOVSX and SAR.
    // VC4.1 and VC5.0 do so only from the cast.
    *indexed = ((signed char)p[0] >> LIBRARY_INDEXED_BIT) & 1;
    for (i = 0; i < DATE_SIZE; ++i) {
        LIBRARY_NODE->date[i] = (char)g_library_date[i];
    }
    modules = (p[LIBRARY_MODULES_OFFSET] << 8) + p[LIBRARY_MODULES_OFFSET + 1];
    if (!modules) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
    LIBRARY_NODE->modules = (unsigned short)modules;
    symbols = (p[LIBRARY_SYMBOLS_OFFSET] << 8) + p[LIBRARY_SYMBOLS_OFFSET + 1];
    LIBRARY_NODE->symbols = (unsigned short)symbols;
    record = (p[LIBRARY_SYMBOL_BLOCK_OFFSET] << 8) +
             p[LIBRARY_SYMBOL_BLOCK_OFFSET + 1];
    LIBRARY_NODE->record = (unsigned short)record;

    first = index = resize_table(LNK_LIBRARY_MODULE_TABLE, modules);
    g_library_modules = g_library_module_table;
    resize_table(LNK_MODULE_ORDER_TABLE, modules);
    g_module_order = g_module_order_table;
    stock_fseek(g_record_file, MODULE_ENTRIES_OFFSET, FILE_START);
    for (i = 0; i < modules; ++i, ++index) {
        error = library_module(&p);
        if (error) {
            return error;
        }
        number = (p[MODULE_ENTRY_BLOCK_OFFSET] << 8) +
                 p[MODULE_ENTRY_BLOCK_OFFSET + 1];
        g_library_modules[index].block = (unsigned short)number;
        if (p[MODULE_ENTRY_NAME_OFFSET] > NAME_LIMIT) {
            len = NAME_LIMIT;
        } else {
            len = p[MODULE_ENTRY_NAME_OFFSET];
        }
        g_library_name[0] = (char)len;
        for (j = 1, k = MODULE_ENTRY_NAME_OFFSET + 1; len >= j; ++j, ++k) {
            g_library_name[j] = (char)p[k];
        }
        g_library_name[j] = 0;
        g_library_modules[index].name = store_string(g_library_name);
        g_library_modules[index].flags = 0;
        g_module_order[index] = index;
    }
    if (g_library_pos != g_library_end) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
    sort_modules(first, index - 1);
    LIBRARY_NODE->first_module = first;

    if (symbols) {
        index = resize_table(LNK_LIBRARY_ENTRY_TABLE, symbols);
        g_library_entries = g_library_entry_table;
        stock_fseek(g_record_file, LIBRARY_NODE->record << BLOCK_SHIFT,
                    FILE_START);
        LIBRARY_NODE->first_symbol = index;
        for (ordinal = 0; ordinal < symbols; ++ordinal, ++index) {
            error = library_symbol(&p);
            if (error) {
                return error;
            }
            number = (p[0] << 8) + p[1];
            // Both originals store number and then add first to it in memory.
            // VC4.1 and VC5.0 do so only from two statements. From one, the
            // function is 10 bytes shorter in R10 and 4 in R26.
            g_library_entries[index].module = (unsigned short)number;
            g_library_entries[index].module += (unsigned short)first;
            if (p[SYMBOL_ENTRY_NAME_OFFSET] > NAME_LIMIT) {
                len = NAME_LIMIT;
            } else {
                len = p[SYMBOL_ENTRY_NAME_OFFSET];
            }
            g_library_name[0] = (char)len;
            for (j = 1, k = SYMBOL_ENTRY_NAME_OFFSET + 1; j <= len; ++j, ++k) {
                g_library_name[j] = (char)p[k];
            }
            g_library_name[j] = 0;
            sym = defined_symbol(g_library_name);
            if (sym != -1) {
                g_library_entries[index].name = g_symbols[sym].name;
            } else {
                g_library_entries[index].name = store_string(g_library_name);
            }
        }
        if (g_library_pos != g_library_end) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
    } else {
        LIBRARY_NODE->first_symbol = -1;
    }
    if (stock_fclose(g_record_file) == -1) {
        return LNK_CANNOT_CLOSE;
    }
    LIBRARY_NODE->next = -1;
    if (!requested) {
        *g_library_tails[2] = node;
        g_library_tails[2] = &LIBRARY_NODE->next;
        return 0;
    }
    if (!type) {
        *g_library_tails[0] = node;
        g_library_tails[0] = &LIBRARY_NODE->next;
    } else {
        *g_library_tails[1] = node;
        g_library_tails[1] = &LIBRARY_NODE->next;
    }
    return 0;
}

#undef LIBRARY_NODE

int SHC_CDECL open_libraries(void)
{
    int node, i, count, first, indexed, error;
    const char *path;

    if (g_library_mode == LNK_OPTION_ON) {
        for (i = 0; i < 2; ++i) {
            g_library_tails[i] = &g_library_heads[i];
        }
        count = g_library_count;
        g_libraries = g_library_table;
        node = resize_table(LNK_LIBRARY_NODE_TABLE, count);
        g_library_nodes = g_library_node_table;
        for (i = 0; i < count; ++i, ++node) {
            g_library_nodes[node].name = g_libraries[i];
            error = read_library(1, node, &indexed);
            if (error) {
                report_error(error, g_string_table + g_libraries[i], 0, 0);
                return LNK_FAILURE_REPORTED;
            }
            g_library_nodes[node].indexed = indexed;
        }
    }
    g_library_tails[2] = &g_library_heads[2];
    node = resize_table(LNK_LIBRARY_NODE_TABLE, LIBRARY_VARIABLES);
    first = node;
    g_library_nodes = g_library_node_table;
    for (i = 0; i < LIBRARY_VARIABLES; ++i) {
        g_library_variable[VARIABLE_DIGIT] = (char)('1' + i);
        path = stock_getenv(g_library_variable);
        if (path) {
            g_library_nodes[node].name = store_string(path);
            error = read_library(0, node, &indexed);
            if (error == LNK_CANNOT_OPEN) {
                break;
            }
            if (error) {
                report_error(error, g_library_variable, 0, 0);
                return LNK_FAILURE_REPORTED;
            }
            g_library_nodes[node].indexed = indexed;
            ++node;
        }
    }
    resize_table(LNK_LIBRARY_NODE_TABLE, node - first - LIBRARY_VARIABLES);
    return 0;
}
