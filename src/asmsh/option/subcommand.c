// The files of arguments, -SUBCOMMAND's and -WS's, and the -LOG file.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_option.h"
#include "asmsh_tables.h"

// The longest line a file of arguments holds, and the bytes fgets reads
// for one.
#define ARGUMENT_LINE_LIMIT 300
#define ARGUMENT_LINE_READ 302

// The most bytes the arguments a file adds may take.
#define ARGUMENT_BYTES_LIMIT 32767

// Take the first byte off a line. The originals' strcpy copies onto its
// own source, which C leaves undefined. The native build moves the
// bytes.
#if defined(_MSC_VER)
#define DROP_BYTE(text, at) strcpy((text) + (at), (text) + ((at) + 1))
#else
#define DROP_BYTE(text, at)                                                    \
    memmove((text) + (at), (text) + ((at) + 1), strlen((text) + (at)))
#endif

// Whether text[at] is a blank to drop from the end of a line. The originals
// read text[at] before they test at, and so the byte before an empty
// line.
#if defined(_MSC_VER)
#define TRAILING_BLANK(text, at)                                               \
    (((text)[at] == ' ' || (text)[at] == '\t') && (at) >= 0)
#else
#define TRAILING_BLANK(text, at)                                               \
    ((at) >= 0 && ((text)[at] == ' ' || (text)[at] == '\t'))
#endif

// Whether the file has ended, c being what getc gave. The originals take a
// byte of 0xff for the end too, and then give the lines after it no room.
#if defined(_MSC_VER)
#define AT_END(file, c) ((c) == EOF)
#else
#define AT_END(file, c) (feof(file) || ferror(file))
#endif

#if SHC_VC4 && SHC_RELEASE == 5010
// R10's parse_subcommand reaches g_ws_name through its block.
#define g_ws_name g_dwi_state.ws_name
#elif SHC_RELEASE != 5010
// R26 holds one "r" for all the files it reads, under the packets'
// queue's name.
#define g_sub_scan_mode g_packet_read_mode
#define g_sub_read_mode g_packet_read_mode
#endif

