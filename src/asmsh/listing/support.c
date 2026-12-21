// What the listing shares: a bounded copy, the state a literal pool's rows
// set aside, the -EXPAND file, the console's line, and a line's text in
// EUC and in Shift JIS.
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_source.h"
#include "asmsh_tables.h"

// The most bytes copy_text_255 copies.
#define TEXT_COPY_LIMIT 255

#if defined(_MSC_VER)
// The copies save_listing_state keeps of the two blocks.
extern asmsh_mark_state g_saved_mark_state;
extern asmsh_render_state g_saved_page_state;
#define EXPAND_NAME g_dwi_state.expand_name
#else
// The counts save_listing_state keeps, which restore_listing_marks puts
// back.
static struct {
    unsigned char has_marks;
    char line_mark_count, read_mark_count;
} g_saved_mark_state;
#define EXPAND_NAME g_expand_name
#endif

// A line's columns between tab stops, and the bytes a line's text is built
// in.
#define TAB_WIDTH 8
#define TEXT_SCRATCH_BYTES 512

// The most bytes written of a line that is made a comment.
#define COMMENTED_LINE_BYTES (SOURCE_LINE_BYTES - 1)

void SHC_CDECL copy_text_255(const char *source, char *out)
{
    int count;
    const char *src;
    char *q;

    src = source;
    q = out;
    for (count = 0;; count++) {
        if (count >= TEXT_COPY_LIMIT) {
            *q = 0;
            break;
        }
        if ((*q = *src) == 0) {
            break;
        }
        src++;
        q++;
    }
}

void SHC_CDECL save_listing_state(void)
{
    int i;

#if defined(_MSC_VER)
    g_saved_mark_state = g_mark_state;
#else
    g_saved_mark_state.has_marks = g_has_marks;
    g_saved_mark_state.line_mark_count = g_line_mark_count;
    g_saved_mark_state.read_mark_count = g_read_mark_count;
#endif
    for (i = 0; i < MARK_LIMIT; i++) {
        g_saved_marks[i] = g_read_marks[i];
    }
#if defined(_MSC_VER)
    g_saved_page_state = g_render_state;
#endif
}

void SHC_CDECL restore_listing_marks(void)
{
    int i;

    MARKS(has_marks) = g_saved_mark_state.has_marks;
    MARKS(line_mark_count) = g_saved_mark_state.line_mark_count;
    MARKS(read_mark_count) = g_saved_mark_state.read_mark_count;
    for (i = 0; i < MARK_LIMIT; i++) {
        g_read_marks[i] = g_saved_marks[i];
    }
}

void SHC_CDECL clear_listing_marks(void)
{
    MARKS(has_marks) = 0;
    MARKS(line_mark_count) = 0;
    MARKS(read_mark_count) = 0;
}

void SHC_CDECL write_expansion_line(void)
{
    char tmp[260], *p, *result;
    short offset, error;
    FILE *fp;

    if (!g_expand_stream) {
        fp = fopen(EXPAND_NAME, g_expansion_write_mode);
        if (!fp) {
            report_error(ASMSH_EXPAND_FILE_IO_ERROR, NULL);
        }
        g_expand_stream = fp;
        g_file_flags = (signed char)g_file_flags | FILE_EXPAND;
    }
    if ((signed char)g_listing_saved & EXPAND_COMMENT) {
        if (!((signed char)g_listing_saved & EXPAND_KEEP_FIELD)) {
            tmp[0] = ';';
            strcpy(tmp + 1, g_source_text);
            tmp[COMMENTED_LINE_BYTES] = 0;
        } else {
            // The ';' goes after the label, the line's first field.
            p = g_source_text;
            offset = 0;
            // Both originals test for the line's end, which a blank can't
            // be. Without that test, R10's code is 19 bytes shorter and
            // R26's 4.
            while (*p == '\t' || *p == ' ') {
                if (!*p) {
                    break;
                }
                p++;
                offset++;
            }
            while (*p != '\t' && *p != ' ') {
                if (!*p) {
                    break;
                }
                p++;
                offset++;
            }
            if (*p) {
                strncpy(tmp, g_source_text, offset);
                tmp[offset] = ';';
                strcpy(&tmp[offset + 1], g_source_text + offset);
                tmp[COMMENTED_LINE_BYTES] = 0;
            } else {
                strcpy(tmp, g_source_text);
                tmp[COMMENTED_LINE_BYTES] = 0;
            }
        }
        result = tmp;
    } else {
        result = g_source_text;
    }
    error = (short)fprintf(g_expand_stream, g_expansion_line_format, result);
    if (error < 0) {
        report_error(ASMSH_EXPAND_FILE_IO_ERROR, NULL);
    }
}

