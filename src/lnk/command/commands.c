// Each command's and option's action, which records what it gives for the
// link.
#include "shc_release.h"
// R10's command_exchange matches only with g_inputs met before the headers'
// names. Without it, VC4.1 swaps the base and index of its store of the new
// input's kind.
#if SHC_VC4
extern struct lnk_input *g_inputs;
#endif
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_listing.h"
#include "lnk_symbols.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// NO_DIRECTORY, which no real index reaches, marks a $name that no DIRECTORY
// defines.
#define NO_DIRECTORY 255

int SHC_CDECL command_input(void)
{
    int start, status;
#if SHC_VC4
    int count;
#endif

    start = g_input_count;
    status = parse_inputs();
    if (status == 0) {
        process_inputs(start, g_input_count - start);
#if SHC_VC4
        // R10 loads g_edit_count into EAX and stores it before it clears
        // g_delete_seen and g_rename_seen. The volatile read through count
        // keeps VC4.1 to that order.
        count = *(const volatile int *)&g_edit_count;
        g_saved_edit_count = count;
#else
        g_saved_edit_count = g_edit_count;
#endif
        g_delete_seen = 0;
        g_rename_seen = 0;
        g_input_seen = 1;
    }
    return status;
}

int SHC_CDECL command_output(void)
{
    if (g_output_mode) {
        g_current_command = g_previous_command;
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_OUTPUT].name,
                     0, 0);
    }
    g_output_mode = LNK_OPTION_ON;
    if (g_arguments->tag == LNK_TAG_END) {
        g_output_id = -1;
    } else {
        g_output_id = g_arguments->value;
        g_saved_output_id = g_arguments->value;
    }
    return 0;
}

int SHC_CDECL command_library(void)
{
    int i, n, saved;

    if (g_library_mode == LNK_OPTION_OFF) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_LIBRARY].name,
                     0, 0);
    }
    saved = g_file_count;
    g_names = g_string_table;
    for (i = 0; g_arguments[i].tag != LNK_TAG_END; ++i) {
        if (g_file_count >= FILE_LIMIT) {
            report_error(LNK_TOO_MANY_INPUTS, 0, 0, 0);
            if (i) {
                resize_table(LNK_LIBRARY_TABLE, -i);
                g_file_count = saved;
            }
            g_current_command = g_previous_command;
            return LNK_REJECTED;
        }
        set_extension(&g_arguments[i].value, EXTENSION_LIB);
        if (!stock_access(g_names + g_arguments[i].value, FILE_EXISTS)) {
            n = resize_table(LNK_LIBRARY_TABLE, 1);
            g_libraries = g_library_table;
            g_libraries[n] = g_arguments[i].value;
            ++g_file_count;
        } else {
            g_current_command = g_previous_command;
            report_error(LNK_FILE_NOT_FOUND, g_names + g_arguments[i].value, 0,
                         0);
            resize_table(LNK_LIBRARY_TABLE, -i);
            g_file_count = saved;
            return LNK_REJECTED;
        }
    }
    g_library_mode = LNK_OPTION_ON;
    return 0;
}

int SHC_CDECL command_print(void)
{
    if (g_print_mode) {
        g_current_command = g_previous_command;
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_PRINT].name,
                     0, 0);
    }
    g_print_mode = LNK_OPTION_ON;
    if (g_arguments->tag == LNK_TAG_HASH) {
        g_print_id = -1;
    } else {
        set_extension(&g_arguments->value, EXTENSION_MAP);
        g_print_id = g_arguments->value;
    }
    return 0;
}

