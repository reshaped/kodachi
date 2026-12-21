// The conversions of constants between int, float and double, and the floating
// folds of one operand.
#include "shcgen_fold.h"

// The biased exponent at which a mantissa, read as an integer, is the value.
// Each place above it shifts the mantissa left once.
#define FLOAT_POINT (SHCGEN_FLOAT_BIAS + SHCGEN_FLOAT_BITS - 1)
#define DOUBLE_POINT (SHCGEN_DOUBLE_BIAS + SHCGEN_DOUBLE_BITS - 1)

// A long double's leading one is bit 31 of its second word. That is 21 places
// below a double's, bit 20 of the first.
#define LONG_DOUBLE_BIAS 16383
#define LONG_DOUBLE_SHIFT 21

short SHC_CDECL convert_uint_to_float(const unsigned int *src,
                                      unsigned int *dst)
{
    int mant[2];
    short exp;
    short status;

    status = 0;
    if (*src == 0U) {
        *dst = 0;
    } else {
        // The word's bit 31 goes to the leading one's place, and exp gives it
        // its weight.
        exp = SHCGEN_FLOAT_BIAS + 31;
        mant[0] = (int)*src;
        mant[1] = mant[0];
        mant[0] >>= 8;
        mant[0] &= 0x00ffffff;
        mant[1] = (int)((unsigned int)mant[1] << 24);
        while ((mant[0] & SHCGEN_FLOAT_LEADING_BIT) == 0) {
            mant[0] <<= 1;
            if ((mant[1] & (int)SHCGEN_FP_TOP_BIT) != 0) {
                mant[0] |= 1;
            }
            mant[1] = (int)((unsigned int)mant[1] << 1);
            exp--;
        }
        // Once normalized, mant[1] holds only the bits a float can't.
        if (mant[1] != 0) {
            status = SHCGEN_FP_STATUS_INEXACT;
        }
        pack_round_float(0, exp, mant, dst);
    }
    return status;
}

short SHC_CDECL convert_uint_to_double(const unsigned int *src,
                                       unsigned int *dst)
{
    int mant[3];
    short status;

    status = 0;
    if (*src == 0U) {
        dst[0] = 0;
        dst[1] = 0;
    } else {
        // The word's bit 31 goes to the leading one's place, and the exponent
        // gives it its weight. VC6 builds the originals of R04 and later only
        // with mant[2] cleared before mant[1] is stored: in the other order,
        // the function has 85 bytes for 84. VC4.1 builds its originals from
        // either.
        mant[0] = (int)*src;
        mant[2] = 0;
        mant[1] = mant[0];
        mant[0] >>= 11;
        mant[0] &= 0x001fffff;
        mant[1] = (int)((unsigned int)mant[1] << 21);
        status = pack_round_double(0, SHCGEN_DOUBLE_BIAS + 31, mant, dst);
    }
    return status;
}

short SHC_CDECL convert_int_to_float(const int *src, unsigned int *dst)
{
    unsigned int magnitude;
    unsigned int sign;
    short status;

    magnitude = (unsigned int)*src;
    sign = magnitude & SHCGEN_FP_TOP_BIT;
    if (sign != 0) {
        magnitude = 0U - magnitude;
    }
    status = convert_uint_to_float(&magnitude, dst);
    *dst |= sign;
    return status;
}

short SHC_CDECL convert_int_to_double(const int *src, unsigned int *dst)
{
    unsigned int magnitude;
    unsigned int sign;
    short status;

    magnitude = (unsigned int)*src;
    sign = magnitude & SHCGEN_FP_TOP_BIT;
    if (sign != 0) {
        magnitude = 0U - magnitude;
    }
    status = convert_uint_to_double(&magnitude, dst);
    dst[0] |= sign;
    return status;
}

short SHC_CDECL convert_float_to_int(const unsigned int *src, int *dst)
{
    unsigned int sign;
    int kind;
    int mant;
    short exp;
    short status;

    status = 0;
    unpack_float(src, &sign, &exp, (unsigned int *)&mant, &kind);
    if (kind != SHCGEN_FP_FINITE) {
        *dst = 0;
        if (kind == SHCGEN_FP_INF || kind == SHCGEN_FP_NAN) {
            status = SHCGEN_FP_STATUS_INVALID;
        }
    } else if (exp < SHCGEN_FLOAT_BIAS || exp > FLOAT_POINT + 31) {
        *dst = 0;
    } else {
        exp = (short)(exp - FLOAT_POINT);
        if (exp > 0) {
            mant = (int)((unsigned int)mant << exp);
        } else if (exp < 0) {
            exp = (short)(-exp);
            mant >>= exp;
        }
        if ((int)sign < 0) {
            *dst = (int)(0U - (unsigned int)mant);
        } else {
            *dst = mant;
        }
    }
    return status;
}

