// convert_dec_to_ieee_float and convert_dec_to_ieee_double check exp10's
// range, then take the digits as an integer and pack it. Each format has
// its own CONVERT_FUNCTION, OVERFLOWS, UNDERFLOWS, INFINITY_BYTES,
// CONVERTED and PACK.

unsigned char *SHC_CDECL CONVERT_FUNCTION(int sign, char *digits, int exp10)
{
    int i;
    int last;
    unsigned char accum[MANTISSA_BYTES];

    if (OVERFLOWS) {
        g_fp_err_code = SHCPREP_FP_OVERFLOW;
        memcpy(CONVERTED, INFINITY_BYTES, sizeof(CONVERTED));
        RETURN_SIGNED();
    }
    if (UNDERFLOWS) {
        g_fp_err_code = SHCPREP_FP_UNDERFLOW;
        memset(CONVERTED, 0, sizeof(CONVERTED));
        RETURN_SIGNED();
    }
    // The point follows the first digit. Taking the digits as an integer moves
    // it past the last, which costs one power of ten a place. A zero at the end
    // is left out and gives one back. The first digit isn't zero, so the loop
    // stops.
    bigint_fill(accum, 0, sizeof(accum));
    exp10 -= SHCPREP_FP_DIGITS - 1;
    last = SHCPREP_FP_DIGITS - 1;
    while (digits[last] == '0') {
        --last;
        ++exp10;
    }
    for (i = 0; i <= last; ++i) {
        bigint_mul10_add(accum, digits[i] - '0', i);
    }
    c_memmove(CONVERTED, PACK(accum, exp10), sizeof(CONVERTED));
    if (sign == -1) {
#if SHC_VC6
    negative:
#endif
        CONVERTED[0] |= SHCPREP_FP_SIGN_BIT;
    }
#if SHC_VC6
done:
#endif
    return CONVERTED;
}
