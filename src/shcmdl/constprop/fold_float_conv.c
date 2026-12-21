// The conversions of constants between the arithmetic classes, and the
// floating folds of one operand.
#include "shcmdl_fp.h"

// The biased exponent at which a significand, read as an integer, equals the
// value.
#define SINGLE_POINT (SINGLE_BIAS + SINGLE_BITS - 1)
#define DOUBLE_POINT (DOUBLE_BIAS + DOUBLE_BITS - 1)
#define LDOUBLE_POINT (LDOUBLE_BIAS + LDOUBLE_BITS - 1)

short SHC_CDECL convert_int_to_float(const unsigned int *src, unsigned int *dst)
{
    unsigned int val;
    unsigned int sign;
    short status;

    val = *src;
    sign = val & 0x80000000U;
    if (sign != 0) {
        val = 0U - val;
    }
    status = convert_uint_to_float(&val, dst);
    *dst |= sign;
    return status;
}

short SHC_CDECL convert_int_to_double(const unsigned int *src,
                                      unsigned int *dst)
{
    unsigned int val;
    unsigned int sign;
    short status;

    val = *src;
    sign = val & 0x80000000U;
    if (sign != 0) {
        val = 0U - val;
    }
    status = convert_uint_to_double(&val, dst);
    dst[0] |= sign;
    return status;
}

short SHC_CDECL convert_int_to_ldouble(const unsigned int *src,
                                       unsigned int *dst)
{
    unsigned int val;
    unsigned int sign;
    short status;

    val = *src;
    sign = val & 0x80000000U;
    if (sign != 0) {
        val = 0U - val;
    }
    status = convert_uint_to_ldouble(&val, dst);
    dst[0] |= sign;
    return status;
}

short SHC_CDECL convert_uint_to_ldouble(const unsigned int *src,
                                        unsigned int *dst)
{
    int mant[4];
    int val;
    short status;

    status = SHCMDL_FP_STATUS_OK;
    val = (int)*src;
    if (val == 0) {
        dst[0] = 0;
        dst[1] = 0;
        dst[2] = 0;
    } else {
        mant[0] = 0;
        mant[1] = val;
        mant[2] = 0;
        mant[3] = 0;
        status = pack_round_double(0, LDOUBLE_BIAS + 31, mant, dst);
    }
    return status;
}

