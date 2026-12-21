// Join the arguments into one command, replace it from a response file,
// and parse its paths and options.
#include "cnvs_command.h"
#include <string.h>

// The longest option name, in bytes: RECORD's.
#define LONGEST_OPTION 6

// The original's C runtime reads the response file in text mode. The
// native build reads it the same way on any host, and keeps the reader's
// state in expand_response's text_flags.
#if !defined(_MSC_VER)
#include "shc_dos_text.h"
#define RESPONSE_GETC(stream) shc_dos_getc(stream, &text_flags)
#define RESPONSE_GETS(line, size, stream)                                      \
    shc_dos_fgets(line, size, stream, &text_flags)
#else
#define RESPONSE_GETC(stream) getc(stream)
#define RESPONSE_GETS(line, size, stream) fgets(line, size, stream)
#endif

int SHC_CDECL scan_token(int mode, const char *src, int limit, char *token,
                         int uppercase, int *leading)
{
    // VC4.0 matches the original with skipped, a second count of the
    // blanks. With count alone, VC4.0 emits 3 fewer bytes.
    int count, skipped, quoted;

    skipped = 0;
    quoted = 0;
    *token = 0;
    count = 0;
    while (*src == ' ' || *src == '\t') {
        src++;
        count++;
        skipped++;
    }
    *leading = skipped;
    for (;;) {
        if (mode == CNVS_SCAN_REST) {
            if (*src == 0) {
                break;
            }
        } else if (mode == CNVS_SCAN_PATH) {
            if (quoted == 1) {
                if ((CNVS_IS_ASCII(*src) && *src < ' ') || *src == '/' ||
                    *src == '=') {
                    break;
                }
                if (*src == '"') {
                    quoted = 0;
                }
            } else {
                if ((CNVS_IS_ASCII(*src) && *src <= ' ') || *src == '/' ||
                    *src == '=' || *src == '-') {
                    break;
                }
                if (*src == '"') {
                    quoted = 1;
                }
            }
        } else if (mode == CNVS_SCAN_LIST) {
            if ((CNVS_IS_ASCII(*src) && *src < '\t') ||
                (*src > '\t' && *src < ' ') || *src == '-' || *src == '/' ||
                *src == ',') {
                break;
            }
        } else if (mode == CNVS_SCAN_OPTION) {
            if ((CNVS_IS_ASCII(*src) && *src <= ' ') || *src == '-' ||
                *src == '/' || *src == '=') {
                break;
            }
        } else if (mode == CNVS_SCAN_FIELD) {
            if (quoted == 1) {
                if ((CNVS_IS_ASCII(*src) && *src < ' ') || *src == '/' ||
                    *src == ',' || *src == ':') {
                    break;
                }
                if (*src == '"') {
                    quoted = 0;
                }
            } else {
                if ((CNVS_IS_ASCII(*src) && *src <= ' ') || *src == '-' ||
                    *src == '/' || *src == ',' || *src == ':') {
                    break;
                }
                if (*src == '"') {
                    quoted = 1;
                }
            }
        }
        if (count > limit) {
            return -1;
        }
        *token = *src;
        if (uppercase == 1 && *token >= 'a' && *token <= 'z') {
            *token -= 'a' - 'A';
        }
        count++;
        token++;
        *token = 0;
        src++;
    }
    return count;
}

