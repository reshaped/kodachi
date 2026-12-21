// Unpack a double, round an unpacked mantissa, and add, subtract, compare
// and negate numbers of several words.
#include "shcfrt_fp.h"

short SHC_CDECL unpack_double(const unsigned int *src, unsigned int *out_sign,
                              short *out_exp, unsigned int *out_mant,
                              int *out_kind)
{
    unsigned int exp_bits;

    out_mant[0] = src[0];
    *out_sign = out_mant[0];
    // Both spellings take the exponent's 11 bits. VC4.1, R10 to R03, builds
    // the original only by masking the word before the shift: from the shift
    // first, it masks SI with 0x7ff, one byte short. VC6, R04 to R13, builds
    // the original only by shifting first: from the mask first, it masks with
    // 0x7ff00000 and shifts unsigned, and 26 bytes differ.
#if SHC_VC6
    exp_bits = *out_sign;
#else
    exp_bits = *out_sign & 0x7ff00000U;
#endif
    out_mant[1] = src[1];
    *out_sign &= 0x80000000U;
#if SHC_VC6
    *out_exp = (short)(((int)exp_bits >> 20) & 0x7ff);
#else
    *out_exp = (short)(exp_bits >> 20);
#endif
    out_mant[0] &= 0x000fffffU;
    if (*out_exp == 0 && out_mant[0] == 0 && out_mant[1] == 0) {
        *out_kind = SHCFRT_FP_KIND_ZERO;
        return 0;
    }
    if (*out_exp == 0x7ff && out_mant[0] == 0 && out_mant[1] == 0) {
        *out_kind = SHCFRT_FP_KIND_INF;
        return 0;
    }
    if (*out_exp == 0x7ff && (out_mant[0] != 0 || out_mant[1] != 0)) {
        *out_kind = SHCFRT_FP_KIND_NAN;
        return 0;
    }
    *out_kind = SHCFRT_FP_KIND_FINITE;
    if (*out_exp != 0) {
        out_mant[0] |= 0x00100000U;
#if SHC_RELEASE >= 5026
    } else if (g_installed_cmn_info->cpu == SHCFRT_CPU_SH4 &&
               (g_installed_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) !=
                   0) {
        *out_kind = SHCFRT_FP_KIND_ZERO;
        out_mant[0] = 0;
        out_mant[1] = 0;
#endif
    } else {
        (*out_exp)++;
        while ((out_mant[0] & 0x00100000U) == 0) {
            out_mant[0] <<= 1;
            if ((out_mant[1] & 0x80000000U) != 0) {
                out_mant[0] |= 1U;
            }
            out_mant[1] <<= 1;
            (*out_exp)--;
        }
    }
    return 0;
}

void SHC_CDECL round_float_mantissa(short *exp, int *mant)
{
    if ((g_installed_cmn_info->fpu_flags & SHC_FPU_ROUND_TO_ZERO) == 0) {
        if ((mant[1] & (int)0x80000000U) != 0) {
            if ((mant[1] & 0x7fffffff) != 0 || (mant[0] & 1) != 0) {
                mant[0]++;
                if ((mant[0] & 0x01000000) != 0) {
                    mant[0] >>= 1;
                    (*exp)++;
                }
            }
        }
    }
}

void SHC_CDECL round_double_mantissa(short *exp, int *mant)
{
#if SHC_RELEASE >= 5026
    if (g_installed_cmn_info->cpu != SHCFRT_CPU_SH4 ||
        (g_installed_cmn_info->fpu_flags & SHC_FPU_ROUND_TO_ZERO) == 0)
#endif
    {
        if ((mant[2] & (int)0x80000000U) != 0) {
            if ((mant[2] & 0x7fffffff) != 0 || (mant[1] & 1) != 0) {
                if (mant[1] == -1) {
                    mant[0]++;
                }
                mant[1] = (int)((unsigned int)mant[1] + 1U);
                if ((mant[0] & 0x00200000) != 0) {
                    mant[0] >>= 1;
                    (*exp)++;
                }
            }
        }
    }
}

