// Fold the arithmetic, bitwise, shift and comparison operators on int and
// unsigned int constants.
#include "shcfrt_fp.h"

short SHC_CDECL fold_int_add(const int *lhs, const int *rhs, int *dst)
{
    *dst = (int)((unsigned int)*rhs + (unsigned int)*lhs);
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
        return SHCFRT_FP_STATUS_INT_DIV_ZERO;
    }
    *dst = *lhs / *rhs;
    return 0;
}

short SHC_CDECL fold_int_neg(const int *src, int *dst)
{
    *dst = (int)(0U - (unsigned int)*src);
    return 0;
}

// Through R03, the original folds each comparison by testing the operands
// and storing 1 or 0 on either side of a branch. From R04 on, it stores the
// comparison with SETcc and no branch. VC4.1 builds the branch only from an
// if: from the assigned comparison, it has 21 to 31 bytes where the original
// has 33 or 38. VC6 builds SETcc only from the assigned comparison: from the
// if, fold_int_not has 37 bytes for 22. Every comparison below, and
// fold_shr_signed's sign fill, is written both ways for that.
short SHC_CDECL fold_int_not(const int *src, int *dst)
{
#if SHC_VC6
    *dst = (*src == 0);
#else
    if (*src == 0) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_int_cmpl(const int *src, int *dst)
{
    *dst = ~(*src);
    return 0;
}

short SHC_CDECL fold_int_eq(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs == *rhs);
#else
    if (*lhs == *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_int_ne(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs != *rhs);
#else
    if (*lhs != *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_int_lt(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs < *rhs);
#else
    if (*lhs < *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_int_gt(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs > *rhs);
#else
    if (*lhs > *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_xor_signed(const int *lhs, const int *rhs, int *dst)
{
    *dst = *lhs ^ *rhs;
    return 0;
}

short SHC_CDECL fold_and_signed(const int *lhs, const int *rhs, int *dst)
{
    // VC4.1 builds R28's original only with *lhs on the left. With *rhs on
    // the left, it loads rhs's pointer first, where the original loads
    // lhs's.
#if SHC_VC4 && SHC_RELEASE == 5028
    *dst = *lhs & *rhs;
#else
    *dst = *rhs & *lhs;
#endif
    return 0;
}

short SHC_CDECL fold_shr_signed(const int *lhs, const int *rhs, int *dst)
{
    int shift;

    shift = *rhs;
    // A negative count is 32 or more as an unsigned int, so the test for a
    // negative count below never passes.
    if ((unsigned int)shift >= 32U) {
#if SHC_VC6
        *dst = ((unsigned int)*lhs & 0x80000000U) ? -1 : 0;
#else
        if (((unsigned int)(*lhs) & 0x80000000U) != 0U) {
            *dst = -1;
            return 0;
        }
        *dst = 0;
#endif
        return 0;
    }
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
        return SHCFRT_FP_STATUS_INT_DIV_ZERO;
    }
    *dst = *lhs / *rhs;
    return 0;
}

short SHC_CDECL fold_neg_unsigned(const unsigned int *src, unsigned int *dst)
{
    *dst = 0U - *src;
    return 0;
}

short SHC_CDECL fold_lnot_unsigned(const unsigned int *src, unsigned int *dst)
{
#if SHC_VC6
    *dst = (*src == 0U);
#else
    if (*src == 0U) {
        *dst = 1U;
        return 0;
    }
    *dst = 0U;
#endif
    return 0;
}

short SHC_CDECL fold_bnot_unsigned(const unsigned int *src, unsigned int *dst)
{
    *dst = ~(*src);
    return 0;
}

short SHC_CDECL fold_eq_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs == *rhs);
#else
    if (*lhs == *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_lt_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs < *rhs);
#else
    if (*lhs < *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_le_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs <= *rhs);
#else
    if (*lhs <= *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_gt_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs > *rhs);
#else
    if (*rhs < *lhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_ge_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs >= *rhs);
#else
    if (*lhs >= *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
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

short SHC_CDECL fold_int_mod(const int *lhs, const int *rhs, int *dst)
{
    short err;
    int d;

    d = *rhs;
    if (d == 0) {
        err = SHCFRT_FP_STATUS_INT_DIV_ZERO;
    } else {
        *dst = *lhs - (*lhs / d) * d;
        err = 0;
    }
    return err;
}

short SHC_CDECL fold_mod_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs, unsigned int *dst)
{
    short err;
    unsigned int d;

    d = *rhs;
    if (d == 0U) {
        err = SHCFRT_FP_STATUS_INT_DIV_ZERO;
    } else {
        *dst = *lhs - (*lhs / d) * d;
        err = 0;
    }
    return err;
}

short SHC_CDECL fold_int_le(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs <= *rhs);
#else
    if (*lhs <= *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_int_ge(const int *lhs, const int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs >= *rhs);
#else
    if (*lhs >= *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_or_signed(const int *lhs, const int *rhs, int *dst)
{
    *dst = *lhs | *rhs;
    return 0;
}

short SHC_CDECL fold_ne_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, int *dst)
{
#if SHC_VC6
    *dst = (*lhs != *rhs);
#else
    if (*lhs != *rhs) {
        *dst = 1;
        return 0;
    }
    *dst = 0;
#endif
    return 0;
}

short SHC_CDECL fold_or_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs, unsigned int *dst)
{
    *dst = *lhs | *rhs;
    return 0;
}