int SHC_CDECL command_start(void)
{
    int i, count, section, n, grouped, groups, added, names, j;

    g_names = g_string_table;
    added = 0;
    names = 0;
#if !defined(_MSC_VER)
    // START's syntax gives a section first, which sets n and count before
    // any use. The native build zeroes them for a caller that skips it.
    n = count = 0;
#endif
    for (i = 0; g_arguments[i].tag != LNK_TAG_END; ++i) {
        grouped = 0;
        groups = 0;
        while (g_arguments[i].tag == LNK_TAG_SECTION ||
               g_arguments[i].tag == LNK_TAG_GROUP_COLON) {
            switch (g_arguments[i].tag) {
            case LNK_TAG_SECTION:
                n = resize_table(LNK_START_TABLE, 1);
                g_starts = g_start_table;
                ++added;
                ++groups;
                count = 0;
                while (g_arguments[i].tag == LNK_TAG_SECTION) {
                    if (duplicate_section(g_arguments[i].value) == -1) {
                        report_error(LNK_DUPLICATE_SECTION_NAME,
                                     g_names + g_arguments[i].value + 1, 0, 0);
                    } else {
                        section = resize_table(LNK_SECTION_TABLE, 1);
                        g_sections = g_section_table;
                        if (!count) {
                            g_starts[n].first = section;
                        }
                        ++count;
                        ++names;
                        g_sections[section] = g_arguments[i].value;
                    }
                    ++i;
                }
                break;
            case LNK_TAG_GROUP_COLON:
                if (!count) {
                    resize_table(LNK_START_TABLE, -1);
                    --added;
                    --groups;
                } else {
                    g_starts[n].group = 1;
                    g_starts[n].count = count;
                    grouped = 1;
                }
                ++i;
                break;
            }
        }
        if (g_arguments[i].tag == LNK_TAG_END) {
            g_starts[n].group = 0;
            g_starts[n].count = count;
            g_starts[n].placed = 0;
            g_starts[n].relative = 0;
            g_starts[n].address = 0;
            g_starts[n].bank = 0;
            if (grouped == 1) {
                g_starts[n].group = 1;
                for (j = 1; j < groups; ++j) {
                    g_starts[n - j].group = 1;
                    g_starts[n - j].placed = 0;
                    g_starts[n - j].relative = 0;
                    g_starts[n - j].address = 0;
                    g_starts[n - j].bank = 0;
                }
            }
            append_start(&g_starts[n]);
            --i;
        } else {
            g_starts[n].count = count;
            g_starts[n].placed = 0;
            if (g_arguments[i].tag == LNK_TAG_BANK) {
                g_starts[n].group = 0;
                g_starts[n].relative = 1;
                g_starts[n].bank = g_arguments[i].value;
                ++i;
                g_starts[n].address = g_arguments[i].value;
            } else {
                g_starts[n].group = 0;
                g_starts[n].relative = 0;
                g_starts[n].address = g_arguments[i].value;
                g_starts[n].bank = 0;
            }
            if (grouped == 1) {
#if SHC_VC4
                lnk_start *last;
#endif
                g_starts[n].group = 1;
                if (groups > 1) {
                    for (j = 1; j < groups; ++j) {
                        g_starts[n - j].group = g_starts[n].group;
                        g_starts[n - j].placed = g_starts[n].placed;
                        g_starts[n - j].relative = g_starts[n].relative;
                        g_starts[n - j].address = g_starts[n].address;
                        g_starts[n - j].bank = g_starts[n].bank;
                    }
                }
#if SHC_VC4
                // Keep a call in each branch, the grouped one through last.
                // VC4.1 merges the two into R10's one call, made after the
                // group has taken the last entry's address and bank. One call
                // in the source builds the same call, but swaps EAX and ECX
                // where groups == 2 clears the first entry's group. VC5.0
                // keeps both calls, so R26 needs its one call.
                last = &g_starts[n];
                append_start(last);
            } else {
                append_start(&g_starts[n]);
            }
#else
            }
            append_start(&g_starts[n]);
#endif
        }
        if (!count) {
            resize_table(LNK_START_TABLE, -1);
            --added;
            if (grouped == 1) {
                if (groups == 2) {
                    g_starts[n - 1].group = 0;
                }
                if (duplicate_start() == -1) {
                    // R10's original holds this failure twice, here and at
                    // duplicate. R26's holds it once. With a goto, VC4.1 emits
                    // one copy, and the function is 1133 bytes, not 1202.
#if SHC_VC4
                    report_error(LNK_DUPLICATE_START, 0, 0, 0);
                    resize_table(LNK_START_TABLE, -added);
                    resize_table(LNK_SECTION_TABLE, -names);
                    --g_start_record_count;
                    return LNK_REJECTED;
#else
                    goto duplicate;
#endif
                }
            } else {
                --g_start_record_count;
            }
        } else if (duplicate_start() == -1) {
            goto duplicate;
        }
    }
    return 0;

