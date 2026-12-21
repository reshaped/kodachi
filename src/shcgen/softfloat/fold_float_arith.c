// The folds of floating arithmetic, and the classifiers that settle a fold
// whose operands' classes decide it.
#include "shcgen_fold.h"

// A float's signed zero is stored as 0 and then ORed with its sign, as the
// originals do. With the sign stored at once, VC4.1's fold_add_float has 648
// bytes, not 656. Its fold_div_float has 362, not 368. Its fold_mul_float has
// 352, not 358.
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
    unsigned int swap_sign;
    int swap_word;
    short swap_exp;

    status = 0;
    unpack_float(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    mant_a[1] = 0;
    unpack_float(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    mant_b[1] = 0;
    classify_add_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != SHCGEN_FP_FINITE) {
        switch (res_kind) {
        case SHCGEN_FP_USE_RIGHT:
            *dst = *rhs;
            break;
        case SHCGEN_FP_USE_LEFT:
            *dst = *lhs;
            break;
        case SHCGEN_FP_ZERO:
            *dst = 0;
            *dst |= res_sign;
            break;
        case SHCGEN_FP_INF:
            *dst = SHCGEN_FLOAT_INFINITY;
            *dst |= res_sign;
            break;
        case SHCGEN_FP_NAN:
            *dst = SHCGEN_FLOAT_NAN;
            status = SHCGEN_FP_STATUS_INVALID;
            break;
        }
    } else {
        if (exp_a < exp_b) {
            swap_sign = sign_a;
            sign_a = sign_b;
            sign_b = swap_sign;
            swap_exp = exp_a;
            exp_a = exp_b;
            exp_b = swap_exp;
            swap_word = mant_a[0];
            mant_a[0] = mant_b[0];
            mant_b[0] = swap_word;
        }
        if (exp_a - exp_b >= SHCGEN_FLOAT_STICKY_SHIFT) {
            exp_b = exp_a;
            mant_b[0] = 0;
            mant_b[1] = SHCGEN_FP_STICKY;
        } else {
            while (exp_a > exp_b) {
                mant_b[1] >>= 1;
                if ((mant_b[0] & 1) != 0) {
                    mant_b[1] |= (int)SHCGEN_FP_TOP_BIT;
                } else {
                    mant_b[1] &= SHCGEN_FP_LOW_BITS;
                }
                mant_b[0] >>= 1;
                if ((mant_b[1] & SHCGEN_FP_SHIFTED_STICKY) != 0) {
                    mant_b[1] &= ~SHCGEN_FP_SHIFTED_STICKY;
                    mant_b[1] |= SHCGEN_FP_STICKY;
                }
                exp_b++;
            }
        }
        if (sign_a == sign_b) {
            add_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          2);
            if ((mant_a[0] & SHCGEN_FLOAT_CARRY_BIT) != 0) {
                mant_a[1] >>= 1;
                if ((mant_a[0] & 1) != 0) {
                    mant_a[1] |= (int)SHCGEN_FP_TOP_BIT;
                } else {
                    mant_a[1] &= SHCGEN_FP_LOW_BITS;
                }
                mant_a[0] >>= 1;
                exp_a++;
            }
        } else {
            sub_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          2);
            // Only with equal exponents can b be the larger. The difference
            // then takes b's sign.
            if (mant_a[0] < 0) {
                sign_a = sign_b;
                negate_multiword(mant_a, 2);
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

    neg_rhs = *rhs ^ SHCGEN_FP_TOP_BIT;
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
    if (res_kind != SHCGEN_FP_FINITE) {
        switch (res_kind) {
        case SHCGEN_FP_ZERO:
            *dst = 0;
            *dst |= res_sign;
            break;
        case SHCGEN_FP_INF:
            *dst = SHCGEN_FLOAT_INFINITY;
            *dst |= res_sign;
            break;
        case SHCGEN_FP_NAN:
            *dst = SHCGEN_FLOAT_NAN;
            status = SHCGEN_FP_STATUS_INVALID;
            break;
        }
    } else {
        quot[1] = 0;
        quot[0] = 0;
        // The mantissas' ratio lies between 1/2 and 2. The two bits past the
        // mantissa's width leave a guard bit even where pack_round_float
        // shifts the quotient left once.
        for (i = SHCGEN_FLOAT_BITS + SHCGEN_FP_GUARD_ROUND_BITS; i != 0; i--) {
            quot[0] <<= 1;
            if (mant_a >= mant_b) {
                mant_a -= mant_b;
                quot[0]++;
            }
            mant_a <<= 1;
        }
        for (i = SHCGEN_FP_GUARD_ROUND_BITS; i != 0; i--) {
            quot[1] >>= 1;
            if ((quot[0] & 1) != 0) {
                quot[1] |= (int)SHCGEN_FP_TOP_BIT;
            } else {
                quot[1] &= SHCGEN_FP_LOW_BITS;
            }
            quot[0] >>= 1;
        }
        if (mant_a != 0) {
            quot[1] |= SHCGEN_FP_STICKY;
        }
        exp_a = (short)(exp_a + (SHCGEN_FLOAT_BIAS - exp_b));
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
    if (res_kind != SHCGEN_FP_FINITE) {
        switch (res_kind) {
        case SHCGEN_FP_ZERO:
            *dst = 0;
            *dst |= res_sign;
            break;
        case SHCGEN_FP_INF:
            *dst = SHCGEN_FLOAT_INFINITY;
            *dst |= res_sign;
            break;
        case SHCGEN_FP_NAN:
            *dst = SHCGEN_FLOAT_NAN;
            status = SHCGEN_FP_STATUS_INVALID;
            break;
        }
    } else {
        prod[1] = 0;
        prod[0] = 0;
        // prod shifts right once for each bit, one place further than the
        // fraction's width. Taking the bias less 1 from the exponents' sum
        // allows for it.
        for (i = SHCGEN_FLOAT_BITS; i != 0; i--) {
            if ((mant_a & 1) != 0) {
                prod[0] += mant_b;
            }
            prod[1] >>= 1;
            if ((prod[0] & 1) != 0) {
                prod[1] |= (int)SHCGEN_FP_TOP_BIT;
            } else {
                prod[1] &= SHCGEN_FP_LOW_BITS;
            }
            prod[0] >>= 1;
            mant_a >>= 1;
        }
        exp_a = (short)(exp_a + (exp_b - (SHCGEN_FLOAT_BIAS - 1)));
        status = pack_round_float(res_sign, exp_a, prod, dst);
    }
    return status;
}

short SHC_CDECL fold_add_double(const unsigned int *lhs,
                                const unsigned int *rhs, unsigned int *dst)
{
    int mant_a[3];
    int mant_b[3];
    unsigned int sign_a;
    unsigned int sign_b;
    unsigned int res_sign;
    int kind_a;
    int kind_b;
    int res_kind;
    short exp_a;
    short exp_b;
    short status;
    unsigned int swap_sign;
    int swap_word;
    short swap_exp;

    status = 0;
    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    mant_a[2] = 0;
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    mant_b[2] = 0;
    classify_add_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != SHCGEN_FP_FINITE) {
        switch (res_kind) {
        case SHCGEN_FP_USE_RIGHT:
            dst[0] = rhs[0];
            dst[1] = rhs[1];
            break;
        case SHCGEN_FP_USE_LEFT:
            dst[0] = lhs[0];
            dst[1] = lhs[1];
            break;
        case SHCGEN_FP_ZERO:
            dst[0] = 0;
            dst[1] = 0;
            dst[0] |= res_sign;
            break;
        case SHCGEN_FP_INF:
            dst[1] = 0;
            dst[0] = SHCGEN_DOUBLE_INFINITY_HI;
            dst[0] |= res_sign;
            break;
        case SHCGEN_FP_NAN:
            dst[0] = SHCGEN_DOUBLE_NAN_HI;
            dst[1] = SHCGEN_DOUBLE_NAN_LO;
            status = SHCGEN_FP_STATUS_INVALID;
            break;
        }
    } else {
        if (exp_a < exp_b) {
            swap_sign = sign_a;
            sign_a = sign_b;
            sign_b = swap_sign;
            swap_exp = exp_a;
            exp_a = exp_b;
            exp_b = swap_exp;
            swap_word = mant_a[0];
            mant_a[0] = mant_b[0];
            mant_b[0] = swap_word;
            swap_word = mant_a[1];
            mant_a[1] = mant_b[1];
            mant_b[1] = swap_word;
        }
        if (exp_a - exp_b >= SHCGEN_DOUBLE_STICKY_SHIFT) {
            exp_b = exp_a;
            mant_b[1] = 0;
            mant_b[0] = 0;
            mant_b[2] = SHCGEN_FP_STICKY;
        } else {
            while (exp_a > exp_b) {
                mant_b[2] >>= 1;
                if ((mant_b[1] & 1) != 0) {
                    mant_b[2] |= (int)SHCGEN_FP_TOP_BIT;
                } else {
                    mant_b[2] &= SHCGEN_FP_LOW_BITS;
                }
                mant_b[1] >>= 1;
                if ((mant_b[0] & 1) != 0) {
                    mant_b[1] |= (int)SHCGEN_FP_TOP_BIT;
                } else {
                    mant_b[1] &= SHCGEN_FP_LOW_BITS;
                }
                mant_b[0] >>= 1;
                if ((mant_b[2] & SHCGEN_FP_SHIFTED_STICKY) != 0) {
                    mant_b[2] &= ~SHCGEN_FP_SHIFTED_STICKY;
                    mant_b[2] |= SHCGEN_FP_STICKY;
                }
                exp_b++;
            }
        }
        if (sign_a == sign_b) {
            add_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          3);
            if ((mant_a[0] & SHCGEN_DOUBLE_CARRY_BIT) != 0) {
                mant_a[2] >>= 1;
                if ((mant_a[1] & 1) != 0) {
                    mant_a[2] |= (int)SHCGEN_FP_TOP_BIT;
                } else {
                    mant_a[2] &= SHCGEN_FP_LOW_BITS;
                }
                mant_a[1] >>= 1;
                if ((mant_a[0] & 1) != 0) {
                    mant_a[1] |= (int)SHCGEN_FP_TOP_BIT;
                } else {
                    mant_a[1] &= SHCGEN_FP_LOW_BITS;
                }
                mant_a[0] >>= 1;
                exp_a++;
            }
        } else {
            sub_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          3);
            if (mant_a[0] < 0) {
                sign_a = sign_b;
                negate_multiword(mant_a, 3);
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

    neg_rhs[0] = rhs[0] ^ SHCGEN_FP_TOP_BIT;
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
    if (res_kind != SHCGEN_FP_FINITE) {
        switch (res_kind) {
        case SHCGEN_FP_ZERO:
            dst[1] = 0;
            dst[0] = 0;
            dst[0] |= res_sign;
            break;
        case SHCGEN_FP_INF:
            dst[0] = SHCGEN_DOUBLE_INFINITY_HI;
            dst[1] = 0;
            dst[0] |= res_sign;
            break;
        case SHCGEN_FP_NAN:
            dst[0] = SHCGEN_DOUBLE_NAN_HI;
            dst[1] = SHCGEN_DOUBLE_NAN_LO;
            status = SHCGEN_FP_STATUS_INVALID;
            break;
        }
    } else {
        prod[3] = 0;
        prod[2] = 0;
        prod[1] = 0;
        prod[0] = 0;
        for (i = SHCGEN_DOUBLE_BITS; i != 0; i--) {
            if ((mant_a[1] & 1) != 0) {
                add_multiword((unsigned int *)prod,
                              (const unsigned int *)mant_b, 2);
            }
            for (j = 3; j != 0; j--) {
                prod[j] >>= 1;
                if ((prod[j - 1] & 1) != 0) {
                    prod[j] |= (int)SHCGEN_FP_TOP_BIT;
                } else {
                    prod[j] &= SHCGEN_FP_LOW_BITS;
                }
            }
            prod[0] >>= 1;
            mant_a[1] >>= 1;
            if ((mant_a[0] & 1) != 0) {
                mant_a[1] |= (int)SHCGEN_FP_TOP_BIT;
            } else {
                mant_a[1] &= SHCGEN_FP_LOW_BITS;
            }
            mant_a[0] >>= 1;
        }
        // pack_round_double reads three words. A one in the fourth goes to
        // the bottom of the third, so that the product doesn't round as a
        // tie.
        if (prod[3] != 0) {
            prod[2] |= 1;
        }
        exp_a = (short)(exp_a + (exp_b - (SHCGEN_DOUBLE_BIAS - 1)));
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
    short i;
    short j;

    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    status = classify_div_operands(sign_a, kind_a, sign_b, kind_b, &res_kind,
                                   &res_sign);
    if (res_kind != SHCGEN_FP_FINITE) {
        switch (res_kind) {
        case SHCGEN_FP_ZERO:
            dst[0] = 0;
            dst[1] = 0;
            dst[0] |= res_sign;
            break;
        case SHCGEN_FP_INF:
            dst[0] = SHCGEN_DOUBLE_INFINITY_HI;
            dst[0] |= res_sign;
            dst[1] = 0;
            break;
        case SHCGEN_FP_NAN:
            dst[0] = SHCGEN_DOUBLE_NAN_HI;
            dst[1] = SHCGEN_DOUBLE_NAN_LO;
            status = SHCGEN_FP_STATUS_INVALID;
            break;
        }
    } else {
        quot[2] = 0;
        quot[1] = 0;
        quot[0] = 0;
        for (i = SHCGEN_DOUBLE_BITS + SHCGEN_FP_GUARD_ROUND_BITS; i != 0; i--) {
            quot[0] <<= 1;
            if ((quot[1] & (int)SHCGEN_FP_TOP_BIT) != 0) {
                quot[0] |= 1;
            }
            quot[1] = (int)((unsigned int)quot[1] << 1);
            if (compare_multiword((unsigned int *)mant_a,
                                  (unsigned int *)mant_b, 2) >= 0) {
                sub_multiword((unsigned int *)mant_a,
                              (const unsigned int *)mant_b, 2);
                quot[1]++;
            }
            mant_a[0] <<= 1;
            if ((mant_a[1] & (int)SHCGEN_FP_TOP_BIT) != 0) {
                mant_a[0] |= 1;
            }
            mant_a[1] = (int)((unsigned int)mant_a[1] << 1);
        }
        for (i = SHCGEN_FP_GUARD_ROUND_BITS; i != 0; i--) {
            for (j = 2; j != 0; j--) {
                quot[j] >>= 1;
                if ((quot[j - 1] & 1) != 0) {
                    quot[j] |= (int)SHCGEN_FP_TOP_BIT;
                } else {
                    quot[j] &= SHCGEN_FP_LOW_BITS;
                }
            }
            quot[0] >>= 1;
        }
        // A nonzero remainder sets the sticky bit.
        if (mant_a[1] != 0 || mant_a[0] != 0) {
            quot[2] |= SHCGEN_FP_STICKY;
        }
        exp_a = (short)(exp_a + (SHCGEN_DOUBLE_BIAS - exp_b));
        status = pack_round_double(res_sign, exp_a, quot, dst);
    }
    return status;
}

void SHC_CDECL classify_add_operands(unsigned int sign_a, int kind_a,
                                     unsigned int sign_b, int kind_b,
                                     int *out_kind, unsigned int *out_sign)
{
    int kind;
    const short *row = g_add_operand_class[kind_a];

    *out_sign = 0;
    kind = row[kind_b];
    *out_kind = kind;
    // VC6 builds the originals of R04 and later only from the if below: from a
    // conditional expression, the function has 112 bytes for 116. VC4.1 builds
    // its originals from either.
    switch (kind) {
    case SHCGEN_FP_ZERO:
        *out_sign = sign_a & sign_b;
        return;
    case SHCGEN_FP_INF:
        if (kind_a == SHCGEN_FP_INF) {
            *out_sign = sign_a;
        } else {
            *out_sign = sign_b;
        }
        return;
    case SHCGEN_FP_ADD_INFINITIES:
        if ((sign_a ^ sign_b) != 0) {
            *out_kind = SHCGEN_FP_NAN;
        } else {
            *out_kind = SHCGEN_FP_INF;
            *out_sign = sign_a;
        }
        return;
    }
}

void SHC_CDECL classify_mul_operands(unsigned int sign_a, int kind_a,
                                     unsigned int sign_b, int kind_b,
                                     int *out_kind, unsigned int *out_sign)
{
    *out_kind = g_mul_operand_class[kind_a][kind_b];
    // VC4.1 builds R10's and R26's originals only with the sign gathered in
    // sign_a: from the one expression, 2 of 40 bytes differ.
#if SHC_VC4 && SHC_RELEASE < 5031
    sign_a ^= sign_b;
    *out_sign = sign_a;
#else
    *out_sign = sign_a ^ sign_b;
#endif
}

short SHC_CDECL classify_div_operands(unsigned int sign_a, int kind_a,
                                      unsigned int sign_b, int kind_b,
                                      int *out_kind, unsigned int *out_sign)
{
    short status;

    status = 0;
    *out_kind = g_div_operand_class[kind_a][kind_b];
    *out_sign = sign_a ^ sign_b;
    if (*out_kind == SHCGEN_FP_DIV_BY_ZERO) {
        *out_kind = SHCGEN_FP_INF;
        status = SHCGEN_FP_STATUS_DIV_ZERO;
    }
    return status;
}
