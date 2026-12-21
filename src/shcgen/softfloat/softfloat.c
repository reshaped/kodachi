// The software floating point's core: the unpackers, rounders and packers that
// every float and double fold goes through, and the multiword arithmetic they
// share.
#include "shcgen_fold.h"

short SHC_CDECL unpack_float(const unsigned int *src, unsigned int *out_sign,
                             short *out_exp, unsigned int *out_mant,
                             int *out_kind)
{
    unsigned int exp_bits;

    out_mant[0] = src[0];
    *out_sign = out_mant[0];
    exp_bits = *out_sign;
    *out_sign &= SHCGEN_FP_TOP_BIT;
    exp_bits &= SHCGEN_FLOAT_EXPONENT_MASK;
    // VC6 builds the originals of R04 and later only from a signed shift, which
    // gives SAR: the unsigned one gives SHR, 1 byte. VC4.1 builds its originals
    // from either.
    *out_exp = (short)((int)exp_bits >> SHCGEN_FLOAT_EXP_SHIFT);
    out_mant[0] &= SHCGEN_FLOAT_FRACTION_MASK;
    if (*out_exp == 0 && out_mant[0] == 0) {
        *out_kind = SHCGEN_FP_ZERO;
        return 0;
    }
    if (*out_exp == SHCGEN_FLOAT_EXP_MAX && out_mant[0] == 0) {
        *out_kind = SHCGEN_FP_INF;
        return 0;
    }
    if (*out_exp == SHCGEN_FLOAT_EXP_MAX && out_mant[0] != 0) {
        *out_kind = SHCGEN_FP_NAN;
        return 0;
    }
    *out_kind = SHCGEN_FP_FINITE;
    if (*out_exp != 0) {
        out_mant[0] |= SHCGEN_FLOAT_LEADING_BIT;
    } else if ((SHCGEN_FPU_FLAGS(g_installed_cmn_info) & SHCGEN_FPU_FLUSH) !=
               0) {
        *out_kind = SHCGEN_FP_ZERO;
        out_mant[0] = 0;
    } else {
        (*out_exp)++;
        while ((out_mant[0] & SHCGEN_FLOAT_LEADING_BIT) == 0) {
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
    // VC6 builds the originals of R04 and later only from the word shifted as
    // an int, then masked: from the word masked, then shifted unsigned, 26
    // bytes differ. VC4.1 builds its originals only from the second: from the
    // first, each is a byte short.
#if SHC_VC6
    int exp_bits;

    out_mant[0] = src[0];
    *out_sign = out_mant[0];
    exp_bits = (int)*out_sign;
    out_mant[1] = src[1];
    *out_sign &= SHCGEN_FP_TOP_BIT;
    *out_exp =
        (short)((exp_bits >> SHCGEN_DOUBLE_EXP_SHIFT) & SHCGEN_DOUBLE_EXP_MAX);
#else
    unsigned int exp_bits;

    out_mant[0] = src[0];
    *out_sign = out_mant[0];
    exp_bits = *out_sign & SHCGEN_DOUBLE_EXPONENT_MASK;
    out_mant[1] = src[1];
    *out_sign &= SHCGEN_FP_TOP_BIT;
    *out_exp = (short)(exp_bits >> SHCGEN_DOUBLE_EXP_SHIFT);
#endif
    out_mant[0] &= SHCGEN_DOUBLE_FRACTION_MASK;
    if (*out_exp == 0 && out_mant[0] == 0 && out_mant[1] == 0) {
        *out_kind = SHCGEN_FP_ZERO;
        return 0;
    }
    if (*out_exp == SHCGEN_DOUBLE_EXP_MAX && out_mant[0] == 0 &&
        out_mant[1] == 0) {
        *out_kind = SHCGEN_FP_INF;
        return 0;
    }
    if (*out_exp == SHCGEN_DOUBLE_EXP_MAX &&
        (out_mant[0] != 0 || out_mant[1] != 0)) {
        *out_kind = SHCGEN_FP_NAN;
        return 0;
    }
    *out_kind = SHCGEN_FP_FINITE;
    if (*out_exp != 0) {
        out_mant[0] |= SHCGEN_DOUBLE_LEADING_BIT;
    } else if (SHCGEN_DOUBLE_OPTION(g_installed_cmn_info, SHCGEN_FPU_FLUSH)) {
        *out_kind = SHCGEN_FP_ZERO;
        out_mant[0] = 0;
        out_mant[1] = 0;
    } else {
        (*out_exp)++;
        while ((out_mant[0] & SHCGEN_DOUBLE_LEADING_BIT) == 0) {
            out_mant[0] <<= 1;
            if ((out_mant[1] & SHCGEN_FP_TOP_BIT) != 0) {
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
    if ((SHCGEN_FPU_FLAGS(g_installed_cmn_info) & SHCGEN_FPU_TRUNCATE) == 0) {
        if ((mant[1] & (int)SHCGEN_FP_TOP_BIT) != 0) {
            if ((mant[1] & SHCGEN_FP_LOW_BITS) != 0 || (mant[0] & 1) != 0) {
                mant[0]++;
                if ((mant[0] & SHCGEN_FLOAT_CARRY_BIT) != 0) {
                    mant[0] >>= 1;
                    (*exp)++;
                }
            }
        }
    }
}

void SHC_CDECL round_double_mantissa(short *exp, int *mant)
{
    if (!SHCGEN_DOUBLE_OPTION(g_installed_cmn_info, SHCGEN_FPU_TRUNCATE)) {
        if ((mant[2] & (int)SHCGEN_FP_TOP_BIT) != 0) {
            if ((mant[2] & SHCGEN_FP_LOW_BITS) != 0 || (mant[1] & 1) != 0) {
                if (mant[1] == -1) {
                    mant[0]++;
                }
                mant[1] = (int)((unsigned int)mant[1] + 1U);
                if ((mant[0] & SHCGEN_DOUBLE_CARRY_BIT) != 0) {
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

    status = 0;
    if (mant[0] == 0 && mant[1] == 0) {
        *dst = 0;
    } else {
        while ((mant[0] & SHCGEN_FLOAT_LEADING_BIT) == 0) {
            mant[0] <<= 1;
            if ((mant[1] & (int)SHCGEN_FP_TOP_BIT) != 0) {
                mant[0] |= 1;
            }
            mant[1] = (int)((unsigned int)mant[1] << 1);
            exp--;
        }
        if (exp <= 0) {
            if (exp < -SHCGEN_FLOAT_BITS) {
                // VC6 builds the originals of R04 and later only with these
                // stores in this order: in the reverse, 12 bytes differ. VC4.1
                // builds its originals from either.
                exp = 0;
                mant[1] = 0;
                mant[0] = 0;
            } else {
                if ((mant[1] & SHCGEN_FP_BELOW_ROUND) != 0) {
                    mant[1] |= SHCGEN_FP_STICKY;
                }
                // An exponent of 0 packs a subnormal at exponent 1's scale.
                // The mantissa shifts right 1 - exp places to it, and exp
                // ends at 0.
                exp--;
                while (exp < 0) {
                    mant[1] >>= 1;
                    if ((mant[0] & 1) != 0) {
                        mant[1] |= (int)SHCGEN_FP_TOP_BIT;
                    } else {
                        mant[1] &= SHCGEN_FP_LOW_BITS;
                    }
                    exp++;
                    mant[0] >>= 1;
                    if ((mant[1] & SHCGEN_FP_SHIFTED_STICKY) != 0) {
                        mant[1] &= ~SHCGEN_FP_SHIFTED_STICKY;
                        mant[1] |= SHCGEN_FP_STICKY;
                    }
                }
            }
        }
        round_float_mantissa(&exp, mant);
        if (exp >= SHCGEN_FLOAT_EXP_MAX) {
            status = SHCGEN_FP_STATUS_OVERFLOW;
            mant[0] = 0;
            exp = SHCGEN_FLOAT_EXP_MAX;
        } else if (exp == 0 && mant[0] == 0) {
            status = SHCGEN_FP_STATUS_UNDERFLOW;
        } else if (exp == 0 && (SHCGEN_FPU_FLAGS(g_installed_cmn_info) &
                                SHCGEN_FPU_FLUSH) != 0) {
            // VC6 builds the originals of R04 and later only with status stored
            // last: with it first, the function has 336 bytes for 337. VC4.1
            // builds its originals from either.
            mant[0] = 0;
            status = 0;
        }
        // A subnormal that rounds up into the leading one's place keeps exp 0.
        // The mask then clears that bit too, which leaves a zero.
        mant[0] &= (int)SHCGEN_FLOAT_FRACTION_MASK;
        *dst = sign | (unsigned int)((int)exp << SHCGEN_FLOAT_EXP_SHIFT) |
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
        // An all-ones src[i] and a carry leave dst[i] as it was and carry
        // again, so an equal word counts as a wrap. Adding nothing would pass
        // for one, and is skipped.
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

    status = 0;
    if (mant[0] == 0 && mant[1] == 0 && mant[2] == 0) {
        dst[0] = 0;
        dst[1] = 0;
    } else {
        while ((mant[0] & SHCGEN_DOUBLE_LEADING_BIT) == 0) {
            mant[0] <<= 1;
            if ((mant[1] & (int)SHCGEN_FP_TOP_BIT) != 0) {
                mant[0] |= 1;
            }
            mant[1] = (int)((unsigned int)mant[1] << 1);
            if ((mant[2] & (int)SHCGEN_FP_TOP_BIT) != 0) {
                mant[1] |= 1;
            }
            mant[2] = (int)((unsigned int)mant[2] << 1);
            exp--;
        }
        if (exp <= 0) {
            if (exp < -SHCGEN_DOUBLE_BITS) {
                // VC4.1 and VC6 build the originals only with these stores in
                // this order: in the reverse, 2 bytes differ in VC4.1's and 11
                // in VC6's.
                exp = 0;
                mant[2] = 0;
                mant[1] = 0;
                mant[0] = 0;
            } else {
                if ((mant[2] & SHCGEN_FP_BELOW_ROUND) != 0) {
                    mant[2] |= SHCGEN_FP_STICKY;
                }
                exp--;
                while (exp < 0) {
                    mant[2] >>= 1;
                    if ((mant[1] & 1) != 0) {
                        mant[2] |= (int)SHCGEN_FP_TOP_BIT;
                    } else {
                        mant[2] &= SHCGEN_FP_LOW_BITS;
                    }
                    mant[1] >>= 1;
                    if ((mant[0] & 1) != 0) {
                        mant[1] |= (int)SHCGEN_FP_TOP_BIT;
                    } else {
                        mant[1] &= SHCGEN_FP_LOW_BITS;
                    }
                    exp++;
                    mant[0] >>= 1;
                    if ((mant[2] & SHCGEN_FP_SHIFTED_STICKY) != 0) {
                        mant[2] &= ~SHCGEN_FP_SHIFTED_STICKY;
                        mant[2] |= SHCGEN_FP_STICKY;
                    }
                }
            }
        }
        round_double_mantissa(&exp, mant);
        if (exp >= SHCGEN_DOUBLE_EXP_MAX) {
            status = SHCGEN_FP_STATUS_OVERFLOW;
            // VC6 builds the originals of R04 and later only with mant[1]
            // cleared first: in the other order, 4 bytes differ. VC4.1 builds
            // its originals from either.
            mant[1] = 0;
            mant[0] = 0;
            exp = SHCGEN_DOUBLE_EXP_MAX;
        } else if (exp == 0 && mant[0] == 0 && mant[1] == 0) {
            status = SHCGEN_FP_STATUS_UNDERFLOW;
        } else if (exp == 0 && SHCGEN_DOUBLE_OPTION(g_installed_cmn_info,
                                                    SHCGEN_FPU_FLUSH)) {
            // VC6 needs status last here as well: with it first, 6 bytes
            // differ.
            mant[0] = 0;
            mant[1] = 0;
            status = 0;
        }
        // A subnormal that rounds up into the leading one's place keeps exp 0.
        // The mask then clears that bit too, which leaves a zero.
        mant[0] &= (int)SHCGEN_DOUBLE_FRACTION_MASK;
        dst[0] = sign | ((unsigned int)exp << SHCGEN_DOUBLE_EXP_SHIFT) |
                 (unsigned int)mant[0];
        dst[1] = (unsigned int)mant[1];
    }
    return status;
}

short SHC_CDECL compare_multiword(unsigned int *a, unsigned int *b, int nwords)
{
    int both_neg;
    unsigned int saved_a[4];
    unsigned int saved_b[4];
    int i;
    short result;

    SHCGEN_HOST_INIT(result, 0);
    both_neg = 0;
    // Of two negatives, the one of larger magnitude is the smaller. Negating
    // both magnitudes in two's complement puts them in that order, with the
    // first words compared as signed and the rest as unsigned.
    if ((a[0] & SHCGEN_FP_TOP_BIT) != 0 && (b[0] & SHCGEN_FP_TOP_BIT) != 0) {
        for (i = nwords; i > 0; i--) {
            saved_a[i - 1] = a[i - 1];
        }
        for (i = nwords; i > 0; i--) {
            saved_b[i - 1] = b[i - 1];
        }
        a[0] &= SHCGEN_FP_LOW_BITS;
        b[0] &= SHCGEN_FP_LOW_BITS;
        negate_multiword((int *)a, nwords);
        negate_multiword((int *)b, nwords);
        both_neg = 1;
    }
    {
        int high_a;
        int high_b;

        high_a = (int)a[0];
        high_b = (int)b[0];
        // The third test can't fail, but VC4.1 builds the originals only with
        // it. With a plain else, the function has 261 bytes, not 278.
        if (high_a > high_b) {
            result = 1;
        } else if (high_a < high_b) {
            result = -1;
        } else if (high_a == high_b) {
            result = 0;
            for (i = 1; i < nwords; i++) {
                if (a[i] > b[i]) {
                    result = 1;
                    break;
                }
                if (a[i] < b[i]) {
                    result = -1;
                    break;
                }
            }
        }
    }
    if (both_neg != 0) {
        for (i = nwords; i > 0; i--) {
            a[i - 1] = saved_a[i - 1];
        }
        for (i = nwords; i > 0; i--) {
            b[i - 1] = saved_b[i - 1];
        }
    }
    return result;
}

void SHC_CDECL negate_multiword(int *value, int nwords)
{
    int borrow;
    int i;
    int old;

    borrow = 0;
    for (i = nwords - 1; i >= 0; i--) {
        old = value[i];
        value[i] = (int)(0U - ((unsigned int)old + (unsigned int)borrow));
        // Subtracting old and the borrow from 0 borrows unless both are 0.
        // Only then are old and value[i] both without their sign bit.
        if (old < 0 || value[i] < 0) {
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
        // As in add_multiword, an equal word counts as a wrap, and
        // subtracting nothing is skipped.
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
