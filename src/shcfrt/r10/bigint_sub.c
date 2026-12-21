// Variable-width big-endian subtraction with optional borrow suppression and
// g_debug_flags operand tracing (used in R10 and from R31 on).
#include "shcfrt/trace.h"
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"

int SHC_CDECL bigint_sub(int ignore_borrow, unsigned char *a,
                         const unsigned char *b, int n)
{
    int i;
    int all_zero;
    int borrow;
    int diff;

    if (g_debug_flags != 0) {
        stock_printf(TRACE_START_SUB);
        stock_printf("-----  *a=<");
        for (i = 0; i < n; i++) {
            stock_printf("%02x", a[i]);
        }
        stock_printf(">\n");
        stock_printf("-----  *b=<");
        for (i = 0; i < n; i++) {
            stock_printf("%02x", b[i]);
        }
        // Ends a's dump with ">\n" while omitting ">\n" after b's dump.
        stock_printf(TRACE_BIGINT_COUNT, n);
    }
    all_zero = 1;
    borrow = 0;
    for (i = n - 1; i >= 0; i--) {
        diff = (int)a[i] - (int)b[i] - borrow;
        if (diff < 0) {
            diff += 256;
            borrow = 1;
        } else {
            borrow = 0;
        }
        if (diff != 0) {
            all_zero = 0;
        }
        a[i] = (unsigned char)diff;
    }
    if (g_debug_flags != 0) {
        stock_printf("debugd99");
        stock_printf(TRACE_C_ZEROFLG, borrow, all_zero);
    }
    if (borrow == 1 && ignore_borrow == 0) {
        return -1;
    }
    if (all_zero == 1) {
        return 0;
    }
    return 1;
}
