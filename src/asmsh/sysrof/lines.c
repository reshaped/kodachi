// The line entries the first pass queues for the debug information, and
// the source files they name.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_macro.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_sysrof.h"

#if defined(_MSC_VER)
// The originals read the default modes by names of their own.
#define DEFAULT_OBJECT_MODE g_default_object_mode
#define DEFAULT_DEBUG_MODE g_default_debug_mode
#else
#define DEFAULT_OBJECT_MODE g_default_modes.object
#define DEFAULT_DEBUG_MODE g_default_modes.debug
#endif

#if SHC_VC4
// R26's originals test and clear INSTRUCTION_CALL in g_line_flags in
// memory, as VC4.0 at /O2 does only for a volatile object. R10's read the
// byte as unsigned to test it and as signed to clear it, which VC4.0 at /Od
// builds as MOVZX and MOVSX.
#define LINE_FLAGS (*(volatile unsigned char *)&g_line_flags)
#define SIGNED_LINE_FLAGS (*(volatile signed char *)&g_line_flags)
#else
#define LINE_FLAGS g_line_flags
#define SIGNED_LINE_FLAGS g_line_flags
#endif

// Whether a macro call, an .AWHILE or an .AREPEAT is being expanded.
#define EXPANDING                                                              \
    (g_macro_depth > 0 || g_awhile_depth > 0 || g_arepeat_depth > 0)

// Lay out a value's eight bytes in buffer from place first on, the high
// word's first. word_at is the value's word by the index word, and the two
// indexes are the caller's.
#define PUT_VALUE(word_at, word, at, first)                                    \
    for ((word) = 0; (word) < 2; (word)++) {                                   \
        for ((at) = 0; (at) < 4; (at)++) {                                     \
            position = (short)(4 * (word) + (at) + (first));                   \
            buffer[position] = (unsigned char)((word_at) >> (24 - (at) * 8));  \
        }                                                                      \
    }

// The most lines and source lines a line entry can number.
#define LINE_LIMIT 0xffff

void SHC_CDECL open_line_entry(unsigned char state)
{
    short i;
    unsigned char buffer[256];
    short wanted_format, result, position;
    short j;
    asmsh_value_words address;

    if ((g_section->flags & SECTION_TYPE) == SECTION_DUMMY) {
        return;
    }
    if ((signed char)g_line_expanded) {
        return;
    }
    if ((signed char)g_line_pending == 2) {
        return;
    }
    if (EXPANDING) {
        return;
    }
    if (!g_object_mode && (signed char)DEFAULT_OBJECT_MODE == SWITCH_OFF) {
        return;
    } else if (g_object_mode == SWITCH_OFF) {
        return;
    }
    if (!g_debug_mode && (signed char)DEFAULT_DEBUG_MODE == DEBUG_SYSROF) {
        wanted_format = FORMAT_SYSROF;
    } else if (g_debug_mode == DEBUG_SYSROF || g_debug_mode == DEBUG_ON) {
        wanted_format = FORMAT_SYSROF;
    } else if (!g_debug_mode &&
               (signed char)DEFAULT_DEBUG_MODE == DEBUG_DWARF) {
        wanted_format = FORMAT_DWARF;
    } else if (g_debug_mode == DEBUG_DWARF) {
        wanted_format = FORMAT_DWARF;
    } else if (!g_debug_mode && (signed char)DEFAULT_DEBUG_MODE == DEBUG_ON) {
        wanted_format = FORMAT_SYSROF;
    } else {
        wanted_format = FORMAT_NONE;
    }
    if (wanted_format == FORMAT_SYSROF || wanted_format == FORMAT_DWARF) {
        if (!((signed char)g_file_flags & FILE_LINES)) {
            if (!g_line_temp_path) {
                select_output_path(PATH_LINES);
            }
            g_line_stream = open_record_queue(&LINE_QUEUE, "w");
            if (!g_line_stream) {
                report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
            }
            g_file_flags = (signed char)g_file_flags | FILE_LINES;
        }
        if (g_line_serial > LINE_LIMIT) {
            report_error(ASMSH_LINE_NUMBER_OVERFLOW, NULL);
            return;
        }
        if (g_source_node->count >= 2) {
            g_source_node->section = g_section_id;
            value_subtract(&LOCATION, &g_section->base, &address.value);
            g_source_node->offset.high = address.value.high;
            g_source_node->offset.low = address.value.low;
        } else {
            // Both originals count the line in the if and report in the
            // else. Turned around, R10's code is 5 bytes shorter and R26's
            // 4.
            if (g_line_count != LINE_LIMIT) {
                g_line_count++;
            } else {
                report_error(ASMSH_LINE_NUMBER_OVERFLOW, NULL);
                return;
            }
            buffer[0] = (unsigned char)(g_line_file >> 8);
            buffer[1] = (unsigned char)g_line_file;
            buffer[2] = (unsigned char)(g_line_number >> 8);
            buffer[3] = (unsigned char)g_line_number;
            buffer[4] = (unsigned char)(g_section_id >> 8);
            buffer[5] = (unsigned char)g_section_id;
            value_subtract(&LOCATION, &g_section->base, &address.value);
            PUT_VALUE(address.signed_words[i], i, j, 6);
            result = queue_record(buffer, LINE_OPEN_BYTES, &LINE_QUEUE);
            if (result != LINE_OPEN_BYTES) {
                report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
            }
            if (wanted_format == FORMAT_DWARF) {
                result = (short)count_line_run(g_line_file, g_section_id);
                if (result) {
                    report_error(ASMSH_MEMORY_OVERFLOW_958, NULL);
                }
            }
        }
        if ((signed char)g_line_pending == 1) {
            g_line_pending = 2;
            g_line_state = LINE_MAPPED;
        } else {
            g_line_state = state;
        }
    }
}

