// The dump's printable ranges are independent of the host locale.
#include "shcpep_crt.h"
#include "shcpep_debug.h"

#define HEX_COLUMNS 18

int SHC_CDECL dump_hex_line(int len, unsigned char *ptr)
{
    int i;
    unsigned char byte;

    for (i = 0; i < len; i++) {
        stock_printf(g_fmt_hex_byte, ptr[i]);
    }
    for (; i < HEX_COLUMNS; i++) {
        stock_printf(g_fmt_hex_pad);
    }
    for (i = 0; i < len; i++) {
        byte = ptr[i];
        if ((byte > 0x1f && byte < 0x60) || (byte > 0xa0 && byte < 0xe0) ||
            (byte > 0x60 && byte < 0x7e)) {
            stock_printf(g_fmt_hex_char, byte);
        } else {
            stock_printf(g_fmt_hex_dot);
        }
    }
    stock_printf(g_fmt_hex_nl);
    return 0;
}
