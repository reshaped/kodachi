// .PAGE, and the second pass of .FORM, .HEADING and .SPACE.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_pass.h"

void SHC_CDECL read_page_dimension(void)
{
    if ((signed char)PACKET[1] == DIMENSION_LINES) {
        g_page_length = (short)((signed char)PACKET[2] * 256);
        g_page_length |= (signed char)PACKET[3] & 0xff;
    } else {
        g_page_width = (short)((signed char)PACKET[2] * 256);
        g_page_width |= (signed char)PACKET[3] & 0xff;
    }
}

void SHC_CDECL read_page_title(void)
{
    g_title_length = PACKET[1];
    copy_bytes(PACKET + 2, g_title_text, (char)g_title_length);
}

void SHC_CDECL queue_page_break(void)
{
    int status;

    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    status = check_field_end();
    (void)status;
    PACKET[0] = DIRECTIVE_PAGE;
    queue_packet(TAG_DIRECTIVE, 1);
    g_row_flags = ROW_HIDDEN;
}

void SHC_CDECL read_page_break(void)
{
    g_row_flags = 0;
    g_listing_flags = 0;
    if (listing_visible()) {
        g_page_break_pending = 1;
    }
}

void SHC_CDECL read_page_space(void)
{
    int listable, lines;

    lines = (signed char)PACKET[1] * 256;
    lines |= (signed char)PACKET[2] & 0xff;
    g_row_flags = 0;
    g_listing_flags = 0;
    if (listing_visible()) {
        listable = g_page_length - g_page_row - MARGIN_ROWS;
        if (lines > listable) {
            lines = listable;
        }
#if !defined(_MSC_VER)
        // The originals count a negative lines down past -2^31.
        if (lines < 0) {
            return;
        }
#endif
        while (lines) {
            print_listing_line(" ", 1);
            lines--;
        }
    }
}
