// The linker's run: its banner, then each link's commands, symbols, layout and
// output, then the log and the exit.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_demangle.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_listing.h"
#include "lnk_symbols.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

short SHC_CDECL select_debug_format(void)
{
#if SHC_VC4
    // VC4.1 merges the default paths with the table cases unless they store
    // g_debug_format through a volatile. The test below reads it back. R10's
    // code also moves status as 16 bits, so it is a short there.
#define CLEAR_FORMAT() (*(volatile int *)&g_debug_format = 0)
    short status = 0;
#else
#define CLEAR_FORMAT() (g_debug_format = 0)
    int status = 0;
#endif
    int mode = g_debug_modes[g_enable_sdebug][g_debug];
    int row = g_format - 1;

    // Both originals jump through a table to a copy of the lookup for each
    // value of g_rof_formats. VC4.1 and VC5.0 build the copies only from a case
    // for each value. With one lookup by g_rof_formats - 1, they build one.
    if (g_form == LNK_FORM_RELOCATABLE) {
        switch (g_rof_formats) {
        case 1:
            g_debug_format = g_debug_tables[1][0][row * DEBUG_MODES + mode];
            break;
        case 2:
            g_debug_format = g_debug_tables[1][1][row * DEBUG_MODES + mode];
            break;
        case 3:
            g_debug_format = g_debug_tables[1][2][row * DEBUG_MODES + mode];
            break;
        case 4:
            g_debug_format = g_debug_tables[1][3][row * DEBUG_MODES + mode];
            break;
        case 5:
            g_debug_format = g_debug_tables[1][4][row * DEBUG_MODES + mode];
            break;
        case 6:
            g_debug_format = g_debug_tables[1][5][row * DEBUG_MODES + mode];
            break;
        case 7:
            g_debug_format = g_debug_tables[1][6][row * DEBUG_MODES + mode];
            break;
        default:
            CLEAR_FORMAT();
            break;
        }
    } else {
        switch (g_rof_formats) {
        case 1:
            g_debug_format = g_debug_tables[0][0][row * DEBUG_MODES + mode];
            break;
        case 2:
            g_debug_format = g_debug_tables[0][1][row * DEBUG_MODES + mode];
            break;
        case 3:
            g_debug_format = g_debug_tables[0][2][row * DEBUG_MODES + mode];
            break;
        case 4:
            g_debug_format = g_debug_tables[0][3][row * DEBUG_MODES + mode];
            break;
        case 5:
            g_debug_format = g_debug_tables[0][4][row * DEBUG_MODES + mode];
            break;
        case 6:
            g_debug_format = g_debug_tables[0][5][row * DEBUG_MODES + mode];
            break;
        case 7:
            g_debug_format = g_debug_tables[0][6][row * DEBUG_MODES + mode];
            break;
        default:
            CLEAR_FORMAT();
            break;
        }
    }
#undef CLEAR_FORMAT
    if (!g_debug_format) {
        status = -1;
    }
    return status;
}

void SHC_CDECL run_linker(int argc, const char **argv)
{
    int i, command, status;

    g_link_argc = argc;
    for (i = 0; i < argc; i++) {
        g_link_argv[i] = argv[i];
    }
    stock_printf(g_log_text, g_log_version);
    stock_printf(g_log_text, g_log_copyright);
    stock_printf(g_log_text, g_log_systems);
    stock_printf(g_log_text, g_log_license);
    stock_printf(g_newline);
    g_subcommand_seen = 0;
    g_subcommand_file = stock_iob;
    g_abort_requested = 0;
    g_interactive = 0;
    g_log_seen = 0;
    g_log_stream = 0;
    g_ws_mode = 0;
    init_demangle_buffers();
    do {
        if (g_interactive == 1) {
            free_tables();
            g_link_argc = 0;
        }
        set_link_date();
        initialize_tables();
        command = run_link_commands();
        if (command != LNK_COMMAND_END && command != LNK_COMMAND_EXIT) {
            fatal_exit();
        } else {
            report_edits();
            if (g_exchange_count > 0) {
                report_exchanges();
            }
            search_libraries();
            group_input_sections();
            if (!g_output_modules) {
                report_error(LNK_ILLEGAL_PARAMETER, 0, 0, 0);
                fatal_exit();
            }
            if (g_rom_count > 0) {
                apply_rom();
            }
            if (g_definition_count > 0) {
                report_definitions();
            }
            check_duplicates();
            report_imports();
            layout_sections();
            if (g_output_mode != LNK_OPTION_OFF) {
                // select_debug_format returns a short. Both originals widen it
                // with MOVSX before the test. VC4.1 and VC5.0 do so only
                // through status. Tested directly, it stays in AX.
                if (g_unresolved == 1 && g_udfcheck == 1 &&
                    g_form != LNK_FORM_RELOCATABLE) {
                    g_names = g_string_table;
                    report_error(LNK_NO_ABSOLUTE_MODULE, g_names + g_output_id,
                                 0, 0);
                } else if ((status = select_debug_format()) != 0) {
                    report_error(LNK_ILLEGAL_PARAMETER, 0, 0, 0);
                    fatal_exit();
                } else {
                    switch (g_debug_format) {
                    case LNK_WRITE_ROF_INDEX:
                    case LNK_WRITE_ROF_DEBUG:
                    case LNK_WRITE_ROF:
                    case LNK_WRITE_ROF_DEBUG_1:
                    case LNK_WRITE_ROF_DEBUG_INDEX:
                    case LNK_WRITE_ROF_MIXED_INDEX:
                    case LNK_WRITE_ROF_BARE:
                        output_rof_object();
                        break;
                    case LNK_WRITE_ROF_PAIR:
                    case LNK_WRITE_ROF_PAIR_2:
                        output_rof_pair();
                        break;
                    case LNK_WRITE_ELF_SIDECAR:
                    case LNK_WRITE_ELF:
                        build_elf();
                        break;
                    case LNK_WRITE_DEBUG_ELF:
                    case LNK_WRITE_DEBUG_ELF_2:
                        build_debug_elf();
                        break;
                    case LNK_WRITE_SYSROFPLUS_SIDECAR:
                    case LNK_WRITE_SYSROFPLUS:
                        output_sysrof();
                        break;
                    default:
                        report_error(LNK_PROGRAM_ERROR, g_format_error, 0, 0);
                        fatal_exit();
                        break;
                    }
                }
            }
            if (g_start_count && g_check_section) {
                warn_unplaced_sections();
            }
            if (g_fsymbol == 1) {
                output_fsymbol();
            }
            if (g_print_mode == LNK_OPTION_ON) {
                finish_listing(0);
            }
        }
        if (g_log_seen) {
            write_log();
        }
    } while (command == LNK_COMMAND_END);
    free_demangle_buffers();
    stock_printf(g_completed_message);
    exit_linker(0);
}

