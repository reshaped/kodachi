// Check and complete the paths a command names, and parse an output's
// range.
#include "cnvs_command.h"
#include <string.h>

// The largest segment number, which first_segment and last_segment
// hold in a byte.
#define SEGMENT_LIMIT 255
// A range's hex field, with the blanks before it, spans at most
// FIELD_SCAN_LIMIT + 1 bytes. scan_token refuses a longer one.
#define FIELD_SCAN_LIMIT 10

int SHC_CDECL add_extension(char *path, int kind)
{
    char *end, *cursor;
    int saw_dot, i, length;

    end = path;
    length = 0;
    while (*end) {
        end++;
        length++;
    }
    // A dot in a directory name doesn't count as the path's extension.
    cursor = end;
    saw_dot = 0;
    while (cursor >= path) {
        if (*cursor == '\\' || *cursor == ':') {
            break;
        }
        if (*cursor == '.') {
            if (saw_dot) {
                report_error(CNVS_BAD_FILENAME, path);
                return 1;
            }
            saw_dot = 1;
        }
#if !defined(_MSC_VER)
        // The native build stops at path. The original steps cursor to
        // path - 1 and lets the loop test end it.
        if (cursor == path) {
            break;
        }
#endif
        cursor--;
    }
    if (saw_dot != 1) {
        if (length > CNVS_EXTENDABLE_PATH_LIMIT) {
            report_error(CNVS_BAD_FILENAME, path);
            return 1;
        }
        cursor = end;
        for (i = 0; g_extensions[kind][i]; i++) {
            *cursor++ = g_extensions[kind][i];
        }
        *cursor = 0;
    }
    return 0;
}

int SHC_CDECL set_input_path(char *path, int length)
{
    if (invalid_path(path) == 1) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    length = unquote_path(length, path);
    if (length <= 0 || length > CNVS_PATH_LIMIT) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    if (!add_extension(path, CNVS_EXT_INPUT)) {
        if (!stock_access(path, CNVS_ACCESS_EXISTS)) {
            strcpy((char *)g_input.records.path, path);
            return 0;
        }
        report_error(CNVS_FILE_NOT_FOUND, path);
        return 1;
    }
    return 1;
}

