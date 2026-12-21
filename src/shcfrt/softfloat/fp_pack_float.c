// Convert a literal's 8-byte significand times a power of ten to a float.
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"

#define FLOAT_BIAS 127
#define FLOAT_STICKY_INDEX 26

unsigned char *SHC_CDECL pack_bigint_to_float(unsigned char *accum, int exp10)
{
    unsigned char norm_mant[8];
    unsigned char pow_mant[9];
    short pow_exp;
    short bin_exp;
    unsigned char mask;
    short lead_zeros;
    int zero_bytes;

    bin_exp = 63;
    fp_memset(norm_mant, 0, 8);
    zero_bytes = 0;
    lead_zeros = 0;
    while (*accum == 0) {
        accum++;
        zero_bytes++;
        bin_exp -= 8;
    }
    mask = 0x80;
    while ((*accum & mask) == 0) {
        mask >>= 1;
        lead_zeros++;
    }
    bigint_shl_bits(accum, 8 - zero_bytes, (int)lead_zeros);
    bin_exp -= lead_zeros;
    c_memmove(norm_mant, accum, (unsigned int)(8 - zero_bytes));
    if (exp10 < 0) {
        compute_pow10_binary(-exp10, &pow_exp, pow_mant);
        bigint_div_norm(&pow_exp, pow_mant, bin_exp, norm_mant);
    } else {
        compute_pow10_binary(exp10, &pow_exp, pow_mant);
        bigint_mul_norm(&pow_exp, pow_mant, bin_exp, norm_mant);
    }
    fp_set_sticky_bit(pow_mant, 9, FLOAT_STICKY_INDEX);
    pow_exp += FLOAT_BIAS;
    c_memmove(g_fp_enc_f32_out, encode_ieee_float(pow_exp, pow_mant), 4);
    return g_fp_enc_f32_out;
}

#undef FLOAT_BIAS
#undef FLOAT_STICKY_INDEX
