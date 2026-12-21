// The folds of floating comparisons, and the comparisons of two constants
// that they share.
#include "shcmdl_fp.h"

short SHC_CDECL fold_float_eq(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    if (compare_float_constants(lhs, rhs) == SHCMDL_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
    }
    return 0;
}

short SHC_CDECL fold_float_ne(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    if (compare_float_constants(lhs, rhs) != SHCMDL_FP_CMP_EQUAL) {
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

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_float_constants(lhs, rhs);
    if (cmp == SHCMDL_FP_CMP_LESS) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_float_le(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    short status;
    short cmp;

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_float_constants(lhs, rhs);
    if (cmp <= SHCMDL_FP_CMP_EQUAL && cmp != SHCMDL_FP_CMP_NAN) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_float_gt(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    short status;
    short cmp;

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_float_constants(lhs, rhs);
    if (cmp == SHCMDL_FP_CMP_GREATER) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_float_ge(const unsigned int *lhs, const unsigned int *rhs,
                              int *dst)
{
    short status;
    short cmp;

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_float_constants(lhs, rhs);
    if (cmp >= SHCMDL_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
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
    if (((a & SINGLE_EXP_MASK) == SINGLE_EXP_MASK &&
         (a & SINGLE_FRAC_MASK) != 0) ||
        ((b & SINGLE_EXP_MASK) == SINGLE_EXP_MASK &&
         (b & SINGLE_FRAC_MASK) != 0)) {
        result = SHCMDL_FP_CMP_NAN;
    } else {
        // Since compare_multiword ranks -0 below +0, clear the sign on zero.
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
    if (compare_double_constants(lhs, rhs) == SHCMDL_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
    }
    return 0;
}

short SHC_CDECL fold_double_ne(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    if (compare_double_constants(lhs, rhs) != SHCMDL_FP_CMP_EQUAL) {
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

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_double_constants(lhs, rhs);
    if (cmp == SHCMDL_FP_CMP_LESS) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_double_le(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    short status;
    short cmp;

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_double_constants(lhs, rhs);
    if (cmp <= SHCMDL_FP_CMP_EQUAL && cmp != SHCMDL_FP_CMP_NAN) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_double_gt(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    short status;
    short cmp;

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_double_constants(lhs, rhs);
    if (cmp == SHCMDL_FP_CMP_GREATER) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_double_ge(const unsigned int *lhs, const unsigned int *rhs,
                               int *dst)
{
    short status;
    short cmp;

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_double_constants(lhs, rhs);
    if (cmp >= SHCMDL_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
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
    if (((a[0] & DOUBLE_EXP_MASK) == DOUBLE_EXP_MASK &&
         ((a[0] & DOUBLE_FRAC_MASK) != 0 || a[1] != 0)) ||
        ((b[0] & DOUBLE_EXP_MASK) == DOUBLE_EXP_MASK &&
         ((b[0] & DOUBLE_FRAC_MASK) != 0 || b[1] != 0))) {
        result = SHCMDL_FP_CMP_NAN;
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

short SHC_CDECL fold_long_double_eq(const unsigned int *lhs,
                                    const unsigned int *rhs, int *dst)
{
    if (compare_long_double_constants(lhs, rhs) == SHCMDL_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
    }
    return 0;
}

short SHC_CDECL fold_long_double_ne(const unsigned int *lhs,
                                    const unsigned int *rhs, int *dst)
{
    if (compare_long_double_constants(lhs, rhs) != SHCMDL_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
    }
    return 0;
}

short SHC_CDECL fold_long_double_lt(const unsigned int *lhs,
                                    const unsigned int *rhs, int *dst)
{
    short status;
    short cmp;

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_long_double_constants(lhs, rhs);
    if (cmp == SHCMDL_FP_CMP_LESS) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_long_double_le(const unsigned int *lhs,
                                    const unsigned int *rhs, int *dst)
{
    short status;
    short cmp;

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_long_double_constants(lhs, rhs);
    if (cmp <= SHCMDL_FP_CMP_EQUAL && cmp != SHCMDL_FP_CMP_NAN) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_long_double_gt(const unsigned int *lhs,
                                    const unsigned int *rhs, int *dst)
{
    short status;
    short cmp;

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_long_double_constants(lhs, rhs);
    if (cmp == SHCMDL_FP_CMP_GREATER) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL fold_long_double_ge(const unsigned int *lhs,
                                    const unsigned int *rhs, int *dst)
{
    short status;
    short cmp;

    status = SHCMDL_FP_STATUS_OK;
    cmp = compare_long_double_constants(lhs, rhs);
    if (cmp >= SHCMDL_FP_CMP_EQUAL) {
        *dst = 1;
    } else {
        *dst = 0;
        if (cmp == SHCMDL_FP_CMP_NAN) {
            status = SHCMDL_FP_STATUS_INVALID;
        }
    }
    return status;
}

short SHC_CDECL compare_long_double_constants(const unsigned int *lhs,
                                              const unsigned int *rhs)
{
    short result;
    // The unpacker writes no mant_*[2], which pack_round_double reads to
    // round. The packer also leaves packed_*[2], the third word that
    // compare_multiword compares. The original reads what the stack held in
    // these words.
    unsigned int mant_lhs[4] SHCMDL_NATIVE_INIT({0});
    unsigned int mant_rhs[4] SHCMDL_NATIVE_INIT({0});
    unsigned int packed_lhs[3] SHCMDL_NATIVE_INIT({0});
    unsigned int packed_rhs[3] SHCMDL_NATIVE_INIT({0});
    unsigned int sign_lhs;
    unsigned int sign_rhs;
    int kind_lhs;
    int kind_rhs;
    short exp_lhs;
    short exp_rhs;

    unpack_double(lhs, &sign_lhs, &exp_lhs, mant_lhs, &kind_lhs);
    mant_lhs[3] = 0;
    unpack_double(rhs, &sign_rhs, &exp_rhs, mant_rhs, &kind_rhs);
    mant_rhs[3] = 0;
    if (kind_lhs == UNPACK_NAN || kind_rhs == UNPACK_NAN) {
        result = SHCMDL_FP_CMP_NAN;
    } else if (kind_lhs == UNPACK_ZERO && kind_rhs == UNPACK_ZERO) {
        result = SHCMDL_FP_CMP_EQUAL;
    } else if (kind_lhs == UNPACK_INFINITY || kind_rhs == UNPACK_INFINITY) {
        if (kind_lhs == UNPACK_INFINITY && kind_rhs == UNPACK_INFINITY) {
            if (sign_lhs == sign_rhs) {
                result = SHCMDL_FP_CMP_EQUAL;
            } else if (sign_lhs == 0) {
                result = SHCMDL_FP_CMP_GREATER;
            } else {
                result = SHCMDL_FP_CMP_LESS;
            }
        } else if ((kind_lhs == UNPACK_INFINITY && sign_lhs == 0) ||
                   (kind_rhs == UNPACK_INFINITY && (int)sign_rhs < 0)) {
            result = SHCMDL_FP_CMP_GREATER;
        } else {
            result = SHCMDL_FP_CMP_LESS;
        }
    } else {
        pack_round_double(sign_lhs, exp_lhs, (int *)mant_lhs, packed_lhs);
        pack_round_double(sign_rhs, exp_rhs, (int *)mant_rhs, packed_rhs);
        result =
            (short)(compare_multiword((int *)packed_lhs, (int *)packed_rhs, 3) +
                    1);
    }
    return result;
}