int SHC_CDECL set_output_path(char *path, unsigned char append, int length)
{
    // A scan takes at most FIELD_SCAN_LIMIT + 2 bytes. The larger size only
    // reproduces the original's stack frame.
    char token[16];
    unsigned int last;
    unsigned int first;
    int leading;
    int consumed;

    if (append == 1 && append_output() == 1) {
        return 1;
    }
    if (*path == ',' || *path == ':' || *path == '=') {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    if (invalid_path(path) == 1) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    length = unquote_path(length, path);
    if (length <= 0 || length > CNVS_PATH_LIMIT) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    if (add_extension(path, CNVS_EXT_OUTPUT) == 1) {
        return 1;
    }
    strcpy(g_output->path, path);

    // Under a limit of 0 the scan takes only the blanks after the path.
    // It fails if another path follows them. Only '=' starts a range.
    // Anything else leaves the cursor for the next path or option.
    consumed =
        scan_token(CNVS_SCAN_OPTION, g_command_cursor, 0, token, 0, &leading);
    if (consumed == -1) {
        return 0;
    }
    if (g_command_cursor[consumed] == '=') {
        g_command_cursor += consumed + 1;
        consumed = scan_token(CNVS_SCAN_FIELD, g_command_cursor,
                              FIELD_SCAN_LIMIT, token, 1, &leading);
        if (consumed == -1) {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        }
        g_command_cursor += consumed;
        if (parse_hex_field(token, &first) == 1) {
            return 1;
        }
        consumed = scan_token(CNVS_SCAN_FIELD, g_command_cursor, 0, token, 0,
                              &leading);
        if (consumed == -1) {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        }
        if (g_command_cursor[consumed] == ':') {
            g_command_cursor += consumed + 1;
            if (first > SEGMENT_LIMIT) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            g_output->first_segment = (unsigned char)first;
            g_output->range_kind = CNVS_SEGMENT_RANGE;
            consumed = scan_token(CNVS_SCAN_FIELD, g_command_cursor,
                                  FIELD_SCAN_LIMIT, token, 1, &leading);
            if (consumed == -1) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            g_command_cursor += consumed;
            if (parse_hex_field(token, &first) == 1) {
                return 1;
            }
            consumed = scan_token(CNVS_SCAN_FIELD, g_command_cursor, 0, token,
                                  0, &leading);
            if (consumed == -1) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
        } else {
            g_output->range_kind = CNVS_ADDRESS_RANGE;
        }
        g_output->first = first;
        if (g_command_cursor[consumed] != ',') {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        }
        g_command_cursor += consumed + 1;
        consumed = scan_token(CNVS_SCAN_FIELD, g_command_cursor,
                              FIELD_SCAN_LIMIT, token, 1, &leading);
        if (consumed == -1) {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        }
        g_command_cursor += consumed;
        if (parse_hex_field(token, &last) == 1) {
            return 1;
        }
        consumed = scan_token(CNVS_SCAN_FIELD, g_command_cursor, 0, token, 0,
                              &leading);
        if (consumed != -1 && g_command_cursor[consumed] == ':') {
            g_command_cursor += consumed + 1;
            if (last > SEGMENT_LIMIT) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            g_output->last_segment = (unsigned char)last;
            if (g_output->range_kind != CNVS_SEGMENT_RANGE) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            consumed = scan_token(CNVS_SCAN_FIELD, g_command_cursor,
                                  FIELD_SCAN_LIMIT, token, 1, &leading);
            if (consumed == -1) {
                report_error(CNVS_BAD_COMMAND, NULL);
                return 1;
            }
            g_command_cursor += consumed;
            if (parse_hex_field(token, &last) == 1) {
                return 1;
            }
        } else if (g_output->range_kind != CNVS_ADDRESS_RANGE) {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        }
        g_output->last = last;
        return validate_output_range() == 1;
    }
    return 0;
}

int SHC_CDECL invalid_path(const char *text)
{
    char name[260];
    int quoted, i, byte, skip_trail, length, last_separator;

    quoted = 0;
    length = 0;
    for (;;) {
#if !defined(_MSC_VER)
        // The original copies without a bound and overruns name.
        if (length == (int)sizeof(name)) {
            return 1;
        }
#endif
        name[length] = *text;
        if (quoted == 1) {
            if ((CNVS_IS_ASCII(*text) && *text < ' ') || *text == '/') {
                break;
            }
            if (*text == '"') {
                quoted = 0;
            }
        } else {
            if ((CNVS_IS_ASCII(*text) && *text <= ' ') || *text == '-' ||
                *text == '/') {
                break;
            }
            if (*text == '"') {
                quoted = 1;
            }
        }
        text++;
        length++;
    }

    // A Shift-JIS trail byte can be 0x5c, a backslash, so skip each one
    // while finding the last separator.
    skip_trail = 0;
    last_separator = 0;
    for (i = 0; i < length; i++) {
        if (skip_trail == 1) {
            skip_trail = 0;
        } else {
            byte = (unsigned char)name[i];
            if (name[i] == '\\') {
                last_separator = i;
            } else if ((byte >= 0x81 && byte <= 0x9f) ||
                       (byte >= 0xe0 && byte <= 0xef)) {
                skip_trail = 1;
            }
        }
    }

    for (i = last_separator; i < length; i++) {
        if ((unsigned char)name[i] >= 0x80 || name[i] == ' ' ||
            name[i] == '-') {
            return 1;
        }
    }
    return 0;
}

int SHC_CDECL unquote_path(int length, char *path)
{
    int starts_quoted = path[0] == '"';
#if !defined(_MSC_VER)
    int ends_quoted;

    if (length <= 0) {
        return -1;
    }
    ends_quoted = path[length - 1] == '"';
#else
    int ends_quoted = path[length - 1] == '"';
#endif
    // Retesting path[0] here makes VC4.0 compare CL with '"', as in the
    // original. With starts_quoted, VC4.0 tests that flag in EAX.
    if (path[0] == '"' && length == 1) {
        return -1;
    }
    if (starts_quoted == 1 && ends_quoted == 0) {
        length = -1;
    } else if (starts_quoted == 0 && ends_quoted == 1) {
        length = -1;
    } else if (starts_quoted == 1 && ends_quoted == 1) {
        path[length - 1] = 0;
#if !defined(_MSC_VER)
        memmove(path, path + 1, (size_t)length - 1);
#else
        strcpy(path, path + 1);
#endif
        length -= 2;
    }
    return length;
}
