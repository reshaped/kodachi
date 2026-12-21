// Print totals, the cross reference and section list, then close files.
#include "asmsh/text.h"
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"

#if defined(_MSC_VER)
// The Windows object refers to g_default_modes by this second name.
extern asmsh_default_modes g_finish_defaults;
#define g_default_modes g_finish_defaults
#endif

#if SHC_VC4
// R26's original loads a switch again at each test, as VC4.0 at /O2 does only
// for a volatile object. R10's code is the same either way.
#define MODE(mode) (*(volatile signed char *)&(mode))
#else
#define MODE(mode) ((signed char)(mode))
#endif

// The line that the messages are built in.
#define LINE ((char *)g_listing_buffer_line)

// Set skip_option to 0 for an option that is on, and to 1 for one that is
// off. An option is on when it is SWITCH_ON, or when it is unset while
// fallback holds.
#define CHECK_MODE(option, fallback)                                           \
    if (!MODE(option) && (fallback)) {                                         \
        skip_option = 0;                                                       \
    } else if ((signed char)(option) == SWITCH_ON) {                           \
        skip_option = 0;                                                       \
    } else {                                                                   \
        skip_option = 1;                                                       \
    }

// A total's message with its terminator, and the place and the length of the
// nnnnn that its count replaces.
#define TOTAL_BYTES 28
#define COUNT_AT 22
#define COUNT_DIGITS 5

// Print message with count in it: in the listing when list_visible is 1,
// then on standard output and in the log.
#define SHOW(message, count)                                                   \
    copy_bytes((const unsigned char *)(message), g_listing_buffer_line,        \
               TOTAL_BYTES);                                                   \
    decimal_field(count, COUNT_DIGITS, LINE + COUNT_AT);                       \
    if (list_visible == 1) {                                                   \
        print_listing_line(LINE, PAGE_SOURCE);                                 \
    }                                                                          \
    fprintf(stdout, "%s\n", LINE);                                             \
    write_log_line(LINE)

// The debug formats whose information is SYSROF's: DEBUG names none, and
// gets it.
#define SYSROF_DEBUG(mode) ((mode) == DEBUG_ON || (mode) == DEBUG_SYSROF)

