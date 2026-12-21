// Read the SYSROF input a record at a time through two pages, and the
// big-endian fields of a record's payload.
#include "cnvs_sysrof.h"

// A record's first byte: its kind, and a bit for the last of a group.
#define RECORD_LAST 0x80
#define RECORD_KIND 0x7f
// Besides the payload, the length byte counts the tag, itself and the
// checksum.
#define RECORD_OVERHEAD 3

int SHC_CDECL copy_bytes(const unsigned char *src, unsigned char *dst,
                         short count)
{
    int i;

    for (i = 0; i < count; i++) {
        *dst++ = *src++;
    }
    return 0;
}

unsigned int SHC_CDECL read_be32(const unsigned char *p)
{
    unsigned int value;

    value = p[0];
    value = (value << 8) + p[1];
    value = (value << 8) + p[2];
    return (value << 8) + p[3];
}

unsigned int SHC_CDECL read_be16(const unsigned char *p)
{
    return ((unsigned int)p[0] << 8) + p[1];
}

unsigned int SHC_CDECL read_byte(const unsigned char *p)
{
    return p[0];
}

unsigned int SHC_CDECL read_be24(const unsigned char *p)
{
    unsigned int value;

    value = p[0];
    value = (value << 8) + p[1];
    return (value << 8) + p[2];
}

int SHC_CDECL select_width(int width)
{
    switch (--width) {
    case 0:
        g_field_reader = read_byte;
        break;
    case 1:
        g_field_reader = read_be16;
        break;
    case 2:
        g_field_reader = read_be24;
        break;
    case 3:
        g_field_reader = read_be32;
        break;
    default:
        report_error(CNVS_BAD_FORMAT, g_input.records.path);
        return 0;
    }
    return width;
}

int SHC_CDECL select_record(signed char wanted, int search, unsigned char stop)
{
    int result;
    // Reading g_error through this pointer lets VC4.0 keep zero in ESI for
    // the whole search.
    const int *error = &g_error;

    switch (search) {
    case CNVS_NEXT:
        result = read_record(g_source, g_record_data);
        if (*error) {
            return 0;
        }
        if (wanted != g_input.records.kind) {
            result = report_error(CNVS_BAD_FORMAT, g_input.records.path);
        }
        return result;
    case CNVS_SEARCH:
        do {
            result = read_record(g_source, g_record_data);
            if (*error) {
                return 0;
            }
            if (stop != CNVS_NO_STOP &&
                (result = g_input.records.kind) == stop) {
                report_error(CNVS_BAD_FORMAT, g_input.records.path);
                return 0;
            }
            if ((g_input.records.kind == CNVS_END_RECORD ||
                 g_input.records.kind == CNVS_DEBUG_HEADER) &&
                wanted == CNVS_SELECT_SECTION) {
                return 0;
            }
        } while (wanted != g_input.records.kind);
        return result;
    }
    return search;
}

int SHC_CDECL read_record(cnvs_input *input, unsigned char *data)
{
    int i;
    int page, offset;

    if (g_page_cursor == -1) {
        read_page(input, 0);
        if (g_error) {
            return 0;
        }
        g_page_cursor = 0;
        input->next_cursor = 0;
    }
    page = g_page_cursor / CNVS_PAGE_BYTES;
    offset = g_page_cursor % CNVS_PAGE_BYTES;
    g_page_cursor++;
    input->kind = g_pages[page][offset] & RECORD_KIND;
    if ((g_pages[page][offset] & RECORD_LAST) == 0) {
        input->last_in_group = 0;
    } else {
        input->last_in_group = 1;
    }
    refill_at_boundary(input);
    if (g_error) {
        return 0;
    }
    page = g_page_cursor / CNVS_PAGE_BYTES;
    offset = g_page_cursor % CNVS_PAGE_BYTES;
    g_page_cursor++;
    input->payload_bytes = g_pages[page][offset];
    if (input->payload_bytes < RECORD_OVERHEAD) {
        report_error(CNVS_BAD_FORMAT, g_input.records.path);
        return 0;
    }
    input->payload_bytes -= RECORD_OVERHEAD;
    if (input->kind == CNVS_KIND_TABLE && input->payload_bytes == 0) {
        report_error(CNVS_BAD_FORMAT, g_input.records.path);
        return 0;
    }
    // The cast changes nothing, since i never passes payload_bytes, an
    // unsigned char. Without it, VC4.0 emits 4 more bytes.
    for (i = 0; (unsigned char)i < input->payload_bytes; i++) {
        refill_at_boundary(input);
        if (g_error) {
            return 0;
        }
        *data++ = g_pages[g_page_cursor / CNVS_PAGE_BYTES]
                         [g_page_cursor % CNVS_PAGE_BYTES];
        g_page_cursor++;
    }
    refill_at_boundary(input);
    if (g_error) {
        return 0;
    }
    // CNVS skips the checksum without validating it.
    g_page_cursor++;
    input->next_cursor = g_page_cursor;
    if (g_page_cursor % CNVS_PAGE_BYTES == 0) {
        g_page_cursor = -1;
    }
    return 0;
}

int SHC_CDECL read_page(cnvs_input *input, int page)
{
    int bytes;

    // A short read leaves zeroes in the unused part of the page.
    copy_bytes(g_clear_page, g_pages[page], CNVS_PAGE_BYTES);
    input->page_offset = stock_seek(input->descriptor, 0, SEEK_CUR);
    if (input->page_offset < 0) {
        report_error(CNVS_BAD_FORMAT, g_input.records.path);
        return 0;
    }
    bytes = stock_read(input->descriptor, g_pages[page], CNVS_PAGE_BYTES);
    if (bytes < 0) {
        report_error(CNVS_READ_ERROR, input->path);
        return 0;
    }
    if (bytes == 0) {
        report_error(CNVS_BAD_FORMAT, g_input.records.path);
    }
    return 0;
}

int SHC_CDECL refill_at_boundary(cnvs_input *input)
{
    if (g_page_cursor % CNVS_PAGE_BYTES == 0) {
        // The mask keeps 256 for page 1 and wraps 512 to 0 for page 0.
        g_page_cursor &= CNVS_PAGE_BYTES;
        read_page(input, g_page_cursor / CNVS_PAGE_BYTES);
    }
    return 0;
}

unsigned short SHC_CDECL section_count(void)
{
    select_width(2);
    return (unsigned short)g_field_reader(g_record_data + 1);
}
