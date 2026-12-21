// The folds of floating comparisons, and the comparisons of two constants
// that they share.
#include "shcgen_fold.h"

short SHC_CDECL fold_float_eq(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    if (compare_float_constants(lhs, rhs) == SHCGEN_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
    }
    return 0;
}

short SHC_CDECL fold_float_ne(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    if (compare_float_constants(lhs, rhs) != SHCGEN_FP_CMP_EQUAL) {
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
    if (cmp == SHCGEN_FP_CMP_LESS) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCGEN_FP_CMP_NAN) {
            status = SHCGEN_FP_STATUS_INVALID;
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
    if (cmp <= SHCGEN_FP_CMP_EQUAL && cmp != SHCGEN_FP_CMP_NAN) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCGEN_FP_CMP_NAN) {
            status = SHCGEN_FP_STATUS_INVALID;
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
    if (cmp == SHCGEN_FP_CMP_GREATER) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCGEN_FP_CMP_NAN) {
            status = SHCGEN_FP_STATUS_INVALID;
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
    if (cmp >= SHCGEN_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCGEN_FP_CMP_NAN) {
            status = SHCGEN_FP_STATUS_INVALID;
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
    if (SHCGEN_FLOAT_IS_NAN(a) || SHCGEN_FLOAT_IS_NAN(b)) {
        result = SHCGEN_FP_CMP_NAN;
    } else {
        // compare_multiword ranks -0 below +0, so a zero drops its sign.
        if ((a & SHCGEN_FP_LOW_BITS) == 0) {
            a &= SHCGEN_FP_LOW_BITS;
        }
        if ((b & SHCGEN_FP_LOW_BITS) == 0) {
            b &= SHCGEN_FP_LOW_BITS;
        }
        result = (short)(compare_multiword(&a, &b, 1) + 1);
    }
    return result;
}

short SHC_CDECL fold_double_eq(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    if (compare_double_constants(lhs, rhs) == SHCGEN_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
    }
    return 0;
}

short SHC_CDECL fold_double_ne(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    if (compare_double_constants(lhs, rhs) != SHCGEN_FP_CMP_EQUAL) {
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
    if (cmp == SHCGEN_FP_CMP_LESS) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCGEN_FP_CMP_NAN) {
            status = SHCGEN_FP_STATUS_INVALID;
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
    if (cmp <= SHCGEN_FP_CMP_EQUAL && cmp != SHCGEN_FP_CMP_NAN) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCGEN_FP_CMP_NAN) {
            status = SHCGEN_FP_STATUS_INVALID;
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
    if (cmp == SHCGEN_FP_CMP_GREATER) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCGEN_FP_CMP_NAN) {
            status = SHCGEN_FP_STATUS_INVALID;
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
    if (cmp >= SHCGEN_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCGEN_FP_CMP_NAN) {
            status = SHCGEN_FP_STATUS_INVALID;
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
    if (SHCGEN_DOUBLE_IS_NAN(a) || SHCGEN_DOUBLE_IS_NAN(b)) {
        result = SHCGEN_FP_CMP_NAN;
    } else {
        if ((a[0] & SHCGEN_FP_LOW_BITS) == 0 && a[1] == 0) {
            a[0] &= SHCGEN_FP_LOW_BITS;
        }
        if ((b[0] & SHCGEN_FP_LOW_BITS) == 0 && b[1] == 0) {
            b[0] &= SHCGEN_FP_LOW_BITS;
        }
        result = (short)(compare_multiword(a, b, 2) + 1);
    }
    return result;
}
