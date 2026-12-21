// The command's options: -S9, -RECORD, -LOG and -WS.
#include "cnvs_command.h"
#include "cnvs_srecord.h"
#include <string.h>

// scan_token's limit for what stands between an option's name and its
// '='. scan_token tests a limit only as it stores a byte. So any number of
// blanks passes alone. Other bytes may follow them up to the third byte,
// the blanks counted, as in "-RECORD xy=S3".
#define BEFORE_EQUALS_SCAN_LIMIT 2
// scan_token's limit for -RECORD's value. It admits "S1" after up to four
// blanks.
#define RECORD_VALUE_SCAN_LIMIT 5

int SHC_CDECL find_option(const char *name, int length)
{
    int index, pos;

    for (index = 0; index < CNVS_OPTION_COUNT; index++) {
        if (g_options[index].minimum <= length &&
            g_options[index].maximum >= length) {
            for (pos = 0; length > pos; pos++) {
                if (name[pos] != g_options[index].name[pos]) {
                    break;
                }
                if (length - pos == 1) {
                    return index;
                }
            }
        }
    }
    return -1;
}

int SHC_CDECL option_s9(int index)
{
    if (!g_append_s9) {
        g_append_s9 = 1;
    } else {
        report_error(CNVS_DUPLICATE_OPTION, g_options[index].name);
    }
    return 0;
}

int SHC_CDECL option_record(int index)
{
    // A scan takes at most RECORD_VALUE_SCAN_LIMIT + 2 bytes. The larger
    // size only reproduces the original's stack frame.
    char token[12];
    int leading;
    int consumed;
    unsigned char record_type;

    // Step past what stands before '='. The token goes unread.
    consumed = scan_token(CNVS_SCAN_OPTION, g_command_cursor,
                          BEFORE_EQUALS_SCAN_LIMIT, token, 0, &leading);
    if (consumed == -1) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    g_command_cursor += consumed;
    if (*g_command_cursor != '=') {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    g_command_cursor++;
    consumed = scan_token(CNVS_SCAN_OPTION, g_command_cursor,
                          RECORD_VALUE_SCAN_LIMIT, token, 1, &leading);
    if (consumed == -1) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    g_command_cursor += consumed;
    if (token[0] == 'S') {
        if (token[1] == '1' && !token[2]) {
            record_type = 1;
        } else if (token[1] == '2' && !token[2]) {
            record_type = 2;
        } else if (token[1] == '3' && !token[2]) {
            record_type = 3;
        } else {
            report_error(CNVS_BAD_COMMAND, NULL);
            return 1;
        }
    } else {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    if (g_forced_record_type) {
        report_error(CNVS_DUPLICATE_OPTION, g_options[index].name);
    }
    g_forced_record_type = record_type;
    return 0;
}

int SHC_CDECL option_log(int index)
{
    char token[CNVS_PATH_TOKEN_BYTES];
    int leading;
    char *cursor;
    int length, saw_dot;

    length = scan_token(CNVS_SCAN_OPTION, g_command_cursor,
                        BEFORE_EQUALS_SCAN_LIMIT, token, 0, &leading);
    if (length == -1) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    g_command_cursor += length;
    if (*g_command_cursor != '=') {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    g_command_cursor++;
    if (invalid_path(g_command_cursor) == 1) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    length = scan_token(CNVS_SCAN_PATH, g_command_cursor, CNVS_PATH_LIMIT + 2,
                        token, 0, &leading);
#if !defined(_MSC_VER)
    if (length < 0) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
#endif
    if (length == 0) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    g_command_cursor += length;
    length = unquote_path(length - leading, token);
    if (length <= 0 || length > CNVS_PATH_LIMIT) {
        report_error(CNVS_BAD_COMMAND, NULL);
        return 1;
    }
    if (token[0] == ',' || token[0] == ':' || token[0] == '=' ||
        token[0] == '.') {
        report_error(CNVS_BAD_FILENAME, token);
        return 1;
    }
    // LOG refuses a second dot anywhere in the path, not only in its last
    // component.
    saw_dot = 0;
    // The original tests token[0] here and then each byte after it, up to the
    // NUL. With a for loop starting at token + 1, VC4.0 tests token[1] here
    // instead. It then emits 1 fewer byte.
    cursor = token + 1;
    if (*token) {
        do {
            if (*cursor == '.') {
                if (saw_dot == 1) {
                    report_error(CNVS_BAD_FILENAME, token);
                    return 1;
                }
                saw_dot = 1;
            }
        } while (*cursor++ != 0);
    }
    if (g_log_requested) {
        report_error(CNVS_DUPLICATE_OPTION, g_options[index].name);
    }
    g_log_requested = 1;
    strcpy((char *)g_report.path, token);
    return 0;
}

int SHC_CDECL option_ws(int index)
{
    (void)index;
    report_error(CNVS_BAD_COMMAND, NULL);
    return 1;
}
