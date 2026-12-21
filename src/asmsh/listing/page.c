// A page's heading.
#include "asmsh/text.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"

#if defined(_MSC_VER)
// The originals reach .HEADING's title and .PROGRAM's name from their
// block's address.
#define PROGRAM(member) g_program_context.member
#else
#define PROGRAM(member) g_##member
#endif

// The heading's columns: the version, then the date and the time, which
// move right by the version's length, and the page number at the right.
// Under the first line, the program's name and its title, or a list's name,
// then the list's column heads.
#define VERSION_COLUMN 38
#define DATE_COLUMN 46
#define TIME_COLUMN 55
#define NAME_COLUMN 15
#define NAME_COLUMNS 32
#define TITLE_COLUMN 48
#define PAGE_NUMBER_WIDTH 5

// Copy length bytes of text into the heading from column on.
#define HEADING_TEXT(column, text, length)                                     \
    copy_bytes((const unsigned char *)(text), g_page_buffer + (column), length)

// Blank the heading's buffer. R26's original tests the width once and then
// fills the buffer with REP STOS, reading the width again for its count.
// VC4.0 at /O2 builds the two reads only from this test and call.
#if SHC_VC4 && SHC_RELEASE != 5010
#define BLANK_HEADING()                                                        \
    if (*(volatile short *)&g_page_width > 0) {                                \
        memset(g_page_buffer, ' ', (unsigned short)g_page_width);              \
    }
#else
#define BLANK_HEADING()                                                        \
    for (column = 0; g_page_width > column; column++) {                        \
        g_page_buffer[column] = ' ';                                           \
    }
#endif

// Print a line of the heading and an empty line.
#define PRINT_HEADING()                                                        \
    status = (short)fprintf(g_listing_stream, "%s\n", g_page_buffer);          \
    if (status < 0) {                                                          \
        report_error(ASMSH_LISTING_FILE_OUTPUT_ERROR, NULL);                   \
    }                                                                          \
    status = (short)fprintf(g_listing_stream, "\n");                           \
    if (status < 0) {                                                          \
        report_error(ASMSH_LISTING_FILE_OUTPUT_ERROR, NULL);                   \
    }

void SHC_CDECL print_listing_page(int kind)
{
    int width;
    short status;
#if !SHC_VC4 || SHC_RELEASE == 5010
    short column;
#endif
    UNUSED_LOCAL(int unused);

    g_page_kind = (signed char)kind;
    g_listing_page++;
    BLANK_HEADING();
    HEADING_TEXT(0, "***", 3);
    HEADING_TEXT(4, TEXT_PAGE_VERSION, 34);
    width = strlen(g_assembler_version);
    HEADING_TEXT(VERSION_COLUMN, g_assembler_version, width);
    HEADING_TEXT(width + VERSION_COLUMN, " ***", 4);
    // The date as MM/DD/YY and the time as hh:mm:ss, from the stamp's
    // YYMMDDhhmmss.
    HEADING_TEXT(width + (DATE_COLUMN + 2), "/  /", 4);
    HEADING_TEXT(width + DATE_COLUMN, STATEMENT(module_stamp) + 2, 2);
    HEADING_TEXT(width + (DATE_COLUMN + 3), STATEMENT(module_stamp) + 4, 2);
    HEADING_TEXT(width + (DATE_COLUMN + 6), STATEMENT(module_stamp), 2);
    HEADING_TEXT(width + (TIME_COLUMN + 2), ":  :", 4);
    HEADING_TEXT(width + TIME_COLUMN, STATEMENT(module_stamp) + 6, 2);
    HEADING_TEXT(width + (TIME_COLUMN + 3), STATEMENT(module_stamp) + 8, 2);
    HEADING_TEXT(width + (TIME_COLUMN + 6), STATEMENT(module_stamp) + 10, 2);
    HEADING_TEXT(g_page_width - 11, "PAGE", 4);
    decimal_field(g_listing_page, PAGE_NUMBER_WIDTH,
                  (char *)g_page_buffer + (g_page_width - 6));
    g_page_buffer[g_page_width - 1] = 0;
    status = (short)fprintf(g_listing_stream, "\f%s\n", g_page_buffer);
    if (status < 0) {
        report_error(ASMSH_LISTING_FILE_OUTPUT_ERROR, NULL);
    }
    if (kind == PAGE_SYMBOLS || kind == PAGE_SECTIONS) {
        status = (short)fprintf(g_listing_stream, "\n");
        if (status < 0) {
            report_error(ASMSH_LISTING_FILE_OUTPUT_ERROR, NULL);
        }
    }
    BLANK_HEADING();
    switch (kind) {
    case PAGE_SOURCE:
        HEADING_TEXT(0, TEXT_PROGRAM_LABEL, 15);
        if (PROGRAM(program_length)) {
            g_page_buffer[NAME_COLUMN - 1] = ' ';
            if (PROGRAM(program_length) > NAME_COLUMNS) {
                HEADING_TEXT(NAME_COLUMN, PROGRAM(program_name), NAME_COLUMNS);
                g_page_buffer[NAME_COLUMN + NAME_COLUMNS] = '*';
                g_page_buffer[NAME_COLUMN + NAME_COLUMNS + 1] = 0;
            } else {
                HEADING_TEXT(NAME_COLUMN, PROGRAM(program_name),
                             PROGRAM(program_length));
                g_page_buffer[PROGRAM(program_length) + NAME_COLUMN] = 0;
            }
        }
        if ((signed char)PROGRAM(title_length)) {
            g_page_buffer[NAME_COLUMN - 1] = ' ';
            g_page_buffer[PROGRAM(program_length) + NAME_COLUMN] = ' ';
            HEADING_TEXT(TITLE_COLUMN, PROGRAM(title_text),
                         (signed char)PROGRAM(title_length));
            g_page_buffer[(signed char)PROGRAM(title_length) + TITLE_COLUMN] =
                0;
        }
        g_page_buffer[g_page_width] = 0;
        break;
    case PAGE_SYMBOLS:
        HEADING_TEXT(0, TEXT_SYMBOLS_TITLE, 24);
        g_page_buffer[24] = 0;
        break;
    case PAGE_SECTIONS:
        HEADING_TEXT(0, TEXT_SECTIONS_TITLE, 21);
        g_page_buffer[21] = 0;
        break;
    }
    PRINT_HEADING();
    if (kind == PAGE_SOURCE) {
        g_page_row = 0;
        return;
    }
    BLANK_HEADING();
    switch (kind) {
    case PAGE_SYMBOLS:
        HEADING_TEXT(0, "NAME", 4);
        HEADING_TEXT(33, TEXT_SYMBOL_COLUMNS, 19);
        HEADING_TEXT(65, TEXT_SEQUENCE_LABEL, 8);
        g_page_buffer[73] = 0;
        break;
    case PAGE_SECTIONS:
        HEADING_TEXT(0, TEXT_SECTION_LABEL, 7);
        HEADING_TEXT(33, TEXT_ATTRIBUTE_LABEL, 9);
        HEADING_TEXT(46, "SIZE", 4);
        HEADING_TEXT(63, "START", 5);
        g_page_buffer[68] = 0;
        break;
    }
    PRINT_HEADING();
    g_page_row = MARGIN_ROWS;
}