short SHC_CDECL convert_float_to_int(const unsigned int *src, unsigned int *dst)
{
    unsigned int sign;
    int kind;
    int mant;
    short exp;
    short status;

    status = SHCMDL_FP_STATUS_OK;
    unpack_float(src, &sign, &exp, (unsigned int *)&mant, &kind);
    if (kind != UNPACK_FINITE) {
        *dst = 0;
        if (kind == UNPACK_INFINITY || kind == UNPACK_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    } else if (exp < SINGLE_BIAS || exp > SINGLE_POINT + 31) {
        *dst = 0;
    } else {
        exp = (short)(exp - SINGLE_POINT);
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

short SHC_CDECL convert_float_to_uint(const unsigned int *src,
                                      unsigned int *dst)
{
    return convert_float_to_int(src, dst);
}

short SHC_CDECL convert_double_to_int(const unsigned int *src,
                                      unsigned int *dst)
{
    unsigned int sign;
    int kind;
    int mant[2];
    short exp;
    short status;
    short i;

    status = SHCMDL_FP_STATUS_OK;
    unpack_double(src, &sign, &exp, (unsigned int *)mant, &kind);
    if (kind != UNPACK_FINITE) {
        *dst = 0;
        if (kind == UNPACK_INFINITY || kind == UNPACK_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    } else if (exp < DOUBLE_BIAS || exp > DOUBLE_POINT + 31) {
        *dst = 0;
    } else {
        exp = (short)(exp - DOUBLE_POINT);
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

short SHC_CDECL convert_double_to_uint(const unsigned int *src,
                                       unsigned int *dst)
{
    return convert_double_to_int(src, dst);
}

short SHC_CDECL convert_ldouble_to_int(const unsigned int *src,
                                       unsigned int *dst)
{
    unsigned int sign;
    int kind;
    int mant[3];
    short exp;
    short status;
    short i;

    status = SHCMDL_FP_STATUS_OK;
    unpack_double(src, &sign, &exp, (unsigned int *)mant, &kind);
    if (kind != UNPACK_FINITE) {
        *dst = 0;
        if (kind == UNPACK_INFINITY || kind == UNPACK_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    } else if (exp >= LDOUBLE_POINT + 32 || exp <= LDOUBLE_BIAS - 1) {
        *dst = 0;
    } else {
        exp = (short)(exp - LDOUBLE_POINT);
        if (exp > 0) {
            for (i = exp; i != 0; i--) {
                mant[0] = (int)((unsigned int)mant[0] << 1);
                if ((mant[1] & (int)0x80000000U) != 0) {
                    mant[0] |= 1;
                }
                mant[1] = (int)((unsigned int)mant[1] << 1);
                if ((mant[2] & (int)0x80000000U) != 0) {
                    mant[1] |= 1;
                }
                mant[2] = (int)((unsigned int)mant[2] << 1);
            }
        } else if (exp < 0) {
            exp = (short)(-exp);
            for (i = exp; i > 0; i--) {
                mant[2] >>= 1;
                if ((mant[1] & 1) != 0) {
                    mant[2] |= (int)0x80000000U;
                } else {
                    mant[2] &= 0x7fffffff;
                }
                mant[1] >>= 1;
                mant[1] &= 0x7fffffff;
            }
        }
        if ((int)sign < 0) {
            *dst = (int)(0U - (unsigned int)mant[2]);
        } else {
            *dst = mant[2];
        }
    }
    return status;
}

short SHC_CDECL convert_ldouble_to_uint(const unsigned int *src,
                                        unsigned int *dst)
{
    return convert_ldouble_to_int(src, dst);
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

    status = SHCMDL_FP_STATUS_OK;
    unpack_float(src, &sign, &exp, (unsigned int *)&mant_f, &kind);
    if (kind != UNPACK_FINITE) {
        switch (kind) {
        case UNPACK_ZERO:
            dst[1] = 0;
            dst[0] = 0;
            dst[0] |= sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = DOUBLE_INFINITY_HI;
            dst[1] = 0;
            dst[0] |= sign;
            break;
        case UNPACK_NAN:
            dst[0] = DOUBLE_NAN_HI;
            dst[1] = DOUBLE_NAN_LO;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        mant_d[2] = 0;
        exp = (short)(exp + (DOUBLE_BIAS - SINGLE_BIAS));
        // The leading one moves from bit 23 to bit 20 of the first word, and
        // the three bits shifted out start the second.
        mant_d[1] = (int)((unsigned int)mant_f << 29);
        mant_d[0] = (mant_f >> 3) & 0x1fffffff;
        status = pack_round_double(sign, exp, mant_d, dst);
    }
    return status;
}

short SHC_CDECL convert_float_to_ldouble(const unsigned int *src,
                                         unsigned int *dst)
{
    int mant_ld[4];
    unsigned int mant_f;
    int kind;
    unsigned int sign;
    short exp;
    short status;

    status = SHCMDL_FP_STATUS_OK;
    unpack_float(src, &sign, &exp, &mant_f, &kind);
    if (kind != UNPACK_FINITE) {
        switch (kind) {
        case UNPACK_ZERO:
            dst[0] = 0;
            dst[1] = 0;
            dst[2] = 0;
            dst[0] |= sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = LDOUBLE_INFINITY_HI;
            dst[1] = 0;
            dst[2] = 0;
            dst[0] |= sign;
            break;
        case UNPACK_NAN:
            dst[0] = LDOUBLE_NAN_HI;
            dst[1] = LDOUBLE_NAN_MID;
            dst[2] = LDOUBLE_NAN_LO;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        exp = (short)(exp + (LDOUBLE_BIAS - SINGLE_BIAS));
        mant_ld[0] = 0;
        mant_ld[2] = 0;
        mant_ld[3] = 0;
        // A long double's leading one is bit 31 of its second word.
        mant_ld[1] = (int)(mant_f << 8);
        status = pack_round_double(sign, exp, mant_ld, dst);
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

    status = SHCMDL_FP_STATUS_OK;
    unpack_double(src, &sign, &exp, (unsigned int *)mant, &kind);
    if (kind != UNPACK_FINITE) {
        switch (kind) {
        case UNPACK_ZERO:
            dst[0] = 0;
            dst[0] |= sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = SINGLE_INFINITY;
            dst[0] |= sign;
            break;
        case UNPACK_NAN:
            dst[0] = SINGLE_NAN;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        // The leading one moves from bit 20 to bit 23. VC6 builds the
        // originals of R04 and later only with the three bits that cross
        // words gathered in low first: from each word shifted in place, 53 of
        // 195 bytes differ. VC4.1 builds its originals from either.
        int low;

        exp = (short)(exp - (DOUBLE_BIAS - SINGLE_BIAS));
        low = (mant[1] >> 29) & 7;
        mant[1] = (int)((unsigned int)mant[1] << 3);
        mant[0] = (int)((unsigned int)mant[0] << 3);
        mant[0] |= low;
        status = pack_round_float(sign, exp, mant, dst);
    }
    return status;
}

short SHC_CDECL convert_double_to_ldouble(const unsigned int *src,
                                          unsigned int *dst)
{
    unsigned int mant_d[2];
    int mant_ld[4];
    int kind;
    unsigned int sign;
    short exp;
    short status;
    short i;

    status = SHCMDL_FP_STATUS_OK;
    unpack_double(src, &sign, &exp, mant_d, &kind);
    if (kind != UNPACK_FINITE) {
        switch (kind) {
        case UNPACK_ZERO:
            dst[0] = 0;
            dst[1] = 0;
            dst[2] = 0;
            dst[0] |= sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = LDOUBLE_INFINITY_HI;
            dst[1] = 0;
            dst[2] = 0;
            dst[0] |= sign;
            break;
        case UNPACK_NAN:
            dst[0] = LDOUBLE_NAN_HI;
            dst[1] = LDOUBLE_NAN_MID;
            dst[2] = LDOUBLE_NAN_LO;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        // VC6 builds the originals of R04 and later only with exp adjusted
        // before mant_ld[2] is stored: in the other order, it has 238 bytes
        // for 237. VC4.1 builds its originals from either.
        mant_ld[0] = 0;
        mant_ld[1] = (int)mant_d[0];
        exp = (short)(exp + (LDOUBLE_BIAS - DOUBLE_BIAS));
        mant_ld[2] = (int)mant_d[1];
        mant_ld[3] = 0;
        // The leading one moves from bit 20 of the first word to bit 31 of
        // the second, a long double's place.
        for (i = 11; i != 0; i--) {
            mant_ld[1] = (int)((unsigned int)mant_ld[1] << 1);
            if ((mant_ld[2] & (int)0x80000000U) != 0) {
                mant_ld[1] |= 1;
            }
            mant_ld[2] = (int)((unsigned int)mant_ld[2] << 1);
        }
        status = pack_round_double(sign, exp, mant_ld, dst);
    }
    return status;
}

short SHC_CDECL convert_ldouble_to_float(const unsigned int *src,
                                         unsigned int *dst)
{
    int kind;
    // unpack_double writes no mant[2], which the shift below reads.
    unsigned int mant[3] SHCMDL_NATIVE_INIT({0});
    unsigned int sign;
    short exp;
    short status;
    short i;

    status = SHCMDL_FP_STATUS_OK;
    unpack_double(src, &sign, &exp, mant, &kind);
    if (kind != UNPACK_FINITE) {
        switch (kind) {
        case UNPACK_ZERO:
            dst[0] = 0;
            dst[0] |= sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = SINGLE_INFINITY;
            dst[0] |= sign;
            break;
        case UNPACK_NAN:
            dst[0] = SINGLE_NAN;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        exp = (short)(exp - (LDOUBLE_BIAS - SINGLE_BIAS));
        // The shift takes a long double's leading one, bit 31 of the second
        // word, to bit 23 of the first. unpack_double left it at bit 20 of
        // the first, which the shift loses.
        for (i = 24; i != 0; i--) {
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
        if (mant[2] != 0) {
            mant[1] |= 1U;
        }
        status = pack_round_float(sign, exp, (int *)mant, dst);
    }
    return status;
}

short SHC_CDECL convert_ldouble_to_double(const unsigned int *src,
                                          unsigned int *dst)
{
    int kind;
    // unpack_double writes no mant[2], which the shift below reads.
    unsigned int mant[3] SHCMDL_NATIVE_INIT({0});
    unsigned int sign;
    short exp;
    short status;
    short i;

    status = SHCMDL_FP_STATUS_OK;
    unpack_double(src, &sign, &exp, mant, &kind);
    if (kind != UNPACK_FINITE) {
        switch (kind) {
        case UNPACK_ZERO:
            dst[1] = 0;
            dst[0] = 0;
            dst[0] |= sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = DOUBLE_INFINITY_HI;
            dst[1] = 0;
            dst[0] |= sign;
            break;
        case UNPACK_NAN:
            dst[0] = DOUBLE_NAN_HI;
            dst[1] = DOUBLE_NAN_LO;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        exp = (short)(exp - (LDOUBLE_BIAS - DOUBLE_BIAS));
        // The shift takes a long double's leading one, bit 31 of the second
        // word, to bit 20 of the first. unpack_double left it at bit 20 of
        // the first, which the shift loses.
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

short SHC_CDECL fold_neg_float(const unsigned int *src, unsigned int *dst)
{
    short status;
    unsigned int val;

    val = *src;
    if ((val & SINGLE_EXP_MASK) == SINGLE_EXP_MASK &&
        (val & SINGLE_FRAC_MASK) != 0) {
        *dst = SINGLE_NAN;
        status = SHCMDL_FP_STATUS_INVALID;
    } else {
        *dst = val ^ 0x80000000U;
        status = SHCMDL_FP_STATUS_OK;
    }
    return status;
}

// Through R03, the original tests the word and stores 1 or 0 on either side
// of a branch. From R04 on, it stores the comparison with no branch. VC4.1
// builds the branch only from an if: from the assigned comparison, it has 28
// bytes for 36. VC6 builds the other only from the assigned comparison: from
// the if, it has 40 bytes for 27.
short SHC_CDECL fold_lnot_float(const unsigned int *src, int *dst)
{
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

    status = SHCMDL_FP_STATUS_OK;
    if ((src[0] & DOUBLE_EXP_MASK) == DOUBLE_EXP_MASK &&
        ((src[0] & DOUBLE_FRAC_MASK) != 0 || src[1] != 0)) {
        dst[0] = DOUBLE_NAN_HI;
        dst[1] = DOUBLE_NAN_LO;
        status = SHCMDL_FP_STATUS_INVALID;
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

short SHC_CDECL fold_neg_ldouble(const unsigned int *src, unsigned int *dst)
{
    short status;

    status = SHCMDL_FP_STATUS_OK;
    if ((src[0] & LDOUBLE_EXP_MASK) == LDOUBLE_EXP_MASK &&
        (src[1] != 0 || src[2] != 0)) {
        dst[0] = LDOUBLE_NAN_HI;
        dst[1] = LDOUBLE_NAN_MID;
        dst[2] = LDOUBLE_NAN_LO;
        status = SHCMDL_FP_STATUS_INVALID;
    } else {
        dst[0] = src[0] ^ 0x80000000U;
        dst[1] = src[1];
        dst[2] = src[2];
    }
    return status;
}

short SHC_CDECL fold_lnot_ldouble(const unsigned int *src, int *dst)
{
    if ((src[0] & 0x7fffffffU) == 0 && src[1] == 0 && src[2] == 0) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
    return 0;
}

short SHC_CDECL convert_uint_to_float(const unsigned int *src,
                                      unsigned int *dst)
{
    int mant[2];
    short exp;
    short status;

    status = SHCMDL_FP_STATUS_OK;
    if (*src == 0U) {
        *dst = 0;
    } else {
        // The value's bit 31 goes to the leading one's place, bit 23, and exp
        // gives it its weight.
        exp = SINGLE_BIAS + 31;
        mant[0] = (int)*src;
        mant[1] = mant[0];
        mant[0] >>= 8;
        mant[0] &= 0x00ffffff;
        mant[1] = (int)((unsigned int)mant[1] << 24);
        while ((mant[0] & SINGLE_LEADING_BIT) == 0) {
            mant[0] = (int)((unsigned int)mant[0] << 1);
            if ((mant[1] & (int)0x80000000U) != 0) {
                mant[0] |= 1;
            }
            mant[1] = (int)((unsigned int)mant[1] << 1);
            exp--;
        }
        // mant[1] holds the bits below the float's 24.
        if (mant[1] != 0) {
            status = SHCMDL_FP_STATUS_INEXACT;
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

    status = SHCMDL_FP_STATUS_OK;
    if (*src == 0U) {
        dst[0] = 0;
        dst[1] = 0;
    } else {
        // The value's bit 31 goes to the leading one's place, bit 20, and
        // exp gives it its weight. VC6 builds the originals of R04 and later
        // only with mant[2] cleared before mant[1] is stored: in the other
        // order, it has 85 bytes for 84. VC4.1 builds its originals from
        // either.
        mant[0] = (int)*src;
        mant[2] = 0;
        mant[1] = mant[0];
        mant[0] >>= 11;
        mant[0] &= 0x001fffff;
        mant[1] = (int)((unsigned int)mant[1] << 21);
        status = pack_round_double(0, DOUBLE_BIAS + 31, mant, dst);
    }
    return status;
}
