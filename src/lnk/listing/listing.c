// The PRINT listing that finish_listing writes, through a staged file, from
// the commands and the link's results. Also here are the lookups and headings
// the listing's parts share.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_listing.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// FIELD_MASK(width) sets the low width bits, or all 32 bits when width is 32 or
// more. For widths 0 through 31, both originals invert 0x80000000 shifted
// arithmetically right by 31 - width. VC4.1 and VC5.0 do so only from that
// spelling. With (1 << width) - 1, format_address is 6 bytes shorter in R10
// and 7 in R26. R10's format_address compares all of width in memory, then
// loads its low byte alone for the shift count. VC4.1 makes both loads only
// with the volatile read.
#if SHC_VC4
#define FIELD_MASK(width)                                                      \
    ((int)*(const volatile unsigned int *)&(width) >= 32                       \
         ? -1                                                                  \
         : ~((-2147483647 - 1) >> (31 - (unsigned char)(width))))
#else
#define FIELD_MASK(width)                                                      \
    ((int)(width) >= 32 ? -1 : ~((-2147483647 - 1) >> (31 - (int)(width))))
#endif

void SHC_CDECL list_results(void *stream)
{
    list_output_map(stream);
    list_crossref(stream, LISTING_PRINT);
    list_undefined(stream, LISTING_PRINT);
    list_edits(stream);
    list_definitions(stream);
}

void SHC_CDECL format_address(int value, char *text)
{
    int bank, low;
    unsigned int mask;

    bank = value >> g_bank_shift;
    mask = FIELD_MASK(g_bank_width);
    bank &= mask;
    mask = FIELD_MASK(g_address_width);
    low = value & mask;
    stock_sprintf(text, g_bank_format, (unsigned long)(unsigned int)bank,
                  (unsigned long)(unsigned int)low);
}

void SHC_CDECL finish_listing(int aborted)
{
    lnk_stream *stream;
    lnk_stream *input;
    void *output;
    const char *dir, *temp, *path;
    int id;

#if !defined(_MSC_VER)
    // Only a listing to a file reads dir and id, and that path sets both.
    // The native build clears them so that its compiler sees them set on
    // every path.
    dir = 0;
    id = 0;
#endif

    g_print_mode = 0;
    if (g_print_id == -1) {
        stream = (lnk_stream *)g_stock_stdout;
    } else {
        g_names = g_string_table;
        if (stock_access(g_names + g_print_id, FILE_WRITABLE) &&
            g_access_status != FILE_MISSING) {
            report_error(LNK_CANNOT_OPEN, g_names + g_print_id, 0, 0);
            fatal_exit();
        }
        temp_basename(g_listing_temp_name, g_listing_temp_ext);
        dir = stock_getenv(g_temp_env);
        if (dir) {
            id = temp_in_directory(dir, g_listing_temp_name);
        } else {
            id = temp_beside_output(g_listing_temp_name, g_print_id);
        }
        g_names = g_string_table;
        stream = stock_fopen(g_names + id, g_log_mode);
        if (!stream) {
            if (!dir) {
                report_error(LNK_CANNOT_OPEN, g_names + g_print_id, 0, 0);
            } else {
                report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
            }
            fatal_exit();
        }
    }
    list_commands(stream);
    if (!aborted) {
        list_results(stream);
    }
    if (g_print_id != -1) {
        if (stream->flags & STREAM_ERROR) {
            if (!dir) {
                report_error(LNK_CANNOT_WRITE, g_names + g_print_id, 0, 0);
            } else {
                report_error(LNK_CANNOT_WRITE_STAGED, 0, 0, 0);
            }
            fatal_exit();
        }
        if (stock_fclose(stream) == -1) {
            if (!dir) {
                g_names = g_string_table;
                report_error(LNK_CANNOT_CLOSE, g_names + g_print_id, 0, 0);
            } else {
                report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);
            }
            fatal_exit();
        }
        temp = g_string_table + id;
        path = g_string_table + g_print_id;
        stock_unlink(path);
        if (!dir) {
            if (stock_rename(temp, path)) {
                report_error(LNK_CANNOT_OPEN, g_names + g_print_id, 0, 0);
                fatal_exit();
            }
        } else {
            input = stock_fopen(temp, g_read_mode);
            if (!input) {
                report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
                fatal_exit();
            }
            output = stock_fopen(path, g_log_mode);
            if (!output) {
                report_error(LNK_CANNOT_OPEN, path, 0, 0);
                fatal_exit();
            }
            copy_temp_file(input, output);
            if (stock_fclose(input)) {
                report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);
                fatal_exit();
            }
            if (stock_fclose(output)) {
                report_error(LNK_CANNOT_CLOSE, path, 0, 0);
                fatal_exit();
            }
            if (stock_remove(temp)) {
                report_error(LNK_CANNOT_DELETE_STAGED, 0, 0, 0);
                fatal_exit();
            }
        }
    }
}

