// From seventeen decimal digits to the bytes of an IEEE float or double.
//
// The digits become a 64-bit integer, which a power of ten then scales. The
// scaled mantissa keeps 66 bits and a sticky bit, and each format rounds it
// to its own precision.
#include "shc_cmn_options.h"
#include "shcprep/trace.h"
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_fp.h"
#include "shcprep_memory.h"

#include <string.h>

#define MANTISSA_BYTES 8
#define MANTISSA_BITS (8 * MANTISSA_BYTES)
// A scaled mantissa carries its rounding bits in a ninth byte.
#define SCALED_BYTES 9
#define SCALED_BITS 66

#define PRODUCT_BYTES (2 * MANTISSA_BYTES)

// Where a precision ends on a byte boundary, the next byte opens with the
// three bits that round it. The third is a sticky bit, the OR of every bit
// below it.
#define ROUNDING_BITS 0xe0
#define STICKY_BIT 0x20

#define TRACE_BYTES(bytes, count)                                              \
    do {                                                                       \
        int i;                                                                 \
        for (i = 0; i < (count); ++i) {                                        \
            stock_printf("%x", (bytes)[i]);                                    \
        }                                                                      \
        stock_printf("\n");                                                    \
    } while (0)

void SHC_CDECL fp_mul_norm(short *exp, unsigned char *mant, short exp2,
                           unsigned char *mant2)
{
    unsigned char product[PRODUCT_BYTES];

    if (g_debug_flags) {
        stock_printf(TRACE_EXP1_EXP2, *exp, exp2);
        TRACE_BYTES(mant, SCALED_BYTES);
#if defined(_MSC_VER)
        // The original traces a ninth byte of mant2, which has only eight.
        TRACE_BYTES(mant2, SCALED_BYTES);
#else
        TRACE_BYTES(mant2, MANTISSA_BYTES);
#endif
    }
    *exp += exp2;
    bigint_mul8x8(mant, mant2, product);
    // Two mantissas in [1, 2) have a product in [1, 4), so its leading
    // one is in the first place or the second.
    if (product[0] & SHCPREP_FP_HIGH_BIT) {
        ++*exp;
    } else {
        bigint_shl1(product, PRODUCT_BYTES);
    }
    bigint_set_sticky_bit(product, PRODUCT_BYTES, SCALED_BITS);
    product[SCALED_BYTES - 1] &= ROUNDING_BITS;
    c_memmove(mant, product, SCALED_BYTES);
    if (g_debug_flags) {
        TRACE_BYTES(mant, SCALED_BYTES);
    }
}

#define DIVIDEND_BYTES 12
#define QUOTIENT_BYTES 16

// Through R28 the division calls fixed-width functions: bigint12_shl1,
// bigint16_shr1, bigint9_shl1 and a 12-byte bigint_sub. From R31 on
// bigint_shl1, bigint_shr1 and bigint_sub take the width, and these macros
// pass it.
#if SHC_RELEASE >= 5031
#define bigint12_shl1(p) bigint_shl1((p), DIVIDEND_BYTES)
#define bigint16_shr1(p) bigint_shr1((p), QUOTIENT_BYTES)
#define bigint9_shl1(p) bigint_shl1((p), SCALED_BYTES)
#define SUBTRACT_DIVISOR(a, b) bigint_sub(0, (a), (b), DIVIDEND_BYTES)
#else
#define SUBTRACT_DIVISOR(a, b) bigint_sub((a), (b))
#endif

