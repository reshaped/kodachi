// Fold the addition, subtraction, multiplication and division of two float
// or double constants.
#include "shcfrt_fp.h"

// The sticky bit, in the word past the mantissa. It stands for every set bit
// that falls below it.
#define STICKY_BIT 0x20000000
// The exponent biases, each the biased exponent of 1.0.
#define FLOAT_BIAS 0x7f
#define DOUBLE_BIAS 0x3ff
// The biases less one. With its hidden bit at 0x800000 or 0x00100000, a
// product's mantissa holds half the mantissas' product. So the product's
// exponent is exp_a + exp_b less the bias, plus one.
#define FLOAT_PRODUCT_BIAS 0x7e
#define DOUBLE_PRODUCT_BIAS 0x3fe

short SHC_CDECL fold_add_float(const unsigned int *lhs, const unsigned int *rhs,
                               unsigned int *dst)
{
    int mant_a[2];
    int mant_b[2];
    unsigned int sign_a;
    unsigned int sign_b;
    unsigned int res_sign;
    int kind_a;
    int kind_b;
    int res_kind;
    short exp_a;
    short exp_b;
    short status;
    unsigned int tmp_u;
    int tmp_i;
    short tmp_s;

    status = 0;
    unpack_float(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    mant_a[1] = 0;
    unpack_float(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    mant_b[1] = 0;
    classify_add_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != 0) {
        switch (res_kind) {
        case SHCFRT_FP_KIND_RHS:
            *dst = *rhs;
            break;
        case SHCFRT_FP_KIND_LHS:
            *dst = *lhs;
            break;
        case SHCFRT_FP_KIND_ZERO:
            *dst = 0;
            *dst |= res_sign;
            break;
        case SHCFRT_FP_KIND_INF:
            *dst = 0x7f800000U;
            *dst |= res_sign;
            break;
        case SHCFRT_FP_KIND_NAN:
            *dst = 0x7f800001U;
            status = SHCFRT_FP_STATUS_INVALID;
            break;
        }
    } else {
        if (exp_a < exp_b) {
            tmp_u = sign_a;
            sign_a = sign_b;
            sign_b = tmp_u;
            tmp_s = exp_a;
            exp_a = exp_b;
            exp_b = tmp_s;
            tmp_i = mant_a[0];
            mant_a[0] = mant_b[0];
            mant_b[0] = tmp_i;
        }
        // Align b to a. The word past b's mantissa keeps the last two bits
        // shifted out, and STICKY_BIT below them takes in every bit shifted
        // out before them. A shift of 26 or more leaves b as STICKY_BIT
        // alone.
        if (exp_a - exp_b >= 26) {
            exp_b = exp_a;
            mant_b[0] = 0;
            mant_b[1] = STICKY_BIT;
        } else {
            while (exp_a > exp_b) {
                mant_b[1] >>= 1;
                if ((mant_b[0] & 1) != 0) {
                    mant_b[1] |= (int)0x80000000U;
                } else {
                    mant_b[1] &= 0x7fffffff;
                }
                mant_b[0] >>= 1;
                if ((mant_b[1] & 0x10000000) != 0) {
                    mant_b[1] &= (int)0xefffffffU;
                    mant_b[1] |= STICKY_BIT;
                }
                exp_b++;
            }
        }
        if (sign_a == sign_b) {
            add_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          2);
            if ((mant_a[0] & 0x01000000) != 0) {
                mant_a[1] >>= 1;
                if ((mant_a[0] & 1) != 0) {
                    mant_a[1] |= (int)0x80000000U;
                } else {
                    mant_a[1] &= 0x7fffffff;
                }
                mant_a[0] >>= 1;
                exp_a++;
            }
        } else {
            sub_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          2);
            // At equal exponents b can exceed a, and the difference takes b's
            // sign.
            if (mant_a[0] < 0) {
                sign_a = sign_b;
                negate_multiword((unsigned int *)mant_a, 2);
            }
        }
        status = pack_round_float(sign_a, exp_a, mant_a, dst);
    }
    return status;
}

short SHC_CDECL fold_sub_float(const unsigned int *lhs, const unsigned int *rhs,
                               unsigned int *dst)
{
    unsigned int neg_rhs;

    neg_rhs = *rhs ^ 0x80000000U;
    return fold_add_float(lhs, &neg_rhs, dst);
}