duplicate:
    report_error(LNK_DUPLICATE_START, 0, 0, 0);
    resize_table(LNK_START_TABLE, -added);
    resize_table(LNK_SECTION_TABLE, -names);
    --g_start_record_count;
    return LNK_REJECTED;
}

int SHC_CDECL command_entry(void)
{
    if (g_entry_seen) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_ENTRY].name,
                     0, 0);
    }
    g_entry_seen = 1;
    g_entry_id = g_arguments->value;
    return 0;
}

int SHC_CDECL command_autopage(void)
{
    if (g_autopage) {
        report_error(LNK_DUPLICATE_OPTION,
                     g_commands[LNK_COMMAND_AUTOPAGE].name, 0, 0);
    }
    g_autopage = LNK_OPTION_ON;
    return 0;
}

int SHC_CDECL command_cpu(void)
{
    g_names = g_string_table;
    if (g_cpu_seen) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_CPU].name, 0,
                     0);
    }
    set_extension(&g_arguments->value, EXTENSION_CPU);
    if (!stock_access(g_names + g_arguments->value, FILE_EXISTS)) {
        g_cpu_id = g_arguments->value;
        g_cpu_seen = 1;
        return 0;
    }
    report_error(LNK_FILE_NOT_FOUND, g_names + g_arguments->value, 0, 0);
    return LNK_REJECTED;
}

int SHC_CDECL command_exchange(void)
{
    int exchange, input, selection, count, missing, module, n, i;
#if SHC_VC4
    int first;
#endif

    g_names = g_string_table;
    set_extension(&g_arguments->value, EXTENSION_OBJ);
    if (!stock_access(g_names + g_arguments->value, FILE_EXISTS)) {
        exchange = resize_table(LNK_EXCHANGE_TABLE, 1);
        g_exchanges = g_exchange_table;
        input = resize_table(LNK_INPUT_TABLE, 1);
        g_inputs = g_input_table;
        g_inputs[input].kind = INPUT_FILE;
        g_inputs[input].name = g_arguments->value;
        g_inputs[input].exchange = 1;
        g_inputs[input].index = -1;
        g_inputs[input].indexed = 0;
        process_inputs(input, 1);
        g_saved_edit_count = g_edit_count;
        g_delete_seen = 0;
        g_rename_seen = 0;
        g_exchanges[exchange].name = g_arguments->value;
        g_exchanges[exchange].input = input;
        if (g_arguments[1].tag == LNK_TAG_END) {
            g_exchanges[exchange].count = -1;
            g_exchanges[exchange].first = -1;
            return 0;
        }

        selection = resize_table(LNK_SELECTION_TABLE, 1);
        g_selections = g_selection_table;
        g_exchanges[exchange].first = selection;
        // R26's original stores the first name ahead of its loop. VC5.0
        // builds that code from this loop too, and VC4.1 builds R10's only
        // from it.
        for (count = 0;;) {
            ++count;
            g_selections[selection].name = g_arguments[count].value;
            if (g_arguments[count + 1].tag == LNK_TAG_END) {
                break;
            }
            selection = resize_table(LNK_SELECTION_TABLE, 1);
            g_selections = g_selection_table;
        }
        g_exchanges[exchange].count = count;
        missing = resolve_exchange(exchange, input, count);
        if (missing == -1) {
            n = g_exchanges[exchange].count;
            module = g_inputs[input].first_module;
            while (module != -1) {
#if SHC_VC4
                // R10's original loads the selections' first index before it
                // tests n, and counts i in EDX. Without first, VC4.1 loads the
                // index after the test and counts in ECX.
                first = g_exchanges[exchange].first;
                for (i = 0; i < n; ++i) {
                    if (g_selections[first + i].module == module) {
                        break;
                    }
                }
#else
                for (i = 0; i < n; ++i) {
                    if (g_selections[g_exchanges[exchange].first + i].module ==
                        module) {
                        break;
                    }
                }
#endif
                if (i >= n) {
                    g_modules[module].state = -1;
                    remove_module_references(module);
                    remove_module_symbols(module);
                }
                module = g_modules[module].next;
            }
            return 0;
        }
        g_current_command = g_previous_command;
        g_names = g_string_table;
        report_error(LNK_UNIT_NOT_FOUND,
                     g_names + g_selections[missing].name + 1, 0, 0);
        module = g_inputs[input].first_module;
        while (module != -1) {
            g_modules[module].state = -1;
            remove_module_references(module);
            remove_module_symbols(module);
            module = g_modules[module].next;
        }
        g_inputs[input].first_module = -1;
        resize_table(LNK_EXCHANGE_TABLE, -1);
        resize_table(LNK_SELECTION_TABLE, -count);
        return LNK_REJECTED;
    } else {
        g_current_command = g_previous_command;
        g_names = g_string_table;
        report_error(LNK_FILE_NOT_FOUND, g_names + g_arguments->value, 0, 0);
        return LNK_REJECTED;
    }
}

