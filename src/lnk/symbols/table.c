// The symbol table, its names hashed into g_symbol_buckets, and the list of
// references for the library search.
#include "lnk_crt.h"
#include "lnk_symbols.h"
#include "lnk_tables.h"

// A bucket's chain holds each name's first entry, and first leads from it to
// the name's later entries.
int SHC_CDECL defined_symbol(const char *name)
{
    int i;

    for (i = g_symbol_buckets[symbol_hash(name + 1)]; i != -1;
         i = g_symbols[i].next) {
        if (!strcmp(g_string_table + g_symbols[i].name, name)) {
            for (; i != -1; i = g_symbols[i].first) {
                if (g_symbols[i].state & (SYMBOL_DEFINED | SYMBOL_REFERENCED)) {
                    return i;
                }
            }
            return -1;
        }
    }
    return -1;
}

int SHC_CDECL symbol_hash(const char *name)
{
    unsigned int value = 0;

    while (*name) {
        value += (signed char)*name++;
        value += value;
    }
    return value % SYMBOL_BUCKETS;
}

void SHC_CDECL append_ref(int index)
{
    g_new_ref = resize_table(LNK_REF_TABLE, 1);
    g_refs = g_ref_table;
    if (g_ref_head == -1) {
        g_ref_head = g_new_ref;
    } else {
        g_refs[g_new_ref - 1].next = g_new_ref;
    }
    g_refs[g_new_ref].index = index;
    g_refs[g_new_ref].next = -1;
}

// The bucket hashes the text after the length byte, and the compare starts
// at the length byte.
int SHC_CDECL find_symbol(const char *name)
{
    int bucket, prev, i;

    bucket = symbol_hash(name + 1);
    i = g_symbol_buckets[bucket];
    for (prev = -1; i != -1; i = g_symbols[i].next) {
        if (!strcmp(g_string_table + g_symbols[i].name, name)) {
            return i;
        }
        prev = i;
    }
    g_new_symbol = resize_table(LNK_SYMBOL_TABLE, 1);
    g_symbols = g_symbol_table;
    g_new_symbol = resize_table(LNK_SYMBOL_AUX_TABLE, 1);
    g_symbol_aux = g_symbol_aux_table;
    if (prev == -1) {
        g_symbol_buckets[bucket] = g_new_symbol;
    } else {
        g_symbols[prev].next = g_new_symbol;
    }
    g_symbols[g_new_symbol].state = 0;
    g_symbols[g_new_symbol].next = -1;
    g_symbols[g_new_symbol].first = -1;
    return -1;
}

// Names compare with strcmp, from the byte after their length. Each gap,
// from half the span down to 1 by halves, takes passes until one swaps
// nothing.
void SHC_CDECL sort_symbol_names(int *order, int first, int last)
{
    int gap = last - first;
    int i, limit, changed, left, other;

    if (gap > 1) {
        gap >>= 1;
    }
    while (gap >= 1) {
        limit = last - gap;
        do {
            changed = 0;
            for (i = first; i <= limit; i++) {
                other = gap + i;
                if (strcmp(g_string_table + g_symbols[order[i]].name + 1,
                           g_string_table + g_symbols[order[other]].name + 1) >
                    0) {
                    left = order[i];
                    order[i] = order[other];
                    order[other] = left;
                    changed = 1;
                }
            }
        } while (changed);
        gap >>= 1;
    }
}