short SHC_CDECL fold_div_float(const unsigned int *lhs, const unsigned int *rhs,
                               unsigned int *dst)
{
    int quot[2];
    int mant_a;
    int mant_b;
    unsigned int sign_a;
    unsigned int sign_b;
    unsigned int res_sign;
    int kind_a;
    int kind_b;
    int res_kind;
    short exp_a;
    short exp_b;
    short status;
    short i;

    unpack_float(lhs, &sign_a, &exp_a, (unsigned int *)&mant_a, &kind_a);
    unpack_float(rhs, &sign_b, &exp_b, (unsigned int *)&mant_b, &kind_b);
    status = classify_div_operands(sign_a, kind_a, sign_b, kind_b, &res_kind,
                                   &res_sign);
    if (res_kind != 0) {
        switch (res_kind) {
        case SHCFRT_FP_KIND_ZERO:
            *dst = 0;
            *dst |= res_sign;
            break;
        case SHCFRT_FP_KIND_INF:
            *dst = 0x7f800000U;
            *dst |= res_sign;
            break;
        case SHCFRT_FP_KIND_NAN:
            *dst = 0x7f800001U;
            status = SHCFRT_FP_STATUS_INVALID;
            break;
        }
    } else {
        // Take 26 quotient bits, integer bit first. The last two shift into
        // quot[1], and a nonzero remainder sets its STICKY_BIT.
        quot[1] = 0;
        quot[0] = 0;
        for (i = 26; i != 0; i--) {
            quot[0] <<= 1;
            if (mant_a >= mant_b) {
                mant_a -= mant_b;
                quot[0]++;
            }
            mant_a <<= 1;
        }
        for (i = 2; i != 0; i--) {
            quot[1] >>= 1;
            if ((quot[0] & 1) != 0) {
                quot[1] |= (int)0x80000000U;
            } else {
                quot[1] &= 0x7fffffff;
            }
            quot[0] >>= 1;
        }
        if (mant_a != 0) {
            quot[1] |= STICKY_BIT;
        }
        exp_a = (short)(exp_a + (FLOAT_BIAS - exp_b));
        status = pack_round_float(res_sign, exp_a, quot, dst);
    }
    return status;
}

short SHC_CDECL fold_mul_float(const unsigned int *lhs, const unsigned int *rhs,
                               unsigned int *dst)
{
    int prod[2];
    int mant_a;
    int mant_b;
    unsigned int sign_a;
    unsigned int sign_b;
    unsigned int res_sign;
    int kind_a;
    int kind_b;
    int res_kind;
    short exp_a;
    short exp_b;
    short status;
    short i;

    status = 0;
    unpack_float(lhs, &sign_a, &exp_a, (unsigned int *)&mant_a, &kind_a);
    unpack_float(rhs, &sign_b, &exp_b, (unsigned int *)&mant_b, &kind_b);
    classify_mul_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != 0) {
        switch (res_kind) {
        case SHCFRT_FP_KIND_ZERO:
            *dst = 0;
            *dst |= res_sign;
            break;
        case SHCFRT_FP_KIND_INF:
            *dst = 0x7f800000U;
            *dst |= res_sign;
            break;
        case SHCFRT_FP_KIND_NAN:
            *dst = 0x7f800001U;
            status = SHCFRT_FP_STATUS_INVALID;
            break;
        }
    } else {
        prod[1] = 0;
        prod[0] = 0;
        for (i = 24; i != 0; i--) {
            if ((mant_a & 1) != 0) {
                prod[0] += mant_b;
            }
            prod[1] >>= 1;
            if ((prod[0] & 1) != 0) {
                prod[1] |= (int)0x80000000U;
            } else {
                prod[1] &= 0x7fffffff;
            }
            prod[0] >>= 1;
            mant_a >>= 1;
        }
        exp_a = (short)(exp_a + (exp_b - FLOAT_PRODUCT_BIAS));
        status = pack_round_float(res_sign, exp_a, prod, dst);
    }
    return status;
}