int SHC_CDECL command_subcommand(void)
{
    void *file;

    g_names = g_string_table;
    if (g_subcommand_seen) {
        report_error(LNK_NESTED_SUBCOMMAND, 0, 0, 0);
        return LNK_REJECTED;
    }
    if (!stock_access(g_names + g_arguments->value, FILE_EXISTS)) {
        file = stock_fopen(g_names + g_arguments->value, g_read_mode);
        if (!file) {
            report_error(LNK_CANNOT_OPEN, g_names + g_arguments->value, 0, 0);
            return -1;
        }
        g_subcommand_id = g_arguments->value;
        g_subcommand_file = file;
        g_subcommand_seen = 1;
        return 0;
    }
    report_error(LNK_FILE_NOT_FOUND, g_names + g_arguments->value, 0, 0);
    return LNK_REJECTED;
}

int SHC_CDECL command_directory(void)
{
    int index;

    g_directory_seen = 1;
    if (g_directory_count < DIRECTORY_LIMIT) {
        index = resize_table(LNK_DIRECTORY_TABLE, 1);
        g_directories = g_directory_table;
        g_directories[index].name = g_arguments->value;
        g_directories[index].path = g_arguments[1].value;
    } else {
        report_error(LNK_TOO_MANY_DIRECTORIES, 0, 0, 0);
    }
    return 0;
}

int SHC_CDECL command_log(void)
{
    if (g_log_seen) {
        g_current_command = g_previous_command;
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_LOG].name, 0,
                     0);
    } else {
        g_log_seen = 1;
        if (g_arguments->tag == LNK_TAG_END) {
            g_log_id = -1;
        } else {
            g_log_id = g_arguments->value;
        }
    }
    return 0;
}

int SHC_CDECL command_sdebug(void)
{
    if (g_enable_sdebug) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_SDEBUG].name,
                     0, 0);
    }
    g_enable_sdebug = 1;
    return 0;
}

#if SHC_VC4
// R10 reads g_names afresh, after it forms each byte's offset, in both
// loops over a directory's path. The volatile read keeps VC4.1 from reusing
// one load.
#define DIRECTORY_NAMES (*(char *volatile *)&g_names)
#endif

