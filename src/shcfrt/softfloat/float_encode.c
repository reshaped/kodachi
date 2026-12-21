// Round a literal's binary mantissa and encode it as an IEEE single or
// double, with the additions and shifts that takes.
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"

void SHC_CDECL bigint_add(unsigned char *dst, const unsigned char *src, int len)
{
    int carry;
    int i;
    int sum;

    carry = 0;
    for (i = len - 1; i >= 0; i--) {
        sum = carry + (int)dst[i] + (int)src[i];
        dst[i] = (unsigned char)sum;
        carry = sum / 256;
    }
}

unsigned char *SHC_CDECL encode_ieee_float(short exp2, unsigned char *mant)
{
    while ((mant[0] & 0x80) == 0) {
        bigint_shl1(mant, 4);
        exp2--;
    }
    if (exp2 <= 0) {
        exp2--;
        if (exp2 <= -26) {
            fp_memset(mant, 0, 4);
            exp2 = 0;
        } else {
            while (exp2 < 0) {
                mant[3] |= (unsigned char)bigint_shr1(mant, 4);
                exp2++;
            }
        }
    }
    if ((mant[3] & 0x1f) != 0) {
        mant[3] |= 0x20;
    }
    if ((g_cmn_info->fpu_flags & SHC_FPU_ROUND_TO_ZERO) == 0) {
        if (bigint_round_even(mant, 24) == 1) {
            exp2++;
        }
    }
    if (exp2 == 0 && (mant[0] & 0x80) != 0) {
        exp2 = 1;
    }
    if (exp2 >= 0xff) {
        g_fp_err_code = SHCFRT_FP_OVERFLOW;
        fp_memset(mant, 0, 4);
        exp2 = 0xff;
    } else if (exp2 == 0) {
        if ((g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) != 0) {
            mant[0] = 0;
            mant[1] = 0;
            mant[2] = 0;
            g_fp_err_code = SHCFRT_FP_UNDERFLOW;
        } else if (mant[0] == 0 && mant[1] == 0 && mant[2] == 0) {
            g_fp_err_code = SHCFRT_FP_UNDERFLOW;
        }
    }
    mant[0] &= 0x7f;
    c_memmove(&g_enc_float_buf[1], mant, 3);
    g_enc_float_buf[0] = (unsigned char)(exp2 / 2);
    g_enc_float_buf[1] |= (unsigned char)((exp2 % 2) << 7);
    return g_enc_float_buf;
}

unsigned char *SHC_CDECL encode_ieee_double(short exp2, unsigned char *mant)
{
    while ((mant[0] & 0x80) == 0) {
        bigint_shl1(mant, 7);
        exp2--;
    }
    if (exp2 <= 0) {
        exp2--;
        if (exp2 <= -55) {
            fp_memset(mant, 0, 7);
            exp2 = 0;
        } else {
            while (exp2 < 0) {
                mant[6] |= (unsigned char)bigint_shr1(mant, 7);
                exp2++;
            }
        }
    }
    // R10 always rounds a double to nearest even and keeps its denormals.
    // Later releases do so on an SH3E and, from R31 on, an SH2E.
#if SHC_RELEASE >= 5026
    if (
#if SHC_RELEASE >= 5031
        SHCFRT_IS_SH2E(g_cmn_info) ||
#endif
        SHCFRT_IS_SH3E(g_cmn_info) ||
        (g_cmn_info->fpu_flags & SHC_FPU_ROUND_TO_ZERO) == 0) {
        if (bigint_round_even(mant, 53) == 1) {
            exp2++;
        }
    }
#else
    if (bigint_round_even(mant, 53) == 1) {
        exp2++;
    }
#endif
    if (exp2 == 0 && (mant[0] & 0x80) != 0) {
        exp2 = 1;
    }
    if (exp2 >= 0x7ff) {
        g_fp_err_code = SHCFRT_FP_OVERFLOW;
        fp_memset(mant, 0, 7);
        exp2 = 0x7ff;
    } else if (exp2 == 0) {
#if SHC_RELEASE >= 5026
        if (
#if SHC_RELEASE >= 5031
            !SHCFRT_IS_SH2E(g_cmn_info) &&
#endif
            !SHCFRT_IS_SH3E(g_cmn_info) &&
            (g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) != 0) {
            mant[0] = 0;
            mant[1] = 0;
            mant[2] = 0;
            mant[3] = 0;
            mant[4] = 0;
            mant[5] = 0;
            mant[6] &= 0x07;
            g_fp_err_code = SHCFRT_FP_UNDERFLOW;
        } else if (mant[0] == 0 && mant[1] == 0 && mant[2] == 0 &&
                   mant[3] == 0 && mant[4] == 0 && mant[5] == 0 &&
                   (mant[6] & 0xf8) == 0) {
            g_fp_err_code = SHCFRT_FP_UNDERFLOW;
        }
#else
        if (mant[0] == 0 && mant[1] == 0 && mant[2] == 0 && mant[3] == 0 &&
            mant[4] == 0 && mant[5] == 0 && (mant[6] & 0xf8) == 0) {
            g_fp_err_code = SHCFRT_FP_UNDERFLOW;
        }
#endif
    }
    mant[0] &= 0x7f;
    bigint_shr_bits(mant, 7, 3);
    c_memmove(&g_enc_double_buf[1], mant, 7);
    g_enc_double_buf[0] = (unsigned char)(exp2 / 16);
    g_enc_double_buf[1] |= (unsigned char)((exp2 % 16) << 4);
    return g_enc_double_buf;
}

int SHC_CDECL bigint_shl1(unsigned char *buf, int len)
{
    int i;
    int carry;
    int next_carry;

    carry = 0;
    for (i = len - 1; i >= 0; i--) {
        next_carry = (int)(buf[i] & 0x80);
        buf[i] <<= 1;
        if (carry != 0) {
            buf[i] |= 1;
        }
        carry = next_carry;
    }
    return (carry != 0) ? 1 : 0;
}
