// Fold the conversions between ints and IEEE floats and doubles, and fold a
// floating constant's negation and logical not.
#include "shcfrt_fp.h"

#define FLOAT_BIAS 0x7f
#define DOUBLE_BIAS 0x3ff
#define FLOAT_INT_EXP 0x96
#define DOUBLE_INT_EXP 0x433
#define FLOAT_INT_EXP_LIMIT 0xb5
#define DOUBLE_INT_EXP_LIMIT 0x452
#define FLOAT_TO_DOUBLE_BIAS 0x380
#define LDOUBLE_TO_DOUBLE_BIAS 0x3c00
#define FLOAT_EXP_2_31 0x9e
#define DOUBLE_EXP_2_31 0x41e

#if SHC_RELEASE >= 5104
short SHC_CDECL convert_int_to_float(const int *src, unsigned int *dst)
#else
void SHC_CDECL convert_int_to_float(const int *src, unsigned int *dst)
#endif
{
    unsigned int val;
    unsigned int sign;
#if SHC_RELEASE >= 5104
    short status;
#endif

    val = (unsigned int)*src;
    sign = val & 0x80000000U;
    if (sign != 0) {
        val = 0U - val;
    }
#if SHC_RELEASE >= 5104
    status = convert_uint_to_float(&val, dst);
#else
    convert_uint_to_float(&val, dst);
#endif
    *dst |= sign;
#if SHC_RELEASE >= 5104
    return status;
#endif
}

