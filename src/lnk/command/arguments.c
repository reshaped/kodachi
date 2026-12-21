// This file handles INPUT's files and library members. Other commands share
// its code for path extensions, string table stores and duplicate name
// checks. It also matches EXCHANGE's selections to modules and appends
// START's records.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_library.h"
#include "lnk_tables.h"
#include "lnk_types.h"

int SHC_CDECL parse_inputs(void)
{
    int saved = g_file_count;
    int i, j, count, members, slot, first, failed, indexed;

#if !defined(_MSC_VER)
    // Each member follows its path, which sets first. The native compiler
    // can't see that order, and would warn of an unset value.
    first = -1;
#endif
    members = 0;
    count = 1;
    for (i = 0; g_arguments[i].tag != LNK_TAG_END; ++i, ++count) {
        if (g_file_count >= FILE_LIMIT) {
            report_error(LNK_TOO_MANY_INPUTS, 0, 0, 0);
            if (i) {
                resize_table(LNK_INPUT_TABLE, 1 - count);
                g_file_count = saved;
            }
            g_current_command = g_previous_command;
            return LNK_REJECTED;
        }

#if !defined(_MSC_VER)
        // Only a quoted member after a chain's second or later member finds
        // members at 0. The originals link it to that chain and search the
        // whole chain again. The native build returns LNK_REJECTED, with no
        // message, instead.
        if (!members && g_arguments[i].tag != LNK_TAG_PATH &&
            g_arguments[i].tag != LNK_TAG_QUOTED_PATH) {
            if (i) {
                resize_table(LNK_INPUT_TABLE, 1 - count);
            }
            g_file_count = saved;
            g_current_command = g_previous_command;
            return LNK_REJECTED;
        }
#endif
        slot = resize_table(LNK_INPUT_TABLE, 1);
        g_inputs = g_input_table;
        g_inputs[slot].exchange = 0;
        g_inputs[slot].index = -1;
        if (g_arguments[i].tag == LNK_TAG_PATH ||
            g_arguments[i].tag == LNK_TAG_QUOTED_PATH) {
            ++g_file_count;
            if (g_arguments[i + 1].tag == LNK_TAG_MODULE ||
                g_arguments[i + 1].tag == LNK_TAG_QUOTED_MODULE) {
                set_extension(&g_arguments[i].value, EXTENSION_LIB);
            } else {
                set_extension(&g_arguments[i].value, EXTENSION_OBJ);
            }
            g_names = g_string_table;
            if (!stock_access(g_names + g_arguments[i].value, FILE_EXISTS)) {
                g_inputs[slot].name = g_arguments[i].value;
                if (g_arguments[i + 1].tag == LNK_TAG_MODULE ||
                    g_arguments[i + 1].tag == LNK_TAG_QUOTED_MODULE) {
                    ++i;
                    ++members;
                    first = slot;
                    g_inputs[slot].kind = INPUT_MODULE;
                    g_inputs[slot].member = g_arguments[i].value;
                    if (g_arguments[i + 1].tag != LNK_TAG_MODULE &&
                        g_arguments[i + 1].tag != LNK_TAG_QUOTED_MODULE) {
                        failed = select_library_inputs(first, &indexed);
                        if (failed != -1) {
                            g_names = g_string_table;
                            report_error(LNK_MODULE_NOT_FOUND,
                                         g_names + g_inputs[failed].member + 1,
                                         0, 0);
                            resize_table(LNK_INPUT_TABLE, -count);
                            g_file_count = saved;
                            g_current_command = g_previous_command;
                            return LNK_REJECTED;
                        }
                        for (j = 0; j < members; ++j) {
                            g_inputs[slot - j].indexed = indexed;
                        }
                        members = 0;
                    }
                } else {
                    g_inputs[slot].kind = INPUT_FILE;
                }
            } else {
                g_names = g_string_table;
                report_error(LNK_FILE_NOT_FOUND, g_names + g_arguments[i].value,
                             0, 0);
                resize_table(LNK_INPUT_TABLE, -count);
                g_file_count = saved;
                g_current_command = g_previous_command;
                return LNK_REJECTED;
            }
        } else {
            ++members;
            g_inputs[slot].kind = INPUT_MODULE;
            g_inputs[slot].member = g_arguments[i].value;
            g_inputs[slot - 1].index = slot;
            g_inputs[slot].name = g_inputs[slot - 1].name;
            // Unlike the first member's test, this one carries the chain on
            // only for an unquoted member.
            if (g_arguments[i + 1].tag != LNK_TAG_MODULE) {
                failed = select_library_inputs(first, &indexed);
                if (failed != -1) {
                    g_names = g_string_table;
                    report_error(LNK_MODULE_NOT_FOUND,
                                 g_names + g_inputs[failed].member + 1, 0, 0);
                    resize_table(LNK_INPUT_TABLE, -count);
                    g_file_count = saved;
                    g_current_command = g_previous_command;
                    return LNK_REJECTED;
                }
                for (j = 0; j < members; ++j) {
                    g_inputs[slot - j].indexed = indexed;
                }
                members = 0;
            }
        }
    }
    return 0;
}

