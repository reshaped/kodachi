// The DELETE and RENAME edits, matched against modules, exports and imports as
// each input is read.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_library.h"
#include "lnk_symbols.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// Record module index as a match of edit, and count it in resolved. Its entry
// goes at the end of edit's chain in g_edit_match_table. resize_table can move
// that table, so the chain is walked only after it.
static SHC_INLINE void append_module_edit(int index, lnk_edit *edit)
{
    lnk_edit_match *match;
    int pos, slot;

    ++edit->resolved;
    pos = resize_table(LNK_EDIT_MATCH_TABLE, 1);
    if (edit->index == -1) {
        edit->index = pos;
    } else {
        // pos names the new entry, then walks the chain, then names the entry
        // again. VC5.0 builds R26's rename_module and delete_module only from
        // this use of pos. With slot for the entry throughout, they are 10 and
        // 7 bytes shorter.
        slot = pos;
        pos = edit->index;
        while (pos != -1) {
            match = &g_edit_match_table[pos];
            pos = match->next;
        }
        match->next = slot;
        pos = slot;
    }
    match = &g_edit_match_table[pos];
    match->index = index;
    match->next = -1;
}

void SHC_CDECL rename_module(int index, lnk_edit *edit)
{
    const char *edit_name, *module_name;
    lnk_module *module = &g_module_table[index];

    edit_name = g_string_table + edit->name;
    module_name = g_string_table + module->name;
    if (!compare_names(edit_name, module_name)) {
        module->name = edit->replacement;
        append_module_edit(index, edit);
    }
}

int SHC_CDECL delete_module(int index, lnk_edit *edit)
{
    const char *edit_name, *module_name;
    lnk_module *module = &g_module_table[index];

    edit_name = g_string_table + edit->name;
    module_name = g_string_table + module->name;
    if (!compare_names(edit_name, module_name)) {
        append_module_edit(index, edit);
        return -1;
    }
    return 0;
}

int SHC_CDECL duplicate_module(int index)
{
    lnk_module *module;
    lnk_input *input;
    int total, count, i, first, j;
    char *name, *other;

    module = &g_module_table[index];
    name = g_string_table + module->name;
    total = g_input_count;
    input = g_input_table;
    for (i = 0; i < total; ++i, ++input) {
        if (!input->exchange) {
            count = input->module_count;
            first = input->first_module;
            module = &g_module_table[first];
            for (j = 0; j < count; ++j, ++module, ++first) {
                if (first >= index) {
                    break;
                }
                if (!module->state) {
                    other = g_string_table + module->name;
                    if (!compare_names(name, other)) {
                        name = g_string_table + g_rof_input->name;
                        report_error(LNK_DUPLICATE_UNIT, other + 1, name, 0);
                        return -1;
                    }
                }
            }
            if (first >= index) {
                break;
            }
        }
    }
    return 0;
}

int SHC_CDECL match_deletion(int index, char *name, int edit)
{
    int pos, last;
    int result = 0;

    if (!strcmp(g_edit_name, g_string_table + g_edits[edit].name) &&
        !strcmp(name, g_string_table + g_edits[edit].qualifier)) {
        g_edits[edit].resolved = 1;
        pos = resize_table(LNK_EDIT_MATCH_TABLE, 1);
        g_edit_matches = g_edit_match_table;
        last = g_edits[edit].index;
        if (last == -1) {
            g_edits[edit].index = pos;
        } else {
            // An edit with matches never comes here. This arm would store the
            // new match's position in the last match's index, where its next
            // belongs.
            while (g_edit_matches[last].next != -1) {
                last = g_edit_matches[last].next;
            }
            g_edit_matches[last].index = pos;
        }
        g_edit_matches[pos].index = index;
        g_edit_matches[pos].next = -1;
        result = -1;
    }
    return result;
}

char *SHC_CDECL match_rename(int index, char *name, int edit)
{
    int last, pos;

    if (!strcmp(g_edit_name, g_string_table + g_edits[edit].name) &&
        !strcmp(g_string_table + g_edits[edit].qualifier, name)) {
        g_edits[edit].resolved = 1;
        pos = resize_table(LNK_EDIT_MATCH_TABLE, 1);
        g_edit_matches = g_edit_match_table;
        last = g_edits[edit].index;
        if (last == -1) {
            g_edits[edit].index = pos;
        } else {
            while (g_edit_matches[last].next != -1) {
                last = g_edit_matches[last].next;
            }
            g_edit_matches[last].index = pos;
        }
        g_edit_matches[pos].index = index;
        g_edit_matches[pos].next = -1;
        return g_string_table + g_edits[edit].replacement;
    }
    return name;
}

int SHC_CDECL apply_export_edits(int module, char *name, char **out)
{
    int end, i, j;
#if SHC_VC5
    int result;
#endif

    g_edits = g_edit_table;
    end = g_edit_count;
    *out = name;
    for (i = g_saved_edit_count; i < end; i++) {
        g_edit_name = g_string_table + g_symbol_modules[module].name;
        for (j = g_edit_count - 1; j > i; j--) {
            if (g_edits[j].operation == EDIT_RENAME &&
                g_edits[j].selector == SELECT_UNIT &&
                g_edits[j].resolved == 1 &&
                !strcmp(g_edit_name, g_string_table + g_edits[j].replacement)) {
                g_edit_name = g_string_table + g_edits[j].name;
            }
        }
        if (!g_edits[i].resolved && g_edits[i].selector == SELECT_EXPORT) {
            if (g_edits[i].operation == EDIT_RENAME) {
                *out = match_rename(module, *out, i);
#if SHC_VC5
                // VC5.0 builds R26's code only with match_deletion's status
                // stored in result, which nothing reads. Without the store,
                // it holds out in EDX, where R26 has EDI.
            } else if ((result = match_deletion(module, *out, i)) == -1) {
#else
            } else if (match_deletion(module, *out, i) == -1) {
#endif
                g_symbol_modules[module].exports--;
                return -1;
            }
        }
    }
    return 0;
}

char *SHC_CDECL apply_import_edits(int module, char *name)
{
    int i, j, last;
    unsigned int pos;
    char *result;

    g_edits = g_edit_table;
    result = name;
    for (i = g_saved_edit_count; i < g_edit_count; i++) {
        g_edit_name = g_string_table + g_symbol_modules[module].name;
        for (j = g_edit_count - 1; j > i; j--) {
            if (g_edits[j].operation == EDIT_RENAME &&
                g_edits[j].selector == SELECT_UNIT &&
                g_edits[j].resolved == 1 &&
                !strcmp(g_edit_name, g_string_table + g_edits[j].replacement)) {
                g_edit_name = g_string_table + g_edits[j].name;
            }
        }
        if (g_edits[i].operation == EDIT_RENAME &&
            g_edits[i].selector == SELECT_IMPORT && !g_edits[i].resolved) {
            if (!strcmp(g_edit_name, g_string_table + g_edits[i].name) &&
                !strcmp(g_string_table + g_edits[i].qualifier, result)) {
                g_edits[i].resolved = 1;
                pos = resize_table(LNK_EDIT_MATCH_TABLE, 1);
                g_edit_matches = g_edit_match_table;
                last = g_edits[i].index;
                if (last == -1) {
                    g_edits[i].index = pos;
                } else {
                    while (g_edit_matches[last].next != -1) {
                        last = g_edit_matches[last].next;
                    }
                    g_edit_matches[last].index = pos;
                }
                g_edit_matches[pos].index = module;
                g_edit_matches[pos].next = -1;
                result = g_string_table + g_edits[i].replacement;
            }
        }
    }
    return result;
}
