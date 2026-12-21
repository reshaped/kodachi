// The folds of floating arithmetic, and the classifiers that settle a fold
// whose operands' kinds decide it.
#include "shcmdl_fp.h"

// The marks that g_add_operand_class and g_div_operand_class leave for their
// classifiers to resolve.
#define INF_PLUS_INF 4
#define NONZERO_OVER_ZERO 4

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

    status = SHCMDL_FP_STATUS_OK;
    unpack_float(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    mant_a[1] = 0;
    unpack_float(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    mant_b[1] = 0;
    classify_add_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != UNPACK_FINITE) {
        switch (res_kind) {
        case KIND_RHS:
            *dst = *rhs;
            break;
        case KIND_LHS:
            *dst = *lhs;
            break;
        case UNPACK_ZERO:
            *dst = 0;
            *dst |= res_sign;
            break;
        case UNPACK_INFINITY:
            *dst = SINGLE_INFINITY;
            *dst |= res_sign;
            break;
        case UNPACK_NAN:
            *dst = SINGLE_NAN;
            status = SHCMDL_FP_STATUS_INVALID;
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
        if (exp_a - exp_b >= SINGLE_STICKY_SHIFT) {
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
                // A one shifted past STICKY_BIT moves back onto it.
                if ((mant_b[1] & SHIFTED_STICKY_BIT) != 0) {
                    mant_b[1] &= ~SHIFTED_STICKY_BIT;
                    mant_b[1] |= STICKY_BIT;
                }
                exp_b++;
            }
        }
        if (sign_a == sign_b) {
            add_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          2);
            if ((mant_a[0] & SINGLE_CARRY_BIT) != 0) {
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
    if (res_kind != UNPACK_FINITE) {
        switch (res_kind) {
        case UNPACK_ZERO:
            *dst = 0;
            *dst |= res_sign;
            break;
        case UNPACK_INFINITY:
            *dst = SINGLE_INFINITY;
            *dst |= res_sign;
            break;
        case UNPACK_NAN:
            *dst = SINGLE_NAN;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        quot[1] = 0;
        quot[0] = 0;
        for (i = SINGLE_BITS + GUARD_ROUND_BITS; i != 0; i--) {
            quot[0] <<= 1;
            if (mant_a >= mant_b) {
                mant_a -= mant_b;
                quot[0]++;
            }
            mant_a <<= 1;
        }
        for (i = GUARD_ROUND_BITS; i != 0; i--) {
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
        exp_a = (short)(exp_a + (SINGLE_BIAS - exp_b));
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

    status = SHCMDL_FP_STATUS_OK;
    unpack_float(lhs, &sign_a, &exp_a, (unsigned int *)&mant_a, &kind_a);
    unpack_float(rhs, &sign_b, &exp_b, (unsigned int *)&mant_b, &kind_b);
    classify_mul_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != UNPACK_FINITE) {
        switch (res_kind) {
        case UNPACK_ZERO:
            *dst = 0;
            *dst |= res_sign;
            break;
        case UNPACK_INFINITY:
            *dst = SINGLE_INFINITY;
            *dst |= res_sign;
            break;
        case UNPACK_NAN:
            *dst = SINGLE_NAN;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        prod[1] = 0;
        prod[0] = 0;
        for (i = SINGLE_BITS; i != 0; i--) {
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
        exp_a = (short)(exp_a + (exp_b - (SINGLE_BIAS - 1)));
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
    unsigned int tmp_u;
    int tmp_i;
    short tmp_s;

    status = SHCMDL_FP_STATUS_OK;
    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    mant_a[2] = 0;
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    mant_b[2] = 0;
    classify_add_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != UNPACK_FINITE) {
        switch (res_kind) {
        case KIND_RHS:
            dst[0] = rhs[0];
            dst[1] = rhs[1];
            break;
        case KIND_LHS:
            dst[0] = lhs[0];
            dst[1] = lhs[1];
            break;
        case UNPACK_ZERO:
            dst[0] = 0;
            dst[1] = 0;
            dst[0] |= res_sign;
            break;
        case UNPACK_INFINITY:
            dst[1] = 0;
            dst[0] = DOUBLE_INFINITY_HI;
            dst[0] |= res_sign;
            break;
        case UNPACK_NAN:
            dst[0] = DOUBLE_NAN_HI;
            dst[1] = DOUBLE_NAN_LO;
            status = SHCMDL_FP_STATUS_INVALID;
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
        if (exp_a - exp_b >= DOUBLE_STICKY_SHIFT) {
            exp_b = exp_a;
            // VC6 builds the originals of R04 and later only with these
            // stores in this order: in the other, 14 bytes differ. VC4.1
            // builds its originals from either.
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
                // A one shifted past STICKY_BIT moves back onto it.
                if ((mant_b[2] & SHIFTED_STICKY_BIT) != 0) {
                    mant_b[2] &= ~SHIFTED_STICKY_BIT;
                    mant_b[2] |= STICKY_BIT;
                }
                exp_b++;
            }
        }
        if (sign_a == sign_b) {
            add_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          3);
            if ((mant_a[0] & DOUBLE_CARRY_BIT) != 0) {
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

    status = SHCMDL_FP_STATUS_OK;
    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    classify_mul_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != UNPACK_FINITE) {
        switch (res_kind) {
        case UNPACK_ZERO:
            dst[1] = 0;
            dst[0] = 0;
            dst[0] |= res_sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = DOUBLE_INFINITY_HI;
            dst[1] = 0;
            dst[0] |= res_sign;
            break;
        case UNPACK_NAN:
            dst[0] = DOUBLE_NAN_HI;
            dst[1] = DOUBLE_NAN_LO;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        prod[3] = 0;
        prod[2] = 0;
        prod[1] = 0;
        prod[0] = 0;
        for (i = DOUBLE_BITS; i != 0; i--) {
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
        if (prod[3] != 0) {
            prod[2] |= 1;
        }
        exp_a = (short)(exp_a + (exp_b - (DOUBLE_BIAS - 1)));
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
    // VC4.1 builds R10's and R26's originals only with j declared first: in
    // the other order, 5 of 494 bytes differ.
#if SHC_VC4 && SHC_RELEASE < 5031
    short j;
    short i;
#else
    short i;
    short j;
#endif

    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    status = classify_div_operands(sign_a, kind_a, sign_b, kind_b, &res_kind,
                                   &res_sign);
    if (res_kind != UNPACK_FINITE) {
        switch (res_kind) {
        case UNPACK_ZERO:
            dst[0] = 0;
            dst[1] = 0;
            dst[0] |= res_sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = DOUBLE_INFINITY_HI;
            dst[0] |= res_sign;
            dst[1] = 0;
            break;
        case UNPACK_NAN:
            dst[0] = DOUBLE_NAN_HI;
            dst[1] = DOUBLE_NAN_LO;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        quot[2] = 0;
        quot[1] = 0;
        quot[0] = 0;
        for (i = DOUBLE_BITS + GUARD_ROUND_BITS; i != 0; i--) {
            quot[0] <<= 1;
            if ((quot[1] & (int)0x80000000U) != 0) {
                quot[0] |= 1;
            }
            quot[1] = (int)((unsigned int)quot[1] << 1);
            if (compare_multiword(mant_a, mant_b, 2) >= 0) {
                sub_multiword((unsigned int *)mant_a,
                              (const unsigned int *)mant_b, 2);
                quot[1]++;
            }
            mant_a[0] <<= 1;
            if ((mant_a[1] & (int)0x80000000U) != 0) {
                mant_a[0] |= 1;
            }
            mant_a[1] = (int)((unsigned int)mant_a[1] << 1);
        }
        for (i = GUARD_ROUND_BITS; i != 0; i--) {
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

short SHC_CDECL fold_sub_ldouble(const unsigned int *lhs,
                                 const unsigned int *rhs, unsigned int *dst)
{
    unsigned int neg_rhs[3];

    neg_rhs[0] = rhs[0] ^ 0x80000000U;
    neg_rhs[1] = rhs[1];
    neg_rhs[2] = rhs[2];
    return fold_add_ldouble(lhs, neg_rhs, dst);
}

short SHC_CDECL classify_div_operands(unsigned int sign_a, int kind_a,
                                      unsigned int sign_b, int kind_b,
                                      int *out_kind, unsigned int *out_sign)
{
    short status;

    status = SHCMDL_FP_STATUS_OK;
    *out_kind = g_div_operand_class[kind_a][kind_b];
    *out_sign = sign_a ^ sign_b;
    if (*out_kind == NONZERO_OVER_ZERO) {
        // VC6 builds the originals of R04 and later only with *out_kind
        // stored first: in the other order, 6 of 64 bytes differ. VC4.1
        // builds its originals from either.
        *out_kind = UNPACK_INFINITY;
        status = SHCMDL_FP_STATUS_DIV_ZERO;
    }
    return status;
}

short SHC_CDECL fold_add_ldouble(const unsigned int *lhs,
                                 const unsigned int *rhs, unsigned int *dst)
{
    int mant_a[4];
    int mant_b[4];
    unsigned int sign_a;
    unsigned int sign_b;
    unsigned int res_sign;
    int kind_a;
    int kind_b;
    int res_kind;
    short exp_a;
    short exp_b;
    // VC4.1 builds R10's and R26's originals only with exp_bi declared
    // first: in the other order, 4 of 924 bytes differ.
#if SHC_VC4 && SHC_RELEASE < 5031
    int exp_bi;
    int exp_ai;
#else
    int exp_ai;
    int exp_bi;
#endif
    short status;
    unsigned int tmp_u;
    int tmp_i;

    status = SHCMDL_FP_STATUS_OK;
    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    mant_a[3] = 0;
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    mant_b[3] = 0;
    exp_ai = exp_a;
    exp_bi = exp_b;
    classify_add_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != UNPACK_FINITE) {
        switch (res_kind) {
        case KIND_RHS:
            dst[0] = rhs[0];
            dst[1] = rhs[1];
            dst[2] = rhs[2];
            break;
        case KIND_LHS:
            dst[0] = lhs[0];
            dst[1] = lhs[1];
            dst[2] = lhs[2];
            break;
        case UNPACK_ZERO:
            dst[2] = 0;
            dst[1] = 0;
            dst[0] = 0;
            dst[0] = res_sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = LDOUBLE_INFINITY_HI;
            dst[2] = 0;
            dst[1] = 0;
            dst[0] = res_sign | LDOUBLE_INFINITY_HI;
            break;
        case UNPACK_NAN:
            dst[0] = LDOUBLE_NAN_HI;
            dst[1] = LDOUBLE_NAN_MID;
            dst[2] = LDOUBLE_NAN_LO;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        // The code below aligns and adds a long double's significand in
        // mant_*[1] and mant_*[2]. But unpack_double wrote a double's
        // significand to mant_*[0] and mant_*[1], and left mant_*[2] as the
        // stack held it.
        if (exp_ai < exp_bi) {
            tmp_u = sign_a;
            sign_a = sign_b;
            sign_b = tmp_u;
            tmp_i = exp_ai;
            exp_ai = exp_bi;
            exp_bi = tmp_i;
            tmp_i = mant_a[1];
            mant_a[1] = mant_b[1];
            mant_b[1] = tmp_i;
            tmp_i = mant_a[2];
            mant_a[2] = mant_b[2];
            mant_b[2] = tmp_i;
        }
        if (exp_ai - exp_bi >= LDOUBLE_STICKY_SHIFT) {
            // VC6 builds the originals of R04 and later only with these
            // stores in this order: in the other, 14 bytes differ. VC4.1
            // builds its originals from either.
            mant_b[2] = 0;
            mant_b[1] = 0;
            mant_b[3] = STICKY_BIT;
        } else {
            while (exp_ai > exp_bi) {
                mant_b[3] >>= 1;
                if ((mant_b[2] & 1) != 0) {
                    mant_b[3] |= (int)0x80000000U;
                } else {
                    mant_b[3] &= 0x7fffffff;
                }
                mant_b[2] >>= 1;
                if ((mant_b[1] & 1) != 0) {
                    mant_b[2] |= (int)0x80000000U;
                } else {
                    mant_b[2] &= 0x7fffffff;
                }
                mant_b[1] >>= 1;
                mant_b[1] &= 0x7fffffff;
                // A one shifted past STICKY_BIT moves back onto it.
                if ((mant_b[3] & SHIFTED_STICKY_BIT) != 0) {
                    mant_b[3] &= ~SHIFTED_STICKY_BIT;
                    mant_b[3] |= STICKY_BIT;
                }
                exp_bi++;
            }
        }
        if (sign_a == sign_b) {
            add_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          4);
            if ((mant_a[0] & 1) != 0) {
                mant_a[3] >>= 1;
                if ((mant_a[2] & 1) != 0) {
                    mant_a[3] |= (int)0x80000000U;
                } else {
                    mant_a[3] &= 0x7fffffff;
                }
                mant_a[2] >>= 1;
                if ((mant_a[1] & 1) != 0) {
                    mant_a[2] |= (int)0x80000000U;
                } else {
                    mant_a[2] &= 0x7fffffff;
                }
                mant_a[1] >>= 1;
                mant_a[1] |= (int)0x80000000U;
                mant_a[0] >>= 1;
                // A one shifted past STICKY_BIT moves back onto it.
                if ((mant_a[3] & SHIFTED_STICKY_BIT) != 0) {
                    mant_a[3] &= ~SHIFTED_STICKY_BIT;
                    mant_a[3] |= STICKY_BIT;
                }
                exp_ai++;
            }
        } else {
            sub_multiword((unsigned int *)mant_a, (const unsigned int *)mant_b,
                          4);
            if (mant_a[0] < 0) {
                sign_a = sign_b;
                negate_multiword(mant_a, 4);
            }
        }
        if (mant_a[1] != 0 || mant_a[2] != 0 || mant_a[3] != 0) {
            while ((mant_a[1] & (int)0x80000000U) == 0) {
                mant_a[1] <<= 1;
                if ((mant_a[2] & (int)0x80000000U) != 0) {
                    mant_a[1] |= 1;
                }
                mant_a[2] <<= 1;
                if ((mant_a[3] & (int)0x80000000U) != 0) {
                    mant_a[2] |= 1;
                }
                mant_a[3] <<= 1;
                exp_ai--;
            }
        }
        // No exponent here reaches 0x7fff, so this infinity is never
        // written.
        if (exp_ai >= LDOUBLE_EXP_MAX) {
            dst[0] = LDOUBLE_INFINITY_HI;
            dst[2] = 0;
            dst[1] = 0;
            dst[0] = sign_a | LDOUBLE_INFINITY_HI;
            status = SHCMDL_FP_STATUS_OVERFLOW;
        } else {
            // pack_round_double packs a double from what the sum left. It
            // shifts mant_a left until bit 20 of mant_a[0] is set. That never
            // happens for a nonzero mant_a whose set bits all lie above that
            // bit.
            exp_a = (short)exp_ai;
            status = pack_round_double(sign_a, exp_a, mant_a, dst);
        }
    }
    return status;
}

void SHC_CDECL classify_add_operands(unsigned int sign_a, int kind_a,
                                     unsigned int sign_b, int kind_b,
                                     int *out_kind, unsigned int *out_sign)
{
    int kind;
    short *row = g_add_operand_class[kind_a];

    *out_sign = 0;
    kind = row[kind_b];
    *out_kind = kind;
    // VC6 builds the originals of R04 and later only from the if and the
    // exclusive or below: from a conditional expression and sign_a !=
    // sign_b, it has 112 bytes for 116. VC4.1 builds its originals from
    // either.
    switch (kind) {
    case UNPACK_ZERO:
        *out_sign = sign_a & sign_b;
        return;
    case UNPACK_INFINITY:
        if (kind_a == UNPACK_INFINITY) {
            *out_sign = sign_a;
        } else {
            *out_sign = sign_b;
        }
        return;
    case INF_PLUS_INF:
        if ((sign_a ^ sign_b) != 0) {
            *out_kind = UNPACK_NAN;
        } else {
            *out_kind = UNPACK_INFINITY;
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
    *out_sign = sign_a ^ sign_b;
}

short SHC_CDECL fold_mul_ldouble(const unsigned int *lhs,
                                 const unsigned int *rhs, unsigned int *dst)
{
    int acc[4];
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
    int exp_ai;
    int exp_bi;
    short status;
    short i;
    short j;
    int prev;

    status = SHCMDL_FP_STATUS_OK;
    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    exp_ai = exp_a;
    exp_bi = exp_b;
    classify_mul_operands(sign_a, kind_a, sign_b, kind_b, &res_kind, &res_sign);
    if (res_kind != UNPACK_FINITE) {
        switch (res_kind) {
        case UNPACK_ZERO:
            dst[2] = 0;
            dst[1] = 0;
            dst[0] = 0;
            dst[0] = res_sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = LDOUBLE_INFINITY_HI;
            dst[2] = 0;
            dst[1] = 0;
            dst[0] = res_sign | LDOUBLE_INFINITY_HI;
            break;
        case UNPACK_NAN:
            dst[0] = LDOUBLE_NAN_HI;
            dst[1] = LDOUBLE_NAN_MID;
            dst[2] = LDOUBLE_NAN_LO;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        acc[3] = 0;
        acc[2] = 0;
        acc[1] = 0;
        acc[0] = 0;
        for (i = LDOUBLE_BITS; i != 0; i--) {
            if ((mant_a[2] & 1) != 0) {
                add_multiword((unsigned int *)acc, (const unsigned int *)mant_b,
                              3);
            }
            for (j = 3; j != 0; j--) {
                prev = j - 1;
                acc[j] >>= 1;
                if ((acc[prev] & 1) != 0) {
                    acc[j] |= (int)0x80000000U;
                } else {
                    acc[j] &= 0x7fffffff;
                }
            }
            acc[0] >>= 1;
            // Any one below STICKY_BIT sets it. Only bit 28 is cleared,
            // so a one below bit 28 stays beside STICKY_BIT.
            if ((acc[3] & (STICKY_BIT - 1)) != 0) {
                acc[3] &= ~SHIFTED_STICKY_BIT;
                acc[3] |= STICKY_BIT;
            }
            mant_a[2] >>= 1;
            if ((mant_a[1] & 1) != 0) {
                mant_a[2] |= (int)0x80000000U;
            } else {
                mant_a[2] &= 0x7fffffff;
            }
            mant_a[1] >>= 1;
            mant_a[1] &= 0x7fffffff;
        }
        exp_ai = exp_ai + exp_bi - (LDOUBLE_BIAS - 1);
        if (acc[1] != 0 || acc[2] != 0 || acc[3] != 0) {
            while ((acc[1] & (int)0x80000000U) == 0) {
                acc[1] <<= 1;
                if ((acc[2] & (int)0x80000000U) != 0) {
                    acc[1] |= 1;
                }
                acc[2] <<= 1;
                if ((acc[3] & (int)0x80000000U) != 0) {
                    acc[2] |= 1;
                }
                acc[3] <<= 1;
                exp_ai--;
            }
        }
        if (exp_ai >= LDOUBLE_EXP_MAX) {
            dst[0] = LDOUBLE_INFINITY_HI;
            dst[2] = 0;
            dst[1] = 0;
            dst[0] = res_sign | LDOUBLE_INFINITY_HI;
            status = SHCMDL_FP_STATUS_OVERFLOW;
        } else {
            exp_a = (short)exp_ai;
            status = pack_round_double(res_sign, exp_a, acc, dst);
        }
    }
    return status;
}

short SHC_CDECL fold_div_ldouble(const unsigned int *lhs,
                                 const unsigned int *rhs, unsigned int *dst)
{
    int quot[4];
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
    int exp_ai;
    int exp_bi;
    short status;
    short j;
    short i;
    int prev;

    unpack_double(lhs, &sign_a, &exp_a, (unsigned int *)mant_a, &kind_a);
    unpack_double(rhs, &sign_b, &exp_b, (unsigned int *)mant_b, &kind_b);
    exp_ai = exp_a;
    exp_bi = exp_b;
    status = classify_div_operands(sign_a, kind_a, sign_b, kind_b, &res_kind,
                                   &res_sign);
    if (res_kind != UNPACK_FINITE) {
        switch (res_kind) {
        case UNPACK_ZERO:
            dst[2] = 0;
            dst[1] = 0;
            dst[0] = 0;
            dst[0] = res_sign;
            break;
        case UNPACK_INFINITY:
            dst[0] = LDOUBLE_INFINITY_HI;
            dst[2] = 0;
            dst[1] = 0;
            dst[0] = res_sign | LDOUBLE_INFINITY_HI;
            break;
        case UNPACK_NAN:
            dst[0] = LDOUBLE_NAN_HI;
            dst[1] = LDOUBLE_NAN_MID;
            dst[2] = LDOUBLE_NAN_LO;
            status = SHCMDL_FP_STATUS_INVALID;
            break;
        }
    } else {
        quot[3] = 0;
        quot[2] = 0;
        quot[1] = 0;
        quot[0] = 0;
        for (i = LDOUBLE_BITS + GUARD_ROUND_BITS; i != 0; i--) {
            quot[0] <<= 1;
            if ((quot[1] & (int)0x80000000U) != 0) {
                quot[0] |= 1;
            }
            quot[1] <<= 1;
            if ((quot[2] & (int)0x80000000U) != 0) {
                quot[1] |= 1;
            }
            quot[2] <<= 1;
            if (compare_multiword(mant_a, mant_b, 3) >= 0) {
                sub_multiword((unsigned int *)mant_a,
                              (const unsigned int *)mant_b, 3);
                quot[2]++;
            }
            mant_a[0] <<= 1;
            if ((mant_a[1] & (int)0x80000000U) != 0) {
                mant_a[0] |= 1;
            }
            mant_a[1] <<= 1;
            if ((mant_a[2] & (int)0x80000000U) != 0) {
                mant_a[1] |= 1;
            }
            mant_a[2] <<= 1;
        }
        for (i = GUARD_ROUND_BITS; i != 0; i--) {
            for (j = 3; j != 0; j--) {
                prev = j - 1;
                quot[j] >>= 1;
                if ((quot[prev] & 1) != 0) {
                    quot[j] |= (int)0x80000000U;
                } else {
                    quot[j] &= 0x7fffffff;
                }
            }
            quot[0] >>= 1;
        }
        // A nonzero remainder sets STICKY_BIT.
        if (mant_a[2] != 0 || mant_a[1] != 0 || mant_a[0] != 0) {
            quot[3] |= STICKY_BIT;
        }
        exp_ai = exp_ai - exp_bi + LDOUBLE_BIAS;
        if (quot[1] != 0 || quot[2] != 0 || quot[3] != 0) {
            while ((quot[1] & (int)0x80000000U) == 0) {
                quot[1] <<= 1;
                if ((quot[2] & (int)0x80000000U) != 0) {
                    quot[1] |= 1;
                }
                quot[2] <<= 1;
                if ((quot[3] & (int)0x80000000U) != 0) {
                    quot[2] |= 1;
                }
                quot[3] <<= 1;
                exp_ai--;
            }
        }
        if (exp_ai >= LDOUBLE_EXP_MAX) {
            dst[0] = LDOUBLE_INFINITY_HI;
            dst[2] = 0;
            dst[1] = 0;
            dst[0] = res_sign | LDOUBLE_INFINITY_HI;
            status = SHCMDL_FP_STATUS_OVERFLOW;
        } else {
            exp_a = (short)exp_ai;
            status = pack_round_double(res_sign, exp_a, quot, dst);
        }
    }
    return status;
}
