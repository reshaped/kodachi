// Multiply, subtract and shift the big-endian integers that a literal's
// conversion works on.
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"

void SHC_CDECL bigint_mul8x8(const unsigned char a[8], const unsigned char b[8],
                             unsigned char out[16])
{
    unsigned char row[32];
    unsigned short acc;
    unsigned short prod;
    short i;
    short j;
    unsigned char *slot;

    fp_memset(out, 0, 16);
    for (i = 7; i >= 0; i--) {
        if (b[i] != 0) {
            fp_memset(row, 0, 16);
            for (j = 7; j >= 0; j--) {
                prod = (unsigned short)((unsigned short)a[j] *
                                        (unsigned short)b[i]);
                slot = &row[i + j];
                bswap16_to_ptr(slot, &acc);
                acc = (unsigned short)(acc + prod);
                bswap16_to_ptr(&acc, slot);
            }
            if (i == 7) {
                c_memmove(&out[i], &row[i], 9);
            } else {
                bigint_add(&out[i], &row[i], 9);
            }
        }
    }
}

#define SUB12_STEP(idx)                                                        \
    diff = (int)a[(idx)] - (int)b[(idx)] - borrow;                             \
    if (diff >= 0) {                                                           \
        borrow = 0;                                                            \
    } else {                                                                   \
        diff += 0x100;                                                         \
        borrow = 1;                                                            \
    }                                                                          \
    if (diff != 0) {                                                           \
        all_zero = 0;                                                          \
    }                                                                          \
    a[(idx)] = (unsigned char)diff;

int SHC_CDECL bigint12_sub(unsigned char *a, const unsigned char *b)
{
    int all_zero;
    int borrow;
    int diff;

    all_zero = 1;
    borrow = 0;
    SUB12_STEP(11)
    SUB12_STEP(10)
    SUB12_STEP(9)
    SUB12_STEP(8)
    SUB12_STEP(7)
    SUB12_STEP(6)
    SUB12_STEP(5)
    SUB12_STEP(4)
    SUB12_STEP(3)
    SUB12_STEP(2)
    SUB12_STEP(1)
    SUB12_STEP(0)
    if (borrow == 1) {
        return -1;
    }
    if (all_zero == 1) {
        return 0;
    }
    return 1;
}

#undef SUB12_STEP

#define SHL1_STEP(idx)                                                         \
    do {                                                                       \
        byte = buf[(idx)];                                                     \
        next_carry = byte & 0x80;                                              \
        buf[(idx)] <<= 1;                                                      \
        if (carry) {                                                           \
            buf[(idx)] |= 1;                                                   \
        }                                                                      \
        carry = next_carry;                                                    \
    } while (0)

int SHC_CDECL bigint12_shl1(unsigned char *buf)
{
    // VC4.1 builds R28's original only with next_carry declared first. In
    // the other order, it has 371 bytes for 373.
#if SHC_VC4 && SHC_RELEASE == 5028
    int next_carry;
    int carry = 0;
#else
    int carry = 0;
    int next_carry;
#endif
    unsigned char byte;

    SHL1_STEP(11);
    SHL1_STEP(10);
    SHL1_STEP(9);
    SHL1_STEP(8);
    SHL1_STEP(7);
    SHL1_STEP(6);
    SHL1_STEP(5);
    SHL1_STEP(4);
    SHL1_STEP(3);
    SHL1_STEP(2);
    SHL1_STEP(1);
    SHL1_STEP(0);
    return carry != 0;
}

int SHC_CDECL bigint9_shl1(unsigned char *buf)
{
    int next_carry;
    int carry = 0;
    unsigned char byte;

    SHL1_STEP(8);
    SHL1_STEP(7);
    SHL1_STEP(6);
    SHL1_STEP(5);
    SHL1_STEP(4);
    SHL1_STEP(3);
    SHL1_STEP(2);
    SHL1_STEP(1);
    SHL1_STEP(0);
    return carry != 0;
}

#undef SHL1_STEP

short SHC_CDECL bigint_shr_bits(unsigned char *buf, int len, int shift)
{
    unsigned char *p;
    unsigned char mask;
    short inv_shift;
    unsigned char carry;
    int i;
    unsigned char next_carry;

    inv_shift = (short)(8 - shift);
    if (inv_shift != 0) {
        mask = (unsigned char)(0xff >> inv_shift);
        carry = 0;
        for (i = 0; len > i; i++) {
            p = &buf[i];
            next_carry = buf[i];
            next_carry &= mask;
            *p >>= shift;
            *p |= carry;
            carry = (unsigned char)(next_carry << inv_shift);
        }
        // Both spellings return 1 when a set bit was shifted out, and 0 at a
        // shift of 8. Through R03, the original returns from inside the test,
        // and at a shift of 8 it ends with no return, where AX still holds
        // inv_shift, 0. VC4.1 builds that only from these two returns: from
        // one return of inv_shift, it has 112 bytes for 118. From R04 on, the
        // original keeps the result in inv_shift for one return. VC6 builds
        // that only from the assignment: from two returns, it has 112 bytes
        // for 103.
#if SHC_VC6
        inv_shift = (carry != 0) ? 1 : 0;
#else
        if (carry != 0) {
            return 1;
        } else {
            return 0;
        }
#endif
    }
#if SHC_VC6
    return inv_shift;
#elif !defined(_MSC_VER) || defined(__clang__)
    // The native build returns the 0 that the original leaves in AX.
    return 0;
#endif
}

int SHC_CDECL bigint_shr1(unsigned char *buf, int len)
{
    int i;
    int next_carry;
    int carry;

    carry = 0;
    for (i = 0; i < len; i++) {
        next_carry = buf[i] & 1;
        buf[i] >>= 1;
        if (carry != 0) {
            buf[i] |= 0x80;
        }
        carry = next_carry;
    }
    return carry;
}

#define SHR1_STEP(idx)                                                         \
    do {                                                                       \
        byte = buf[(idx)];                                                     \
        next_carry = byte & 1;                                                 \
        buf[(idx)] >>= 1;                                                      \
        if (carry) {                                                           \
            buf[(idx)] |= 0x80;                                                \
        }                                                                      \
        carry = next_carry;                                                    \
    } while (0)

int SHC_CDECL bigint16_shr1(unsigned char *buf)
{
    int next_carry;
    unsigned char byte;
    int carry = 0;

    SHR1_STEP(0);
    SHR1_STEP(1);
    SHR1_STEP(2);
    SHR1_STEP(3);
    SHR1_STEP(4);
    SHR1_STEP(5);
    SHR1_STEP(6);
    SHR1_STEP(7);
    SHR1_STEP(8);
    SHR1_STEP(9);
    SHR1_STEP(10);
    SHR1_STEP(11);
    SHR1_STEP(12);
    SHR1_STEP(13);
    SHR1_STEP(14);
    SHR1_STEP(15);
    return carry;
}

#undef SHR1_STEP