void SHC_CDECL add_multiword(unsigned int *dst, const unsigned int *src,
                             int count)
{
    int i;
    unsigned int carry;
    unsigned int old_val;

    carry = 0;
    for (i = count - 1; i >= 0; i--) {
        if (src[i] != 0 || carry != 0) {
            old_val = dst[i];
            dst[i] = dst[i] + src[i] + carry;
            // A sum at or below old_val carried. It equals old_val only when
            // carry and src[i] sum to 2^32.
            if (dst[i] <= old_val) {
                carry = 1;
            } else {
                carry = 0;
            }
        }
    }
}

void SHC_CDECL sub_multiword(unsigned int *dst, const unsigned int *src,
                             int nwords)
{
    unsigned int borrow;
    int i;
    unsigned int old;

    borrow = 0;
    for (i = nwords - 1; i >= 0; i--) {
        if (src[i] != 0 || borrow != 0) {
            old = dst[i];
            dst[i] = dst[i] - borrow - src[i];
            // A difference at or above old borrowed. It equals old only when
            // borrow and src[i] sum to 2^32.
            borrow = (dst[i] >= old) ? 1U : 0U;
        }
    }
}

short SHC_CDECL compare_multiword(int *a, int *b, int nwords)
{
    int negated;
    int saved_a[4];
    int saved_b[4];
    int i;
    int j;
    short cmp SHCFRT_NATIVE_INIT(0);
    int high_a;
#if SHC_RELEASE < 5101
    int high_b;
#endif

    negated = 0;
    if ((a[0] & 0x80000000U) != 0 && (b[0] & 0x80000000U) != 0) {
        for (i = nwords; i > 0; i--) {
            saved_a[i - 1] = a[i - 1];
        }
        for (i = nwords; i > 0; i--) {
            saved_b[i - 1] = b[i - 1];
        }
        a[0] &= 0x7fffffffU;
        b[0] &= 0x7fffffffU;
        negate_multiword((unsigned int *)a, nwords);
        negate_multiword((unsigned int *)b, nwords);
        negated = 1;
    }

    high_a = a[0];
    // Both arms compare the same top words. The originals through R32 build
    // only with b[0] in its own local: from b[0] itself, R26's has 274 bytes
    // for 278. From the local, 4 bytes differ in R01 and R03, and 3 in R04
    // and later.
#if SHC_RELEASE >= 5101
    if (high_a > b[0]) {
        cmp = 1;
    } else if (high_a < b[0]) {
        cmp = -1;
    } else if (high_a == b[0]) {
#else
    high_b = b[0];
    if (high_b < high_a) {
        cmp = 1;
    } else if (high_b > high_a) {
        cmp = -1;
    } else if (high_a == high_b) {
#endif
        cmp = 0;
        for (j = 1; j < nwords; j++) {
            if ((unsigned int)a[j] > (unsigned int)b[j]) {
                cmp = 1;
                break;
            } else if ((unsigned int)a[j] < (unsigned int)b[j]) {
                cmp = -1;
                break;
            }
        }
    }

    if (negated != 0) {
        for (i = nwords; i > 0; i--) {
            a[i - 1] = saved_a[i - 1];
        }
        for (i = nwords; i > 0; i--) {
            b[i - 1] = saved_b[i - 1];
        }
    }
    return cmp;
}

void SHC_CDECL negate_multiword(unsigned int *value, int nwords)
{
    int i;
    int borrow;
    unsigned int old;

    borrow = 0;
    for (i = nwords - 1; i >= 0; i--) {
        old = value[i];
        value[i] = 0U - ((unsigned int)borrow + value[i]);
        // A borrow passes to the next word when old or the incoming borrow
        // is nonzero. That holds exactly when old or the new value[i] has its
        // top bit set.
        if ((int)old < 0 || (int)value[i] < 0) {
            borrow = 1;
        } else {
            borrow = 0;
        }
    }
}
