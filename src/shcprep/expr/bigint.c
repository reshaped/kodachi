// Arithmetic on the big-endian integers that hold a mantissa.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_fp.h"
#include "shcprep_memory.h"

#include <limits.h>

#define RADIX (UCHAR_MAX + 1)

#define ACCUM_BYTES 8
#define DIGITS_PER_GROUP 5
#define BYTES_PER_GROUP 2

unsigned char *SHC_CDECL bigint_fill(unsigned char *dst, int val,
                                     unsigned int len)
{
    unsigned int i;

    for (i = 0; i < len; ++i) {
        dst[i] = (unsigned char)val;
    }
    return dst;
}

void SHC_CDECL bigint_add(unsigned char *dst, const unsigned char *src, int len)
{
    int carry;
    int i;
    int sum;

    carry = 0;
    for (i = len - 1; i >= 0; --i) {
        sum = carry + dst[i] + src[i];
        dst[i] = (unsigned char)sum;
        carry = sum / RADIX;
    }
}

int SHC_CDECL bigint_shl1(unsigned char *buf, int len)
{
    int i;
    int carry;
    int high;

    carry = 0;
    for (i = len - 1; i >= 0; --i) {
        high = buf[i] & SHCPREP_FP_HIGH_BIT;
        buf[i] <<= 1;
        if (carry) {
            buf[i] |= 1;
        }
        carry = high;
    }
    return carry != 0;
}

int SHC_CDECL bigint_shr1(unsigned char *buf, int len)
{
    int i;
    int low;
    int carry;

    carry = 0;
    for (i = 0; i < len; ++i) {
        low = buf[i] & 1;
        buf[i] >>= 1;
        if (carry) {
            buf[i] |= SHCPREP_FP_HIGH_BIT;
        }
        carry = low;
    }
    return carry;
}

#if SHC_RELEASE >= 5031
int SHC_CDECL bigint_sub(int mode, unsigned char *a, const unsigned char *b,
                         int len)
{
    int zero;
    int borrow;
    int diff;
    int i;

    if (g_debug_flags != 0) {
        stock_printf(g_trace_sub);
        stock_printf(g_trace_a);
        for (i = 0; i < len; ++i) {
            stock_printf(g_trace_byte, a[i]);
        }
        stock_printf(g_trace_close);
        stock_printf(g_trace_b);
        for (i = 0; i < len; ++i) {
            stock_printf(g_trace_byte, b[i]);
        }
        stock_printf(g_trace_n, len);
    }
    zero = 1;
    borrow = 0;
    for (i = len - 1; i >= 0; --i) {
        diff = a[i] - b[i] - borrow;
        if (diff < 0) {
            diff += RADIX;
            borrow = 1;
        } else {
            borrow = 0;
        }
        if (diff != 0) {
            zero = 0;
        }
        a[i] = (unsigned char)diff;
    }
    if (g_debug_flags != 0) {
        stock_printf(g_trace_d99);
        stock_printf(g_trace_zero_flag, borrow, zero);
    }
    if (borrow == 1 && mode == 0) {
        return -1;
    }
    if (zero == 1) {
        return 0;
    }
    return 1;
}
#else
// Through R28 the images unroll the loops of these four, each for the one
// length that long division uses.
#define SUBTRACT_BYTE(i)                                                       \
    do {                                                                       \
        diff = a[i] - b[i] - borrow;                                           \
        if (diff >= 0) {                                                       \
            borrow = 0;                                                        \
        } else {                                                               \
            diff += RADIX;                                                     \
            borrow = 1;                                                        \
        }                                                                      \
        if (diff != 0) {                                                       \
            zero = 0;                                                          \
        }                                                                      \
        a[i] = (unsigned char)diff;                                            \
    } while (0)

// VC4.1 and VC4.0 build the shifts only with byte among their locals.
// Without it, bigint9_shl1 is 2 bytes longer. In R26, no count of names
// up to 256 makes bigint12_shl1 or bigint16_shr1 match.
#define SHIFT_LEFT(i)                                                          \
    do {                                                                       \
        byte = buf[i];                                                         \
        high = byte & SHCPREP_FP_HIGH_BIT;                                     \
        buf[i] <<= 1;                                                          \
        if (carry) {                                                           \
            buf[i] |= 1;                                                       \
        }                                                                      \
        carry = high;                                                          \
    } while (0)