void SHC_CDECL expand_directories(char *line, int skip, int listing)
{
    int i;
#if SHC_VC4
    const char *base;
    int offset;
#endif
    char out[LINE_LIMIT + 1], word[LINE_LIMIT + 1];
    unsigned short index, k;
    int n, length, j, start;

    g_directories = g_directory_table;
    g_names = g_string_table;
    i = g_command_pos;
    n = 0;
    word[0] = out[0] = 0;
    start = g_command_pos + skip;
    while (line[i] == ' ' || line[i] == '\t') {
        i++;
    }
    while (line[i] && line[i] != '\n' && line[i] != ';' &&
           start + n < LINE_LIMIT) {
        index = NO_DIRECTORY;
        if (line[i] == '$') {
            k = 0;
            while (line[i] != '\\' && line[i] != '\n' && line[i] &&
                   line[i] != ';') {
                word[k] = line[i];
                i++;
                k++;
            }
            word[k] = 0;
            length = k;
            if (line[i] == '\\') {
                for (j = 0; j < g_directory_count; j++) {
                    if (!strcmp(word + 1,
                                g_names + g_directories[j].name + 1)) {
                        index = (unsigned short)j;
                        break;
                    }
                }
            }
            if (index != NO_DIRECTORY) {
#if SHC_VC4
                length = 0;
                while ((offset = g_directories[index].path + length,
                        base = DIRECTORY_NAMES, base[offset])) {
                    length++;
                }
#else
                length = 0;
                while (g_names[g_directories[index].path + length]) {
                    length++;
                }
#endif
                if (start + length - 1 + n >= LINE_LIMIT && !listing) {
                    report_error(LNK_LINE_TOO_LONG, 0, 0, 0);
                }
#if SHC_VC4
                for (j = 0; j < length && start + n < LINE_LIMIT; j++) {
                    offset = g_directories[index].path + j;
                    base = DIRECTORY_NAMES;
                    out[n++] = base[offset];
                }
#else
                for (j = 0; j < length && start + n < LINE_LIMIT; j++) {
                    out[n++] = g_names[g_directories[index].path + j];
                }
#endif
            } else {
                if (start + length - 1 + n >= LINE_LIMIT && !listing) {
                    report_error(LNK_LINE_TOO_LONG, 0, 0, 0);
                }
                for (j = 0; j < length && start + n < LINE_LIMIT; j++) {
                    out[n++] = word[j];
                }
            }
        } else {
            k = 0;
            while (line[i] && line[i] != '$' && line[i] != ';') {
                word[k] = line[i];
                i++;
                k++;
            }
            word[k] = 0;
            length = k;
            if (start + length - 1 + n >= LINE_LIMIT && !listing) {
                report_error(LNK_LINE_TOO_LONG, 0, 0, 0);
            }
            for (j = 0; j < length && start + n < LINE_LIMIT; j++) {
                out[n++] = word[j];
            }
        }
    }
    if (start + n < LINE_LIMIT) {
        while (line[i] != '\n' && line[i]) {
            if (start + n >= LINE_LIMIT) {
                if (!listing) {
                    report_error(LNK_LINE_TOO_LONG, 0, 0, 0);
                }
                break;
            }
            out[n++] = line[i];
            i++;
        }
    }
    i = start;
    for (j = 0; j < n; ++j) {
        line[i++] = out[j];
    }
    line[i] = 0;
#undef DIRECTORY_NAMES
}

int SHC_CDECL command_fsymbol(void)
{
    int i, n;
    int *table;

    g_fsymbol = 1;
    for (i = 0; g_arguments[i].tag != LNK_TAG_END; ++i) {
        if (!duplicate_fsymbol(g_arguments[i].value)) {
            n = resize_table(LNK_FSYMBOL_TABLE, 1);
            table = g_fsymbol_table;
            table[n] = g_arguments[i].value;
        } else {
            g_names = g_string_table;
            report_error(LNK_DUPLICATE_SECTION_NAME,
                         g_names + g_arguments[i].value + 1, 0, 0);
        }
    }
    return 0;
}

int SHC_CDECL command_check_section(void)
{
    if (g_check_section) {
        report_error(LNK_DUPLICATE_OPTION,
                     g_commands[LNK_COMMAND_CHECK_SECTION].name, 0, 0);
    }
    g_check_section = 1;
    return 0;
}

int SHC_CDECL command_align_section(void)
{
    if (g_align_section) {
        report_error(LNK_DUPLICATE_OPTION,
                     g_commands[LNK_COMMAND_ALIGN_SECTION].name, 0, 0);
    }
    g_align_section = 1;
    return 0;
}

int SHC_CDECL command_form(void)
{
    if (g_arguments->tag == 'R' &&
        (g_rom_count || g_start_count || g_exclude == LNK_OPTION_ON)) {
        report_error(LNK_ILLEGAL_SUBCOMMAND, 0, 0, 0);
        return LNK_REJECTED;
    }
    if (g_form) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_FORM].name, 0,
                     0);
    }
    if (g_arguments->tag == 'A') {
        g_form = LNK_FORM_ABSOLUTE;
    } else {
        g_form = LNK_FORM_RELOCATABLE;
    }
    if (g_form == LNK_FORM_RELOCATABLE && g_fsymbol == 1) {
        g_form = 0;
        report_error(LNK_ILLEGAL_SUBCOMMAND, 0, 0, 0);
        return LNK_REJECTED;
    }
    return 0;
}

