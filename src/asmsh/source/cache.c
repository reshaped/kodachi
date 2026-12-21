// The lines that expansions make, kept in the first pass for the second
// to read again.
#include "asmsh_diagnostic.h"
#include "asmsh_memory.h"
#include "asmsh_source.h"

#if defined(_MSC_VER)
// The kept lines' state as the originals hold it, in one block. They reach
// each member from the block's address, and CACHE(name) names it.
typedef struct asmsh_cache_view {
    signed char cache_pending;
    int cached_length;
    char cached_text[SOURCE_LINE_BYTES];
    asmsh_record_node *line_head, *line_cursor;
    signed char rewind_lines;
} asmsh_cache_view;
extern asmsh_cache_view g_cache_state;
#define CACHE(member) g_cache_state.member

// A kept line is its node's link and then its text.
#define LINE_BYTES(length) (length)
#else
#define CACHE(member) g_##member

// The pool rounds a size to 4 bytes, and a node's link needs its
// pointer's alignment, so the native build rounds the text to that.
#define LINE_BYTES(length)                                                     \
    (((length) + (int)sizeof(void *) - 1) & ~((int)sizeof(void *) - 1))
#endif

// The most bytes a kept line holds, its terminator among them.
#define KEPT_LINE_BYTES SOURCE_LINE_BYTES

void SHC_CDECL track_source_line(int action)
{
    asmsh_record_node *entry;
    int n;
    asmsh_record_node *list_tail;

    switch (action) {
    case LINE_TAKE_BACK:
        g_source_line--;
        if ((signed char)g_from_expansion == 1) {
            CACHE(cache_pending) = 0;
        }
        break;
    case LINE_COUNT:
        g_source_line++;
        if (!(signed char)g_from_expansion) {
            break;
        }
        // An expansion's line is kept, as LINE_KEEP keeps it.
    case LINE_KEEP:
        if (CACHE(cache_pending) == 1) {
            entry = (asmsh_record_node *)pool_alloc(
                sizeof(asmsh_record_node) + LINE_BYTES(CACHE(cached_length)));
            if (!entry) {
                report_error(ASMSH_MEMORY_OVERFLOW_906, NULL);
            }
            list_tail = entry;
            list_tail->next = NULL;
            copy_bytes((const unsigned char *)CACHE(cached_text),
                       (unsigned char *)(entry + 1), CACHE(cached_length));
            if (!CACHE(line_head)) {
                CACHE(line_head) = entry;
            } else {
                list_tail = CACHE(line_cursor);
                list_tail->next = entry;
            }
            CACHE(line_cursor) = entry;
        }
        CACHE(cache_pending) = 1;
        CACHE(cached_length) = 0;
        for (n = 0;; n++) {
            CACHE(cached_text)[n] = g_source_text[n];
            CACHE(cached_length)++;
            if (g_source_text[n] == '\n') {
                CACHE(cached_text)[n] = 0;
                break;
            } else if (g_source_text[n] == 0) {
                break;
            }
            if (n == KEPT_LINE_BYTES - 1) {
                CACHE(cached_text)[n] = 0;
                break;
            }
        }
        break;
    }
}

void SHC_CDECL next_source_line(void)
{
    char *cursor;
    int pos;
    asmsh_record_node *link;

    if (CACHE(rewind_lines) == 1) {
        CACHE(line_cursor) = CACHE(line_head);
        CACHE(rewind_lines) = 0;
    } else if (CACHE(line_cursor)) {
        link = CACHE(line_cursor);
        CACHE(line_cursor) = link->next;
    }
    if (CACHE(line_cursor)) {
        cursor = (char *)(CACHE(line_cursor) + 1);
        for (pos = 0;; pos++) {
            g_source_text[pos] = *cursor;
            if (!g_source_text[pos]) {
                break;
            }
            cursor++;
        }
    } else {
        g_source_text[0] = 0;
    }
}
