// Convert a literal's 17 digits and decimal exponent to a float or a
// double.
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"

#define LAST_DIGIT 16

unsigned char *SHC_CDECL convert_dec_to_ieee_float(int sign, char *digits,
                                                   int exp10)
{
    unsigned char acc[8];
    int i;
    int last_idx;

    if (exp10 > SHCFRT_FLOAT_MAX_EXP10) {
        g_fp_err_code = SHCFRT_FP_OVERFLOW;
        memcpy(g_fp_out_f32, g_fp_inf_f32, 4);
        // Overflow, underflow and a converted value each end by storing the
        // sign and returning. Through R03, the original repeats the two on
        // each path. From R04 on, the three paths share one sign store and
        // one return. VC6 shares them only where overflow jumps to the labels
        // at the end: from a return here, it has 11 bytes more. From the
        // jumps, VC4.1 has 11 bytes fewer.
#if SHC_VC6
        if (sign != -1) {
            goto done;
        }
        goto apply_sign;
#else
        if (sign == -1) {
            g_fp_out_f32[0] |= SHCFRT_FP_SIGN_BIT;
        }
        return g_fp_out_f32;
#endif
    }
    if (((g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) == 0 &&
         exp10 < SHCFRT_FLOAT_MIN_EXP10) ||
        ((g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) != 0 &&
         exp10 < SHCFRT_FLOAT_FLUSH_EXP10)) {
        g_fp_err_code = SHCFRT_FP_UNDERFLOW;
        memset(g_fp_out_f32, 0, 4);
        if (sign == -1) {
            g_fp_out_f32[0] |= SHCFRT_FP_SIGN_BIT;
        }
        return g_fp_out_f32;
    }
    fp_memset(acc, 0, 8);
    exp10 -= LAST_DIGIT;
    last_idx = LAST_DIGIT;
    while (digits[last_idx] == '0') {
        last_idx--;
        exp10++;
    }
    for (i = 0; i <= last_idx; i++) {
        bigint_mul10_add(acc, digits[i] - '0', i);
    }
    c_memmove(g_fp_out_f32, pack_bigint_to_float(acc, exp10), 4);
#if SHC_VC6
    if (sign != -1) {
        goto done;
    }
apply_sign:
    g_fp_out_f32[0] |= SHCFRT_FP_SIGN_BIT;
done:
#else
    if (sign == -1) {
        g_fp_out_f32[0] |= SHCFRT_FP_SIGN_BIT;
    }
#endif
    return g_fp_out_f32;
}

unsigned char *SHC_CDECL convert_dec_to_ieee_double(int sign, char *digits,
                                                    int exp10)
{
    unsigned char acc[8];
    int i;
    int last_idx;

    if (exp10 > SHCFRT_DOUBLE_MAX_EXP10) {
        g_fp_err_code = SHCFRT_FP_OVERFLOW;
        memcpy(g_fp_out_f64, g_fp_inf_f64, 8);
        // The three paths end as convert_dec_to_ieee_float's do, for the same
        // reason. From a return here, VC6 has 13 bytes more. From the jumps,
        // VC4.1 has 11 or 12 bytes fewer.
#if SHC_VC6
        if (sign != -1) {
            goto done;
        }
        goto apply_sign;
#else
        if (sign == -1) {
            g_fp_out_f64[0] |= SHCFRT_FP_SIGN_BIT;
        }
        return g_fp_out_f64;
#endif
    }
#if SHC_RELEASE == 5010
    if (exp10 < SHCFRT_DOUBLE_MIN_EXP10) {
#elif SHC_RELEASE >= 5031
    if ((((g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) == 0 ||
          SHCFRT_IS_SH3E(g_cmn_info) || SHCFRT_IS_SH2E(g_cmn_info)) &&
         exp10 < SHCFRT_DOUBLE_MIN_EXP10) ||
        (((g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) != 0 &&
          !SHCFRT_IS_SH3E(g_cmn_info) && !SHCFRT_IS_SH2E(g_cmn_info)) &&
         exp10 < SHCFRT_DOUBLE_FLUSH_EXP10)) {
#else
    if ((((g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) == 0 ||
          SHCFRT_IS_SH3E(g_cmn_info)) &&
         exp10 < SHCFRT_DOUBLE_MIN_EXP10) ||
        (((g_cmn_info->fpu_flags & SHC_FPU_FLUSH_DENORMALS) != 0 &&
          !SHCFRT_IS_SH3E(g_cmn_info)) &&
         exp10 < SHCFRT_DOUBLE_FLUSH_EXP10)) {
#endif
        g_fp_err_code = SHCFRT_FP_UNDERFLOW;
        memset(g_fp_out_f64, 0, 8);
        if (sign == -1) {
            g_fp_out_f64[0] |= SHCFRT_FP_SIGN_BIT;
        }
        return g_fp_out_f64;
    }
    fp_memset(acc, 0, 8);
    exp10 -= LAST_DIGIT;
    last_idx = LAST_DIGIT;
    while (digits[last_idx] == '0') {
        last_idx--;
        exp10++;
    }
    for (i = 0; i <= last_idx; i++) {
        bigint_mul10_add(acc, digits[i] - '0', i);
    }
    c_memmove(g_fp_out_f64, pack_bigint_to_double(acc, exp10), 8);
#if SHC_VC6
    if (sign != -1) {
        goto done;
    }
apply_sign:
    g_fp_out_f64[0] |= SHCFRT_FP_SIGN_BIT;
done:
#else
    if (sign == -1) {
        g_fp_out_f64[0] |= SHCFRT_FP_SIGN_BIT;
    }
#endif
    return g_fp_out_f64;
}