void SHC_CDECL set_link_date(void)
{
    long now;

    stock_time(&now);
    g_link_time = stock_localtime(&now);
    date_field(g_link_time->year, g_linker_date, 2);
    date_field(g_link_time->month + 1, g_linker_date + 2, 2);
    date_field(g_link_time->day, g_linker_date + 4, 2);
    date_field(g_link_time->hour, g_linker_date + 6, 2);
    date_field(g_link_time->minute, g_linker_date + 8, 2);
    date_field(g_link_time->second, g_linker_date + 10, 2);
}

void SHC_CDECL date_field(int value, char *p, int width)
{
    for (; width > 0; --width) {
        p[width - 1] = g_date_digits[value % 10];
        value /= 10;
    }
}

void SHC_CDECL fatal_exit(void)
{
    if (g_print_mode == LNK_OPTION_ON) {
        finish_listing(1);
    }
    stock_printf(g_abort_message);
    exit_linker(1);
}

short SHC_CDECL write_log(void)
{
    int i;
    int *invocations = g_invocation_table;
    lnk_subcommand_line *sub = g_subcommand_table;
#if SHC_VC5
    const char *names;
#endif

    g_names = g_string_table;
    if (!g_log_stream) {
        g_log_stream = stock_fopen(g_names + g_log_id, g_log_mode);
        if (!g_log_stream) {
            report_error(LNK_CANNOT_OPEN, g_names + g_log_id, 0, 0);
            g_abort_requested = 1;
            g_log_stream = LNK_LOG_FAILED;
            return 1;
        }
        stock_fprintf(g_log_stream, g_log_text, g_log_version);
        stock_fprintf(g_log_stream, g_log_text, g_log_copyright);
        stock_fprintf(g_log_stream, g_log_text, g_log_systems);
        stock_fprintf(g_log_stream, g_log_text, g_log_license);
        for (i = 1; i < g_invocation_count; ++i) {
            stock_fprintf(g_log_stream, g_command_entry,
                          g_string_table + invocations[i]);
        }
    }
    // The loop makes this test too, and both originals make it twice. Without
    // it here, VC4.1 makes the function 6 bytes shorter, and 78 of VC5.0's 348
    // bytes differ.
    if (g_subcommand_count) {
        for (i = 0; i < g_subcommand_count; ++i) {
#if SHC_VC5
            // R26's original loads g_string_table into EAX on each pass and
            // adds the line's offset from memory. VC5.0 builds that only
            // through names. Without names, it loads the offset first and
            // adds g_string_table from EBX.
            names = g_string_table;
            stock_fprintf(g_log_stream, g_line_format, names + sub[i].text);
#else
            stock_fprintf(g_log_stream, g_line_format,
                          g_string_table + sub[i].text);
#endif
        }
    }
    return 0;
}

void SHC_CDECL close_log(short aborted)
{
#if SHC_VC5
    int id;
#endif

    g_names = g_string_table;
    if (!aborted) {
        stock_fprintf(g_log_stream, g_log_text, g_log_done);
    } else {
        stock_fprintf(g_log_stream, g_log_text, g_log_abort);
    }
    stock_fprintf(g_log_stream, g_log_status, g_abort_requested);
    if (g_log_stream->flags & STREAM_ERROR) {
        report_error(LNK_CANNOT_WRITE, g_names + g_log_id, 0, 0);
        g_abort_requested = 1;
    }
    if (stock_fclose(g_log_stream) == -1) {
        g_names = g_string_table;
#if SHC_VC5
        // VC5.0 builds R26's close_log only with g_log_id read into id here.
        // Without id, it sums g_names and g_log_id for the LNK_CANNOT_WRITE
        // report above in ECX, where R26's original sums them in EAX. No
        // count of 0 to 255 unused names above close_log settles that tie.
        id = g_log_id;
        report_error(LNK_CANNOT_CLOSE, g_names + id, 0, 0);
#else
        report_error(LNK_CANNOT_CLOSE, g_names + g_log_id, 0, 0);
#endif
        g_abort_requested = 1;
    }
}

void SHC_CDECL exit_linker(short status)
{
    if (g_log_seen == 1) {
        lnk_stream *stream = g_log_stream;

        if (status) {
            if (stream != LNK_LOG_FAILED && !write_log()) {
                close_log(1);
            }
        } else if (stream != LNK_LOG_FAILED) {
            close_log(0);
        }
    }
    stock_exit(g_abort_requested);
}