#if SHC_RELEASE >= 5104
short SHC_CDECL convert_int_to_double(const int *src, unsigned int *dst)
#else
void SHC_CDECL convert_int_to_double(const int *src, unsigned int *dst)
#endif
{
    unsigned int val;
    unsigned int sign;
#if SHC_RELEASE >= 5104
    short status;
#endif

    val = (unsigned int)*src;
    sign = val & 0x80000000U;
    if (sign != 0) {
        val = 0U - val;
    }
#if SHC_RELEASE >= 5104
    status = convert_uint_to_double(&val, dst);
#else
    convert_uint_to_double(&val, dst);
#endif
    dst[0] |= sign;
#if SHC_RELEASE >= 5104
    return status;
#endif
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
    if (kind != 0) {
        *dst = 0;
        if (kind == SHCFRT_FP_KIND_INF || kind == SHCFRT_FP_KIND_NAN) {
            status = SHCFRT_FP_STATUS_INVALID;
        }
    } else if (exp < FLOAT_BIAS || exp > FLOAT_INT_EXP_LIMIT) {
        *dst = 0;
    } else {
        exp = (short)(exp - FLOAT_INT_EXP);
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

void SHC_CDECL convert_float_to_uint(const unsigned int *src, int *dst)
{
    convert_float_to_int(src, dst);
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
    if (kind != 0) {
        *dst = 0;
        if (kind == SHCFRT_FP_KIND_INF || kind == SHCFRT_FP_KIND_NAN) {
            status = SHCFRT_FP_STATUS_INVALID;
        }
    } else if (exp < DOUBLE_BIAS || exp > DOUBLE_INT_EXP_LIMIT) {
        *dst = 0;
    } else {
        exp = (short)(exp - DOUBLE_INT_EXP);
        if (exp > 0) {
            for (i = exp; i != 0; i--) {
                mant[0] = (int)((unsigned int)mant[0] << 1);
                if ((mant[1] & (int)0x80000000U) != 0) {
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
                    mant[1] |= (int)0x80000000U;
                } else {
                    mant[1] &= 0x7fffffff;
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

void SHC_CDECL convert_double_to_uint(const unsigned int *src, int *dst)
{
    convert_double_to_int(src, dst);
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
    if (kind != 0) {
        switch (kind) {
        case SHCFRT_FP_KIND_ZERO:
            dst[1] = 0;
            dst[0] = 0;
            dst[0] |= sign;
            break;
        case SHCFRT_FP_KIND_INF:
            dst[0] = 0x7ff00000U;
            dst[1] = 0;
            dst[0] |= sign;
            break;
        case SHCFRT_FP_KIND_NAN:
            dst[0] = 0x7ff00000U;
            dst[1] = 1;
            status = SHCFRT_FP_STATUS_INVALID;
            break;
        }
    } else {
        mant_d[2] = 0;
        exp = (short)(exp + FLOAT_TO_DOUBLE_BIAS);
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
    if (kind != 0) {
        switch (kind) {
        case SHCFRT_FP_KIND_ZERO:
            dst[0] = 0;
            dst[0] |= sign;
            break;
        case SHCFRT_FP_KIND_INF:
            dst[0] = 0x7f800000U;
            dst[0] |= sign;
            break;
        case SHCFRT_FP_KIND_NAN:
            dst[0] = 0x7f800001U;
            status = SHCFRT_FP_STATUS_INVALID;
            break;
        }
    } else {
        // Both spellings shift the mantissa left 3 bits across its two words.
        // VC4.1, R10 to R03, builds the original only by shifting the high
        // word in place first: from the carry gathered first, it has 224
        // bytes for 220. VC6, R04 to R13, builds the original only from the
        // carry gathered first: from the shift in place, 53 of its 195 bytes
        // differ.
#if SHC_VC6
        int carry;

        exp = (short)(exp - FLOAT_TO_DOUBLE_BIAS);
        carry = (mant[1] >> 29) & 7;
        mant[1] = (int)((unsigned int)mant[1] << 3);
        mant[0] = (int)((unsigned int)mant[0] << 3) | carry;
#else
        mant[0] = (int)((unsigned int)mant[0] << 3);
        exp = (short)(exp - FLOAT_TO_DOUBLE_BIAS);
        mant[0] |= (mant[1] >> 29) & 7;
        mant[1] = (int)((unsigned int)mant[1] << 3);
#endif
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
    // unpack_double fills two words, and the original shifts mant[2] in unset.
    // What it holds can decide the sign and status of the zero that a value
    // of kind 0 becomes, and whether the call returns at all. The native
    // build clears it.
#if !defined(_MSC_VER) || defined(__clang__)
    mant[2] = 0;
#endif
    if (kind != 0) {
        switch (kind) {
        case SHCFRT_FP_KIND_ZERO:
            dst[1] = 0;
            dst[0] = 0;
            dst[0] |= sign;
            break;
        case SHCFRT_FP_KIND_INF:
            dst[0] = 0x7ff00000U;
            dst[1] = 0;
            dst[0] |= sign;
            break;
        case SHCFRT_FP_KIND_NAN:
            dst[0] = 0x7ff00000U;
            dst[1] = 1;
            status = SHCFRT_FP_STATUS_INVALID;
            break;
        }
    } else {
        exp = (short)(exp - LDOUBLE_TO_DOUBLE_BIAS);
        for (i = 21; i != 0; i--) {
            mant[0] <<= 1;
            if ((mant[1] & 0x80000000U) != 0) {
                mant[0] |= 1U;
            }
            mant[1] <<= 1;
            if ((mant[2] & 0x80000000U) != 0) {
                mant[1] |= 1U;
            }
            mant[2] <<= 1;
        }
        status = pack_round_double(sign, exp, (int *)mant, dst);
    }
    return status;
}

#if SHC_RELEASE >= 5104
int SHC_CDECL fold_neg_float(const unsigned int *src, unsigned int *dst)
#else
short SHC_CDECL fold_neg_float(const unsigned int *src, unsigned int *dst)
#endif
{
    unsigned int val;

    val = *src;
    if ((val & 0x7f800000U) == 0x7f800000U && (val & 0x007fffffU) != 0) {
        *dst = 0x7f800001U;
        return SHCFRT_FP_STATUS_INVALID;
    }
    *dst = val ^ 0x80000000U;
    return 0;
}

short SHC_CDECL fold_lnot_float(const unsigned int *src, int *dst)
{
    // Written both ways, as fold_int_ops.c's comparisons are: a branch
    // through R03, and SETE from R04 on.
#if SHC_VC6
    *dst = (*src & 0x7fffffffU) == 0;
#else
    if ((*src & 0x7fffffffU) != 0) {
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
    if ((src[0] & 0x7ff00000U) == 0x7ff00000U &&
        ((src[0] & 0x000fffffU) != 0 || src[1] != 0)) {
        dst[0] = 0x7ff00000U;
        dst[1] = 1;
        status = SHCFRT_FP_STATUS_INVALID;
    } else {
        dst[0] = src[0] ^ 0x80000000U;
        dst[1] = src[1];
    }
    return status;
}

short SHC_CDECL fold_lnot_double(const unsigned int *src, int *dst)
{
    if ((src[0] & 0x7fffffffU) == 0 && src[1] == 0) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
    return 0;
}

short SHC_CDECL copy_double_const(const unsigned int *src, unsigned int *dst)
{
    dst[0] = src[0];
    dst[1] = src[1];
    return 0;
}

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
        exp = FLOAT_EXP_2_31;
        mant[0] = (int)*src;
        mant[1] = mant[0];
        mant[0] >>= 8;
        mant[0] &= 0x00ffffff;
        mant[1] = (int)((unsigned int)mant[1] << 24);
        while ((mant[0] & 0x00800000) == 0) {
            mant[0] <<= 1;
            if ((mant[1] & (int)0x80000000U) != 0) {
                mant[0] |= 1;
            }
            mant[1] = (int)((unsigned int)mant[1] << 1);
            exp--;
        }
        if (mant[1] != 0) {
            status = SHCFRT_FP_STATUS_INEXACT;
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
        mant[0] = (int)*src;
        // VC6, R04 to R13, builds the original only with *src read again:
        // from mant[0], it has 85 bytes for 84. VC4.1, R10 to R03, builds the
        // original only from mant[0]: from *src, it has 83 bytes for 88.
#if SHC_VC6
        mant[1] = (int)*src;
#else
        mant[1] = mant[0];
#endif
        mant[2] = 0;
        mant[0] >>= 11;
        mant[0] &= 0x001fffff;
        mant[1] = (int)((unsigned int)mant[1] << 21);
        status = pack_round_double(0, DOUBLE_EXP_2_31, mant, dst);
    }
    return status;
}