int SHC_CDECL command_debug(void)
{
    if (g_debug) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_DEBUG].name,
                     0, 0);
    }
    g_debug = LNK_OPTION_ON;
    return 0;
}

int SHC_CDECL command_end(void)
{
    if (finish_command() == -1) {
        return -1;
    }
    return LNK_COMMAND_END;
}

int SHC_CDECL command_exit(void)
{
    if (finish_command() == -1) {
        return -1;
    }
    return LNK_COMMAND_EXIT;
}

int SHC_CDECL command_abort(void)
{
    g_abort_requested = 1;
    return LNK_COMMAND_ABORT;
}

int SHC_CDECL command_list(void)
{
    switch (g_arguments->tag) {
    case 'M':
        list_map();
        break;
    case 'U':
        list_undefined(g_stock_stdout, LISTING_CONSOLE);
        break;
    case 'X':
        list_crossref(g_stock_stdout, LISTING_CONSOLE);
        break;
    }
    return 0;
}

int SHC_CDECL command_rename(void)
{
    int i, n;

    g_rename_seen = 1;
    for (i = 0; g_arguments[i].tag != LNK_TAG_END; ++i) {
        n = resize_table(LNK_EDIT_TABLE, 1);
        g_edits = g_edit_table;
        g_edits[n].index = -1;
        g_edits[n].operation = EDIT_RENAME;
        g_edits[n].resolved = 0;
        if (g_arguments[i].tag == LNK_TAG_UN_PREFIX) {
            g_edits[n].selector = SELECT_UNIT;
            g_edits[n].name = g_arguments[++i].value;
            g_edits[n].replacement = g_arguments[++i].value;
        } else {
            if (g_arguments[i].tag == LNK_TAG_ED_PREFIX) {
                g_edits[n].selector = SELECT_EXPORT;
            } else {
                g_edits[n].selector = SELECT_IMPORT;
            }
            g_edits[n].name = g_arguments[++i].value;
            g_edits[n].qualifier = g_arguments[++i].value;
            g_edits[n].replacement = g_arguments[++i].value;
        }
    }
    return 0;
}

int SHC_CDECL command_delete(void)
{
    int i, n;

    g_delete_seen = 1;
    for (i = 0; g_arguments[i].tag != LNK_TAG_END; ++i) {
        n = resize_table(LNK_EDIT_TABLE, 1);
        g_edits = g_edit_table;
        g_edits[n].index = -1;
        g_edits[n].operation = EDIT_DELETE;
        g_edits[n].resolved = 0;
        if (g_arguments[i].tag == LNK_TAG_UN_PREFIX) {
            g_edits[n].name = g_arguments[++i].value;
            g_edits[n].selector = SELECT_UNIT;
        } else {
            g_edits[n].name = g_arguments[++i].value;
            g_edits[n].qualifier = g_arguments[++i].value;
            g_edits[n].selector = SELECT_EXPORT;
        }
    }
    return 0;
}

int SHC_CDECL command_define(void)
{
    int i, n;

    for (i = 0; g_arguments[i].tag != LNK_TAG_END; ++i) {
        n = resize_table(LNK_DEFINITION_TABLE, 1);
        g_definitions = g_definition_table;
        g_definitions[n].name = g_arguments[i].value;
        g_definitions[n].resolved = DEFINE_PENDING;
        g_definitions[n].index = -1;
        if (g_arguments[i].tag == LNK_TAG_CPP_NAME) {
            g_definitions[n].special = 1;
        } else {
            g_definitions[n].special = 0;
        }
        switch (g_arguments[++i].tag) {
        case LNK_TAG_ADDRESS:
            g_definitions[n].kind = DEFINITION_ADDRESS;
            g_definitions[n].offset = g_arguments[i].value;
            g_definitions[n].bank = 0;
            break;
        case LNK_TAG_BANK:
            g_definitions[n].kind = DEFINITION_BANK;
            g_definitions[n].bank = g_arguments[i].value;
            g_definitions[n].offset = g_arguments[++i].value;
            break;
        default:
            g_definitions[n].kind = DEFINITION_SYMBOL;
            g_definitions[n].target = g_arguments[i].value;
            break;
        }
    }
    return 0;
}