int SHC_CDECL parse_subcommand(int argc, char **argv, int *count, char ***args)
{
    char option[24];
    char line_bytes[312], *from, *new_buffer, *option_place;
    int split, line_count, total_bytes, at, inside;
    int path_length, option_letters, left_alone;
    FILE *command_file;
    char byte;
    int outcome;
    UNUSED_LOCAL(int empty_slot);

    command_file = NULL;
    left_alone = 1;
    from = argv[argc - 1];
    while (*from) {
        if (*from == '-' || *from == '/') {
            option_place = from++;
            option_letters = scan_option_arg(SCAN_WORD, from, 20, option, 1);
            from += option_letters;
            if (find_option(option, option_letters) == OPTION_SUBCOMMAND) {
                if (*from != '=') {
                    return ARGUMENT_SYNTAX_ERROR;
                }
                from++;
                if (check_option_path(from) == 1) {
                    return ARGUMENT_SYNTAX_ERROR;
                }
                path_length = scan_option_arg(SCAN_WORD, from, PATH_NAME_LIMIT,
                                              g_ws_name, 0);
                if (!path_length || path_length > PATH_NAME_LIMIT) {
                    return ARGUMENT_FILE_ERROR;
                }
                g_ws_name[path_length] = 0;
                split = split_source_path(g_ws_name, path_length);
                if (split == PATH_TWO_DOTS) {
                    return ARGUMENT_FILE_ERROR;
                }
                if (!(split & 0xff00) && (split & 0xff) == 1) {
                    return ARGUMENT_FILE_ERROR;
                }
                from += path_length;
                if (*from) {
                    return ARGUMENT_SYNTAX_ERROR;
                }
                command_file = fopen(g_ws_name, g_sub_scan_mode);
                if (!command_file) {
                    return ARGUMENT_FILE_ERROR;
                }
                // Cut the argument where the option began. The originals
                // find that place again from the argument's end, back past
                // the path, the '=', the option's name and the '-'. R10's
                // subtracts the two lengths' sum, as VC4.0 at /Od builds one
                // expression. R26's subtracts path_length first, which VC4.0
                // at /O2 builds only from two statements.
#if SHC_VC4 && SHC_RELEASE == 5010
                *(from - (path_length + option_letters + 2)) = 0;
#elif SHC_VC4
                from -= path_length;
                from -= option_letters;
                from[-2] = 0;
#else
                *option_place = 0;
#endif
                break;
            } else {
                left_alone = 0;
            }
        } else {
            from++;
            left_alone = 0;
        }
    }
    // left_alone is 1 if the last argument holds nothing but the option.
    if (left_alone == 1 && argc == 3) {
        *count = argc - 1;
    } else {
        *count = argc;
    }
    *args = argv;
    if (command_file) {
        for (total_bytes = 0, line_count = 1;; total_bytes++) {
            byte = (char)getc(command_file);
            if (byte == '\n') {
                line_count++;
            } else if (AT_END(command_file, byte)) {
                break;
            }
        }
        if (!total_bytes) {
            return 0;
        }
        total_bytes += (int)(strlen(argv[*count - 1]) + line_count);
        if (total_bytes > ARGUMENT_BYTES_LIMIT) {
            return ARGUMENT_MEMORY_ERROR;
        }
        outcome = fclose(command_file);
        if (outcome < 0) {
            report_error(ASMSH_SUBCOMMAND_FILE_INPUT_ERROR, NULL);
        }
        command_file = fopen(g_ws_name, g_sub_read_mode);
        if (!command_file) {
            return ARGUMENT_FILE_ERROR;
        }
        g_ws_stream = command_file;
        g_ws_path = g_ws_name;
#if defined(_MSC_VER)
        new_buffer = (char *)malloc(total_bytes);
#else
        // total_bytes has no room for the ',' before a lone line that has no
        // newline. The originals write one byte past their allocation.
        new_buffer = (char *)malloc(total_bytes + 1);
#endif
        if (!new_buffer) {
            return ARGUMENT_MEMORY_ERROR;
        }
        strcpy(new_buffer, argv[*count - 1]);
        argv[*count - 1] = new_buffer;
        while (fgets(line_bytes, ARGUMENT_LINE_READ, command_file)) {
            for (at = 0; line_bytes[at]; at++) {
                if (line_bytes[at] == '\n') {
                    line_bytes[at] = 0;
                    break;
                }
            }
            if (at > ARGUMENT_LINE_LIMIT) {
                return ARGUMENT_SYNTAX_ERROR;
            }
            while (*line_bytes == ' ' || *line_bytes == '\t') {
                DROP_BYTE(line_bytes, 0);
            }
            for (at = (int)strlen(line_bytes) - 1;
                 TRAILING_BLANK(line_bytes, at); at--) {
                line_bytes[at] = 0;
            }
            // A blank outside quotes is refused. The scan starts at the
            // line's second byte, so it misses a quote that starts the
            // line, and takes what that quote opens as outside: "a b" is
            // refused, and "a" b passes as a b.
            inside = 0;
            for (at = 1; line_bytes[at]; at++) {
                if (line_bytes[at] == '"') {
                    if (!inside) {
                        inside = 1;
                    } else {
                        inside = 0;
                    }
                } else if ((line_bytes[at] == ' ' || line_bytes[at] == '\t') &&
                           !inside) {
                    return ARGUMENT_SYNTAX_ERROR;
                }
            }
            // Take the quotes out. Inside quotes, "" stands for one quote.
            // A quote left open is refused.
            inside = 0;
            for (at = 0;; at++) {
                if (line_bytes[at] == '"') {
                    if (!inside) {
                        DROP_BYTE(line_bytes, at);
                        at--;
                        inside = 1;
                    } else if (inside == 1) {
                        DROP_BYTE(line_bytes, at);
                        at--;
                        inside = 2;
                    } else if (inside == 2) {
                        inside = 1;
                    }
                } else if (!line_bytes[at]) {
                    if (inside == 1) {
                        return ARGUMENT_SYNTAX_ERROR;
                    }
                    break;
                } else if (inside == 2) {
                    inside = 0;
                }
            }
            if (*line_bytes != '-' && *line_bytes != '/' && *line_bytes &&
                *argv[*count - 1]) {
                strcat(argv[*count - 1], g_filename_separator);
            }
            strcat(argv[*count - 1], line_bytes);
        }
        outcome = fclose(command_file);
        if (outcome < 0) {
            report_error(ASMSH_SUBCOMMAND_FILE_INPUT_ERROR, NULL);
        }
    }
    return 0;
}

#if SHC_VC4 && SHC_RELEASE == 5010
#undef g_ws_name
#elif SHC_RELEASE != 5010
#undef g_sub_scan_mode
#undef g_sub_read_mode
#endif

#if defined(_MSC_VER)
// parse_log_option and parse_ws_option reach the name buffers through
// their block.
#define g_log_filename g_dwi_state.log_filename
#define g_ws_name g_dwi_state.ws_name
#endif