short SHC_CDECL convert_float_to_uint(const unsigned int *src, int *dst_bits)
{
    return convert_float_to_int(src, dst_bits);
}

short SHC_CDECL convert_double_to_int(const unsigned int *src, int *dst)
{
    unsigned int sign;
    int kind;
    int mant[2];
    short exp;
    short status;
    short i;

    status = 0;
    unpack_double(src, &sign, &exp, (unsigned int *)mant, &kind);
    if (kind != SHCGEN_FP_FINITE) {
        *dst = 0;
        if (kind == SHCGEN_FP_INF || kind == SHCGEN_FP_NAN) {
            status = SHCGEN_FP_STATUS_INVALID;
        }
    } else if (exp < SHCGEN_DOUBLE_BIAS || exp > DOUBLE_POINT + 31) {
        *dst = 0;
    } else {
        exp = (short)(exp - DOUBLE_POINT);
        if (exp > 0) {
            for (i = exp; i != 0; i--) {
                mant[0] = (int)((unsigned int)mant[0] << 1);
                if ((mant[1] & (int)SHCGEN_FP_TOP_BIT) != 0) {
                    mant[0] |= 1;
                } else {
                    mant[0] &= ~1;
                }
                mant[1] = (int)((unsigned int)mant[1] << 1);
            }
        } else if (exp < 0) {
            exp = (short)(-exp);
            for (i = exp; i > 0; i--) {
                mant[1] >>= 1;
                if ((mant[0] & 1) != 0) {
                    mant[1] |= (int)SHCGEN_FP_TOP_BIT;
                } else {
                    mant[1] &= SHCGEN_FP_LOW_BITS;
                }
                mant[0] >>= 1;
            }
        }
        if ((int)sign < 0) {
            *dst = (int)(0U - (unsigned int)mant[1]);
        } else {
            *dst = mant[1];
        }
    }
    return status;
}

short SHC_CDECL convert_double_to_uint(const unsigned int *src, int *dst_bits)
{
    return convert_double_to_int(src, dst_bits);
}

short SHC_CDECL convert_float_to_double(const unsigned int *src,
                                        unsigned int *dst)
{
    int mant_d[3];
    int mant_f;
    int kind;
    unsigned int sign;
    short exp;
    short status;

    status = 0;
    unpack_float(src, &sign, &exp, (unsigned int *)&mant_f, &kind);
    if (kind != SHCGEN_FP_FINITE) {
        switch (kind) {
        case SHCGEN_FP_ZERO:
            dst[1] = 0;
            dst[0] = 0;
            dst[0] |= sign;
            break;
        case SHCGEN_FP_INF:
            dst[0] = SHCGEN_DOUBLE_INFINITY_HI;
            dst[1] = 0;
            dst[0] |= sign;
            break;
        case SHCGEN_FP_NAN:
            dst[0] = SHCGEN_DOUBLE_NAN_HI;
            dst[1] = SHCGEN_DOUBLE_NAN_LO;
            status = SHCGEN_FP_STATUS_INVALID;
            break;
        }
    } else {
        mant_d[2] = 0;
        exp = (short)(exp + (SHCGEN_DOUBLE_BIAS - SHCGEN_FLOAT_BIAS));
        // The leading one moves from bit 23 to bit 20 of the first word, and
        // the three bits shifted out start the second.
        mant_d[1] = (int)((unsigned int)mant_f << 29);
        mant_d[0] = (mant_f >> 3) & 0x1fffffff;
        status = pack_round_double(sign, exp, mant_d, dst);
    }
    return status;
}

