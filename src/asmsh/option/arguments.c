// The command line's arguments, and the input files the first of them
// names.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_option.h"
#include "asmsh_sysrof.h"
#include "asmsh_tables.h"
#include <time.h>

// Print message on standard output and in the log, and end the run.
#define FAIL(message)                                                          \
    do {                                                                       \
        fprintf(stdout, "%s\n", message);                                      \
        write_log_line(message);                                               \
        close_log(FATAL_STATUS);                                               \
        stock_exit(FATAL_STATUS);                                              \
    } while (0)

// Fail with g_open_error and path, joined in buffer.
#define FAIL_TO_OPEN(path)                                                     \
    do {                                                                       \
        strcpy(buffer, g_open_error);                                          \
        strcat(buffer, path);                                                  \
        FAIL(buffer);                                                          \
    } while (0)

#if defined(_MSC_VER)
// parse_arguments reaches the name buffers through their block.
#define g_object_name g_dwi_state.object_name
#define g_listing_buffer g_dwi_state.listing_buffer
#define g_input_filename g_dwi_state.input_filename
#define g_ws_name g_dwi_state.ws_name
#define g_log_filename g_dwi_state.log_filename
#endif

void SHC_CDECL parse_arguments(int argc, char **argv)
{
    int have_file, mode, k, ret;
    int entries;
    char **command_args;
    time_t timestamp;
    char *time_text;
    char buffer[260];

    fprintf(stdout, g_banner_version, g_assembler_version);
    fprintf(stdout, g_banner_copyright, g_copyright_year);
    fprintf(stdout, g_banner_company, g_copyright_year);
#if defined(_MSC_VER)
    // The originals pass the license as fprintf's format. The native
    // compiler refuses a format that is no literal.
    fprintf(stdout, g_banner_license);
#else
    fputs(g_banner_license, stdout);
#endif
    mode = parse_ws_option(argc, argv, &entries, &command_args);
    if (mode == -1) {
        mode = parse_subcommand(argc, argv, &entries, &command_args);
    }
    if (mode == ARGUMENT_FILE_ERROR) {
        FAIL_TO_OPEN(g_ws_name);
    } else if (mode == ARGUMENT_SYNTAX_ERROR) {
        FAIL(g_invalid_command);
    } else if (mode == ARGUMENT_MEMORY_ERROR) {
        FAIL(g_memory_error);
    }
    mode = parse_log_option(entries, command_args);
    if (mode == ARGUMENT_FILE_ERROR) {
        FAIL_TO_OPEN(g_log_filename);
    } else if (mode == ARGUMENT_SYNTAX_ERROR) {
        FAIL(g_invalid_command);
    }
    if (entries <= 1) {
        FAIL(g_missing_input);
    }
    // From here mode is 1 once an option has come.
    have_file = 0;
    mode = 0;
    for (k = 1; entries > k; k++) {
        g_option_cursor = command_args[k];
        // R10's original jumps back here after each option. As a while,
        // its code is 5 bytes shorter.
    next_option:
        if (*g_option_cursor < 0 || *g_option_cursor > ' ') {
            if (*g_option_cursor != '/' && *g_option_cursor != '-') {
                if (k == 1 && !mode) {
                    if (have_file == 1) {
                        if (*g_option_cursor == ',') {
                            g_option_cursor++;
                        } else {
                            FAIL(g_invalid_command);
                        }
                    }
                    ret = parse_input_file();
                    if (ret == INPUT_TOO_LONG || ret == INPUT_UNOPENED) {
                        FAIL_TO_OPEN(g_input_filename);
                    } else if (ret == INPUT_NO_MEMORY) {
                        FAIL(g_memory_error);
                    } else if (ret == INPUT_REFUSED) {
                        FAIL(g_invalid_command);
                    } else {
                        have_file = 1;
                    }
                } else {
                    FAIL(g_invalid_command);
                }
            } else {
                if (!have_file) {
                    FAIL(g_missing_input);
                }
                mode = 1;
                ret = dispatch_option();
                if (ret == OBJECT_FILE_FAILED) {
                    FAIL_TO_OPEN(g_object_name);
                } else if (ret == LISTING_FILE_FAILED) {
                    FAIL_TO_OPEN(g_listing_buffer);
                } else if (ret == OPTION_INCLUDE) {
                    FAIL(g_memory_error);
                } else if (ret) {
                    FAIL(g_invalid_command);
                }
            }
            goto next_option;
        } else if ((*(const unsigned char *)g_option_cursor & 0xff) >= 0x80) {
            FAIL(g_invalid_command);
        }
    }
    resolve_outcode();
    if (!have_file) {
        FAIL(g_missing_input);
    }
    // ctime's text reads "Www Mmm dd hh:mm:ss yyyy". k becomes the month's
    // number, from 1.
    time(&timestamp);
    time_text = ctime(&timestamp);
    time_text += 4;
    for (k = 0; k < 12; k++) {
        if (!compare_name(time_text, g_months[k], 3, 0)) {
            break;
        }
    }
    k++;
    if (k >= 10) {
        k -= 10;
        g_module_stamp[2] = '1';
    } else {
        g_module_stamp[2] = '0';
    }
    g_module_stamp[3] = (unsigned char)('0' + k);
    time_text += 4;
    g_module_stamp[4] = *time_text++;
    g_module_stamp[5] = *time_text++;
    time_text++;
    g_module_stamp[6] = *time_text++;
    g_module_stamp[7] = *time_text++;
    time_text++;
    g_module_stamp[8] = *time_text++;
    g_module_stamp[9] = *time_text++;
    time_text++;
    g_module_stamp[10] = *time_text++;
    g_module_stamp[11] = *time_text++;
    time_text += 3;
    g_module_stamp[0] = *time_text++;
    g_module_stamp[1] = *time_text;
    for (k = 0; k < STAMP_BYTES; k++) {
        if ((signed char)g_module_stamp[k] == ' ') {
            g_module_stamp[k] = '0';
        }
    }
}

