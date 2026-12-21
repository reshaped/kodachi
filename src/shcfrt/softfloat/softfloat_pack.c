// Unpack a float, and normalize, round and pack a float or a double.
#include "shcfrt_fp.h"

#define STICKY_BIT_U 0x20000000U
#define STICKY_BIT 0x20000000

short SHC_CDECL unpack_float(const unsigned int *src, unsigned int *out_sign,
                             short *out_exp, unsigned int *out_mant,
                             int *out_kind)
{
    unsigned int exp_bits;

    out_mant[0] = src[0];
    *out_sign = out_mant[0];
    exp_bits = *out_sign;
    *out_sign &= 0x80000000U;
    exp_bits &= 0x7f800000U;
    *out_exp = (short)((int)exp_bits >> 23);
    out_mant[0] &= 0x007fffffU;
    if (*out_exp == 0 && out_mant[0] == 0) {
        *out_kind = SHCFRT_FP_KIND_ZERO;
        return 0;
    }
    if (*out_exp == 0xff && out_mant[0] == 0) {
        *out_kind = SHCFRT_FP_KIND_INF;
        return 0;
    }
    if (*out_exp == 0xff && out_mant[0] != 0) {
        *out_kind = SHCFRT_FP_KIND_NAN;
        return 0;
    }
    *out_kind = SHCFRT_FP_KIND_FINITE;
    if (*out_exp != 0) {
        out_mant[0] |= 0x00800000U;
    } else if ((g_installed_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) !=
               0) {
        *out_kind = SHCFRT_FP_KIND_ZERO;
        out_mant[0] = 0;
    } else {
        (*out_exp)++;
        while ((out_mant[0] & 0x00800000U) == 0) {
            out_mant[0] <<= 1;
            (*out_exp)--;
        }
    }
    return 0;
}

short SHC_CDECL pack_round_float(unsigned int sign, short exponent,
                                 int *mantissa, unsigned int *result)
{
    short status;

    status = 0;
    // A zero mantissa packs +0.0, whatever the sign.
    if (mantissa[0] == 0 && mantissa[1] == 0) {
        *result = 0;
    } else {
        while ((mantissa[0] & 0x800000U) == 0) {
            mantissa[0] = (int)((unsigned int)mantissa[0] << 1);
            if ((mantissa[1] & 0x80000000U) != 0) {
                mantissa[0] |= 1;
            }
            mantissa[1] = (int)((unsigned int)mantissa[1] << 1);
            exponent--;
        }
        if (exponent <= 0) {
            if (exponent < -24) {
                exponent = 0;
                mantissa[1] = 0;
                mantissa[0] = 0;
            } else {
                if ((mantissa[1] & 0x3fffffffU) != 0) {
                    mantissa[1] |= (int)STICKY_BIT_U;
                }
                exponent--;
                while (exponent < 0) {
                    mantissa[1] >>= 1;
                    if ((mantissa[0] & 1) != 0) {
                        mantissa[1] |= (int)0x80000000U;
                    } else {
                        mantissa[1] &= 0x7fffffff;
                    }
                    exponent++;
                    mantissa[0] >>= 1;
                    if ((mantissa[1] & 0x10000000) != 0) {
                        mantissa[1] &= (int)0xefffffffU;
                        mantissa[1] |= (int)STICKY_BIT_U;
                    }
                }
            }
        }
        round_float_mantissa(&exponent, mantissa);
        if (exponent >= 0xff) {
            status = SHCFRT_FP_STATUS_OVERFLOW;
            mantissa[0] = 0;
            exponent = 0xff;
        } else if (exponent == 0 && mantissa[0] == 0) {
            status = SHCFRT_FP_STATUS_UNDERFLOW;
        } else if (exponent == 0 && (g_installed_cmn_info->fpu_flags &
                                     SHC_FPU_FLUSH_DENORMALS) != 0) {
            mantissa[0] = 0;
            status = 0;
        }
        // A denormal rounding up into 0x800000 leaves exponent == 0 and masks
        // off the hidden bit, flushing to +0.0 instead of FLT_MIN.
        mantissa[0] &= 0x7fffff;
        *result =
            sign | ((unsigned int)exponent << 23) | (unsigned int)mantissa[0];
    }
    return status;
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
        while ((mant[0] & 0x00100000) == 0) {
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
            if (exp < -53) {
                exp = 0;
                mant[2] = 0;
                mant[1] = 0;
                mant[0] = 0;
            } else {
                if ((mant[2] & 0x3fffffff) != 0) {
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
                    if ((mant[2] & 0x10000000) != 0) {
                        mant[2] &= (int)0xefffffffU;
                        mant[2] |= STICKY_BIT;
                    }
                }
            }
        }
        round_double_mantissa(&exp, mant);
        if (exp >= 0x7ff) {
            status = SHCFRT_FP_STATUS_OVERFLOW;
            mant[1] = 0;
            mant[0] = 0;
            exp = 0x7ff;
        } else if (exp == 0 && mant[0] == 0 && mant[1] == 0) {
            status = SHCFRT_FP_STATUS_UNDERFLOW;
#if SHC_RELEASE >= 5026
        } else if (exp == 0 && g_installed_cmn_info->cpu == SHCFRT_CPU_SH4 &&
                   (g_installed_cmn_info->fpu_flags &
                    SHC_FPU_FLUSH_DENORMALS) != 0) {
            mant[0] = 0;
            mant[1] = 0;
            status = 0;
#endif
        }
        // A denormal rounding up into 0x00100000 leaves exp == 0 and masks off
        // the hidden bit, flushing to +0.0 instead of DBL_MIN.
        mant[0] &= 0x000fffff;
        dst[0] = sign | ((unsigned int)exp << 20) | (unsigned int)mant[0];
        dst[1] = (unsigned int)mant[1];
    }
    return status;
}