short SHC_CDECL convert_double_to_float(const unsigned int *src,
                                        unsigned int *dst)
{
    int kind;
    int mant[2];
    unsigned int sign;
    short exp;
    short status;

    status = 0;
    unpack_double(src, &sign, &exp, (unsigned int *)mant, &kind);
    if (kind != SHCGEN_FP_FINITE) {
        switch (kind) {
        case SHCGEN_FP_ZERO:
            dst[0] = 0;
            dst[0] |= sign;
            break;
        case SHCGEN_FP_INF:
            dst[0] = SHCGEN_FLOAT_INFINITY;
            dst[0] |= sign;
            break;
        case SHCGEN_FP_NAN:
            dst[0] = SHCGEN_FLOAT_NAN;
            status = SHCGEN_FP_STATUS_INVALID;
            break;
        }
    } else {
        // The leading one moves from bit 20 to bit 23. VC6 builds the originals
        // of R04 and later only with the three bits that cross words gathered
        // in low first: from each word shifted in place, 69 of 195 bytes
        // differ. VC4.1 builds its originals from either.
        int low;

        exp = (short)(exp - (SHCGEN_DOUBLE_BIAS - SHCGEN_FLOAT_BIAS));
        low = (mant[1] >> 29) & 7;
        mant[1] = (int)((unsigned int)mant[1] << 3);
        mant[0] = (int)((unsigned int)mant[0] << 3);
        mant[0] |= low;
        status = pack_round_float(sign, exp, mant, dst);
    }
    return status;
}

short SHC_CDECL convert_ldouble_to_double(const unsigned int *src,
                                          unsigned int *dst)
{
    int kind;
    unsigned int mant[3];
    unsigned int sign;
    short exp;
    short status;
    short i;

    status = 0;
    unpack_double(src, &sign, &exp, mant, &kind);
    mant[2] = 0;
    if (kind != SHCGEN_FP_FINITE) {
        switch (kind) {
        case SHCGEN_FP_ZERO:
            dst[1] = 0;
            dst[0] = 0;
            dst[0] |= sign;
            break;
        case SHCGEN_FP_INF:
            dst[0] = SHCGEN_DOUBLE_INFINITY_HI;
            dst[1] = 0;
            dst[0] |= sign;
            break;
        case SHCGEN_FP_NAN:
            dst[0] = SHCGEN_DOUBLE_NAN_HI;
            dst[1] = SHCGEN_DOUBLE_NAN_LO;
            status = SHCGEN_FP_STATUS_INVALID;
            break;
        }
    } else {
        exp = (short)(exp - (LONG_DOUBLE_BIAS - SHCGEN_DOUBLE_BIAS));
        for (i = LONG_DOUBLE_SHIFT; i != 0; i--) {
            mant[0] <<= 1;
            if ((mant[1] & SHCGEN_FP_TOP_BIT) != 0) {
                mant[0] |= 1U;
            }
            mant[1] <<= 1;
            if ((mant[2] & SHCGEN_FP_TOP_BIT) != 0) {
                mant[1] |= 1U;
            }
            mant[2] <<= 1;
        }
        status = pack_round_double(sign, exp, (int *)mant, dst);
    }
    return status;
}

short SHC_CDECL fold_neg_float(const unsigned int *src, unsigned int *dst)
{
    short status;
    unsigned int val;

    val = *src;
    if (SHCGEN_FLOAT_IS_NAN(val)) {
        *dst = SHCGEN_FLOAT_NAN;
        status = SHCGEN_FP_STATUS_INVALID;
    } else {
        *dst = val ^ SHCGEN_FP_TOP_BIT;
        status = 0;
    }
    return status;
}

short SHC_CDECL fold_lnot_float(const unsigned int *src, int *dst)
{
    // Through R03 the originals store 1 or 0 on either side of a branch, which
    // VC4.1 builds only from an if. From R04 on they store the comparison,
    // which VC6 builds only from an assignment.
#if SHC_VC6
    *dst = (*src & SHCGEN_FP_LOW_BITS) == 0;
#else
    if ((*src & SHCGEN_FP_LOW_BITS) != 0) {
        *dst = 0;
        return 0;
    }
    *dst = 1;
#endif
    return 0;
}

short SHC_CDECL fold_neg_double(const unsigned int *src, unsigned int *dst)
{
    short status;

    status = 0;
    if (SHCGEN_DOUBLE_IS_NAN(src)) {
        dst[0] = SHCGEN_DOUBLE_NAN_HI;
        dst[1] = SHCGEN_DOUBLE_NAN_LO;
        status = SHCGEN_FP_STATUS_INVALID;
    } else {
        dst[0] = src[0] ^ SHCGEN_FP_TOP_BIT;
        dst[1] = src[1];
    }
    return status;
}

short SHC_CDECL fold_lnot_double(const unsigned int *src, int *dst)
{
    if ((src[0] & SHCGEN_FP_LOW_BITS) == 0 && src[1] == 0) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
    return 0;
}
