// The folds of int and unsigned operators and comparisons, each from its
// operands' values to the result's. Two's-complement values wrap.
#include "shcgen_fold.h"

// Store the truth value of cond in *dst and return 0. VC4.1 builds the
// originals only with a branch. With *(dst) = (cond), fold_int_eq has 29 bytes,
// not 38. VC6 builds either.
#define RETURN_TRUTH(dst, cond)                                                \
    if (cond) {                                                                \
        *(dst) = 1;                                                            \
    } else {                                                                   \
        *(dst) = 0;                                                            \
    }                                                                          \
    return 0

short SHC_CDECL fold_int_add(const int *lhs, const int *rhs, int *dst)
{
    *dst = (int)((unsigned int)*lhs + (unsigned int)*rhs);
    return 0;
}

short SHC_CDECL fold_int_sub(const int *lhs, const int *rhs, int *dst)
{
    *dst = (int)((unsigned int)*lhs - (unsigned int)*rhs);
    return 0;
}

short SHC_CDECL fold_int_mul(const int *lhs, const int *rhs, int *dst)
{
    *dst = (int)((unsigned int)*lhs * (unsigned int)*rhs);
    return 0;
}

short SHC_CDECL fold_int_div(const int *lhs, const int *rhs, int *dst)
{
    if (*rhs == 0) {
        *dst = 0;
        return SHCGEN_FP_STATUS_INT_DIV_ZERO;
    }
    *dst = *lhs / *rhs;
    return 0;
}

// The originals compute a remainder from the quotient. With %, VC4.1's
// function has 34 bytes, not 44. In VC6's, 38 of its 44 differ. The unsigned
// fold computes its remainder the same way.
short SHC_CDECL fold_int_mod(const int *lhs, const int *rhs, int *dst)
{
    short status;
    int divisor;

    divisor = *rhs;
    if (divisor == 0) {
        status = SHCGEN_FP_STATUS_INT_DIV_ZERO;
    } else {
        *dst = *lhs - (*lhs / divisor) * divisor;
        status = 0;
    }
    return status;
}

short SHC_CDECL fold_int_neg(const int *src, int *dst)
{
    *dst = (int)(0U - (unsigned int)*src);
    return 0;
}

short SHC_CDECL fold_int_not(const int *src, int *dst)
{
    RETURN_TRUTH(dst, *src == 0);
}

short SHC_CDECL fold_int_cmpl(const int *src, int *dst)
{
    *dst = ~(*src);
    return 0;
}

short SHC_CDECL fold_int_eq(const int *lhs, const int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs == *rhs);
}

short SHC_CDECL fold_int_ne(const int *lhs, const int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs != *rhs);
}

short SHC_CDECL fold_int_lt(const int *lhs, const int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs < *rhs);
}

short SHC_CDECL fold_int_le(const int *lhs, const int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs <= *rhs);
}

short SHC_CDECL fold_int_gt(const int *lhs, const int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs > *rhs);
}

short SHC_CDECL fold_ge_signed(const int *lhs, const int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs >= *rhs);
}

short SHC_CDECL fold_or_signed(const int *lhs, const int *rhs, int *dst)
{
    *dst = *lhs | *rhs;
    return 0;
}

short SHC_CDECL fold_xor_signed(const int *lhs, const int *rhs, int *dst)
{
    *dst = *lhs ^ *rhs;
    return 0;
}

short SHC_CDECL fold_and_signed(const int *lhs, const int *rhs, int *dst)
{
    *dst = *lhs & *rhs;
    return 0;
}

short SHC_CDECL fold_shr_signed(const int *lhs, const int *rhs, int *dst)
{
    int shift;

    shift = *rhs;
    if ((unsigned int)shift >= 32U) {
        // The originals test the sign by its bit. With *lhs < 0, VC4.1's
        // function has 80 bytes, not 81. In VC6's, 66 of its 79 differ.
        if (((unsigned int)*lhs & 0x80000000U) != 0U) {
            *dst = -1;
        } else {
            *dst = 0;
        }
        return 0;
    }
    // This never runs: the test above takes a negative count too.
    if (shift < 0) {
        *dst = (int)((unsigned int)*lhs << -shift);
        return 0;
    }
    *dst = *lhs >> shift;
    return 0;
}

short SHC_CDECL fold_shl_signed(const int *lhs, const int *rhs, int *dst)
{
    int shift;

    shift = *rhs;
    if ((unsigned int)shift >= 32U) {
        *dst = 0;
        return 0;
    }
    // This never runs: the test above takes a negative count too.
    if (shift < 0) {
        *dst = *lhs >> -shift;
        return 0;
    }
    *dst = (int)((unsigned int)*lhs << shift);
    return 0;
}

short SHC_CDECL fold_add_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs + *rhs;
    return 0;
}

short SHC_CDECL fold_sub_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs - *rhs;
    return 0;
}

short SHC_CDECL fold_mul_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs * *rhs;
    return 0;
}

short SHC_CDECL fold_div_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    if (*rhs == 0U) {
        *dst = 0U;
        return SHCGEN_FP_STATUS_INT_DIV_ZERO;
    }
    *dst = *lhs / *rhs;
    return 0;
}

short SHC_CDECL fold_mod_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    short status;
    unsigned int divisor;

    divisor = *rhs;
    if (divisor == 0U) {
        status = SHCGEN_FP_STATUS_INT_DIV_ZERO;
    } else {
        *dst = *lhs - (*lhs / divisor) * divisor;
        status = 0;
    }
    return status;
}

short SHC_CDECL fold_neg_unsigned(const unsigned int *src, unsigned int *dst)
{
    *dst = 0U - *src;
    return 0;
}

short SHC_CDECL fold_lnot_unsigned(const unsigned int *src, unsigned int *dst)
{
    RETURN_TRUTH(dst, *src == 0);
}

short SHC_CDECL fold_bnot_unsigned(const unsigned int *src, unsigned int *dst)
{
    *dst = ~(*src);
    return 0;
}

short SHC_CDECL fold_eq_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs == *rhs);
}

short SHC_CDECL fold_ne_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs != *rhs);
}

short SHC_CDECL fold_lt_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs < *rhs);
}

short SHC_CDECL fold_le_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs <= *rhs);
}

short SHC_CDECL fold_gt_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs > *rhs);
}

short SHC_CDECL fold_ge_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
    RETURN_TRUTH(dst, *lhs >= *rhs);
}

short SHC_CDECL fold_or_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs | *rhs;
    return 0;
}

short SHC_CDECL fold_xor_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs ^ *rhs;
    return 0;
}

short SHC_CDECL fold_and_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs & *rhs;
    return 0;
}

short SHC_CDECL fold_shr_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    unsigned int shift;

    shift = *rhs;
    if (shift >= 32U) {
        *dst = 0U;
        return 0;
    }
    *dst = *lhs >> shift;
    return 0;
}

short SHC_CDECL fold_shl_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    unsigned int shift;

    shift = *rhs;
    if (shift >= 32U) {
        *dst = 0U;
        return 0;
    }
    *dst = *lhs << shift;
    return 0;
}