short SHC_CDECL fold_add_double(const unsigned int *lhs,
                                const unsigned int *rhs, unsigned int *dst)
{
    int mant_a[3];
    int mant_b[3];
    // VC4.1 builds R32's original, which R28 links too, only with sign_b
    // declared first. In the other order, it gives the two signs each
    // other's stack slots.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    unsigned int sign_b;
    unsigned int sign_a;
#else
    unsigned int sign_a;
    unsigned int sign_b;
#endif
    unsigned int res_sign;
    int kind_a;
    int kind_b;
    int res_kind;
    short exp_a;
    short exp_b;
    short status;
    unsigned int tmp_u;
    int tmp_i;
    short tmp_s;

    status = 0;
    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    mant_a[2] = 0;
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    mant_b[2] = 0;
    classify_add_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != 0) {
        switch (res_kind) {
        case SHCFRT_FP_KIND_RHS:
            dst[0] = rhs[0];
            dst[1] = rhs[1];
            break;
        case SHCFRT_FP_KIND_LHS:
            dst[0] = lhs[0];
            dst[1] = lhs[1];
            break;
        case SHCFRT_FP_KIND_ZERO:
            dst[0] = 0;
            dst[1] = 0;
            dst[0] |= res_sign;
            break;
        case SHCFRT_FP_KIND_INF:
            dst[1] = 0;
            dst[0] = 0x7ff00000U;
            dst[0] |= res_sign;
            break;
        case SHCFRT_FP_KIND_NAN:
            dst[0] = 0x7ff00000U;
            dst[1] = 1;
            status = SHCFRT_FP_STATUS_INVALID;
            break;
        }
    } else {
        if (exp_a < exp_b) {
            tmp_u = sign_a;
            sign_a = sign_b;
            sign_b = tmp_u;
            tmp_s = exp_a;
            exp_a = exp_b;
            exp_b = tmp_s;
            tmp_i = mant_a[0];
            mant_a[0] = mant_b[0];
            mant_b[0] = tmp_i;
            tmp_i = mant_a[1];
            mant_a[1] = mant_b[1];
            mant_b[1] = tmp_i;
        }
        // Align b to a as fold_add_float does. A shift of 55 or more leaves
        // b as STICKY_BIT alone.
        if (exp_a - exp_b >= 55) {
            exp_b = exp_a;
            mant_b[1] = 0;
            mant_b[0] = 0;
            mant_b[2] = STICKY_BIT;
        } else {
            while (exp_a > exp_b) {
                mant_b[2] >>= 1;
                if ((mant_b[1] & 1) != 0) {
                    mant_b[2] |= (int)0x80000000U;
                } else {
                    mant_b[2] &= 0x7fffffff;
                }
                mant_b[1] >>= 1;
                if ((mant_b[0] & 1) != 0) {
                    mant_b[1] |= (int)0x80000000U;
                } else {
                    mant_b[1] &= 0x7fffffff;
                }
                mant_b[0] >>= 1;
                if ((mant_b[2] & 0x10000000) != 0) {
                    mant_b[2] &= (int)0xefffffffU;
                    mant_b[2] |= STICKY_BIT;
                }
                exp_b++;
            }
        }
        if (sign_a == sign_b) {
            add_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          3);
            if ((mant_a[0] & 0x00200000) != 0) {
                mant_a[2] >>= 1;
                if ((mant_a[1] & 1) != 0) {
                    mant_a[2] |= (int)0x80000000U;
                } else {
                    mant_a[2] &= 0x7fffffff;
                }
                mant_a[1] >>= 1;
                if ((mant_a[0] & 1) != 0) {
                    mant_a[1] |= (int)0x80000000U;
                } else {
                    mant_a[1] &= 0x7fffffff;
                }
                mant_a[0] >>= 1;
                exp_a++;
            }
        } else {
            sub_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          3);
            // At equal exponents b can exceed a, and the difference takes b's
            // sign.
            if (mant_a[0] < 0) {
                sign_a = sign_b;
                negate_multiword((unsigned int *)mant_a, 3);
            }
        }
        status = pack_round_double(sign_a, exp_a, mant_a, dst);
    }
    return status;
}

short SHC_CDECL fold_sub_double(const unsigned int *lhs,
                                const unsigned int *rhs, unsigned int *dst)
{
    unsigned int neg_rhs[2];

    neg_rhs[0] = rhs[0] ^ 0x80000000U;
    neg_rhs[1] = rhs[1];
    return fold_add_double(lhs, neg_rhs, dst);
}

