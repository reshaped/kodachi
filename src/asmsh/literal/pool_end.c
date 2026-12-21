// The row that ends a literal pool in the second pass.
#include "asmsh/text.h"
#include "asmsh_code_row.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_source.h"

// First column of the section name.
#define END_NAME_COLUMN (TEXT_COLUMN + 24)

void SHC_CDECL print_pool_end(asmsh_section *section)
{
    int i, visible;

    g_source_line++;
    visible = listing_visible();
    if (visible) {
        for (i = 0; g_page_width > i; i++) {
            g_listing_buffer_line[i] = ' ';
        }
        decimal_field(g_source_line, NUMBER_WIDTH,
                      (char *)g_listing_buffer_line);
        COPY_LABEL();
        if (!section) {
            ROW_TEXT(TEXT_COLUMN, TEXT_POOL_END, 21);
        } else {
            ROW_TEXT(TEXT_COLUMN, TEXT_POOL_SECTION_END, 24);
            ROW_TEXT(END_NAME_COLUMN, section->name->name,
                     section->name->length);
            ROW_TEXT(END_NAME_COLUMN + section->name->length, TEXT_POOL_SUFFIX,
                     8);
        }
        PRINT_ROW();
    }
}