void SHC_CDECL fp_div_norm(short *quotient_exp, unsigned char *quotient,
                           short dividend_exp, unsigned char *dividend)
{
    unsigned char remainder[DIVIDEND_BYTES];
    unsigned char bits[QUOTIENT_BYTES];
    unsigned char divisor[DIVIDEND_BYTES];
    int i;

    bigint_fill(remainder, 0, 4);
    c_memmove(remainder + 4, dividend, MANTISSA_BYTES);
    bigint_fill(divisor, 0, 4);
    c_memmove(divisor + 4, quotient, MANTISSA_BYTES);
    bigint_fill(bits, 0, sizeof(bits));

    // Each subtraction that succeeds puts a one at the low end of the first
    // twelve bytes. One that borrows is undone before the next trial.
    for (i = 0; i < SCALED_BITS; ++i) {
        bigint12_shl1(bits);
        if (SUBTRACT_DIVISOR(remainder, divisor) >= 0) {
            ++bits[11];
        } else {
            bigint_add(remainder, divisor, DIVIDEND_BYTES);
        }
        bigint12_shl1(remainder);
    }

    // Move the first quotient bit to the top of bits[4]. That leaves the last
    // two at the top of bits[12], with the sticky bit just below them.
    for (i = 0; i < 2; ++i) {
        bigint16_shr1(bits);
    }
    if (remainder[0] || remainder[1] || remainder[2] || remainder[3] ||
        remainder[4] || remainder[5] || remainder[6] || remainder[7] ||
        remainder[8] || remainder[9] || remainder[10] || remainder[11]) {
        bits[12] |= STICKY_BIT;
    }
    *quotient_exp = (short)(dividend_exp - *quotient_exp);
    if (bits[4] || bits[5] || bits[6] || bits[7] || bits[8] || bits[9] ||
        bits[10] || bits[11] || bits[12]) {
        while ((bits[4] & SHCPREP_FP_HIGH_BIT) == 0) {
            bigint9_shl1(bits + 4);
            --*quotient_exp;
        }
    }
    c_memmove(quotient, bits + 4, SCALED_BYTES);
}

void SHC_CDECL copy_pow5(int r, unsigned char *dst)
{
    c_memmove(dst, g_pow5_table[r], MANTISSA_BYTES);
}

void SHC_CDECL get_small_pow10(int r, short *exp2, unsigned char *mant)
{
    unsigned char power[MANTISSA_BYTES];
    unsigned char *first;
    int skipped;
    short shift;
    unsigned char mask;

    // 10^r is 5^r * 2^r. The table has 5^r as an integer, so the exponent
    // starts at r + 63 and drops by one for each of its leading zeros.
    *exp2 = (short)(r + MANTISSA_BITS - 1);
    copy_pow5(r, power);
    bigint_fill(mant, 0, MANTISSA_BYTES);
    skipped = 0;
    shift = 0;
    first = power;
    // VC6 builds R04 to R13 only with *exp2 decremented last. With the
    // decrement any sooner, VC6 places its ADD before the load of the next
    // byte, not after it.
    while (*first == 0) {
        ++first;
        ++skipped;
        *exp2 -= 8;
    }
    mask = SHCPREP_FP_HIGH_BIT;
    while ((*first & mask) == 0) {
        mask >>= 1;
        ++shift;
    }
    bigint_shl_bits(first, MANTISSA_BYTES - skipped, shift);
    *exp2 -= shift;
    c_memmove(mant, first, (unsigned int)(MANTISSA_BYTES - skipped));
}

// The tables have 10^(27 * 2^i) and its reciprocal for i from 0 to 7, and 5^r
// for r from 0 to 27.
#define DECIMAL_STEP 27
#define POWER_BITS 8

void SHC_CDECL compute_pow10_binary(int exp10, short *exp2, unsigned char *mant)
{
    int reciprocal;
    int blocks;
    int rest;
    int bit;
    short exponent;
    unsigned char product[SCALED_BYTES];

    if (exp10 >= 0) {
        reciprocal = 0;
    } else {
        reciprocal = 1;
        exp10 = -exp10;
    }
    blocks = exp10 / DECIMAL_STEP;
    rest = exp10 % DECIMAL_STEP;
    // get_small_pow10 has no reciprocals. So 10^-r is 10^-27 times
    // 10^(27 - r).
    if (reciprocal == 1 && rest != 0) {
        rest = DECIMAL_STEP - rest;
        exponent = g_pow10_exp_table[1][0];
        c_memmove(product, g_pow10_mant_table[1][0], MANTISSA_BYTES);
        product[SCALED_BYTES - 1] = 0;
    } else {
        bigint_fill(product, 0, sizeof(product));
        product[0] |= SHCPREP_FP_HIGH_BIT;
        exponent = 0;
    }
    // A carry out of every bit leaves the next power of two.
    for (bit = 0; bit < POWER_BITS; ++bit) {
        if ((blocks & 1) != 0) {
            fp_mul_norm(&exponent, product, g_pow10_exp_table[reciprocal][bit],
                        g_pow10_mant_table[reciprocal][bit]);
            if (bigint_round_even(product, MANTISSA_BITS)) {
                ++exponent;
                product[0] |= SHCPREP_FP_HIGH_BIT;
            }
        }
        blocks >>= 1;
    }

    if (rest != 0) {
        get_small_pow10(rest, exp2, mant);
        fp_mul_norm(&exponent, product, *exp2, mant);
        if (bigint_round_even(product, MANTISSA_BITS) == 1) {
            ++exponent;
            product[0] |= SHCPREP_FP_HIGH_BIT;
        }
    }
    *exp2 = exponent;
    c_memmove(mant, product, MANTISSA_BYTES);
}

