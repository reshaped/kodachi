// A row of the listing, which starts a page where it must.
#include "asmsh_file.h"
#include "asmsh_listing.h"
#include "asmsh_option.h"
#include "asmsh_tables.h"

void SHC_CDECL print_listing_line(const char *text, int kind)
{
    short visible, status;
    FILE *output;

    visible = 1;
    if (!(signed char)g_list_mode) {
        if ((signed char)g_default_modes.listing != SWITCH_ON) {
            visible = 0;
        }
    } else if ((signed char)g_list_mode == SWITCH_OFF && !g_listing_path) {
        visible = 0;
    }
    if (!visible) {
        return;
    }
    if (g_page_kind != kind) {
        if (!((signed char)g_file_flags & FILE_LISTING)) {
            if (!g_listing_path) {
                select_output_path(PATH_LISTING);
            }
            output = fopen(g_listing_path, g_listing_write_mode);
            if (!output) {
                report_error(ASMSH_LISTING_FILE_OUTPUT_ERROR, NULL);
            }
            g_file_flags = (signed char)g_file_flags | FILE_LISTING;
            g_listing_stream = output;
        }
        print_listing_page(kind);
    }
    if (g_page_length - MARGIN_ROWS <= g_page_row) {
        print_listing_page(kind);
    }
    if (*text == '\f') {
        print_listing_page(PAGE_SOURCE);
        return;
    }
    status = (short)fprintf(g_listing_stream, g_listing_line_format, text);
    if (status < 0) {
        report_error(ASMSH_LISTING_FILE_OUTPUT_ERROR, NULL);
    }
    g_page_row++;
}
