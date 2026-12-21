// pack_bigint_to_float and pack_bigint_to_double scale the integer at accum
// by 10^exp10 and encode it. Each format has its own PACK_FUNCTION,
// PRECISION, BIAS, ENCODE and ENCODED.

unsigned char *SHC_CDECL PACK_FUNCTION(unsigned char *accum, int exp10)
{
    unsigned char significand[MANTISSA_BYTES];
    unsigned char scale[SCALED_BYTES];
    short scale_exp;
    short binary_exp;
    short shift;
    int skipped;
    unsigned char mask;

    binary_exp = MANTISSA_BITS - 1;
    bigint_fill(significand, 0, MANTISSA_BYTES);
    skipped = 0;
    shift = 0;
    while (*accum == 0) {
        ++accum;
        ++skipped;
        binary_exp -= 8;
    }
    mask = SHCPREP_FP_HIGH_BIT;
    while ((*accum & mask) == 0) {
        mask >>= 1;
        ++shift;
    }
    bigint_shl_bits(accum, MANTISSA_BYTES - skipped, shift);
    binary_exp -= shift;
    c_memmove(significand, accum, (unsigned int)(MANTISSA_BYTES - skipped));

    // Only positive powers are used here. Either operation leaves its result
    // in scale.
    if (exp10 < 0) {
        compute_pow10_binary(-exp10, &scale_exp, scale);
        fp_div_norm(&scale_exp, scale, binary_exp, significand);
    } else {
        compute_pow10_binary(exp10, &scale_exp, scale);
        fp_mul_norm(&scale_exp, scale, binary_exp, significand);
    }
    // Rounding looks at three bits past the precision. Gather the rest in the
    // third of them.
    bigint_set_sticky_bit(scale, SCALED_BYTES, PRECISION + 2);
    scale_exp += BIAS;
    c_memmove(ENCODED, ENCODE(scale_exp, scale), sizeof(ENCODED));
    return ENCODED;
}
