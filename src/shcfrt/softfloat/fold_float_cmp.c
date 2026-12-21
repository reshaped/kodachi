// Classify the operands of a floating constant fold, and fold the
// comparisons of floats and doubles.
#include "shcfrt_fp.h"

#define INF_PLUS_INF 4
#define NONZERO_OVER_ZERO 4

void SHC_CDECL classify_add_operands(unsigned int sign_a, int kind_a,
                                     unsigned int sign_b, int kind_b,
                                     int *out_kind, unsigned int *out_sign)
{
    *out_sign = 0;
    *out_kind = g_add_operand_class[kind_a][kind_b];
    switch (*out_kind) {
    case SHCFRT_FP_KIND_ZERO:
        *out_sign = sign_a & sign_b;
        break;
    case SHCFRT_FP_KIND_INF:
        if (kind_a == SHCFRT_FP_KIND_INF) {
            *out_sign = sign_a;
        } else {
            *out_sign = sign_b;
        }
        break;
    case INF_PLUS_INF:
        if ((sign_a ^ sign_b) != 0) {
            *out_kind = SHCFRT_FP_KIND_NAN;
        } else {
            *out_kind = SHCFRT_FP_KIND_INF;
            *out_sign = sign_a;
        }
        break;
    }
}

void SHC_CDECL classify_mul_operands(unsigned int sign_a, int kind_a,
                                     unsigned int sign_b, int kind_b,
                                     int *out_kind, unsigned int *out_sign)
{
    *out_kind = g_mul_operand_class[kind_a][kind_b];
    *out_sign = sign_a ^ sign_b;
}

short SHC_CDECL classify_div_operands(unsigned int sign_a, int kind_a,
                                      unsigned int sign_b, int kind_b,
                                      int *out_kind, unsigned int *out_sign)
{
    short status;

    status = 0;
    *out_kind = g_div_operand_class[kind_a][kind_b];
    *out_sign = sign_a ^ sign_b;
    if (*out_kind == NONZERO_OVER_ZERO) {
        *out_kind = SHCFRT_FP_KIND_INF;
        status = SHCFRT_FP_STATUS_DIV_ZERO;
    }
    return status;
}

short SHC_CDECL fold_float_eq(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    if (compare_float_constants(lhs, rhs) == SHCFRT_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
    }
    return 0;
}

short SHC_CDECL fold_float_ne(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    if (compare_float_constants(lhs, rhs) != SHCFRT_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
    }
    return 0;
}

short SHC_CDECL fold_float_lt(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    short status;
    short cmp;

    status = 0;
    cmp = compare_float_constants(lhs, rhs);
    if (cmp == SHCFRT_FP_CMP_LESS) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCFRT_FP_CMP_NAN) {
            status = SHCFRT_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_float_le(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    short status;
    short cmp;

    status = 0;
    cmp = compare_float_constants(lhs, rhs);
    if (cmp <= SHCFRT_FP_CMP_EQUAL && cmp != SHCFRT_FP_CMP_NAN) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCFRT_FP_CMP_NAN) {
            status = SHCFRT_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_float_gt(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    short status;
    short cmp;

    status = 0;
    cmp = compare_float_constants(lhs, rhs);
    if (cmp == SHCFRT_FP_CMP_GREATER) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCFRT_FP_CMP_NAN) {
            status = SHCFRT_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_float_ge(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    short status;
    short cmp;

    status = 0;
    cmp = compare_float_constants(lhs, rhs);
    if (cmp >= SHCFRT_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCFRT_FP_CMP_NAN) {
            status = SHCFRT_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL compare_float_constants(const unsigned int *lhs,
                                        const unsigned int *rhs)
{
    short result;
    unsigned int a;
    unsigned int b;

    a = *lhs;
    b = *rhs;
    if (((a & 0x7f800000U) == 0x7f800000U && (a & 0x007fffffU) != 0) ||
        ((b & 0x7f800000U) == 0x7f800000U && (b & 0x007fffffU) != 0)) {
        result = SHCFRT_FP_CMP_NAN;
    } else {
        if ((a & 0x7fffffffU) == 0) {
            a &= 0x7fffffffU;
        }
        if ((b & 0x7fffffffU) == 0) {
            b &= 0x7fffffffU;
        }
        result = (short)(compare_multiword((int *)&a, (int *)&b, 1) + 1);
    }
    return result;
}

short SHC_CDECL fold_double_eq(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    if (compare_double_constants(lhs, rhs) == SHCFRT_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
    }
    return 0;
}

short SHC_CDECL fold_double_ne(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    if (compare_double_constants(lhs, rhs) != SHCFRT_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
    }
    return 0;
}

short SHC_CDECL fold_double_lt(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    short status;
    short cmp;

    status = 0;
    cmp = compare_double_constants(lhs, rhs);
    if (cmp == SHCFRT_FP_CMP_LESS) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCFRT_FP_CMP_NAN) {
            status = SHCFRT_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_double_le(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    short status;
    short cmp;

    status = 0;
    cmp = compare_double_constants(lhs, rhs);
    if (cmp <= SHCFRT_FP_CMP_EQUAL && cmp != SHCFRT_FP_CMP_NAN) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCFRT_FP_CMP_NAN) {
            status = SHCFRT_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_double_gt(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    short status;
    short cmp;

    status = 0;
    cmp = compare_double_constants(lhs, rhs);
    if (cmp == SHCFRT_FP_CMP_GREATER) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCFRT_FP_CMP_NAN) {
            status = SHCFRT_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_double_ge(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    short status;
    short cmp;

    status = 0;
    cmp = compare_double_constants(lhs, rhs);
    if (cmp >= SHCFRT_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCFRT_FP_CMP_NAN) {
            status = SHCFRT_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL compare_double_constants(const unsigned int *lhs,
                                         const unsigned int *rhs)
{
    short result;
    unsigned int a[2];
    unsigned int b[2];

    a[0] = lhs[0];
    a[1] = lhs[1];
    b[0] = rhs[0];
    b[1] = rhs[1];
    if (((a[0] & 0x7ff00000U) == 0x7ff00000U &&
         ((a[0] & 0x000fffffU) != 0 || a[1] != 0)) ||
        ((b[0] & 0x7ff00000U) == 0x7ff00000U &&
         ((b[0] & 0x000fffffU) != 0 || b[1] != 0))) {
        result = SHCFRT_FP_CMP_NAN;
    } else {
        if ((a[0] & 0x7fffffffU) == 0 && a[1] == 0) {
            a[0] &= 0x7fffffffU;
        }
        if ((b[0] & 0x7fffffffU) == 0 && b[1] == 0) {
            b[0] &= 0x7fffffffU;
        }
        result = (short)(compare_multiword((int *)a, (int *)b, 2) + 1);
    }
    return result;
}