// A precision counts the leading one, which an IEEE value doesn't store.
#define FLOAT_PRECISION 24
#define FLOAT_BIAS 127
#define FLOAT_INFINITY 0xff
#define DOUBLE_PRECISION 53
#define DOUBLE_BIAS 1023
#define DOUBLE_INFINITY 0x7ff
// Each encoder's mantissa holds its precision and the bits that round
// it.
#define FLOAT_MANTISSA_BYTES 4
#define DOUBLE_MANTISSA_BYTES 7

#define FLUSH_DENORMALS (g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS)
#define TRUNCATE (g_cmn_info->fpu_flags & SHC_FPU_ROUND_TO_ZERO)

// The FPUs of the SH2E and the SH3E have no doubles. Software handles those,
// and neither mode applies to it.
#if SHC_RELEASE >= 5031
#define HAS_FPU(kind)                                                          \
    (g_cmn_info->cpu == (kind) &&                                              \
     (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0)
#define SINGLE_FPU (HAS_FPU(SHCPREP_CPU_SH2) || HAS_FPU(SHCPREP_CPU_SH3))
#else
#define SINGLE_FPU                                                             \
    (g_cmn_info->cpu == SHCPREP_CPU_SH3 &&                                     \
     g_cmn_info->fpu_flags == SHCPREP_FPU_SH3E)
#endif

unsigned char *SHC_CDECL encode_ieee_float(short exponent, unsigned char *mant)
{
    while ((mant[0] & SHCPREP_FP_HIGH_BIT) == 0) {
        bigint_shl1(mant, FLOAT_MANTISSA_BYTES);
        --exponent;
    }
    // A normal value has an exponent of 1 or more. Below that the leading one
    // moves down into the fraction. The last bit keeps any one that falls out,
    // which tells exactly half a unit from just over half.
    if (exponent <= 0) {
        --exponent;
        if (exponent <= -(FLOAT_PRECISION + 2)) {
            bigint_fill(mant, 0, FLOAT_MANTISSA_BYTES);
            exponent = 0;
        } else {
            while (exponent < 0) {
                mant[FLOAT_MANTISSA_BYTES - 1] |=
                    (unsigned char)bigint_shr1(mant, FLOAT_MANTISSA_BYTES);
                ++exponent;
            }
        }
    }
    // bigint_round_even looks at only three of the bits it drops.
    if ((mant[3] & (STICKY_BIT - 1)) != 0) {
        mant[3] |= STICKY_BIT;
    }
    if (TRUNCATE == 0 && bigint_round_even(mant, FLOAT_PRECISION) == 1) {
        ++exponent;
    }
    if (exponent == 0 && (mant[0] & SHCPREP_FP_HIGH_BIT)) {
        exponent = 1;
    }
    if (exponent >= FLOAT_INFINITY) {
        g_fp_err_code = SHCPREP_FP_OVERFLOW;
        bigint_fill(mant, 0, FLOAT_MANTISSA_BYTES);
        exponent = FLOAT_INFINITY;
    } else if (exponent == 0) {
        if (FLUSH_DENORMALS) {
            mant[0] = 0;
            mant[1] = 0;
            mant[2] = 0;
            g_fp_err_code = SHCPREP_FP_UNDERFLOW;
        } else if (mant[0] == 0 && mant[1] == 0 && mant[2] == 0) {
            g_fp_err_code = SHCPREP_FP_UNDERFLOW;
        }
    }

    mant[0] &= ~SHCPREP_FP_HIGH_BIT;
    // The copy leaves out the last byte, which holds only rounding bits.
    c_memmove(g_fp_enc_f32 + 1, mant, FLOAT_MANTISSA_BYTES - 1);
    g_fp_enc_f32[0] = (unsigned char)(exponent / 2);
    g_fp_enc_f32[1] |= (unsigned char)((exponent % 2) << 7);
    return g_fp_enc_f32;
}

// VC4.1 builds R01's original only from an int copied to a local. That keeps
// exponent in DI and mant in ESI. With a promoted short parameter, VC4.1
// exchanges the two registers.
#if SHC_VC4 && SHC_RELEASE == 5101
unsigned char *SHC_CDECL encode_ieee_double(int exp2, unsigned char *mant)
{
    short exponent = (short)exp2;
#else
unsigned char *SHC_CDECL encode_ieee_double(short exponent, unsigned char *mant)
{
#endif

    while ((mant[0] & SHCPREP_FP_HIGH_BIT) == 0) {
        bigint_shl1(mant, DOUBLE_MANTISSA_BYTES);
        --exponent;
    }
    if (exponent <= 0) {
        --exponent;
        if (exponent <= -(DOUBLE_PRECISION + 2)) {
            bigint_fill(mant, 0, DOUBLE_MANTISSA_BYTES);
            exponent = 0;
        } else {
            while (exponent < 0) {
                mant[DOUBLE_MANTISSA_BYTES - 1] |=
                    (unsigned char)bigint_shr1(mant, DOUBLE_MANTISSA_BYTES);
                ++exponent;
            }
        }
    }
    if ((SINGLE_FPU || TRUNCATE == 0) &&
        bigint_round_even(mant, DOUBLE_PRECISION) == 1) {
        ++exponent;
    }
    if (exponent == 0 && (mant[0] & SHCPREP_FP_HIGH_BIT)) {
        exponent = 1;
    }
    if (exponent >= DOUBLE_INFINITY) {
        g_fp_err_code = SHCPREP_FP_OVERFLOW;
        bigint_fill(mant, 0, DOUBLE_MANTISSA_BYTES);
        exponent = DOUBLE_INFINITY;
    } else if (exponent == 0) {
        if (!SINGLE_FPU && FLUSH_DENORMALS) {
            mant[0] = 0;
            mant[1] = 0;
            mant[2] = 0;
            mant[3] = 0;
            mant[4] = 0;
            mant[5] = 0;
            mant[6] &= 7;
            g_fp_err_code = SHCPREP_FP_UNDERFLOW;
        } else if (mant[0] == 0 && mant[1] == 0 && mant[2] == 0 &&
                   mant[3] == 0 && mant[4] == 0 && mant[5] == 0 &&
                   (mant[6] & 0xf8) == 0) {
            g_fp_err_code = SHCPREP_FP_UNDERFLOW;
        }
    }

    // The shift drops the three rounding bits and leaves four places at the
    // top of the fraction for the low bits of the exponent.
    mant[0] &= ~SHCPREP_FP_HIGH_BIT;
    bigint_shr_bits(mant, DOUBLE_MANTISSA_BYTES, 3);
    c_memmove(g_fp_enc_f64 + 1, mant, DOUBLE_MANTISSA_BYTES);
    g_fp_enc_f64[0] = (unsigned char)(exponent / 16);
    g_fp_enc_f64[1] |= (unsigned char)((exponent % 16) << 4);
    return g_fp_enc_f64;
}

// Give a zero or an infinity the number's sign and return it. VC6 builds R04
// to R13 only with a jump from each place to one OR and one return, which
// convert_decimal.inc labels. With a return in each place, VC6 repeats the OR
// and the return there. VC4.1 builds R26, R32, R01 and R03 only with that
// return in each place, and VC4.0 builds R28 only with it. With the jumps,
// both share one OR and one return, which shortens each converter by 28 or
// 29 bytes.
#if SHC_VC6
#define RETURN_SIGNED()                                                        \
    do {                                                                       \
        if (sign != -1) {                                                      \
            goto done;                                                         \
        }                                                                      \
        goto negative;                                                         \
    } while (0)
#else
#define RETURN_SIGNED()                                                        \
    do {                                                                       \
        if (sign == -1) {                                                      \
            CONVERTED[0] |= SHCPREP_FP_SIGN_BIT;                               \
        }                                                                      \
        return CONVERTED;                                                      \
    } while (0)
#endif

#define PRECISION FLOAT_PRECISION
#define BIAS FLOAT_BIAS
#define ENCODE encode_ieee_float
#define ENCODED g_fp_pack_f32
#define PACK_FUNCTION pack_bigint_to_float
#include "pack_decimal.inc"
#undef PRECISION
#undef BIAS
#undef ENCODE
#undef ENCODED
#undef PACK_FUNCTION

#define PRECISION DOUBLE_PRECISION
#define BIAS DOUBLE_BIAS
#define ENCODE encode_ieee_double
#define ENCODED g_fp_pack_f64
#define PACK_FUNCTION pack_bigint_to_double
#include "pack_decimal.inc"
#undef PRECISION
#undef BIAS
#undef ENCODE
#undef ENCODED
#undef PACK_FUNCTION

// The outermost decimal exponents that still reach the encoder, since each
// test below is strict. A denormal goes further down than a normal value. The
// _FLUSHED_ limits apply when denormals flush. Each is one below the least
// normal value's exponent.
#define FLOAT_MAX_EXP10 38
#define FLOAT_MIN_EXP10 (-45)
#define FLOAT_FLUSHED_MIN_EXP10 (-39)
#define DOUBLE_MAX_EXP10 308
#define DOUBLE_MIN_EXP10 (-324)
#define DOUBLE_FLUSHED_MIN_EXP10 (-309)

// From R31 on the float's test for infinity uses the lower limits, so a tiny
// float becomes infinity and the test for zero never holds. encode_ieee_float
// still catches the large ones.
#if SHC_RELEASE >= 5031
#define FLOAT_OVERFLOWS                                                        \
    (((g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) == 0 &&                \
      exp10 < FLOAT_MIN_EXP10) ||                                              \
     ((g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) != 0 &&                \
      exp10 < FLOAT_FLUSHED_MIN_EXP10))
#define KEEP_DENORMALS                                                         \
    ((g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) == 0 ||                 \
     HAS_FPU(SHCPREP_CPU_SH3) || HAS_FPU(SHCPREP_CPU_SH2))
#define DOUBLE_UNDERFLOWS                                                      \
    ((KEEP_DENORMALS && exp10 < DOUBLE_MIN_EXP10) ||                           \
     (!KEEP_DENORMALS && exp10 < DOUBLE_FLUSHED_MIN_EXP10))
#else
#define FLOAT_OVERFLOWS (exp10 > FLOAT_MAX_EXP10)
#define DOUBLE_UNDERFLOWS (exp10 < DOUBLE_MIN_EXP10)
#endif

#define OVERFLOWS FLOAT_OVERFLOWS
#define UNDERFLOWS (exp10 < FLOAT_MIN_EXP10)
#define INFINITY_BYTES g_fp_inf_f32
#define CONVERTED g_fp_out_f32
#define PACK pack_bigint_to_float
#define CONVERT_FUNCTION convert_dec_to_ieee_float
#include "convert_decimal.inc"
#undef OVERFLOWS
#undef UNDERFLOWS
#undef INFINITY_BYTES
#undef CONVERTED
#undef PACK
#undef CONVERT_FUNCTION

#define OVERFLOWS (exp10 > DOUBLE_MAX_EXP10)
#define UNDERFLOWS DOUBLE_UNDERFLOWS
#define INFINITY_BYTES g_fp_inf_f64
#define CONVERTED g_fp_out_f64
#define PACK pack_bigint_to_double
#define CONVERT_FUNCTION convert_dec_to_ieee_double
#include "convert_decimal.inc"
