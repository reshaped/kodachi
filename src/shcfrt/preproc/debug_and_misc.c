// Hexadecimal buffer trace printer used by buffered output streams and
// floating-point token dumps.
#include "shcfrt/trace.h"
#include "shcfrt_io.h"

#define TRACE_COLUMNS 16
#define TRACE_GROUP 8
#define TRACE_WARNING_LIMIT 0x100

void SHC_CDECL dump_buf_write_debug(const void *buf, int len_in)
{
    unsigned long addr_pos;
    int col;
    char ch;
    signed char nib;
    int len;

    len = len_in;
    stock_printf(TRACE_BUFWRT_LENGTH, (long)len);
    SHCFRT_PUTCHAR('\n');
    addr_pos = (unsigned long)buf;
    // Addresses at or below 0x100 print an address-violation banner first and
    // still proceed to read the requested bytes.
    if ((long)buf <= TRACE_WARNING_LIMIT && (long)buf >= 0) {
        stock_printf(TRACE_ADDRESS_RULE);
        stock_printf(TRACE_ADDRESS_RULE);
        stock_printf(TRACE_ADDRESS_RULE);
        stock_printf(TRACE_ADDRESS_MARGIN);
        stock_printf(TRACE_ERROR_ADDRESS_VIOLATION);
        stock_printf(TRACE_ADDRESS_MARGIN);
        stock_printf(TRACE_ADDRESS_RULE);
        stock_printf(TRACE_ADDRESS_RULE);
        stock_printf(TRACE_ADDRESS_RULE);
    }
    while (len != 0) {
        stock_printf("*%8lx* ", addr_pos);
        addr_pos += TRACE_COLUMNS;
        for (col = 1; len != 0 && col <= TRACE_COLUMNS; col++) {
            ch = *(const char *)buf;
            nib = (signed char)((ch >> 4) & 0x0f);
            SHCFRT_PUTCHAR(g_hex_digits[nib]);
            nib = (signed char)(ch & 0x0f);
            SHCFRT_PUTCHAR(g_hex_digits[nib]);
            if ((col % TRACE_GROUP) == 0) {
                SHCFRT_PUTCHAR(' ');
            }
            len--;
            buf = (const char *)buf + 1;
        }
        SHCFRT_PUTCHAR('\n');
    }
}