int SHC_CDECL parse_command(int argc, char **argv)
{
    char token[CNVS_PATH_TOKEN_BYTES], default_output[CNVS_PATH_TOKEN_BYTES];
    // VC4.0 matches the original with leading unsigned, though scan_token
    // stores an int. With an int, VC4.0 emits 22 fewer bytes.
    unsigned int leading;
    int have_input = 0, have_output = 0, saw_option = 0;
    int consumed;
    int index, result, end;

    if (join_arguments(argc, argv) == 1) {
        return 1;
    }
    g_response_option_index = 0;
    if (expand_response(argc, argv) == CNVS_RESPONSE_ERROR) {
        return 1;
    }
    while (*g_command_cursor) {
        consumed = scan_token(CNVS_SCAN_PATH, g_command_cursor,
                              CNVS_PATH_LIMIT + 2, token, 0, (int *)&leading);
        if (consumed == -1) {
            report_error(CNVS_BAD_FILENAME, token);
            return 1;
        }
        g_command_cursor += consumed;

        // A scan that took only blanks found no path. It stopped at '-',
        // '/', '=' or a control character, the command's end included.
        if (leading == (unsigned int)consumed) {
            if (*g_command_cursor != '-' && *g_command_cursor != '/') {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            g_command_cursor++;
            if (!have_input) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            consumed =
                scan_token(CNVS_SCAN_OPTION, g_command_cursor,
                           CNVS_OPTION_SCAN_LIMIT, token, 1, (int *)&leading);
            if (consumed == -1) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            g_command_cursor += consumed;
            if ((unsigned int)consumed - leading > LONGEST_OPTION) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            index = find_option(token, consumed - (int)leading);
            if (index == -1) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            if (g_options[index].apply(index) == 1) {
                return 1;
            }
            saw_option = 1;
        } else {
            if ((unsigned int)consumed - leading > CNVS_PATH_LIMIT) {
                report_error(CNVS_BAD_FILENAME, token);
                return 1;
            }
            if (saw_option == 1) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            if (!have_input) {
                result = set_input_path(token, consumed - (int)leading);
                have_input = 1;
                strcpy(default_output, token);
            } else if (!have_output) {
                result = set_output_path(token, 0, consumed - (int)leading);
                have_output = 1;
            } else {
                result = set_output_path(token, 1, consumed - (int)leading);
            }
            if (result == 1) {
                return 1;
            }
        }
    }
#if !defined(_MSC_VER)
    // One empty argument leaves nothing after the program name, so the
    // loop finds no input. The original has no such check. Its code
    // below names the output from default_output, never set.
    if (!have_input) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
#endif
    // With no output named, the output takes the input's name with its
    // extension replaced by .MOT. The search for the dot never reads
    // index 0, so "cnvs .abs" names .abs as its own output.
    if (!have_output) {
        end = 0;
        while (default_output[end]) {
            end++;
        }
        while (end > 0) {
            if (default_output[end] == '.') {
                default_output[end] = 0;
                break;
            }
            end--;
        }
        if (add_extension(default_output, CNVS_EXT_OUTPUT) == 1) {
            return 1;
        }
        strcpy(g_output->path, default_output);
    }
    return 0;
}

int SHC_CDECL join_arguments(unsigned int argc, char **argv)
{
    unsigned int total = 0;
    unsigned int i, length;
    char *dest = g_command_line;

    if (argc == 1) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    for (i = 0; i < argc; i++) {
        length = 0;
        while (argv[i][length]) {
            length++;
        }
        if (total + length > CNVS_COMMAND_LIMIT) {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        }
        strcpy(dest, argv[i]);
        dest += length;
        *dest = ' ';
        if (i >= argc - 1) {
            *dest = 0;
        }
        dest++;
        if (i == 0) {
            g_command_cursor = dest;
        }
        total += ++length;
    }
    return 0;
}

int SHC_CDECL expand_response(int argc, char **argv)
{
    const char *cursor;
    char path[CNVS_PATH_TOKEN_BYTES];
    // A read takes CNVS_RESPONSE_LINE_LIMIT + 2 bytes. The larger size only
    // reproduces the original's stack frame.
    char line[312];
    char option[CNVS_OPTION_SCAN_LIMIT + 2];
    int leading;
    int option_bytes, pos, quoted;
    unsigned int length, line_count;
    FILE *response;
    // Narrowed to ch, a byte 0xFF equals EOF and ends the count early.
    // The bytes after it escape CNVS_RESPONSE_BUDGET.
    signed char ch;
#if !defined(_MSC_VER)
    int text_flags = 0;
#endif

    (void)argc;
    if (*g_command_cursor != '-' && *g_command_cursor != '/') {
        return CNVS_NO_RESPONSE;
    }
    cursor = g_command_cursor + 1;
    option_bytes = scan_token(CNVS_SCAN_OPTION, cursor, CNVS_OPTION_SCAN_LIMIT,
                              option, 1, &leading);
#if !defined(_MSC_VER)
    if (option_bytes < 0) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return CNVS_RESPONSE_ERROR;
    }
#endif
    cursor += option_bytes;
    if (option_bytes) {
        g_response_option_index = find_option(option, option_bytes - leading);
        if (g_response_option_index != CNVS_OPTION_WS) {
            return CNVS_NO_RESPONSE;
        }
        while (CNVS_IS_ASCII(*cursor) && *cursor <= ' ') {
#if !defined(_MSC_VER)
            // NUL passes the test above, so the original's loop steps
            // past the command's terminator. The native build stops at
            // it.
            if (!*cursor) {
                break;
            }
#endif
            cursor++;
        }
        if (*cursor != '=') {
            report_error(CNVS_BAD_COMMAND, NULL);
            return CNVS_RESPONSE_ERROR;
        }
        cursor++;
        // scan_token skips the blanks just after '=', but counts them in
        // length. The path runs from the byte after them to the command's
        // end, blanks and all.
        length = scan_token(CNVS_SCAN_REST, cursor, CNVS_PATH_LIMIT, path, 0,
                            &leading);
        if (length && length <= CNVS_PATH_LIMIT) {
            if (add_extension(path, CNVS_EXT_RESPONSE) == 1) {
                return CNVS_RESPONSE_ERROR;
            }
            cursor += length;
            if (*cursor) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return CNVS_RESPONSE_ERROR;
            }
#if !defined(_MSC_VER)
            if (strlen(argv[0]) > CNVS_COMMAND_LIMIT) {
                report_error(CNVS_OUT_OF_MEMORY, NULL);
                return CNVS_RESPONSE_ERROR;
            }
#endif
            strcpy(g_command_line, argv[0]);
            response = fopen(path, g_response_mode);
            if (response) {
                length = 0;
                line_count = 1;
                for (;;) {
                    ch = (signed char)RESPONSE_GETC(response);
                    if (ch == '\n') {
                        line_count++;
                        length++;
                        continue;
                    } else if (ch == EOF) {
                        break;
                    }
                    length++;
                }
                // The original returns from each error below with the
                // response file still open. The native build closes it.
                if (!length) {
#if !defined(_MSC_VER)
                    fclose(response);
#endif
                    report_error(CNVS_BAD_COMMAND, NULL);
                    return CNVS_RESPONSE_ERROR;
                }
                if (length + line_count > CNVS_RESPONSE_BUDGET) {
#if !defined(_MSC_VER)
                    fclose(response);
#endif
                    report_error(CNVS_OUT_OF_MEMORY, NULL);
                    return CNVS_RESPONSE_ERROR;
                }
                rewind(response);
#if !defined(_MSC_VER)
                text_flags = 0;
#endif
                while (RESPONSE_GETS(line, CNVS_RESPONSE_LINE_LIMIT + 2,
                                     response)) {
                    for (pos = 0; line[pos]; pos++) {
                        if (line[pos] == '\n') {
                            line[pos] = 0;
                            break;
                        }
                    }
                    if (pos > CNVS_RESPONSE_LINE_LIMIT) {
#if !defined(_MSC_VER)
                        fclose(response);
#endif
                        report_error(CNVS_BAD_COMMAND, NULL);
                        return CNVS_RESPONSE_ERROR;
                    }
                    while (line[0] == ' ' || line[0] == '\t') {
#if !defined(_MSC_VER)
                        // strcpy between overlapping strings is undefined.
                        // The original's inline strcpy copies forward, which
                        // shifts the line left a byte.
                        memmove(line, line + 1, strlen(line));
#else
                        strcpy(line, line + 1);
#endif
                    }
#if !defined(_MSC_VER)
                    // For an empty line the loop below reads line[-1]. Such
                    // a line adds nothing to the command anyway.
                    if (!*line) {
                        continue;
                    }
#endif
                    pos = (int)strlen(line) - 1;
                    while ((line[pos] == ' ' || line[pos] == '\t') &&
                           pos >= 0) {
                        line[pos--] = 0;
                    }
                    quoted = 0;
                    for (pos = 0; line[pos]; pos++) {
                        if (line[pos] == '"') {
                            quoted = !quoted;
                        } else if ((line[pos] == ' ' || line[pos] == '\t') &&
                                   !quoted) {
#if !defined(_MSC_VER)
                            fclose(response);
#endif
                            report_error(CNVS_BAD_COMMAND, NULL);
                            return CNVS_RESPONSE_ERROR;
                        }
                    }
                    if (*line) {
#if !defined(_MSC_VER)
                        if (strlen(g_command_line) + strlen(line) + 1 >
                            CNVS_COMMAND_LIMIT) {
                            fclose(response);
                            report_error(CNVS_OUT_OF_MEMORY, NULL);
                            return CNVS_RESPONSE_ERROR;
                        }
#endif
                        strcat(g_command_line, g_response_separator);
                        strcat(g_command_line, line);
                    }
                }
                if (fclose(response) < 0) {
                    report_error(CNVS_CLOSE_ERROR, path);
                    return CNVS_RESPONSE_ERROR;
                }
                return CNVS_RESPONSE_EXPANDED;
            } else {
                report_error(CNVS_OPEN_ERROR, path);
                return CNVS_RESPONSE_ERROR;
            }
        } else {
            report_error(CNVS_BAD_COMMAND, NULL);
            return CNVS_RESPONSE_ERROR;
        }
    } else {
        report_error(CNVS_BAD_COMMAND, NULL);
        return CNVS_RESPONSE_ERROR;
    }
}