int SHC_CDECL set_extension(int *path_id, int kind)
{
    int first, end, i, dot, replace, keep, stop, next, length;

    g_names = g_string_table;
    first = *path_id;
    end = *path_id;
    while (g_names[end]) {
        ++end;
    }
    i = end;
    replace = 0;
    keep = 0;
    for (; i >= first; --i) {
        if (g_names[i] == '\\' || g_names[i] == ':') {
            break;
        }
        if (g_names[i] == '.') {
            if (kind == EXTENSION_FSY) {
                keep = 0;
                replace = 1;
                dot = i;
            } else {
                keep = 1;
                replace = 0;
            }
        }
    }
    if (keep != 1) {
        if (replace == 1) {
            stop = dot;
        } else {
            stop = end;
        }
        next = resize_table(LNK_STRING_TABLE, STRING_BLOCK);
        g_names = g_string_table;
        *path_id = next;
        length = 0;
        while (first < stop) {
            g_names[next] = g_names[first];
            ++first;
            ++next;
            ++length;
        }
        i = 0;
        while (g_extensions[kind][i]) {
            g_names[next] = g_extensions[kind][i];
            ++i;
            ++next;
            ++length;
        }
        if (kind == EXTENSION_FSY) {
            first = end;
        }
        while (first <= end) {
            g_names[next] = g_names[first];
            ++first;
            ++next;
            ++length;
        }
        resize_table(LNK_STRING_TABLE, length - STRING_BLOCK);
    }
    return 0;
}

int SHC_CDECL store_string(const char *text)
{
    int first, next, size;

    next = resize_table(LNK_STRING_TABLE, STRING_BLOCK);
    g_names = g_string_table;
    first = next;
    for (size = 1; *text; ++size, ++next, ++text) {
        g_names[next] = *text;
    }
    g_names[next] = *text;
    resize_table(LNK_STRING_TABLE, size - STRING_BLOCK);
    return first;
}

// Names match by their length bytes, then their text and its end.
int SHC_CDECL resolve_exchange(int exchange, int input, int count)
{
#if SHC_VC4
    // VC4.1 builds R10's frame only from this order of the locals. R26's
    // order makes it 4 bytes larger and moves every slot.
    int first, module, from, to, i, j, k;
#else
    int i, j, k, n, module, first, from, to;
#endif

    g_inputs = g_input_table;
    g_exchanges = g_exchange_table;
    g_selections = g_selection_table;
    g_modules = g_module_table;
    g_names = g_string_table;
    first = g_exchanges[exchange].first;
#if SHC_VC4
    // R10 rereads the unsigned length byte at each step, and counts j
    // before it follows next. VC4.1 makes R10's code only from this loop.
    for (i = 0; count > i; ++i, ++first) {
        module = g_inputs[input].first_module;
        for (j = 0; j < g_inputs[input].module_count;) {
            from = g_modules[module].name;
            to = g_selections[first].name;
            if (g_names[to] == g_names[from]) {
                ++from;
                ++to;
                k = 0;
                while ((unsigned char)g_names[g_selections[first].name] > k) {
                    if (g_names[to] != g_names[from]) {
                        break;
                    }
                    ++k;
                    ++from;
                    ++to;
                }
                if (!g_names[from] && !g_names[to]) {
                    g_selections[first].module = module;
                    break;
                }
            }
            ++j;
            module = g_modules[module].next;
        }
        if (g_inputs[input].module_count <= j) {
            return first;
        }
    }
#else
    for (i = 0; i < count; ++i, ++first) {
        module = g_inputs[input].first_module;
        for (j = 0; j < g_inputs[input].module_count; ++j) {
            to = g_selections[first].name;
            from = g_modules[module].name;
            if (g_names[from] == g_names[to]) {
                ++from;
                ++to;
                k = 0;
                n = (unsigned char)g_names[g_selections[first].name];
                while (n > k) {
                    if (g_names[from] != g_names[to]) {
                        break;
                    }
                    ++k;
                    ++from;
                    ++to;
                }
                if (!g_names[from] && !g_names[to]) {
                    g_selections[first].module = module;
                    break;
                }
            }
            module = g_modules[module].next;
        }
        if (j >= g_inputs[input].module_count) {
            return first;
        }
    }
#endif
    return -1;
}