void SHC_CDECL write_console_line(const char *text)
{
    fprintf(stdout, g_line_format, text);
    write_log_line(text);
}

void SHC_CDECL listing_euc(unsigned char *out, int width)
{
    unsigned char scratch[TEXT_SCRATCH_BYTES];
    int input, saved, dst, size;
    int tab_width = TAB_WIDTH;

    input = 0;
    dst = 0;
    while (dst < width) {
        if (!g_source_text[input]) {
            scratch[dst] = 0;
            break;
        } else if (g_source_text[input] == '\t') {
            saved = dst;
            dst += tab_width - dst % tab_width;
            for (; saved < dst; saved++) {
                scratch[saved] = ' ';
            }
            input++;
        } else if (g_source_text[input] & 0x80) {
            if (EUC_BYTE(g_source_text[input])) {
                size = 2;
            } else if (g_source_text[input] == (char)EUC_KANA) {
                size = 2;
            } else if (g_source_text[input] == (char)EUC_TRIPLE) {
                size = 3;
            } else {
                size = 1;
            }
            if (dst + size > width) {
                scratch[dst] = ' ';
                break;
            } else {
                copy_bytes((const unsigned char *)g_source_text + input,
                           scratch + dst, size);
                dst += size;
                input += size;
            }
        } else {
            scratch[dst++] = g_source_text[input];
            input++;
        }
    }
    if (dst > 0) {
        dst--;
        for (input = dst;; input--) {
            if ((scratch[input] >= 0x21 && scratch[input] <= 0x7e) ||
                (scratch[input] & 0x80)) {
                scratch[input + 1] = 0;
                width = input + 2;
                break;
            } else if (!input) {
                scratch[0] = 0;
                width = 1;
                break;
            }
        }
    }
    copy_bytes(scratch, out, width);
}

void SHC_CDECL listing_sjis(unsigned char *out, int width)
{
    unsigned char scratch[TEXT_SCRATCH_BYTES];
    int input, dst, saved, size;
    int tab_width = TAB_WIDTH;

    input = 0;
    dst = 0;
    while (dst < width) {
        if (!g_source_text[input]) {
            scratch[dst] = 0;
            break;
        } else if (g_source_text[input] == '\t') {
            saved = dst;
            dst += tab_width - dst % tab_width;
            for (; saved < dst; saved++) {
                scratch[saved] = ' ';
            }
            input++;
        } else if (g_source_text[input] & 0x80) {
            if (SJIS_KANA(g_source_text[input])) {
                size = 1;
            } else if (SJIS_FIRST(g_source_text[input])) {
                size = 2;
            } else {
                size = 1;
            }
            if (dst + size > width) {
                scratch[dst] = ' ';
                break;
            } else {
                copy_bytes((const unsigned char *)g_source_text + input,
                           scratch + dst, size);
                dst += size;
                input += size;
            }
        } else {
            scratch[dst++] = g_source_text[input];
            input++;
        }
    }
    if (dst > 0) {
        dst--;
        for (input = dst;; input--) {
            if ((scratch[input] >= 0x21 && scratch[input] <= 0x7e) ||
                (scratch[input] & 0x80)) {
                scratch[input + 1] = 0;
                width = input + 2;
                break;
            } else if (!input) {
                scratch[0] = 0;
                width = 1;
                break;
            }
        }
    }
    copy_bytes(scratch, out, width);
}
