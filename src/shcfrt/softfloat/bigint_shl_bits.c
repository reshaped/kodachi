// Shift a big-endian integer left by under 8 bits.
#include "shcfrt_fp.h"

short SHC_CDECL bigint_shl_bits(unsigned char *buf, int len, int shift)
{
    short inv_shift;
    unsigned char mask;
    unsigned char next_carry;
    unsigned char carry;
    int i;

    inv_shift = (short)(8 - shift);
    // Both bodies return 1 when a set bit was shifted out, and 0 at a shift
    // of 8. From R04 on, the original shifts inside a test of inv_shift, and
    // at a shift of 8 it ends with no return, where AX still holds inv_shift,
    // 0. VC6 builds that only from the first body: from the second, it has
    // 105 bytes for 101. Through R03, the original returns at the test first.
    // VC4.1 builds that only from the second body: from the first, R10's has
    // 99 bytes for 100, and the other releases' registers differ.
#if SHC_VC6
    if (inv_shift != 0) {
        mask = (unsigned char)(0xff << inv_shift);
        carry = 0;
        for (i = len - 1; i >= 0; i--) {
            next_carry = buf[i];
            next_carry &= mask;
            buf[i] <<= shift;
            buf[i] |= carry;
            carry = (unsigned char)(next_carry >> inv_shift);
        }
        return (carry != 0) ? 1 : 0;
    }
#if !defined(_MSC_VER) || defined(__clang__)
    // The native build returns the 0 that the original leaves in AX.
    return 0;
#endif
#else
    if (inv_shift == 0) {
        return inv_shift;
    }
    mask = 0xff;
    mask <<= inv_shift;
    carry = 0;
    for (i = len - 1; i >= 0; i--) {
        next_carry = buf[i];
        next_carry &= mask;
        buf[i] <<= shift;
        buf[i] |= carry;
        carry = (unsigned char)(next_carry >> inv_shift);
    }
    return (carry != 0) ? 1 : 0;
#endif
}
