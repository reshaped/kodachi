// The statement's messages, printed under its lines.
#include "asmsh/text.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_source.h"

// The messages from 700 to 899 are warnings.
#define FIRST_WARNING 700
#define LAST_WARNING 899

// A message's line holds its file's path, at most PATH_COLUMNS of it, its
// line in parentheses, its code and its text.
#define PATH_COLUMNS 178
#define LINE_DIGITS 5
#define LINE_WRAP 100000
#define LINE_END ") :"

// The row a message is built in, in chars.
#define ROW ((char *)g_listing_buffer_line)

// Start a message's line: its file's path, its expanded form under
// -ERRORPATH, and its line number, past which used points.
#define WRITE_PREFIX()                                                         \
    file = g_diagnostic_path;                                                  \
    if ((signed char)g_error_path == 1) {                                      \
        result_code = expand_path(file, expanded_path);                        \
        if (!result_code) {                                                    \
            file = expanded_path;                                              \
        }                                                                      \
    }                                                                          \
    for (used = 0; used < PATH_COLUMNS; used++) {                              \
        ROW[used] = *file++;                                                   \
        if (!ROW[used]) {                                                      \
            break;                                                             \
        }                                                                      \
    }                                                                          \
    ROW[used++] = '(';                                                         \
    current = g_file_line;                                                     \
    if (current >= LINE_WRAP) {                                                \
        divisor = current / LINE_WRAP;                                         \
        current -= divisor * LINE_WRAP;                                        \
    }                                                                          \
    divisor = LINE_WRAP / 10;                                                  \
    for (digits = LINE_DIGITS; digits > 1; digits--) {                         \
        if (current / divisor >= 1) {                                          \
            break;                                                             \
        }                                                                      \
        divisor /= 10;                                                         \
    }                                                                          \
    decimal_field(current, digits, ROW + used);                                \
    used += digits;                                                            \
    copy_bytes((const unsigned char *)LINE_END, (unsigned char *)ROW + used,   \
               3);                                                             \
    used += 3

// Count marks[i] as a warning or an error, and write its code, its text
// and its mnemonics.
#define WRITE_MESSAGE(marks)                                                   \
    if (marks[i].code >= FIRST_WARNING && marks[i].code <= LAST_WARNING) {     \
        g_warning_count++;                                                     \
    } else {                                                                   \
        g_error_count++;                                                       \
    }                                                                          \
    ROW[used++] = ' ';                                                         \
    decimal_field(marks[i].code, CODE_DIGITS, ROW + used);                     \
    used += CODE_DIGITS;                                                       \
    result_code = message_text(marks[i].code, ROW + used);                     \
    used += result_code;                                                       \
    append_mnemonics(marks[i].first, marks[i].last, ROW + used)

// Print the line to the console and the log, and to the listing cut to
// the page's width.
#define PRINT_MESSAGE()                                                        \
    write_console_line(ROW);                                                   \
    ROW[g_page_width] = 0;                                                     \
    print_listing_line(ROW, PAGE_SOURCE)

void SHC_CDECL print_listing_diagnostics(void)
{
    char expanded_path[SOURCE_PATH_BYTES];
    char *file;
    short i, used, digits;
    int current, divisor, overflow, mark_count, result_code;

    mark_count = g_line_mark_count + g_read_mark_count;
    overflow = 0;
    if (mark_count >= MARK_LIMIT) {
        overflow = 1;
        if (g_read_mark_count >= MARK_LIMIT) {
            g_read_mark_count = MARK_LIMIT - 1;
            g_line_mark_count = 0;
        } else {
            g_line_mark_count = (char)(MARK_LIMIT - 1 - g_read_mark_count);
        }
    }
    // Both originals test each count before the loop that tests it.
    // Without the two ifs, R10's code is 30 bytes shorter and R26's 12.
    if (g_read_mark_count) {
        for (i = 0; g_read_mark_count > i; i++) {
            WRITE_PREFIX();
            WRITE_MESSAGE(g_read_marks);
            PRINT_MESSAGE();
        }
    }
    if (g_line_mark_count) {
        for (i = 0; g_line_mark_count > i; i++) {
            WRITE_PREFIX();
            WRITE_MESSAGE(g_line_marks);
            PRINT_MESSAGE();
        }
    }
    if (overflow) {
        g_error_count++;
        WRITE_PREFIX();
        copy_bytes((const unsigned char *)TEXT_TOO_MANY_ERRORS,
                   (unsigned char *)ROW + used, 24);
        used += 24;
        ROW[used] = 0;
        PRINT_MESSAGE();
    }
}