#define SHIFT_RIGHT(i)                                                         \
    do {                                                                       \
        byte = buf[i];                                                         \
        low = byte & 1;                                                        \
        buf[i] >>= 1;                                                          \
        if (carry) {                                                           \
            buf[i] |= SHCPREP_FP_HIGH_BIT;                                     \
        }                                                                      \
        carry = low;                                                           \
    } while (0)

int SHC_CDECL bigint_sub(unsigned char *a, const unsigned char *b)
{
    int zero;
    int borrow;
    int diff;

    zero = 1;
    borrow = 0;
    SUBTRACT_BYTE(11);
    SUBTRACT_BYTE(10);
    SUBTRACT_BYTE(9);
    SUBTRACT_BYTE(8);
    SUBTRACT_BYTE(7);
    SUBTRACT_BYTE(6);
    SUBTRACT_BYTE(5);
    SUBTRACT_BYTE(4);
    SUBTRACT_BYTE(3);
    SUBTRACT_BYTE(2);
    SUBTRACT_BYTE(1);
    SUBTRACT_BYTE(0);
    if (borrow == 1) {
        return -1;
    }
    if (zero == 1) {
        return 0;
    }
    return 1;
}

int SHC_CDECL bigint12_shl1(unsigned char *buf)
{
    int carry;
    int high;
    unsigned char byte;

    carry = 0;
    SHIFT_LEFT(11);
    SHIFT_LEFT(10);
    SHIFT_LEFT(9);
    SHIFT_LEFT(8);
    SHIFT_LEFT(7);
    SHIFT_LEFT(6);
    SHIFT_LEFT(5);
    SHIFT_LEFT(4);
    SHIFT_LEFT(3);
    SHIFT_LEFT(2);
    SHIFT_LEFT(1);
    SHIFT_LEFT(0);
    return carry != 0;
}

int SHC_CDECL bigint9_shl1(unsigned char *buf)
{
    int high;
    int carry;
    unsigned char byte;

    carry = 0;
    SHIFT_LEFT(8);
    SHIFT_LEFT(7);
    SHIFT_LEFT(6);
    SHIFT_LEFT(5);
    SHIFT_LEFT(4);
    SHIFT_LEFT(3);
    SHIFT_LEFT(2);
    SHIFT_LEFT(1);
    SHIFT_LEFT(0);
    return carry != 0;
}

int SHC_CDECL bigint16_shr1(unsigned char *buf)
{
    int low;
    unsigned char byte;
    int carry;

    carry = 0;
    SHIFT_RIGHT(0);
    SHIFT_RIGHT(1);
    SHIFT_RIGHT(2);
    SHIFT_RIGHT(3);
    SHIFT_RIGHT(4);
    SHIFT_RIGHT(5);
    SHIFT_RIGHT(6);
    SHIFT_RIGHT(7);
    SHIFT_RIGHT(8);
    SHIFT_RIGHT(9);
    SHIFT_RIGHT(10);
    SHIFT_RIGHT(11);
    SHIFT_RIGHT(12);
    SHIFT_RIGHT(13);
    SHIFT_RIGHT(14);
    SHIFT_RIGHT(15);
    return carry;
}
#endif