int SHC_CDECL command_echo(void)
{
    if (g_echo) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_ECHO].name, 0,
                     0);
    }
    g_echo = LNK_OPTION_ON;
    return 0;
}

int SHC_CDECL command_udf(void)
{
    if (g_udf) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_UDF].name, 0,
                     0);
    }
    g_udf = LNK_OPTION_ON;
    return 0;
}

int SHC_CDECL command_exclude(void)
{
    if (g_exclude) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_EXCLUDE].name,
                     0, 0);
    }
    g_exclude = LNK_OPTION_ON;
    return 0;
}

int SHC_CDECL command_cpucheck(void)
{
    if (g_cpucheck) {
        report_error(LNK_DUPLICATE_OPTION,
                     g_commands[LNK_COMMAND_CPUCHECK].name, 0, 0);
    }
    g_cpucheck = 1;
    return 0;
}

int SHC_CDECL command_udfcheck(void)
{
    if (g_udfcheck) {
        report_error(LNK_DUPLICATE_OPTION,
                     g_commands[LNK_COMMAND_UDFCHECK].name, 0, 0);
    }
    g_udfcheck = 1;
    return 0;
}

int SHC_CDECL command_elf(void)
{
    if (g_format_seen) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_ELF].name, 0,
                     0);
    } else {
        g_format_seen = 1;
    }
    g_format = LNK_FORMAT_ELF;
    return 0;
}

int SHC_CDECL command_sysrof(void)
{
    if (g_format_seen) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_SYSROF].name,
                     0, 0);
    } else {
        g_format_seen = 1;
    }
    g_format = LNK_FORMAT_SYSROF;
    return 0;
}

int SHC_CDECL command_sysrofplus(void)
{
    if (g_format_seen) {
        report_error(LNK_DUPLICATE_OPTION,
                     g_commands[LNK_COMMAND_SYSROFPLUS].name, 0, 0);
    } else {
        g_format_seen = 1;
    }
    g_format = LNK_FORMAT_SYSROFPLUS;
    return 0;
}

int SHC_CDECL command_nooutput(void)
{
    if (g_output_mode) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_OUTPUT].name,
                     0, 0);
    }
    g_output_mode = LNK_OPTION_OFF;
    g_output_id = -1;
    return 0;
}

int SHC_CDECL command_nolibrary(void)
{
    if (g_library_mode) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_LIBRARY].name,
                     0, 0);
    }
    g_library_mode = LNK_OPTION_OFF;
    if (g_library_count) {
        resize_table(LNK_LIBRARY_TABLE, -g_library_count);
    }
    return 0;
}

int SHC_CDECL command_noprint(void)
{
    if (g_print_mode) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_PRINT].name,
                     0, 0);
    }
    g_print_mode = LNK_OPTION_OFF;
    g_print_id = -1;
    return 0;
}

int SHC_CDECL command_nodebug(void)
{
    if (g_debug) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_DEBUG].name,
                     0, 0);
    }
    g_debug = LNK_OPTION_OFF;
    return 0;
}

int SHC_CDECL command_noautopage(void)
{
    if (g_autopage) {
        report_error(LNK_DUPLICATE_OPTION,
                     g_commands[LNK_COMMAND_AUTOPAGE].name, 0, 0);
    }
    g_autopage = LNK_OPTION_OFF;
    return 0;
}

int SHC_CDECL command_noecho(void)
{
    if (g_echo) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_ECHO].name, 0,
                     0);
    }
    g_echo = LNK_OPTION_OFF;
    return 0;
}

int SHC_CDECL command_noudf(void)
{
    if (g_udf) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_UDF].name, 0,
                     0);
    }
    g_udf = LNK_OPTION_OFF;
    return 0;
}

int SHC_CDECL command_noexclude(void)
{
    if (g_exclude) {
        report_error(LNK_DUPLICATE_OPTION, g_commands[LNK_COMMAND_EXCLUDE].name,
                     0, 0);
    }
    g_exclude = LNK_OPTION_OFF;
    return 0;
}