int SHC_CDECL parse_log_option(int argc, char **argv)
{
    char *start;
    int bare_length;
    FILE *logging_file;
    int slot, log_found;
    char *s;
    int error_status;
    char text[24];
    int name_length;
    short removed;

    log_found = 0;
    for (slot = 1; slot < argc; slot++) {
        s = argv[slot];
        while (*s) {
            if (*s == '-' || *s == '/') {
                start = s++;
                name_length = scan_option_arg(SCAN_WORD, s, 20, text, 1);
                s += name_length;
                if (find_option(text, name_length) == OPTION_LOG) {
                    if (*s == '=') {
                        s++;
                        if (check_option_path(s) == 1) {
                            return ARGUMENT_SYNTAX_ERROR;
                        }
                        name_length = scan_option_arg(
                            SCAN_FILE, s, PATH_NAME_BYTES, g_log_filename, 0);
                        if (!name_length) {
                            return ARGUMENT_FILE_ERROR;
                        }
                        s += name_length;
                        bare_length =
                            strip_outer_quotes(name_length, g_log_filename);
                        if (bare_length == -1) {
                            return ARGUMENT_SYNTAX_ERROR;
                        } else if (!bare_length ||
                                   bare_length > PATH_NAME_LIMIT) {
                            return ARGUMENT_FILE_ERROR;
                        }
                        name_length = bare_length;
                        g_log_filename[name_length] = 0;
                        error_status =
                            split_source_path(g_log_filename, name_length);
                        if (error_status == PATH_TWO_DOTS) {
                            return ARGUMENT_FILE_ERROR;
                        }
                        if (!(error_status & 0xff00) &&
                            (error_status & 0xff) == 1) {
                            return ARGUMENT_FILE_ERROR;
                        }
                    } else {
                        return ARGUMENT_SYNTAX_ERROR;
                    }
                    // The file is probed by making it and removing it, so
                    // a file of that name is lost. R10's original stores
                    // removed, which nothing reads.
                    logging_file = fopen(g_log_filename, g_log_probe_mode);
                    if (!logging_file) {
                        return ARGUMENT_FILE_ERROR;
                    }
                    error_status = fclose(logging_file);
                    if (error_status) {
                        report_error(ASMSH_LOG_FILE_OUTPUT_ERROR, NULL);
                    }
                    removed = remove_output_file(g_log_filename);
                    (void)removed;
                    log_found = 1;
                    // The originals' strcat copies the rest of the
                    // argument down over the option, onto its own source.
                    // The native build moves the bytes.
                    *start = 0;
#if defined(_MSC_VER)
                    strcat(start, s);
#else
                    memmove(start, s, strlen(s) + 1);
#endif
                    s = start;
                }
            } else {
                s++;
            }
        }
    }
    if (log_found == 1) {
        logging_file = fopen(g_log_filename, g_log_open_mode);
        if (!logging_file) {
            return ARGUMENT_FILE_ERROR;
        }
        error_status =
            fprintf(logging_file, g_logged_version, g_assembler_version);
        if (error_status < 0) {
            report_error(ASMSH_LOG_FILE_OUTPUT_ERROR, NULL);
        }
        error_status =
            fprintf(logging_file, g_logged_copyright, g_copyright_year);
        if (error_status < 0) {
            report_error(ASMSH_LOG_FILE_OUTPUT_ERROR, NULL);
        }
        error_status =
            fprintf(logging_file, g_logged_company, g_copyright_year);
        if (error_status < 0) {
            report_error(ASMSH_LOG_FILE_OUTPUT_ERROR, NULL);
        }
#if defined(_MSC_VER)
        // The originals pass the license as fprintf's format. The native
        // compiler refuses a format that is no literal.
        error_status = fprintf(logging_file, g_logged_license);
#else
        error_status = fputs(g_logged_license, logging_file);
#endif
        if (error_status < 0) {
            report_error(ASMSH_LOG_FILE_OUTPUT_ERROR, NULL);
        }
        g_log_path = g_log_filename;
        g_log_file = logging_file;
        g_file_flags = (signed char)g_file_flags | FILE_LOG;
    }
    return 0;
}

