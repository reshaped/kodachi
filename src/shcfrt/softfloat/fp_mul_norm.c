// Multiply two normalized 8-byte mantissas.
#include "shcfrt/trace.h"
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"

#define STICKY_INDEX 66
#define ROUNDING_BITS 0xe0

void SHC_CDECL bigint_mul_norm(short *exp_io, unsigned char *mant, short exp2,
                               unsigned char *mant2)
{
    int i;
    unsigned char prod[16];

    if (g_debug_flags != 0) {
        stock_printf(TRACE_EXP1_EXP2, (int)*exp_io, (int)exp2);
        for (i = 0; i < 9; i++) {
            stock_printf("%x", (int)mant[i]);
        }
        stock_printf("\n");
        // Reads 9 bytes of 8-byte mant2 when g_debug_flags is nonzero.
        for (i = 0; i < 9; i++) {
            stock_printf("%x", (int)mant2[i]);
        }
        stock_printf("\n");
    }
    *exp_io += exp2;
    bigint_mul8x8(mant, mant2, prod);
    if ((prod[0] & 0x80) != 0) {
        (*exp_io)++;
    } else {
        bigint_shl1(prod, 16);
    }
    fp_set_sticky_bit(prod, 16, STICKY_INDEX);
    prod[8] &= ROUNDING_BITS;
    c_memmove(mant, prod, 9);
    if (g_debug_flags != 0) {
        int j;

        for (j = 0; j < 9; j++) {
            stock_printf("%x", (int)mant[j]);
        }
        stock_printf("\n");
    }
}

#undef STICKY_INDEX
#undef ROUNDING_BITS