short SHC_CDECL bigint_shl_bits(unsigned char *buf, int len, short shift)
{
    short right;
    unsigned char mask;
    unsigned char lost;
    unsigned char carry;
    int i;

    right = (short)(CHAR_BIT - shift);
    if (right != 0) {
        mask = (unsigned char)(UCHAR_MAX << right);
        carry = 0;
        for (i = len - 1; i >= 0; --i) {
            // VC4.1 builds R26's original, and VC4.0 builds R28's, only with
            // the mask in a statement of its own. With buf[i] & mask, VC4.1 is
            // 2 bytes short, and VC4.0 is 1 byte longer. The other releases
            // build from either.
            lost = buf[i];
            lost &= mask;
            buf[i] <<= shift;
            buf[i] |= carry;
            carry = (unsigned char)(lost >> right);
        }
        return carry != 0;
    }
    // The R28 and VC6 images leave AX unspecified for a count of eight. Every
    // caller discards the result. VC4.1 builds R26, R32, R01 and R03 only with
    // this return. Without it, VC4.1 computes right in BX, not AX. VC4.0 builds
    // R28 only without it. With it, VC4.0 computes right in AX, not DX. VC6
    // builds R04 to R13 only without it. With it, VC6 adds a second exit that
    // clears AX.
#if !SHC_VC6 && !(SHC_VC4 && SHC_RELEASE == 5028)
    return right;
#endif
}

short SHC_CDECL bigint_shr_bits(unsigned char *buf, int len, int shift)
{
    unsigned char carry;
    short left;
    unsigned char mask;
    int i;
    unsigned char lost;

    left = (short)(CHAR_BIT - shift);
    if (left != 0) {
        mask = (unsigned char)(UCHAR_MAX >> left);
        carry = 0;
        for (i = 0; i < len; ++i) {
            lost = (unsigned char)(buf[i] & mask);
            buf[i] >>= shift;
            buf[i] |= carry;
            carry = (unsigned char)(lost << left);
        }
#if SHC_VC4
        // VC4.1 builds R26 to R03 only with these two returns. With them, it
        // keeps left in a stack slot through the loop. A shift of eight falls
        // off the end with left, which is 0, still in AX. With one return of
        // left after the if, VC4.1 keeps left in AX throughout, and its code is
        // 9 bytes shorter. VC6 builds R04 to R13 only with that one return, and
        // it sets left from the carry with SETNE. With these two, VC6 ends in
        // two exits that load AX.
        if (carry != 0) {
            return 1;
        } else {
            return 0;
        }
#else
        left = (short)(carry != 0);
#endif
    }
#if !SHC_VC4
    return left;
#endif
}

void SHC_CDECL bigint_mul10_add(unsigned char *accum, int digit, int idx)
{
    unsigned char scratch[16];
    int width;
    unsigned char *scaled;
    unsigned char *value;
    unsigned short carry;
    unsigned short i;
    unsigned short sum;

    // Multiply by ten as (4x + x) * 2 before adding the units digit.
    width = (idx + 1) / DIGITS_PER_GROUP * BYTES_PER_GROUP + BYTES_PER_GROUP;
    scaled = scratch + ACCUM_BYTES - width;
    value = accum + ACCUM_BYTES - width;
    c_memmove(scaled, value, (unsigned int)width);
    bigint_shl_bits(scaled, width, 2);
    bigint_add(value, scaled, width);
    bigint_shl1(value, width);
    if (digit != 0) {
        carry = 0;
        i = ACCUM_BYTES - 1;
        do {
            sum = (unsigned short)(accum[i] + (unsigned short)digit + carry);
            accum[i] = (unsigned char)sum;
#if SHC_VC6
            // VC6 builds R04 to R13 only with this loop, which keeps carry
            // in ESI. With the carry test at the bottom, VC6 peels the first
            // addition out of the loop and drops carry. VC4.1 builds R26 to
            // R03 only with that test at the bottom, which keeps carry in
            // BX. With this loop, VC4.1 peels the first addition too.
            if (sum >= RADIX) {
                digit = 0;
                carry = 1;
                --i;
            } else {
                break;
            }
        } while (1);
#else
            if (sum < RADIX) {
                break;
            }
            carry = 1;
            digit = 0;
            --i;
        } while (carry);
#endif
    }
}

