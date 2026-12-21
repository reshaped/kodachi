// The reports: a code recorded as a mark of the statement, or a fatal code
// printed before the run ends.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_listing.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_sysrof.h"

void SHC_CDECL report_error(int code, const char *detail)
{
    int lineno, col;
    const char *origin;
    short argument1, argument2;

    // R10's original passes the two mnemonics from locals. Both are 0, which
    // means none.
    argument1 = 0;
    argument2 = 0;
    if ((signed char)g_pass == 1) {
        if (!(signed char)g_previous_line) {
            lineno = g_source_line;
        } else {
            lineno = g_source_line - 1;
        }
        if (detail != NULL) {
            origin = g_source_text;
#if SHC_VC4
            // R26's original subtracts the line's address and then adds
            // 1. VC4.0 at /O2 folds the 1 into the subtraction of a
            // pointer difference, and keeps the two steps for numbers.
            col = (int)((unsigned long)detail - (unsigned long)origin + 1);
#else
            col = (int)(detail - origin) + 1;
#endif
        } else {
            col = 0;
        }
    } else {
        lineno = 0;
        col = 0;
    }
    emit_diagnostic(code, lineno, col, argument1, argument2);
}

void SHC_CDECL report_at(int code, int line, int column)
{
    short argument1, argument2;

    // R10's original passes the two mnemonics from locals. Both are 0, which
    // means none.
    argument1 = 0;
    argument2 = 0;
    emit_diagnostic(code, line, column, argument1, argument2);
}

int SHC_CDECL message_text(int code, char *text)
{
    int low, hi, mid;
    int is_found, size;
    char *output;

    output = text;
    *text = 0;
    low = 0;
    hi = g_message_count - 1;
    is_found = 0;
    while (hi >= low) {
        mid = (low + hi) / 2;
        if (g_messages[mid].code == code) {
            strcpy(text, g_messages[mid].text);
            is_found = 1;
            break;
        } else if (g_messages[mid].code > code) {
            hi = mid - 1;
        } else if (g_messages[mid].code < code) {
            // Both originals make this test, which can't fail.
            low = mid + 1;
        }
    }
    if (!is_found) {
        strcpy(text, g_messages[g_message_count - 1].text);
    }
    for (size = 1; *output; size++) {
        output++;
    }
    return size;
}

#if defined(_MSC_VER) && SHC_RELEASE != 5010
// R26 shares the format string across writers. Each Windows object
// names its own copy.
#undef g_diagnostic_format
extern const char g_diagnostic_format[];
#endif

#if SHC_VC4
// R26's original loads these where it tests them, as VC4.0 at /O2 does only
// for volatile objects. R10's code is the same either way.
#define OBJECT_FILE (*(FILE *volatile *)&g_object_file)
#define MARK_COUNT (*(volatile char *)&g_line_mark_count)
#else
#define OBJECT_FILE g_object_file
#define MARK_COUNT g_line_mark_count
#endif

void SHC_CDECL emit_diagnostic(int code, int line, int column, short first,
                               short last)
{
    char message[80], digits[CODE_DIGITS + 1];
    short keep_file, result;
    int outcome;

    if (code >= ASMSH_FIRST_FATAL) {
        decimal_field(code, CODE_DIGITS, digits);
        digits[CODE_DIGITS] = 0;
        strcpy(message, g_fatal_prefix);
        strcat(message, digits);
        message_text(code, &message[strlen(g_fatal_prefix) + CODE_DIGITS]);
        fprintf(stdout, g_diagnostic_format, message);
        write_log_line(message);
        // R10's original stores the result of each call that closes or
        // removes a file, and nothing reads them.
        if (g_expand_path && (FILE_FLAGS & FILE_EXPAND)) {
            outcome = fclose(g_expand_stream);
            (void)outcome;
            FILE_FLAGS &= ~FILE_EXPAND;
        }
        if (!OBJECT_MODE && (signed char)g_default_modes.object != SWITCH_OFF) {
            keep_file = 0;
        } else {
            keep_file = OBJECT_MODE == SWITCH_ON ? 0 : 1;
        }
        if (g_keep_object == 1) {
            keep_file = 1;
        }
        if (!keep_file) {
            if (FILE_FLAGS & FILE_OBJECT) {
                result = object_close(OBJECT_FILE);
                FILE_FLAGS &= ~FILE_OBJECT;
            }
            if (OBJECT_FILE) {
                result = remove_output_file((const char *)g_object_path);
            }
            if (g_elf_file) {
                result = remove_output_file(g_elf_filename);
            }
            (void)result;
        }
        close_log(FATAL_STATUS);
        stock_exit(FATAL_STATUS);
    }
    if (!(signed char)g_statement_skipped && MARK_COUNT < MARK_LIMIT) {
        g_has_marks = 1;
        g_line_marks[(int)g_line_mark_count].code = (short)code;
        g_line_marks[(int)g_line_mark_count].line = line;
        g_line_marks[(int)g_line_mark_count].column = (short)column;
        g_line_marks[(int)g_line_mark_count].first = first;
        g_line_marks[(int)g_line_mark_count].last = last;
        MARK_COUNT++;
    }
}