void SHC_CDECL close_statement_line(void)
{
    unsigned char buffer[256];
    asmsh_value_words address;
    short j, i, result, position;

    if ((signed char)g_line_expanded) {
        return;
    }
    if ((signed char)g_line_state != LINE_STATEMENT) {
        return;
    }
    value_subtract(&LOCATION, &g_section->base, &address.value);
    PUT_VALUE(address.signed_words[i], i, j, 0);
    // Both originals store buffer[8] in each arm. With one store before
    // the test, each one's code is 7 bytes shorter.
    if ((LINE_FLAGS & INSTRUCTION_CALL) == INSTRUCTION_CALL) {
        buffer[8] = 0;
        buffer[9] = 1;
    } else {
        buffer[8] = 0;
        buffer[9] = 0;
    }
    g_line_flags = (signed char)g_line_flags & ~INSTRUCTION_CALL;
    result = queue_record(buffer, LINE_CLOSE_BYTES, &LINE_QUEUE);
    if (result != LINE_CLOSE_BYTES) {
        report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
    }
    g_line_state = LINE_CLOSED;
}

void SHC_CDECL close_expansion_line(unsigned char force)
{
    unsigned char buffer[256];
    asmsh_value_words address;
    short i, position, j, result;

    if ((signed char)g_line_state != LINE_EXPANSION) {
        return;
    }
    if (!(signed char)force && EXPANDING) {
        return;
    }
    value_subtract(&LOCATION, &g_section->base, &address.value);
    PUT_VALUE(address.signed_words[i], i, j, 0);
    buffer[8] = 0;
    buffer[9] = 0;
    LINE_FLAGS = (signed char)LINE_FLAGS & ~INSTRUCTION_CALL;
    result = queue_record(buffer, LINE_CLOSE_BYTES, &LINE_QUEUE);
    if (result != LINE_CLOSE_BYTES) {
        report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
    }
    g_line_state = LINE_CLOSED;
}

// The longest path a source file's records hold whole.
#define RECORD_PATH_BYTES 251

