// Find the binary mantissa and exponent of a power of ten, divide one
// normalized mantissa by another, and fold low bits into a sticky bit.
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"

#define POW10_STEP 27

unsigned char *SHC_CDECL fp_memset(unsigned char *dst, int val,
                                   unsigned int len)
{
    unsigned int i;

    for (i = 0; i < len; i++) {
        dst[i] = (unsigned char)val;
    }
    return dst;
}

void SHC_CDECL compute_pow10_binary(int exp10, short *out_exp2,
                                    unsigned char *out_mant)
{
    int neg;
    int q;
    int r;
    int i;
    short exp2;
    unsigned char mant[9];

    if (exp10 >= 0) {
        neg = 0;
    } else {
        neg = 1;
        exp10 = -exp10;
    }
    q = exp10 / POW10_STEP;
    r = exp10 % POW10_STEP;
    // 10^-(27q + r) is 10^-27(q + 1) * 10^(27 - r), so a negative exp10 with
    // a remainder starts from 10^-27. Neither caller passes a negative
    // exp10.
    if (neg == 1 && r != 0) {
        r = POW10_STEP - r;
        exp2 = g_pow10_exp_table[1][0];
        c_memmove(mant, g_pow10_mant_table[1][0], 8);
        mant[8] = 0;
    } else {
        fp_memset(mant, 0, 9);
        mant[0] |= 0x80;
        exp2 = 0;
    }
    for (i = 0; i < 8; i++) {
        if ((q & 1) != 0) {
            bigint_mul_norm(&exp2, mant, g_pow10_exp_table[neg][i],
                            g_pow10_mant_table[neg][i]);
            if (bigint_round_even(mant, 64) != 0) {
                exp2++;
                mant[0] |= 0x80;
            }
        }
        q >>= 1;
    }
    if (r != 0) {
        get_small_pow10(r, out_exp2, out_mant);
        bigint_mul_norm(&exp2, mant, *out_exp2, out_mant);
        if (bigint_round_even(mant, 64) == 1) {
            exp2++;
            mant[0] |= 0x80;
        }
    }
    *out_exp2 = exp2;
    c_memmove(out_mant, mant, 8);
}

void SHC_CDECL copy_small_pow10_mant(int r, unsigned char *dst)
{
    c_memmove(dst, g_small_pow10_table[r], 8);
}

void SHC_CDECL bigint_div_norm(short *exp_a, unsigned char *mant_a, short exp_b,
                               unsigned char *mant_b)
{
    unsigned char dividend[12];
    unsigned char quot[16];
    unsigned char divisor[12];
    int i;

    fp_memset(dividend, 0, 4);
    c_memmove(&dividend[4], mant_b, 8);
    fp_memset(divisor, 0, 4);
    c_memmove(&divisor[4], mant_a, 8);
    fp_memset(quot, 0, 16);
    // bigint_div_norm calls either the shifts and subtraction that take a
    // length or copies fixed at its lengths, and both give the same quotient.
    // R26's and R28's originals call the copies. R32, R01 and R03 link R10's
    // bigint_div_norm on Windows, so only their native builds read the
    // copies' arm.
    for (i = 0; i < 66; i++) {
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5104
        bigint_shl1(quot, 12);
        if (bigint_sub(0, dividend, divisor, 12) >= 0) {
#else
        bigint12_shl1(quot);
        if (bigint12_sub(dividend, divisor) >= 0) {
#endif
            quot[11]++;
        } else {
            bigint_add(dividend, divisor, 12);
        }
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5104
        bigint_shl1(dividend, 12);
#else
        bigint12_shl1(dividend);
#endif
    }
    for (i = 0; i < 2; i++) {
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5104
        bigint_shr1(quot, 16);
#else
        bigint16_shr1(quot);
#endif
    }
    if (dividend[0] != 0 || dividend[1] != 0 || dividend[2] != 0 ||
        dividend[3] != 0 || dividend[4] != 0 || dividend[5] != 0 ||
        dividend[6] != 0 || dividend[7] != 0 || dividend[8] != 0 ||
        dividend[9] != 0 || dividend[10] != 0 || dividend[11] != 0) {
        quot[12] |= 0x20;
    }
    *exp_a = (short)(exp_b - *exp_a);
    if (quot[4] != 0 || quot[5] != 0 || quot[6] != 0 || quot[7] != 0 ||
        quot[8] != 0 || quot[9] != 0 || quot[10] != 0 || quot[11] != 0 ||
        quot[12] != 0) {
        while ((quot[4] & 0x80) == 0) {
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5104
            bigint_shl1(&quot[4], 9);
#else
            bigint9_shl1(&quot[4]);
#endif
            (*exp_a)--;
        }
    }
    c_memmove(mant_a, &quot[4], 9);
}

void SHC_CDECL fp_set_sticky_bit(unsigned char *buf, int len, int bit_idx)
{
    unsigned char *byte_ptr;
    unsigned char *scan_ptr;
    unsigned char bit_mask;
    unsigned char m;
    unsigned char low_mask;

    byte_ptr = buf + bit_idx / 8;
    scan_ptr = buf + bit_idx / 8;
    bit_mask = (unsigned char)(0x80 >> (bit_idx % 8));
    if ((*scan_ptr & bit_mask) == 0) {
        m = bit_mask;
        low_mask = 0;
        while (m != 0) {
            low_mask |= m;
            m >>= 1;
        }
        if ((*scan_ptr & low_mask) != 0) {
            *scan_ptr |= bit_mask;
        } else {
            while (++scan_ptr < buf + len) {
                if (*scan_ptr != 0) {
                    *byte_ptr |= bit_mask;
                    break;
                }
            }
        }
    }
}

void SHC_CDECL get_small_pow10(int r, short *out_exp2, unsigned char *out_mant)
{
    unsigned char raw[8];
    unsigned char *p;
    int zero_bytes;
    short lead_zeros;
#if SHC_RELEASE >= 5031
    unsigned char ch;
    unsigned char mask;
#else
    unsigned char mask;
    unsigned char ch;
#endif

    *out_exp2 = (short)(r + 63);
    copy_small_pow10_mant(r, raw);
    fp_memset(out_mant, 0, 8);
    zero_bytes = 0;
    lead_zeros = 0;
    p = raw;
    while (*p == 0) {
        p++;
        zero_bytes++;
        *out_exp2 -= 8;
    }
    mask = 0x80;
    ch = *p;
    while ((ch & mask) == 0) {
        mask >>= 1;
        lead_zeros++;
    }
    bigint_shl_bits(p, 8 - zero_bytes, (int)lead_zeros);
    *out_exp2 -= lead_zeros;
    c_memmove(out_mant, p, (unsigned int)(8 - zero_bytes));
}
