// The rows of the code that the second pass makes of its own: a literal
// pool's (literal/pool_*.c), and the instructions of a REPEAT
// (dsp/repeat_*.c). These macros declare nothing, and a source that uses one
// includes the headers of what it calls.
#ifndef ASMSH_CODE_ROW_H
#define ASMSH_CODE_ROW_H

#include "asmsh_abi.h"

// Begin an instruction at the location, with none of its bits merged yet.
#define BEGIN_CODE()                                                           \
    do {                                                                       \
        g_generated_length = 0;                                                \
        g_generated_position = 0;                                              \
        g_generated_flags = 0;                                                 \
        RENDER(render_address).high = LOCATION.high;                           \
        RENDER(render_address).low = LOCATION.low;                             \
        g_generated_index = 0;                                                 \
        g_generated_text[0] = 0;                                               \
        g_render_cursor = RENDER(render_bytes);                                \
    } while (0)

// Make the two bytes of code the statement's, for the row to list.
#define STORE_CODE(code)                                                       \
    do {                                                                       \
        RENDER(render_bytes)[0] = (char)((code) >> 8);                         \
        RENDER(render_bytes)[1] = (char)(code);                                \
        g_render_remaining = 2;                                                \
        g_statement_size.high = 0;                                             \
        g_statement_size.low = 2;                                              \
    } while (0)

// Fill the row with blanks, with fill, a local, as the counter. R26's
// originals call memset, and test the width in memory, as VC4.0 at /O2 does
// only for a volatile object.
#if SHC_VC4 && SHC_RELEASE != 5010
#define BLANK_CODE_ROW(fill)                                                   \
    do {                                                                       \
        if (*(volatile short *)&g_page_width > 0) {                            \
            memset(g_listing_buffer_line, ' ', g_page_width);                  \
        }                                                                      \
    } while (0)
#else
#define BLANK_CODE_ROW(fill)                                                   \
    do {                                                                       \
        for (fill = 0; g_page_width > fill; fill++) {                          \
            g_listing_buffer_line[fill] = ' ';                                 \
        }                                                                      \
    } while (0)
#endif

// Fill in the row's columns before its text: the line's number, the address,
// the code and the label.
#define CODE_COLUMNS()                                                         \
    do {                                                                       \
        decimal_field(g_source_line, NUMBER_WIDTH,                             \
                      (char *)g_listing_buffer_line);                          \
        hex_field((const int *)&RENDER(render_address), ADDRESS_WIDTH,         \
                  (char *)g_listing_buffer_line + ADDRESS_COLUMN);             \
        format_object_bytes(g_listing_buffer_line + BYTES_COLUMN,              \
                            g_render_remaining);                               \
        COPY_LABEL();                                                          \
    } while (0)

// Print the row, cut to the page's width.
#define PRINT_ROW()                                                            \
    do {                                                                       \
        g_listing_buffer_line[g_page_width] = 0;                               \
        print_listing_line((char *)g_listing_buffer_line, PAGE_SOURCE);        \
    } while (0)

// List the stored code in a row with text, of length bytes. fill is for
// BLANK_CODE_ROW.
#define LIST_CODE_ROW(text, length, fill)                                      \
    do {                                                                       \
        BLANK_CODE_ROW(fill);                                                  \
        CODE_COLUMNS();                                                        \
        ROW_TEXT(TEXT_COLUMN, text, length);                                   \
        PRINT_ROW();                                                           \
    } while (0)

// Write the stored code to the object, move past it, and finish the row's
// line.
#define FINISH_CODE()                                                          \
    do {                                                                       \
        emit_object_data(NULL, 0, 0, (unsigned char *)RENDER(render_bytes), 2, \
                         NULL, &LOCATION, ORDER_REVERSED);                     \
        advance_location();                                                    \
        print_listing_diagnostics();                                           \
        g_render_remaining = 0;                                                \
        clear_listing_marks();                                                 \
    } while (0)

#endif // ASMSH_CODE_ROW_H
