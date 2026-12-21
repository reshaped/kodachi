// The soft float's core: the unpackers and packers that every float and
// double fold goes through, and the multiword arithmetic they share.
#include "shcmdl_fp.h"
#include "shcmdl_request.h"

short SHC_CDECL unpack_float(const unsigned int *src, unsigned int *out_sign,
                             short *out_exp, unsigned int *out_mant,
                             int *out_kind)
{
    unsigned int exp_bits;

    out_mant[0] = src[0];
    *out_sign = out_mant[0];
    exp_bits = *out_sign;
    *out_sign &= 0x80000000U;
    exp_bits &= SINGLE_EXP_MASK;
    // VC6 builds the originals of R04 and later only from a signed shift,
    // which gives SAR: the unsigned one gives SHR, 1 byte. VC4.1 builds its
    // originals from either.
    *out_exp = (short)((int)exp_bits >> SINGLE_EXP_SHIFT);
    out_mant[0] &= SINGLE_FRAC_MASK;
    if (*out_exp == 0 && out_mant[0] == 0) {
        *out_kind = UNPACK_ZERO;
        return 0;
    }
    if (*out_exp == SINGLE_EXP_MAX && out_mant[0] == 0) {
        *out_kind = UNPACK_INFINITY;
        return 0;
    }
    if (*out_exp == SINGLE_EXP_MAX && out_mant[0] != 0) {
        *out_kind = UNPACK_NAN;
        return 0;
    }
    *out_kind = UNPACK_FINITE;
    if (*out_exp != 0) {
        out_mant[0] |= SINGLE_LEADING_BIT;
    } else if ((g_installed_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) !=
               0) {
        *out_kind = UNPACK_ZERO;
        out_mant[0] = 0;
    } else {
        (*out_exp)++;
        while ((out_mant[0] & SINGLE_LEADING_BIT) == 0) {
            out_mant[0] <<= 1;
            (*out_exp)--;
        }
    }
    return 0;
}