short SHC_CDECL fold_mul_double(const unsigned int *lhs,
                                const unsigned int *rhs, unsigned int *dst)
{
    int prod[4];
    int mant_a[2];
    int mant_b[2];
    unsigned int sign_a;
    unsigned int sign_b;
    unsigned int res_sign;
    int kind_a;
    int kind_b;
    int res_kind;
    short exp_a;
    short exp_b;
    short status;
    short i;
    short j;

    status = 0;
    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    classify_mul_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != 0) {
        switch (res_kind) {
        case SHCFRT_FP_KIND_ZERO:
            dst[1] = 0;
            dst[0] = 0;
            dst[0] |= res_sign;
            break;
        case SHCFRT_FP_KIND_INF:
            dst[0] = 0x7ff00000U;
            dst[1] = 0;
            dst[0] |= res_sign;
            break;
        case SHCFRT_FP_KIND_NAN:
            dst[0] = 0x7ff00000U;
            dst[1] = 1;
            status = SHCFRT_FP_STATUS_INVALID;
            break;
        }
    } else {
        prod[3] = 0;
        prod[2] = 0;
        prod[1] = 0;
        prod[0] = 0;
        for (i = 53; i != 0; i--) {
            if ((mant_a[1] & 1) != 0) {
                add_multiword((unsigned int *)prod,
                              (const unsigned int *)mant_b, 2);
            }
            for (j = 3; j != 0; j--) {
                prod[j] >>= 1;
                if ((prod[j - 1] & 1) != 0) {
                    prod[j] |= (int)0x80000000U;
                } else {
                    prod[j] &= 0x7fffffff;
                }
            }
            prod[0] >>= 1;
            mant_a[1] >>= 1;
            if ((mant_a[0] & 1) != 0) {
                mant_a[1] |= (int)0x80000000U;
            } else {
                mant_a[1] &= 0x7fffffff;
            }
            mant_a[0] >>= 1;
        }
        // A set bit in prod[3] survives as prod[2]'s lowest bit, which
        // rounding reads as sticky.
        if (prod[3] != 0) {
            prod[2] |= 1;
        }
        exp_a = (short)(exp_a + (exp_b - DOUBLE_PRODUCT_BIAS));
        status = pack_round_double(res_sign, exp_a, prod, dst);
    }
    return status;
}

short SHC_CDECL fold_div_double(const unsigned int *lhs,
                                const unsigned int *rhs, unsigned int *dst)
{
    int quot[3];
    int mant_a[2];
    int mant_b[2];
    unsigned int sign_a;
    unsigned int sign_b;
    unsigned int res_sign;
    int kind_a;
    int kind_b;
    int res_kind;
    short exp_a;
    short exp_b;
    short status;
#if SHC_RELEASE >= 5031
    short i;
    short j;
#else
    short j;
    short i;
#endif

    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    status = classify_div_operands(sign_a, kind_a, sign_b, kind_b, &res_kind,
                                   &res_sign);
    if (res_kind != 0) {
        switch (res_kind) {
        case SHCFRT_FP_KIND_ZERO:
            dst[0] = 0;
            dst[1] = 0;
            dst[0] |= res_sign;
            break;
        case SHCFRT_FP_KIND_INF:
            dst[0] = 0x7ff00000U;
            dst[0] |= res_sign;
            dst[1] = 0;
            break;
        case SHCFRT_FP_KIND_NAN:
            dst[0] = 0x7ff00000U;
            dst[1] = 1;
            status = SHCFRT_FP_STATUS_INVALID;
            break;
        }
    } else {
        // Take 55 quotient bits, integer bit first. The last two shift into
        // quot[2], and a nonzero remainder sets its STICKY_BIT.
        quot[2] = 0;
        quot[1] = 0;
        quot[0] = 0;
        for (i = 55; i != 0; i--) {
            quot[0] = (int)((unsigned int)quot[0] << 1);
            if ((quot[1] & (int)0x80000000U) != 0) {
                quot[0] |= 1;
            }
            quot[1] = (int)((unsigned int)quot[1] << 1);
            if (compare_multiword(mant_a, mant_b, 2) >= 0) {
                sub_multiword((unsigned int *)mant_a,
                              (const unsigned int *)mant_b, 2);
                quot[1]++;
            }
            mant_a[0] = (int)((unsigned int)mant_a[0] << 1);
            if ((mant_a[1] & (int)0x80000000U) != 0) {
                mant_a[0] |= 1;
            }
            mant_a[1] = (int)((unsigned int)mant_a[1] << 1);
        }
        for (i = 2; i != 0; i--) {
            for (j = 2; j != 0; j--) {
                quot[j] >>= 1;
                if ((quot[j - 1] & 1) != 0) {
                    quot[j] |= (int)0x80000000U;
                } else {
                    quot[j] &= 0x7fffffff;
                }
            }
            quot[0] >>= 1;
        }
        if (mant_a[1] != 0 || mant_a[0] != 0) {
            quot[2] |= STICKY_BIT;
        }
        exp_a = (short)(exp_a + (DOUBLE_BIAS - exp_b));
        status = pack_round_double(res_sign, exp_a, quot, dst);
    }
    return status;
}
