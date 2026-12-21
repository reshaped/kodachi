// A statement's first field, and its label.
#include "asmsh_diagnostic.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_symbol.h"

// Read the statement's next field into g_field_text and its companions.
#define READ_FIELD_TO_STATEMENT(mode)                                          \
    do {                                                                       \
        status = read_statement_token(mode, &text, &size, &delimiter);         \
        g_field_status = (char)status;                                         \
        g_field_text = text;                                                   \
        g_field_length = (short)size;                                          \
        g_field_separator = delimiter;                                         \
    } while (0)

// The bits of read_symbol_name's byte that refuse a label. R10's and R26's
// originals test the byte for 0xf9. From ~(NAME_TRUNCATED | NAME_LOCAL)
// alone, VC4.0 tests the whole word for 0xfffffff9.
#define NAME_REFUSED ((unsigned char)~(NAME_TRUNCATED | NAME_LOCAL))

// Read the label in the field, and the field after it.
#define READ_LABEL()                                                           \
    do {                                                                       \
        status = read_symbol_name(g_field_text, g_field_length, &g_label);     \
        if (status & NAME_BAD) {                                               \
            report_error(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_202,             \
                         g_field_text);                                        \
        } else if (status & NAME_TRUNCATED) {                                  \
            report_error(ASMSH_SYMBOL_NAME_TOO_LONG, g_field_text);            \
        }                                                                      \
        if (!(status & NAME_REFUSED)) {                                        \
            g_has_label = 1;                                                   \
            if (status & NAME_LOCAL) {                                         \
                g_label_local = 1;                                             \
            }                                                                  \
        }                                                                      \
        READ_FIELD_TO_STATEMENT(READ_FIELD);                                   \
    } while (0)

int SHC_CDECL read_statement_start(void)
{
    char *text;
    int size, status;
    char delimiter;

    g_has_label = 0;
    g_label_local = 0;
    READ_FIELD_TO_STATEMENT(READ_STATEMENT);
    g_line_expanded = g_from_expansion;
    g_statement_level = g_include_level;
    if (g_field_status == READ_CONTINUATION) {
        report_error(ASMSH_ILLEGAL_CONTINUATION_LINE, g_source_text);
        g_statement_kind = STATEMENT_NONE;
        status = 1;
    } else if (g_field_status == READ_EMPTY) {
        g_statement_kind = STATEMENT_NONE;
        status = 1;
    } else if (g_field_status == READ_TOKEN) {
        g_line_serial = g_source_line;
        g_line_file = g_file_number;
        if (!(signed char)g_line_expanded) {
            g_line_number = g_file_line;
            g_statement_line = g_file_line;
            g_statement_source = g_source_name;
        } else {
            g_line_number = 0;
        }
        if (g_field_text == g_source_text) {
            if (g_field_text[g_field_length - 1] == ':') {
                --g_field_length;
            }
            READ_LABEL();
        } else if (g_field_text[g_field_length - 1] == ':') {
            --g_field_length;
            READ_LABEL();
        }
        status = 0;
    }
    return status;
}