void SHC_CDECL bigint_mul8x8(const unsigned char *a, const unsigned char *b,
                             unsigned char *out)
{
    unsigned char row[32];
    unsigned short pair;
    unsigned short product;
    short i;
    short j;

    bigint_fill(out, 0, 16);
    for (i = 7; i >= 0; --i) {
        if (b[i] != 0) {
            bigint_fill(row, 0, 16);
            // Adjacent products share a byte. The high byte of one
            // product supplies the carry into the next pair.
            for (j = 7; j >= 0; --j) {
#if SHC_VC6
                // VC6 builds R04 to R13 only with j cast to unsigned
                // short. With the signed index, VC6 loads a[j] into DX and
                // b[i] into SI, the reverse of the original. VC4.1 builds
                // R26 to R03 only with the signed index. With the cast,
                // VC4.1 extends j twice, with MOVZX for a[j] and with MOVSX
                // for the row.
                product = (unsigned short)(a[(unsigned short)j] * b[i]);
#else
                product = (unsigned short)(a[j] * b[i]);
#endif
                bswap16_to_ptr(row + (i + j), &pair);
                pair = (unsigned short)(pair + product);
                bswap16_to_ptr(&pair, row + (i + j));
            }
            if (i == 7) {
                c_memmove(out + i, row + i, 9);
            } else {
                bigint_add(out + i, row + i, 9);
            }
        }
    }
}

void SHC_CDECL bigint_set_sticky_bit(unsigned char *buf, int len, int bit_idx)
{
    unsigned char *byte;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    // VC4.1 builds R32's original, which R28, R01 and R03 share, only in
    // this order. It then builds tail in CL and shifts bit in AL. In the
    // default order, VC4.1 exchanges the two registers.
    unsigned char bit;
    unsigned char mask;
    unsigned char tail;
    unsigned char *scan;
#else
    unsigned char *scan;
    unsigned char mask;
    unsigned char tail;
    unsigned char bit;
#endif

    // byte stays at the sticky bit while scan goes on past it. VC6 builds
    // R04 to R13 only with scan computed apart from byte, which keeps byte
    // in EDI. With scan = byte, VC6 forms the address with ADD in EAX, not
    // with LEA in EDI. VC4.1 builds either.
    byte = buf + bit_idx / CHAR_BIT;
    scan = buf + bit_idx / CHAR_BIT;
    mask = (unsigned char)(SHCPREP_FP_HIGH_BIT >> (bit_idx % CHAR_BIT));
    if ((*scan & mask) == 0) {
        bit = mask;
        tail = 0;
        while (bit != 0) {
            tail |= bit;
            bit >>= 1;
        }
        if ((*scan & tail) != 0) {
            *scan |= mask;
        } else {
            while (++scan < buf + len) {
                if (*scan != 0) {
                    *byte |= mask;
                    break;
                }
            }
        }
    }
}

int SHC_CDECL bigint_round_even(unsigned char *buf, int bit_pos)
{
    unsigned char *discard;
    unsigned char *last;
    unsigned char half;
    unsigned char guard;
    unsigned char sticky;
    unsigned char unit;
    int increment;

    increment = 0;
    discard = buf + bit_pos / CHAR_BIT;
    half = (unsigned char)(SHCPREP_FP_HIGH_BIT >> (bit_pos % CHAR_BIT));
    guard = (unsigned char)(half >> 1);
    sticky = (unsigned char)(guard >> 1);
    last = buf + (bit_pos - 1) / CHAR_BIT;
    unit = (unsigned char)(SHCPREP_FP_HIGH_BIT >> ((bit_pos - 1) % CHAR_BIT));

    // At exactly half a unit, the last bit kept breaks the tie.
    if ((*discard & half) != 0) {
        if ((*discard & guard) != 0 || (*discard & sticky) != 0 ||
            (*last & unit) != 0) {
            increment = 1;
        }
    }
    if (increment == 1) {
        while ((*last & unit) != 0) {
#if defined(_MSC_VER)
            // After a carry out of buf[0], the original tests the byte before
            // buf in the loop's condition, and only then sees that last has
            // left buf. The native build returns before that read.
            if (last < buf) {
                break;
            }
#endif
            *last &= (unsigned char)~unit;
            unit <<= 1;
            if (unit == 0) {
#if !defined(_MSC_VER)
                if (last == buf) {
                    return 1;
                }
#endif
                --last;
                unit = 1;
            }
        }
        if (last >= buf) {
            *last |= unit;
        } else {
            return 1;
        }
    }
    return 0;
}