void SHC_CDECL add_source_file(const char *path, const char *short_name)
{
    asmsh_source_file *file;
    // The DWARF test adds the length of the current directory's path,
    // which is always empty.
    char current_path[256];
    int index, directory_length, expanded_size, status;

    file = malloc(sizeof(*file));
    if (!file) {
        report_error(ASMSH_MEMORY_OVERFLOW_906, NULL);
    }
    file->next = NULL;
    status = absolute_path(path, (char *)file->path);
    if (!status) {
        strcpy((char *)file->path, path);
        file->truncated = 1;
        file->length = (short)strlen(path);
    }
    // Both originals store the length as the loop ends. With the store after
    // a loop that tests the byte, each one's code is 5 bytes shorter.
    for (index = 0;; index++) {
        if ((signed char)file->path[index] == 0) {
            file->length = (short)index;
            break;
        }
    }
    if (g_debug_mode == DEBUG_DWARF ||
        (!g_debug_mode && (signed char)DEFAULT_DEBUG_MODE == DEBUG_DWARF)) {
        current_path[0] = 0;
        directory_length = strlen(current_path);
        expanded_size = directory_length + file->length;
        if (expanded_size <= RECORD_PATH_BYTES) {
            file->truncated = 0;
        } else {
            file->truncated = 1;
        }
    } else if (file->length <= RECORD_PATH_BYTES) {
        file->truncated = 0;
    } else {
        file->truncated = 1;
        for (index = 0;; index++) {
            file->path[index] = *short_name++;
            if ((signed char)file->path[index] == 0) {
                file->length = (short)index;
                break;
            }
        }
    }
    if ((short)g_source_count == 0) {
        g_source_files = file;
    } else {
        g_source_tail->next = file;
    }
    g_source_tail = file;
    g_source_count++;
}

void SHC_CDECL close_mapped_lines(unsigned char force)
{
    unsigned char buffer[256];
    asmsh_value_words address;
    int idx;
    short offset, i, position, result;
    int map_count;
    asmsh_line_map *ref;

    g_line_pending = 0;
    if (!(signed char)force && EXPANDING) {
        return;
    }
    if ((signed char)g_line_state != LINE_MAPPED) {
        return;
    }
    map_count = g_source_node->count;
    if (map_count >= 2) {
        // ASMSH_INTERNAL_ERROR_960 ends the run before a NULL ref is
        // read.
        ref = g_source_node->map;
        for (idx = 0; idx < map_count; idx++) {
            ref = ref->previous;
            if (!ref) {
                report_error(ASMSH_INTERNAL_ERROR_960, NULL);
            }
        }
        for (idx = 0; idx < map_count; idx++) {
            // R10's original counts the line in the if and reports in the
            // else. Turned around, its code is 5 bytes shorter.
            if (g_line_count != LINE_LIMIT) {
                g_line_count++;
            } else {
                report_error(ASMSH_LINE_NUMBER_OVERFLOW, NULL);
                return;
            }
            buffer[0] = (unsigned char)(ref->file >> 8);
            buffer[1] = (unsigned char)(ref->file & 0xff);
            buffer[2] = (unsigned char)(ref->line >> 8);
            buffer[3] = (unsigned char)(ref->line & 0xff);
            buffer[4] = (unsigned char)(g_source_node->section >> 8);
            buffer[5] = (unsigned char)g_source_node->section;
            PUT_VALUE(VALUE_WORDS(g_source_node->offset)->signed_words[i], i,
                      offset, 6);
            value_subtract(&LOCATION, &g_section->base, &address.value);
            PUT_VALUE(address.signed_words[i], i, offset, LINE_OPEN_BYTES);
            buffer[22] = 0;
            buffer[23] = 0;
            SIGNED_LINE_FLAGS &= ~INSTRUCTION_CALL;
            result = queue_record(buffer, LINE_OPEN_BYTES, &LINE_QUEUE);
            if (result != LINE_OPEN_BYTES) {
                report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
            }
            result = queue_record(buffer + LINE_OPEN_BYTES, LINE_CLOSE_BYTES,
                                  &LINE_QUEUE);
            if (result != LINE_CLOSE_BYTES) {
                report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
            }
            result = (short)count_line_run(ref->file, g_source_node->section);
            if (result) {
                report_error(ASMSH_MEMORY_OVERFLOW_958, NULL);
            }
            ref = ref->next;
        }
    } else {
        value_subtract(&LOCATION, &g_section->base, &address.value);
        PUT_VALUE(address.signed_words[i], i, offset, 0);
        buffer[8] = 0;
        buffer[9] = 0;
        SIGNED_LINE_FLAGS &= ~INSTRUCTION_CALL;
        result = queue_record(buffer, LINE_CLOSE_BYTES, &LINE_QUEUE);
        if (result != LINE_CLOSE_BYTES) {
            report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
        }
    }
    g_line_state = LINE_CLOSED;
    g_source_node->count = 0;
}
