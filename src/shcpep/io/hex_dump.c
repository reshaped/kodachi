// The memory dump has one address and title for all its lines.
#include "shcpep_crt.h"
#include "shcpep_debug.h"

#define BYTES_PER_LINE 16

int SHC_CDECL dump_memory_hex(void *ptr, const char *title, int len)
{
    int lines;
    int i;

    if (ptr == 0) {
        stock_printf(g_fmt_hex_null_ref);
        return 0;
    }
    stock_printf(g_fmt_hex_addr, ptr);
    stock_printf(g_fmt_hex_title, title);
    lines = (len - 1) / BYTES_PER_LINE + 1;
    for (i = 0; i < lines; i++) {
        // VC4.1 in R10 to R03 forms len - 16 with LEA, tests it and carries it
        // into the next iteration. Comparing len with 16 gives a CMP and a
        // separate SUB, one byte shorter.
        if (len - BYTES_PER_LINE >= 0) {
            dump_hex_line(BYTES_PER_LINE, ptr);
        } else {
            dump_hex_line(len, ptr);
        }
        ptr = (unsigned char *)ptr + BYTES_PER_LINE;
        len -= BYTES_PER_LINE;
    }
// The original falls off the end here without a result. A return 0
// makes the function two bytes longer under VC4.1 and one under VC6.
// The native build returns 0.
#if !defined(_MSC_VER)
    return 0;
#endif
}
