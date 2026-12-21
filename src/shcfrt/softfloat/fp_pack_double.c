// Convert a literal's 8-byte significand times a power of ten to a double.
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"

#define DOUBLE_BIAS 1023
#define DOUBLE_STICKY_INDEX 55

unsigned char *SHC_CDECL pack_bigint_to_double(unsigned char *accum, int exp10)
{
    unsigned char norm_mant[8];
    unsigned char pow_mant[9];
    short pow_exp;
    short bin_exp;
    short lead_zeros;
    int zero_bytes;
    unsigned char mask;
#if SHC_VC4 && SHC_RELEASE == 5026
    unsigned char ch;
#endif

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
    // VC4.1 builds R26's original only with the byte copied to ch, and the
    // others' only with it read through accum. R28 and R32 link R10's
    // pack_bigint_to_double. From the other spelling, VC4.1 changes 1 to 5
    // bytes where the byte is loaded.
#if SHC_VC4 && SHC_RELEASE == 5026
    ch = *accum;
    while ((ch & mask) == 0) {
#else
    while ((*accum & mask) == 0) {
#endif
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
    fp_set_sticky_bit(pow_mant, 9, DOUBLE_STICKY_INDEX);
    pow_exp += DOUBLE_BIAS;
    c_memmove(g_fp_enc_f64_out, encode_ieee_double(pow_exp, pow_mant), 8);
    return g_fp_enc_f64_out;
}

#undef DOUBLE_BIAS
#undef DOUBLE_STICKY_INDEX