int SHC_CDECL parse_ws_option(int argc, char **argv, int *count, char ***args)
{
    char option[24];
    char line_bytes[312], *from, *new_buffer, *option_place;
    int split, line_count, total_bytes, at, inside;
    int path_length, option_letters, left_alone;
    FILE *command_file;
    char byte;
    int outcome;
    UNUSED_LOCAL(int empty_slot);

    // R10's original stores left_alone and option_place, which nothing
    // reads.
    (void)left_alone;
    (void)option_place;
    command_file = NULL;
    left_alone = 1;
    if (argc == 1) {
        return -1;
    }
    from = argv[1];
    if (*from == '-' || *from == '/') {
        option_place = from;
        from++;
        option_letters = scan_option_arg(SCAN_WORD, from, 20, option, 1);
        from += option_letters;
        if (option_letters == 2 && !strncmp(option, g_ws_key, 2)) {
            if (argc >= 3) {
                return ARGUMENT_SYNTAX_ERROR;
            }
            if (*from != '=') {
                return ARGUMENT_SYNTAX_ERROR;
            }
            from++;
            path_length =
                scan_option_arg(SCAN_REST, from, PATH_NAME_LIMIT, g_ws_name, 0);
            if (!path_length || path_length > PATH_NAME_LIMIT) {
                return ARGUMENT_FILE_ERROR;
            }
            g_ws_name[path_length] = 0;
            split = split_source_path(g_ws_name, path_length);
            if (split == PATH_TWO_DOTS) {
                return ARGUMENT_FILE_ERROR;
            }
            if (!(split & 0xff00) && (split & 0xff) == 1) {
                return ARGUMENT_FILE_ERROR;
            }
            from += path_length;
            if (*from) {
                return ARGUMENT_SYNTAX_ERROR;
            }
            command_file = fopen(g_ws_name, g_ws_scan_mode);
            if (!command_file) {
                return ARGUMENT_FILE_ERROR;
            }
            argv[1][0] = 0;
        } else {
            return -1;
        }
    } else {
        return -1;
    }
    *count = argc;
    *args = argv;
    if (command_file) {
        for (total_bytes = 0, line_count = 1;; total_bytes++) {
            byte = (char)getc(command_file);
            if (byte == '\n') {
                line_count++;
            } else if (AT_END(command_file, byte)) {
                break;
            }
        }
        if (!total_bytes) {
            return 0;
        }
        total_bytes += (int)(strlen(argv[*count - 1]) + line_count);
        if (total_bytes > ARGUMENT_BYTES_LIMIT) {
            return ARGUMENT_MEMORY_ERROR;
        }
        outcome = fclose(command_file);
        if (outcome < 0) {
            report_error(ASMSH_SUBCOMMAND_FILE_INPUT_ERROR, NULL);
        }
        command_file = fopen(g_ws_name, g_ws_read_mode);
        if (!command_file) {
            return ARGUMENT_FILE_ERROR;
        }
        g_ws_stream = command_file;
        g_ws_path = g_ws_name;
        new_buffer = (char *)malloc(total_bytes);
        if (!new_buffer) {
            return ARGUMENT_MEMORY_ERROR;
        }
        strcpy(new_buffer, argv[1]);
        argv[1] = new_buffer;
        while (fgets(line_bytes, ARGUMENT_LINE_READ, command_file)) {
            for (at = 0; line_bytes[at]; at++) {
                if (line_bytes[at] == '\n' || line_bytes[at] == '\r') {
                    line_bytes[at] = 0;
                    break;
                }
            }
            if (at > ARGUMENT_LINE_LIMIT) {
                return ARGUMENT_SYNTAX_ERROR;
            }
            while (*line_bytes == ' ' || *line_bytes == '\t') {
                DROP_BYTE(line_bytes, 0);
            }
            for (at = (int)strlen(line_bytes) - 1;
                 TRAILING_BLANK(line_bytes, at); at--) {
                line_bytes[at] = 0;
            }
            inside = 0;
            for (at = 0; line_bytes[at]; at++) {
                if (line_bytes[at] == '"') {
                    if (!inside) {
                        inside = 1;
                    } else {
                        inside = 0;
                    }
                } else if ((line_bytes[at] == ' ' || line_bytes[at] == '\t') &&
                           !inside) {
                    return ARGUMENT_SYNTAX_ERROR;
                }
            }
            if (*line_bytes != '-' && *line_bytes != '/' && *line_bytes &&
                *argv[*count - 1]) {
                strcat(argv[*count - 1], g_ws_separator);
            }
            strcat(argv[*count - 1], line_bytes);
        }
        outcome = fclose(command_file);
        if (outcome < 0) {
            report_error(ASMSH_SUBCOMMAND_FILE_INPUT_ERROR, NULL);
        }
    }
    return 0;
}