void SHC_CDECL finish_assembly(void)
{
    short skip_option, remove_file, status;
    int closed;
    int list_visible;
    asmsh_source_file *source;

    CHECK_MODE(g_object_mode,
               (signed char)g_default_modes.object != SWITCH_OFF);
    if (!skip_option) {
        if (!DEBUG_MODE && (SYSROF_DEBUG(MODE(g_default_modes.debug)) ||
                            MODE(g_default_modes.debug) == DEBUG_DWARF)) {
            skip_option = 0;
        } else if (SYSROF_DEBUG(DEBUG_MODE) || DEBUG_MODE == DEBUG_DWARF) {
            skip_option = 0;
        } else {
            skip_option = 1;
        }
    }
    if (!skip_option) {
        skip_option = 1;
        for (source = g_source_files; source; source = source->next) {
            if (source->truncated == 1) {
                g_warning_count++;
                skip_option = 0;
            }
        }
    }
    list_visible = 0;
    if (!MODE(g_list_mode)) {
        if ((signed char)g_default_modes.listing == SWITCH_ON) {
            list_visible = 1;
        }
    } else if ((signed char)g_list_mode == SWITCH_ON) {
        list_visible = 1;
    } else if (g_listing_path && (g_error_count || g_warning_count)) {
        list_visible = 1;
    }
    if (!skip_option) {
        for (source = g_source_files; source; source = source->next) {
            if (source->truncated == 1) {
                strcpy(LINE, g_truncation_warning);
                strncpy(LINE + strlen(g_truncation_warning),
                        (const char *)source->path, 255 - strlen(LINE));
#if !defined(_MSC_VER)
                // strncpy leaves a path that fills the line unterminated.
                LINE[255] = 0;
#endif
                write_console_line(LINE);
                LINE[g_page_width] = 0;
                if (list_visible == 1) {
                    print_listing_line(LINE, PAGE_SOURCE);
                }
            }
        }
    }
    SHOW(TEXT_TOTAL_ERRORS, g_error_count);
    SHOW(TEXT_TOTAL_WARNINGS, g_warning_count);
    CHECK_MODE(g_list_mode, (signed char)g_default_modes.listing == SWITCH_ON);
    if (!skip_option) {
        CHECK_MODE(g_cross_reference,
                   (signed char)g_default_modes.cross_reference != SWITCH_OFF);
    }
    if (!skip_option) {
        print_symbols();
    }
    CHECK_MODE(g_list_mode, (signed char)g_default_modes.listing == SWITCH_ON);
    if (!skip_option) {
        CHECK_MODE(g_section_mode,
                   (signed char)g_default_modes.section != SWITCH_OFF);
    }
    if (!skip_option) {
        print_sections();
    }
    finish_object();
    CHECK_MODE(g_object_mode,
               (signed char)g_default_modes.object != SWITCH_OFF);
    if (!skip_option) {
        if (!MODE(g_abort_level) || (signed char)g_abort_level == ABORT_ERROR) {
            if (g_error_count > 0) {
                remove_file = 1;
            } else {
                remove_file = 0;
            }
        } else {
            if (g_error_count > 0 || g_warning_count > 0) {
                remove_file = 1;
            } else {
                remove_file = 0;
            }
        }
        if (g_keep_object == 1) {
            remove_file = 0;
        }
        if (FILE_FLAGS & FILE_OBJECT) {
            FILE_FLAGS &= ~FILE_OBJECT;
            status = object_close(g_object_file);
            if (status == -1) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
            }
        }
        if (remove_file == 1) {
            status = remove_output_file((const char *)g_object_path);
            if (status) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
            }
            if (g_elf_file) {
                status = remove_output_file(g_elf_filename);
                if (status) {
                    report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                }
            }
        }
    }
    if (FILE_FLAGS & FILE_PACKETS) {
        FILE_FLAGS &= ~FILE_PACKETS;
    }
    if (FILE_FLAGS & FILE_LISTING) {
        closed = fclose(g_listing_stream);
        if (closed) {
            report_error(ASMSH_LISTING_FILE_OUTPUT_ERROR, NULL);
        }
        FILE_FLAGS &= ~FILE_LISTING;
    }
    if (FILE_FLAGS & FILE_PRIMARY) {
        closed = fclose(g_primary_stream);
        if (closed) {
            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
        }
        FILE_FLAGS &= ~FILE_PRIMARY;
    }
    if (g_include_level > 0) {
        closed = fclose(g_input_streams[g_include_level - 1]);
        if (closed) {
            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
        }
    }
    g_include_level = 0;
    if (FILE_FLAGS & FILE_EXPAND) {
        FILE_FLAGS &= ~FILE_EXPAND;
        closed = fclose(g_expand_stream);
        if (closed) {
            report_error(ASMSH_EXPAND_FILE_IO_ERROR, NULL);
        }
    }
    // From here skip_option is 1 to write the .DWI file: for a run that
    // kept its object file and has SYSROF's debug information.
    skip_option = 0;
    if ((!OBJECT_MODE && (signed char)g_default_modes.object != SWITCH_OFF) ||
        g_object_mode == SWITCH_ON) {
        if (g_abort_level == ABORT_WARNING) {
            if (!g_warning_count && !g_error_count) {
                skip_option = 1;
            }
        } else if (!g_error_count) {
            skip_option = 1;
        }
        if (g_keep_object == 1) {
            skip_option = 1;
        }
    }
    if (skip_option == 1 &&
        (SYSROF_DEBUG(DEBUG_MODE) ||
         (!g_debug_mode && SYSROF_DEBUG(MODE(g_default_modes.debug))))) {
        emit_dwi();
    }
}
