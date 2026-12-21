// Report each error to stdout and to an open report. Run one conversion:
// reset the state, parse the command, convert the input by its format,
// and report how it ended.
#include "cnvs_driver.h"
#include <string.h>

// A SYSROF file starts with its kind table's tag. That is kind 0, with
// the bit that marks a group's last record.
#define KIND_TABLE_TAG 0x80
// An ELF file starts with this byte and then "ELF".
#define ELFMAG0 0x7f

int SHC_CDECL report_error(int code, const char *argument)
{
    g_error = code;
    code = -code - 1;
    switch (g_messages[code].kind) {
    case CNVS_PLAIN_ERROR:
        stock_printf(g_messages[code].format);
        if (g_report.is_open &&
            stock_fprintf(g_report.stream, g_messages[code].format) == EOF) {
            report_error(CNVS_WRITE_ERROR, g_report.path);
        }
        break;
    case CNVS_NAMED_ERROR:
        stock_printf(g_messages[code].format, argument);
        if (g_report.is_open &&
            stock_fprintf(g_report.stream, g_messages[code].format, argument) ==
                EOF) {
            report_error(CNVS_WRITE_ERROR, g_report.path);
        }
        break;
    case CNVS_NAMED_WARNING:
        stock_printf(g_messages[code].format, argument);
        if (g_report.is_open &&
            stock_fprintf(g_report.stream, g_messages[code].format, argument) ==
                EOF) {
            report_error(CNVS_WRITE_ERROR, g_report.path);
        }
        g_error = 0;
        break;
    }
    return 0;
}

void SHC_CDECL cnvs_main(int argc, char **argv)
{
    cnvs_elf_header header;
    cnvs_segment *segments;
    int format, status;
    // The original compares g_error in memory at each test. Without this
    // pointer, VC4.0 loads g_error into EAX before each test.
    const int *error = &g_error;

    initialize_converter(CNVS_START_CONVERSION);
    parse_command(argc, argv);
    if (!*error) {
        format = detect_format();
        if (!*error) {
            if (g_log_requested == 1) {
                open_report_stream(&g_report);
                initialize_converter(CNVS_WRITE_REPORT_BANNER);
            }
            if (format == CNVS_ELF) {
                read_elf_headers(&header, &segments);
            } else if (format == CNVS_SYSROF) {
                read_sysrof_header();
            }
            if (!*error) {
                prepare_outputs();
                if (!*error) {
                    if (format == CNVS_ELF) {
                        validate_elf_ranges();
                        if (!*error) {
                            convert_elf(&header, segments);
                        }
                    } else if (format == CNVS_SYSROF) {
                        prepare_sysrof_ranges();
                        if (!*error) {
                            convert_sysrof();
                        }
                    }
                }
            }
        }
    }
    finish_conversion();
    status = *error != 0;
    if (g_report.is_open) {
        if (stock_fprintf(g_report.stream, g_exit_message, status) == -1) {
            report_error(CNVS_WRITE_ERROR, g_report.path);
        }
        close_report_stream(&g_report);
    }
    stock_exit(*error != 0);
}

int SHC_CDECL initialize_converter(int mode)
{
    int result;

    if (mode == CNVS_START_CONVERSION) {
        stock_printf(g_banner_title);
        stock_printf(g_banner_copyright);
        stock_printf(g_banner_system);
        stock_printf(g_banner_license);
        g_output = &g_first_output;
        g_initial_output = &g_first_output;
        g_payload_cursor = g_payload;
        g_command_cursor = g_command_line;
        g_source = &g_input.records;
        g_log = &g_report;
        g_srecord_cursor = (unsigned char *)g_record_words;
        g_error = 0;
        g_input.records.path = g_input_path;
        g_input.records.page_offset = 0;
        g_input.records.next_cursor = 0;
        g_record_data = g_payload;
        g_output->pending_bytes = 0;
        g_output->record = g_record_words;
        g_output->first_segment = 0;
        g_output->last_segment = 0;
        g_output->range_kind = CNVS_FULL_OUTPUT;
        g_output->range_bytes = 0;
        g_output->has_prior_data = 0;
        g_output->first = 0;
        g_output->last = 0;
        g_output->next = NULL;
        g_log_requested = 0;
        g_forced_record_type = 0;
        g_append_s9 = 0;
        g_little_endian = 0;
        g_report.path = g_report_path;
        return 0;
    }
    // When the report failed to open, the original reads result
    // uninitialized. The native build reports no error.
#if !defined(_MSC_VER)
    result = 0;
    if (g_report.stream != NULL) {
#else
    // The original tests the stream as greater than zero, an unsigned
    // comparison. Tested with !=, VC4.0 makes JE where the original has
    // JBE.
    if (g_report.stream > (FILE *)0) {
#endif
        result = stock_fprintf(g_report.stream, g_banner_format, g_banner_title,
                               g_banner_copyright, g_banner_system,
                               g_banner_license);
    }
    if (result == -1) {
        report_error(CNVS_WRITE_ERROR, g_report.path);
    }
    return 0;
}

int SHC_CDECL finish_conversion(void)
{
    free_outputs();
    if (g_input.records.is_open) {
        close_input(&g_input.records);
    }
    if (!g_error) {
        stock_printf(g_completed);
        if (g_report.is_open &&
            stock_fprintf(g_report.stream, g_completed) == EOF) {
            report_error(CNVS_WRITE_ERROR, g_report.path);
        }
    } else {
        stock_printf(g_aborted);
        if (g_report.is_open &&
            stock_fprintf(g_report.stream, g_aborted) == EOF) {
            report_error(CNVS_WRITE_ERROR, g_report.path);
        }
    }
    return 0;
}

int SHC_CDECL detect_format(void)
{
    // A read takes 4 bytes. The larger size only reproduces the original's
    // stack frame.
    char magic[5];
    int format;

    open_input_stream(&g_input.buffered);
    if (!g_error) {
        if ((int)fread(magic, 1, 4, g_input.buffered.stream) < 4) {
            if (ferror(g_input.buffered.stream)) {
                report_error(CNVS_READ_ERROR, g_input.buffered.path);
            } else {
                report_error(CNVS_BAD_FORMAT, g_input.buffered.path);
            }
            format = -1;
        } else if ((unsigned char)magic[0] == KIND_TABLE_TAG) {
            format = CNVS_SYSROF;
        } else if (magic[0] == ELFMAG0) {
            if (strncmp(magic + 1, g_elf_magic, 3) == 0) {
                format = CNVS_ELF;
            } else {
                report_error(CNVS_BAD_FORMAT, g_input.buffered.path);
                format = -1;
            }
        } else {
            report_error(CNVS_BAD_FORMAT, g_input.buffered.path);
            format = -1;
        }
        close_input_stream(&g_input.buffered);
        if (g_error) {
            format = -1;
        }
    } else {
        format = -1;
    }
    return format;
}