int SHC_CDECL duplicate_start(void)
{
#if SHC_VC4
    // VC4.1 builds R10's code only through the volatile read, which loads
    // g_start_records once, ahead of the loop's first test. A plain read
    // makes it load g_start_records after the test and again for the last
    // record. VC5.0 builds R26's test only from i < g_start_record_count - 1.
    // R10's test makes it compare with CMP ESI,ECX and JA, where R26 has CMP
    // ECX,ESI and JB.
    lnk_start_record *table;
    unsigned int i;

    table = *(lnk_start_record *volatile *)&g_start_records;
    for (i = 0; g_start_record_count - 1 > i; ++i) {
#else
    unsigned int i;
    lnk_start_record *table;

    table = g_start_records;
    for (i = 0; i < g_start_record_count - 1; ++i) {
#endif
        if (table[i].address == table[g_start_record_count - 1].address &&
            table[i].bank == table[g_start_record_count - 1].bank) {
            return -1;
        }
    }
    return 0;
}

int SHC_CDECL duplicate_section(int name)
{
    int i, j, k;

    g_names = g_string_table;
    g_sections = g_section_table;
    for (i = 0; g_section_count > i; ++i) {
        k = name;
        j = g_sections[i];
        if (g_names[j] != g_names[k]) {
            continue;
        }
        ++j;
        ++k;
        while (g_names[j] == g_names[k]) {
            if (!g_names[k]) {
                return -1;
            }
            ++j;
            ++k;
        }
    }
    return 0;
}

int SHC_CDECL duplicate_rom(int side, int name)
{
    int count, which, i, j, k;

    g_rom_pairs = g_rom_table;
    g_names = g_string_table;
    if (side == ROM_SOURCE) {
        count = g_rom_count;
    } else {
        count = g_rom_count - 1;
    }
    for (i = 0; count > i; ++i) {
        for (which = 0; which < 2; ++which) {
            if (which == 1) {
                j = g_rom_pairs[i].source;
            } else {
                j = g_rom_pairs[i].destination;
            }
            k = name;
            if (g_names[j] != g_names[k]) {
                continue;
            }
            ++j;
            ++k;
            while (g_names[j] == g_names[k]) {
                if (!g_names[k]) {
                    return -1;
                }
                ++j;
                ++k;
            }
        }
    }
    if (side == ROM_DESTINATION) {
        j = g_rom_pairs[i].source;
        k = name;
        if (g_names[j] == g_names[k]) {
            ++j;
            ++k;
            while (g_names[j] == g_names[k]) {
                if (!g_names[k]) {
                    return -1;
                }
                ++j;
                ++k;
            }
        }
    }
    return 0;
}

// Each name is counted, so the first comparison is of the length bytes.
int SHC_CDECL duplicate_fsymbol(int name)
{
    int i, j, k;
    int *table;

    g_names = g_string_table;
    table = g_fsymbol_table;
    for (i = 0; i < g_fsymbol_count; ++i) {
        k = table[i];
        j = name;
        if (g_names[j] != g_names[k]) {
            continue;
        }
        ++k;
        ++j;
        while (g_names[j] == g_names[k]) {
            if (!g_names[j]) {
                return -1;
            }
            ++k;
            ++j;
        }
    }
    return 0;
}

int SHC_CDECL store_substring(const char *text, int length)
{
    int first, next, i;

    next = resize_table(LNK_STRING_TABLE, length + 1);
    g_names = g_string_table;
    first = next;
    for (i = 0; i < length; ++i) {
        g_names[next++] = *text;
        ++text;
    }
    g_names[next] = '\0';
    return first;
}

void SHC_CDECL append_start(const lnk_start *start)
{
    lnk_start_record *next, *records;
    unsigned int index;

    if (!g_start_records) {
        g_start_records = (lnk_start_record *)stock_malloc(
            START_RECORD_BLOCK * sizeof(lnk_start_record));
        if (!g_start_records) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        g_start_capacity = START_RECORD_BLOCK;
    }
    if (g_start_capacity <= g_start_record_count) {
        next = (lnk_start_record *)stock_malloc(
            (g_start_capacity + START_RECORD_BLOCK) * sizeof(lnk_start_record));
        if (!next) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        copy_block(g_start_records, next,
                   g_start_record_count * sizeof(lnk_start_record));
        stock_free(g_start_records);
        g_start_records = next;
        g_start_capacity += START_RECORD_BLOCK;
    }
    index = g_start_record_count;
    records = g_start_records;
    records[index].group = start->group;
    records[index].bank = start->bank;
    records[index].address = start->address;
    records[index].size = 0;
    ++g_start_record_count;
}