void SHC_CDECL list_commands(void *stream)
{
    char line[512];
    int i, j, skip;
    const char *text;
    int *commands = g_invocation_table;
    lnk_subcommand_line *sub = g_subcommand_table;

    stock_fprintf(stream, g_command_banner, g_list_space, g_list_version);
    stock_fprintf(stream, g_command_header, g_command_title);
    for (i = 0; i < g_invocation_count; i++) {
        stock_fprintf(stream, g_command_entry, g_string_table + commands[i]);
    }
    if (g_subcommand_count) {
        stock_fprintf(stream, g_subcommand_header, g_subcommand_title);
        for (i = 0; i < g_subcommand_count; i++) {
            text = g_string_table + sub[i].text;
            if (g_directory_seen && (sub[i].kind == LNK_COMMAND_OUTPUT ||
                                     sub[i].kind == LNK_COMMAND_LIBRARY ||
                                     sub[i].kind == LNK_COMMAND_PRINT ||
                                     sub[i].kind == LNK_COMMAND_CPU ||
                                     sub[i].kind == LNK_COMMAND_SUBCOMMAND ||
                                     sub[i].kind == LNK_COMMAND_INPUT ||
                                     sub[i].kind == LNK_COMMAND_EXCHANGE)) {
                j = 0;
                while (*text) {
                    line[j] = *text++;
                    j++;
                }
                line[j] = 0;
                g_command_pos = 0;
                while (line[g_command_pos] == ' ' ||
                       line[g_command_pos] == '\t') {
                    g_command_pos++;
                }
                if (sub[i].continuation == 1) {
                    skip = 0;
                } else {
                    skip = 1;
                    while (line[g_command_pos] != ' ' &&
                           line[g_command_pos] != '\t') {
                        g_command_pos++;
                    }
                }
                expand_directories(line, skip, 1);
                text = line;
            }
            stock_fprintf(stream, g_line_format, text);
        }
    }
}

int SHC_CDECL input_for_index(int index)
{
    int i, count;

    g_inputs = g_input_table;
    count = 0;
    for (i = 0; i < g_input_count; i++) {
        count += g_inputs[i].module_count;
        if (index < count) {
            return i;
        }
    }
    report_error(LNK_PROGRAM_ERROR, g_listing_index_error, 0, 0);
    fatal_exit();
#if !defined(_MSC_VER)
    // fatal_exit never returns, but nothing tells the native compiler so.
    return -1;
#endif
}

int SHC_CDECL input_for_module(int module)
{
    int i, j;

    g_inputs = g_input_table;
    g_symbol_modules = g_module_table;
    for (i = 0; i < g_input_count; i++) {
        if (g_inputs[i].exchange) {
            continue;
        }
        for (j = g_inputs[i].first_module; j != -1;
             j = g_symbol_modules[j].next) {
            if (j == module) {
                return i;
            }
        }
    }
    report_error(LNK_PROGRAM_ERROR, g_module_error, 0, 0);
    fatal_exit();
#if !defined(_MSC_VER)
    // fatal_exit never returns, but nothing tells the native compiler so.
    return -1;
#endif
}

void SHC_CDECL list_page(void *stream, int page, int mode)
{
    if (mode == LISTING_PRINT) {
        stock_fprintf(stream, g_page_break, '\f');
        stock_fprintf(stream, g_version_left, g_list_space, g_list_version);
        stock_fprintf(stream, g_page_right, g_page_label, page);
    } else {
        stock_fprintf(stream, g_page_top, g_list_space, g_page_label, page);
        stock_fprintf(stream, g_version_bottom, g_list_space, g_list_version);
    }
}

void SHC_CDECL list_map_heading(void *stream)
{
    stock_fprintf(stream, g_map_heading, g_list_space, g_map_title);
    stock_fprintf(stream, g_map_columns, 37, 37, g_section_label, g_start_label,
                  g_list_space, g_end_label, g_length_label);
    stock_fprintf(stream, g_map_subcolumns, g_list_space, 33, 33, g_unit_label,
                  g_module_label);
}