short SHC_CDECL unpack_double(const unsigned int *src, unsigned int *out_sign,
                              short *out_exp, unsigned int *out_mant,
                              int *out_kind)
{
    // VC6 builds the originals of R04 and later only from the word shifted
    // as an int, then masked: from the word masked, then shifted unsigned, 26
    // bytes differ. VC4.1 builds its originals only from the second: from
    // the first, each is a byte short.
#if SHC_VC6
    int exp_bits;

    out_mant[0] = src[0];
    *out_sign = out_mant[0];
    exp_bits = (int)*out_sign;
    out_mant[1] = src[1];
    *out_sign &= 0x80000000U;
    *out_exp = (short)((exp_bits >> DOUBLE_EXP_SHIFT) & DOUBLE_EXP_MAX);
#else
    unsigned int exp_bits;

    out_mant[0] = src[0];
    *out_sign = out_mant[0];
    exp_bits = *out_sign & DOUBLE_EXP_MASK;
    out_mant[1] = src[1];
    *out_sign &= 0x80000000U;
    *out_exp = (short)(exp_bits >> DOUBLE_EXP_SHIFT);
#endif
    out_mant[0] &= DOUBLE_FRAC_MASK;
    if (*out_exp == 0 && out_mant[0] == 0 && out_mant[1] == 0) {
        *out_kind = UNPACK_ZERO;
        return 0;
    }
    if (*out_exp == DOUBLE_EXP_MAX && out_mant[0] == 0 && out_mant[1] == 0) {
        *out_kind = UNPACK_INFINITY;
        return 0;
    }
    if (*out_exp == DOUBLE_EXP_MAX && (out_mant[0] != 0 || out_mant[1] != 0)) {
        *out_kind = UNPACK_NAN;
        return 0;
    }
    *out_kind = UNPACK_FINITE;
    if (*out_exp != 0) {
        out_mant[0] |= DOUBLE_LEADING_BIT;
#if SHC_RELEASE >= 5026
    } else if (g_installed_cmn_info->cpu == SHCMDL_CPU_SH4 &&
               (g_installed_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) !=
                   0) {
        *out_kind = UNPACK_ZERO;
        out_mant[0] = 0;
        out_mant[1] = 0;
#endif
    } else {
        (*out_exp)++;
        while ((out_mant[0] & DOUBLE_LEADING_BIT) == 0) {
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
                if ((mant[0] & SINGLE_CARRY_BIT) != 0) {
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
    if (g_installed_cmn_info->cpu != SHCMDL_CPU_SH4 ||
        (g_installed_cmn_info->fpu_flags & SHC_FPU_ROUND_TO_ZERO) == 0)
#endif
    {
        if ((mant[2] & (int)0x80000000U) != 0) {
            if ((mant[2] & 0x7fffffff) != 0 || (mant[1] & 1) != 0) {
                if (mant[1] == -1) {
                    mant[0]++;
                }
                mant[1] = (int)((unsigned int)mant[1] + 1U);
                if ((mant[0] & DOUBLE_CARRY_BIT) != 0) {
                    mant[0] >>= 1;
                    (*exp)++;
                }
            }
        }
    }
}

short SHC_CDECL pack_round_float(unsigned int sign, short exp, int *mant,
                                 unsigned int *dst)
{
    short status;

    status = SHCMDL_FP_STATUS_OK;
    if (mant[0] == 0 && mant[1] == 0) {
        *dst = 0;
    } else {
        while ((mant[0] & SINGLE_LEADING_BIT) == 0) {
            mant[0] = (int)((unsigned int)mant[0] << 1);
            if ((mant[1] & (int)0x80000000U) != 0) {
                mant[0] |= 1;
            }
            mant[1] = (int)((unsigned int)mant[1] << 1);
            exp--;
        }
        if (exp <= 0) {
            if (exp < -SINGLE_BITS) {
                // VC6 builds the originals of R04 and later only with these
                // stores in this order: in the other, 7 bytes differ. VC4.1
                // builds its originals from either.
                exp = 0;
                mant[1] = 0;
                mant[0] = 0;
            } else {
                if ((mant[1] & BELOW_ROUND_MASK) != 0) {
                    mant[1] |= STICKY_BIT;
                }
                exp--;
                while (exp < 0) {
                    mant[1] >>= 1;
                    if ((mant[0] & 1) != 0) {
                        mant[1] |= (int)0x80000000U;
                    } else {
                        mant[1] &= 0x7fffffff;
                    }
                    exp++;
                    mant[0] >>= 1;
                    // A one shifted past STICKY_BIT moves back onto it.
                    if ((mant[1] & SHIFTED_STICKY_BIT) != 0) {
                        mant[1] &= ~SHIFTED_STICKY_BIT;
                        mant[1] |= STICKY_BIT;
                    }
                }
            }
        }
        round_float_mantissa(&exp, mant);
        if (exp >= SINGLE_EXP_MAX) {
            status = SHCMDL_FP_STATUS_OVERFLOW;
            mant[0] = 0;
            exp = SINGLE_EXP_MAX;
        } else if (exp == 0 && mant[0] == 0) {
            status = SHCMDL_FP_STATUS_UNDERFLOW;
        } else if (exp == 0 && (g_installed_cmn_info->fpu_flags &
                                SHC_FPU_FLUSH_DENORMALS) != 0) {
            // VC6 builds the originals of R04 and later only with these
            // stores in this order: in the other, the function has 336 bytes
            // for 337. VC4.1 builds its originals from either.
            mant[0] = 0;
            status = SHCMDL_FP_STATUS_OK;
        }
        // A subnormal that rounds up into bit 23 keeps exp 0. This mask then
        // clears the bit the carry set, which leaves a zero of the sign.
        mant[0] &= SINGLE_FRAC_MASK;
        *dst = sign | (unsigned int)((int)exp << SINGLE_EXP_SHIFT) |
               (unsigned int)mant[0];
    }
    return status;
}

void SHC_CDECL add_multiword(unsigned int *dst, const unsigned int *src,
                             int count)
{
    int i;
    unsigned int carry;
    unsigned int old_val;

    carry = 0;
    for (i = count - 1; i >= 0; i--) {
        // Adding nothing would leave the word equal to old_val, which the
        // test below would take for a wrap.
        if (src[i] != 0 || carry != 0) {
            old_val = dst[i];
            dst[i] = dst[i] + src[i] + carry;
            if (dst[i] <= old_val) {
                carry = 1;
            } else {
                carry = 0;
            }
        }
    }
}

short SHC_CDECL pack_round_double(unsigned int sign, short exp, int *mant,
                                  unsigned int *dst)
{
    short status;

    status = SHCMDL_FP_STATUS_OK;
    if (mant[0] == 0 && mant[1] == 0 && mant[2] == 0) {
        dst[0] = 0;
        dst[1] = 0;
    } else {
        while ((mant[0] & DOUBLE_LEADING_BIT) == 0) {
            mant[0] = (int)((unsigned int)mant[0] << 1);
            if ((mant[1] & (int)0x80000000U) != 0) {
                mant[0] |= 1;
            }
            mant[1] = (int)((unsigned int)mant[1] << 1);
            if ((mant[2] & (int)0x80000000U) != 0) {
                mant[1] |= 1;
            }
            mant[2] = (int)((unsigned int)mant[2] << 1);
            exp--;
        }
        if (exp <= 0) {
            if (exp < -DOUBLE_BITS) {
                // VC6 builds the originals of R04 and later only with these
                // stores in this order: in the other, 9 bytes differ. VC4.1
                // builds its originals from either.
                exp = 0;
                mant[2] = 0;
                mant[1] = 0;
                mant[0] = 0;
            } else {
                if ((mant[2] & BELOW_ROUND_MASK) != 0) {
                    mant[2] |= STICKY_BIT;
                }
                exp--;
                while (exp < 0) {
                    mant[2] >>= 1;
                    if ((mant[1] & 1) != 0) {
                        mant[2] |= (int)0x80000000U;
                    } else {
                        mant[2] &= 0x7fffffff;
                    }
                    mant[1] >>= 1;
                    if ((mant[0] & 1) != 0) {
                        mant[1] |= (int)0x80000000U;
                    } else {
                        mant[1] &= 0x7fffffff;
                    }
                    exp++;
                    mant[0] >>= 1;
                    // A one shifted past STICKY_BIT moves back onto it.
                    if ((mant[2] & SHIFTED_STICKY_BIT) != 0) {
                        mant[2] &= ~SHIFTED_STICKY_BIT;
                        mant[2] |= STICKY_BIT;
                    }
                }
            }
        }
        round_double_mantissa(&exp, mant);
        if (exp >= DOUBLE_EXP_MAX) {
            status = SHCMDL_FP_STATUS_OVERFLOW;
            // VC6 builds the originals of R04 and later only with mant[1]
            // cleared first: in the other order, 4 bytes differ. VC4.1 builds
            // its originals from either.
            mant[1] = 0;
            mant[0] = 0;
            exp = DOUBLE_EXP_MAX;
        } else if (exp == 0 && mant[0] == 0 && mant[1] == 0) {
            status = SHCMDL_FP_STATUS_UNDERFLOW;
#if SHC_RELEASE >= 5026
        } else if (exp == 0 && g_installed_cmn_info->cpu == SHCMDL_CPU_SH4 &&
                   (g_installed_cmn_info->fpu_flags &
                    SHC_FPU_FLUSH_DENORMALS) != 0) {
            // VC6 builds the originals of R04 and later only with status
            // stored last: with it first, 6 bytes differ. VC4.1 builds its
            // originals from either.
            mant[0] = 0;
            mant[1] = 0;
            status = SHCMDL_FP_STATUS_OK;
#endif
        }
        // A subnormal that rounds up into bit 20 keeps exp 0. This mask then
        // clears the bit the carry set, which leaves a zero of the sign.
        mant[0] &= DOUBLE_FRAC_MASK;
        dst[0] = sign | ((unsigned int)exp << DOUBLE_EXP_SHIFT) |
                 (unsigned int)mant[0];
        dst[1] = (unsigned int)mant[1];
    }
    return status;
}

short SHC_CDECL compare_multiword(int *lhs, int *rhs, int count)
{
    // VC4.1 builds R32's and R03's originals, which R28 and R01 link, only
    // with i declared first, and R26's only with it last. In the other order
    // it swaps ECX and EDX between i and the rhs pointer, and 18 bytes
    // differ. R10's and VC6's build from either.
#if SHC_VC4 && SHC_RELEASE >= 5031
    int i;
    unsigned int saved_a[4];
    unsigned int saved_b[4];
    int both_neg;
#else
    int both_neg;
    unsigned int saved_a[4];
    unsigned int saved_b[4];
    int i;
#endif
    // VC4.1 builds R03's CMP EAX,ECX, which R01 links, only with left_high
    // declared here: in the inner block it gives CMP ECX,EAX and the opposite
    // jumps, 4 bytes.
#if SHC_VC4 && SHC_RELEASE >= 5101
    int left_high;
#endif
    short result SHCMDL_NATIVE_INIT(0);
    unsigned int *a;
    // VC6 builds the originals of R04 and later only with the right words
    // read through rhs: through its copy in b, the function has 318 bytes for
    // 317. VC4.1 builds R10's only through b: through rhs, 4 bytes differ.
#if SHC_VC6
#define RIGHT_WORDS ((unsigned int *)rhs)
#else
    unsigned int *b;
#define RIGHT_WORDS b
#endif

    a = (unsigned int *)lhs;
#if !SHC_VC6
    b = (unsigned int *)rhs;
#endif
    both_neg = 0;
    // Of two negatives, the one of larger magnitude is the smaller.
    // Negating both magnitudes in two's complement puts them in that order,
    // with the first words compared as signed and the rest as unsigned.
    if ((a[0] & 0x80000000U) != 0 && (RIGHT_WORDS[0] & 0x80000000U) != 0) {
        for (i = count; i > 0; i--) {
            saved_a[i - 1] = a[i - 1];
        }
        for (i = count; i > 0; i--) {
            saved_b[i - 1] = RIGHT_WORDS[i - 1];
        }
        a[0] &= 0x7fffffffU;
        RIGHT_WORDS[0] &= 0x7fffffffU;
        negate_multiword((int *)a, count);
        negate_multiword((int *)RIGHT_WORDS, count);
        both_neg = 1;
    }
    {
#if !SHC_VC4 || SHC_RELEASE < 5101
        int left_high;
#endif
        int right_high;

        left_high = (int)a[0];
        right_high = (int)RIGHT_WORDS[0];
        if (left_high > right_high) {
            result = 1;
        } else if (left_high < right_high) {
            result = -1;
        } else if (left_high == right_high) {
            result = 0;
            for (i = 1; i < count; i++) {
                if (a[i] > RIGHT_WORDS[i]) {
                    result = 1;
                    break;
                }
                if (a[i] < RIGHT_WORDS[i]) {
                    result = -1;
                    break;
                }
            }
        }
    }
    if (both_neg != 0) {
        for (i = count; i > 0; i--) {
            a[i - 1] = saved_a[i - 1];
        }
        for (i = count; i > 0; i--) {
            RIGHT_WORDS[i - 1] = saved_b[i - 1];
        }
    }
#undef RIGHT_WORDS
    return result;
}

void SHC_CDECL negate_multiword(int *words, int count)
{
    int i;
    int borrow;
    int old_word;

    borrow = 0;
    for (i = count - 1; i >= 0; i--) {
        old_word = words[i];
        words[i] = (int)(0U - ((unsigned int)words[i] + (unsigned int)borrow));
        // If the old sign bit is clear, subtracting the word and borrow
        // from zero sets the new sign bit unless both were zero.
        if (old_word < 0 || words[i] < 0) {
            borrow = 1;
        } else {
            borrow = 0;
        }
    }
}

void SHC_CDECL sub_multiword(unsigned int *dst, const unsigned int *src,
                             int count)
{
    unsigned int borrow;
    int i;
    unsigned int old_val;

    borrow = 0;
    for (i = count - 1; i >= 0; i--) {
        // Subtracting nothing would leave the word equal to old_val, which
        // the test below would take for a wrap.
        if (src[i] != 0 || borrow != 0) {
            old_val = dst[i];
            dst[i] = dst[i] - borrow - src[i];
            if (dst[i] >= old_val) {
                borrow = 1;
            } else {
                borrow = 0;
            }
        }
    }
}