#if defined(_MSC_VER)
// parse_input_file reaches g_input_filename through g_file_state.
#undef g_input_filename
#define g_input_filename g_file_state.input_filename
#endif

int SHC_CDECL parse_input_file(void)
{
    int consumed, unquoted, status;

    if (check_option_path(g_option_cursor) == 1) {
        return INPUT_REFUSED;
    }
    consumed = scan_option_arg(SCAN_ITEM, g_option_cursor, PATH_NAME_BYTES,
                               g_input_filename, 0);
    if (consumed < 0) {
        return INPUT_TOO_LONG;
    } else if (!consumed) {
        return INPUT_UNOPENED;
    }
    g_option_cursor += consumed;
    unquoted = strip_outer_quotes(consumed, g_input_filename);
    if (unquoted < 1 || unquoted > PATH_NAME_LIMIT) {
        return INPUT_TOO_LONG;
    }
    consumed = unquoted;
    g_input_filename[consumed] = 0;
    status = queue_input_file(g_input_filename, consumed);
    return status;
}

int SHC_CDECL queue_input_file(char *path, int length)
{
    FILE *file;
    int split, stem_length, ext;
    char *new_file, *link, *cursor;
#if defined(_MSC_VER)
    unsigned int member;
#else
    char *member;
#endif

    split = split_source_path(path, length);
    if (split == PATH_TWO_DOTS) {
        return INPUT_UNOPENED;
    }
    stem_length = split >> 8;
    ext = split & 0xff;
    if (ext) {
        if (length - ext > PATH_STEM_LIMIT) {
            return INPUT_TOO_LONG;
        }
        file = fopen(path, g_explicit_source_mode);
        if (!file) {
            return INPUT_UNOPENED;
        }
    } else {
        if (length > PATH_STEM_LIMIT) {
            return INPUT_TOO_LONG;
        }
        copy_bytes(g_source_suffix, (unsigned char *)path + length,
                   SUFFIX_BYTES);
        length += SUFFIX_BYTES - 1;
        ext = SUFFIX_BYTES - 1;
        file = fopen(path, g_implicit_source_mode);
        if (!file) {
            return INPUT_UNOPENED;
        }
    }
    // R10's original stores fclose's result, which nothing reads.
    split = fclose(file);
    // Each name is followed by its terminator and the next name's address,
    // or 0: in the originals four bytes, the high byte first.
    new_file = (char *)malloc(length + (1 + sizeof(char *)));
    if (!new_file) {
        return INPUT_NO_MEMORY;
    }
    copy_bytes((const unsigned char *)path, (unsigned char *)new_file,
               length + 1);
#if defined(_MSC_VER)
    new_file[length + 1] = 0;
    new_file[length + 2] = 0;
    new_file[length + 3] = 0;
    new_file[length + 4] = 0;
#else
    member = NULL;
    memcpy(new_file + length + 1, &member, sizeof(member));
#endif
    if (!g_input_files) {
        g_input_prefix_length = (short)(length - ext);
        g_input_stem_length = (short)stem_length;
        g_input_files = new_file;
    } else {
        cursor = g_input_files;
        // R10's original jumps back here from the test of the link.
        // A loop in place of that jump makes R10's code 5 bytes longer.
    scan:
        for (; *cursor; cursor++) {
        }
        link = ++cursor;
#if defined(_MSC_VER)
        member = (unsigned int)*cursor++ << 24;
        member |= (*cursor++ & 0xff) << 16;
        member |= ((unsigned int)*cursor++ << 8) & 0xff00;
        if ((member |= *cursor & 0xff) != 0) {
#else
        memcpy(&member, link, sizeof(member));
        if (member) {
#endif
            cursor = (char *)member;
            goto scan;
        }
#if defined(_MSC_VER)
        *link++ = (char)((int)new_file >> 24);
        *link++ = (char)((int)new_file >> 16);
        *link++ = (char)((int)new_file >> 8);
        *link = (char)(int)new_file;
#else
        memcpy(link, &new_file, sizeof(new_file));
#endif
    }
    return 0;
}

int SHC_CDECL split_source_path(const char *text, int length)
{
    int out, i;
    const char *p;
    int stem_length, read;
    short dot_seen;

    // Only a ':' or a backslash ends the last part: a '/' is part of a
    // name.
    out = 0;
    stem_length = 0;
    read = 0;
    p = text + length - 1;
    dot_seen = 0;
    for (i = 0; i < length; i++) {
        if (*p == '.') {
            if (!dot_seen) {
                out = (read + 1) & 0xff;
                stem_length = 0;
                dot_seen = 1;
            } else {
                out = PATH_TWO_DOTS;
                return out;
            }
        } else if (*p == ':' || *p == '\\') {
            out |= (stem_length << 8) & 0xff00;
            return out;
        } else {
            stem_length++;
            read++;
        }
        p--;
    }
    out |= (stem_length << 8) & 0xff00;
    return out;
}
