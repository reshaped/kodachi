// The fixed-point and floating-point literals. R26 builds this file at /Od,
// as R10 builds all of the program.
#include "asmsh_diagnostic.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_statement.h"

// A size's code, SIZE_WORD for .W and SIZE_LONG for .L.
#define SIZE_CODE(suffix) ((signed char)(suffix)->code)

// The digits a fraction keeps after its point, in .W and in .L. The value
// is scaled to ten digits of fraction, LONG_DIGITS, in both.
#define WORD_DIGITS 5
#define LONG_DIGITS 10

// 10^10 as a value's two words, and half of it.
#define TEN_DIGITS_HIGH 2
#define TEN_DIGITS_LOW 0x540be400
#define HALF_TEN_DIGITS_HIGH 1
#define HALF_TEN_DIGITS_LOW 0x2a05f200

// The unit .W rounds at, 2^-16, as bit 18 of the fraction's bits.
#define WORD_ROUND_UNIT 0x40000

// The largest binary exponent a mantissa holds, and the largest written
// decimal exponent scan_float reads.
#define MAX_EXPONENT 32767
#define EXPONENT_LIMIT 5206

// The exponents of a single and of a double: the bias, the biased exponent
// of an infinity, and the least biased exponent that can still round to a
// denormal.
#define SINGLE_BIAS 127
#define SINGLE_INFINITY 255
#define SINGLE_LEAST (-23)
#define DOUBLE_BIAS 1023
#define DOUBLE_INFINITY 2047
#define DOUBLE_LEAST (-52)

int SHC_CDECL parse_fixed(const char *text, int length, unsigned int *out,
                          int negative)
{
    const asmsh_suffix *precision;
    int bytes_left, in_fraction;
    UNUSED_LOCAL(int unused_space);
    asmsh_value accumulator;
    const char *current_byte;
    int digit_overflow, digits_after_point;

    accumulator.high = 0;
    accumulator.low = 0;
    bytes_left = length;
    current_byte = text;
    in_fraction = 0;
    digits_after_point = 0;
    precision = g_suffix;
    while (bytes_left-- > 0) {
        if (CTYPE_IS((int)*current_byte, CTYPE_DIGIT)) {
            if (in_fraction == 1) {
                digits_after_point++;
                if (digits_after_point > WORD_DIGITS &&
                    SIZE_CODE(precision) == SIZE_WORD) {
                    report_error(ASMSH_ILLEGAL_FIGURE_IN_OPERAND, NULL);
                    digits_after_point = WORD_DIGITS;
                    break;
                } else if (digits_after_point > LONG_DIGITS &&
                           SIZE_CODE(precision) == SIZE_LONG) {
                    report_error(ASMSH_ILLEGAL_FIGURE_IN_OPERAND, NULL);
                    digits_after_point = LONG_DIGITS;
                    break;
                }
            }
            digit_overflow = unsigned_times_ten(&accumulator);
            if (digit_overflow) {
                return LITERAL_FIXED_OVERFLOW;
            }
            digit_overflow = add_small(&accumulator, *current_byte - '0');
            if (digit_overflow) {
                return LITERAL_FIXED_OVERFLOW;
            }
        } else if (*current_byte == '.') {
            in_fraction = 1;
        } else {
            *out = 0;
            return LITERAL_INVALID;
        }
        current_byte++;
    }
    while (digits_after_point < LONG_DIGITS) {
        digit_overflow = unsigned_times_ten(&accumulator);
        if (digit_overflow) {
            return LITERAL_FIXED_OVERFLOW;
        }
        digits_after_point++;
    }
    if (compare_ten_billion(&accumulator) > 1) {
        return LITERAL_FIXED_OVERFLOW;
    }
    // The fraction holds -1 but not +1, so 1 gives the bound of its sign.
    if (compare_ten_billion(&accumulator) == 1) {
        if (!negative) {
            *out = 0x7fffffff;
        } else {
            *out = 0x80000000U;
        }
        if (SIZE_CODE(precision) == SIZE_WORD) {
            *out >>= 16;
            *out &= 0xffff;
        }
        return 0;
    }
    *out = binary_fraction(&accumulator);
    return 0;
}

int SHC_CDECL unsigned_times_ten(asmsh_value *v)
{
    unsigned int high;
    asmsh_value times_eight, times_two;

    times_eight.high = v->low >> 29;
    times_eight.low = v->low << 3;
    times_two.high = v->low >> 31;
    times_two.low = v->low << 1;
    high = v->high * 10 + times_two.high + times_eight.high;
    if (v->high > high) {
        return 1;
    } else {
        v->high = high;
    }
    if (times_two.low + times_eight.low < times_eight.low) {
        v->high++;
    }
    v->low = times_two.low + times_eight.low;
    return 0;
}

int SHC_CDECL add_small(asmsh_value *v, unsigned int n)
{
    if (v->low + n < v->low) {
        if (v->high + 1 < v->high) {
            return 1;
        } else {
            v->high++;
        }
    }
    v->low += n;
    return 0;
}

unsigned int SHC_CDECL binary_fraction(asmsh_value *value)
{
    const asmsh_suffix *precision;
    asmsh_value half_denominator;
    int i;
    unsigned int bit_mask, leading_three, rounding_tail;

    leading_three = 0;
    rounding_tail = 0;
    // A remainder of at least half of 10^10 sets the next bit. Subtracting
    // that half and doubling what is left readies the next.
    half_denominator.high = HALF_TEN_DIGITS_HIGH;
    half_denominator.low = HALF_TEN_DIGITS_LOW;
    precision = g_suffix;
    // The first three bits go apart, which leaves rounding_tail room for a
    // carry above its 31 bits.
    for (i = 3, bit_mask = 4; i > 0; i--, bit_mask >>= 1) {
        if (unsigned_ge(value, &half_denominator)) {
            subtract_unsigned(value, &half_denominator);
            leading_three += bit_mask;
        }
        double_unsigned(value);
    }
    if (SIZE_CODE(precision) == SIZE_WORD) {
        for (i = 31, bit_mask = 0x40000000U; i > 18; i--, bit_mask >>= 1) {
            if (unsigned_ge(value, &half_denominator)) {
                subtract_unsigned(value, &half_denominator);
                rounding_tail += bit_mask;
            }
            double_unsigned(value);
        }
        if (unsigned_ge(value, &half_denominator)) {
            if (value->high == half_denominator.high &&
                value->low == half_denominator.low) {
                if (rounding_tail & WORD_ROUND_UNIT) {
                    rounding_tail += WORD_ROUND_UNIT;
                }
            } else {
                rounding_tail += WORD_ROUND_UNIT;
            }
        }
    } else if (SIZE_CODE(precision) == SIZE_LONG) {
        for (i = 31, bit_mask = 0x40000000U; i > 0; i--, bit_mask >>= 1) {
            if (unsigned_ge(value, &half_denominator)) {
                subtract_unsigned(value, &half_denominator);
                rounding_tail += bit_mask;
            }
            double_unsigned(value);
        }
        if (unsigned_ge(value, &half_denominator)) {
            if (value->high == half_denominator.high &&
                value->low == half_denominator.low) {
                if (rounding_tail & 1) {
                    rounding_tail += 1;
                }
            } else {
                rounding_tail += 1;
            }
        }
    }
    // A carry out of the rounding would add to the first three bits. The
    // mask meant for it clears bit 28 and leaves bit 31, but parse_fixed
    // never passes a value that carries.
    if (rounding_tail & 0x80000000U) {
        rounding_tail &= 0xefffffffU;
        leading_three++;
    }
    rounding_tail >>= 3;
    leading_three <<= 28;
    rounding_tail |= leading_three;
    if (SIZE_CODE(precision) == SIZE_WORD) {
        rounding_tail >>= 16;
        rounding_tail &= 0xffff;
    }
    return rounding_tail;
}

int SHC_CDECL unsigned_ge(const asmsh_value *a, const asmsh_value *b)
{
    if (b->high < a->high) {
        return 1;
    } else if (b->high == a->high && b->low <= a->low) {
        return 1;
    } else {
        return 0;
    }
}

int SHC_CDECL compare_ten_billion(const asmsh_value *v)
{
    asmsh_value limit;

    limit.high = TEN_DIGITS_HIGH;
    limit.low = TEN_DIGITS_LOW;
    if (v->high > limit.high) {
        return 2;
    } else if (v->high == limit.high && v->low > limit.low) {
        return 2;
    } else if (v->high == limit.high && v->low == limit.low) {
        return 1;
    } else {
        return 0;
    }
}

void SHC_CDECL subtract_unsigned(asmsh_value *a, const asmsh_value *b)
{
    if (b->low > a->low) {
        a->high -= b->high + 1;
    } else {
        a->high -= b->high;
    }
    a->low -= b->low;
}

void SHC_CDECL double_unsigned(asmsh_value *v)
{
    v->high = (v->high << 1) + (v->low >> 31);
    v->low <<= 1;
}

// A mantissa rounds to nearest when the bit below the last kept is set,
// and the three below it are not all clear or the last kept bit is odd.
// For a single those are bits 7, 6 to 4 and 8 of word 0. For a double they
// are bits 10, 9 to 7 and 11 of word 1.
#define ROUND_SINGLE(m)                                                        \
    (((m)[0] & 0x80) &&                                                        \
     (((m)[0] & 0x70) || (!((m)[0] & 0x70) && ((m)[0] & 0x100))))
#define ROUND_DOUBLE(m)                                                        \
    (((m)[1] & 0x400) &&                                                       \
     (((m)[1] & 0x380) || (((m)[1] & 0xf00) == 0xc00 && !((m)[1] & 0x80))))

int SHC_CDECL parse_single(const char *text, int length, int *out)
{
    int ieee_exponent, negative, scan_step;
    UNUSED_LOCAL(int unused_value);
    int literal_result;
    char rounding_option, subnormal_setting;
    asmsh_mantissa unrounded_significand, result_mantissa;

    rounding_option = g_round_mode;
    if (!rounding_option) {
        if ((signed char)g_cpu == CPU_SH3E || (signed char)g_cpu == CPU_SH2E) {
            rounding_option = ROUND_ZERO;
        } else {
            rounding_option = ROUND_NEAREST;
        }
    }
    subnormal_setting = g_denormal_mode;
    if (!subnormal_setting) {
        if ((signed char)g_cpu == CPU_SH3E || (signed char)g_cpu == CPU_SH2E) {
            subnormal_setting = DENORMALIZE_OFF;
        } else {
            subnormal_setting = DENORMALIZE_ON;
        }
    }
    out[0] = 0;
    literal_result = scan_float(text, length, g_single_marker, result_mantissa,
                                &ieee_exponent, &negative);
    switch (literal_result) {
    case 0:
        if (ieee_exponent == 0) {
            for (scan_step = 0; scan_step < MANTISSA_WORDS; scan_step++) {
                if (result_mantissa[scan_step]) {
                    break;
                }
            }
            if (scan_step >= MANTISSA_WORDS) {
                if (negative) {
                    out[0] |= 0x80000000U;
                }
                return 0;
            }
        }
        unrounded_significand[0] = result_mantissa[0];
        unrounded_significand[1] = result_mantissa[1];
        unrounded_significand[2] = result_mantissa[2];
        if (rounding_option == ROUND_NEAREST && ROUND_SINGLE(result_mantissa)) {
            if (add_mantissa(result_mantissa, g_single_ulp)) {
                ieee_exponent++;
                shift_mantissa_right(result_mantissa);
                result_mantissa[0] |= 0x80000000U;
            }
        }
        ieee_exponent += SINGLE_BIAS;
        if (ieee_exponent <= 0) {
            goto denormal;
        } else if (ieee_exponent >= SINGLE_INFINITY) {
            goto overflow;
        }
        out[0] = ((unsigned int)ieee_exponent << 23) & 0x7f800000U;
        out[0] |= ((result_mantissa[0] >> 8) & 0x7fffff);
        break;
    case LITERAL_RANGE:
        // The originals jump once more after this goto and after the next,
        // and hold a case for LITERAL_UNDERFLOW. VC4.0 at /Od builds those
        // 15 bytes only from the dead breaks and the case.
        goto overflow;
        break;
    case LITERAL_UNDERFLOW:
        goto finish;
        break;
    default:
        goto finish;
    }
    if (negative) {
        out[0] |= 0x80000000U;
    }
    return literal_result;
overflow:
    literal_result = LITERAL_FLOAT_OVERFLOW;
    out[0] = 0x7f800000U;
    if (negative) {
        out[0] |= 0x80000000U;
    }
    return literal_result;
denormal:
    if (subnormal_setting == DENORMALIZE_ON) {
        if (ieee_exponent < SINGLE_LEAST) {
            literal_result = LITERAL_UNDERFLOW;
            goto finish;
        }
        // A denormal rounds once, from the scanner's bits shifted into the
        // fraction.
        result_mantissa[0] = unrounded_significand[0];
        result_mantissa[1] = unrounded_significand[1];
        result_mantissa[2] = unrounded_significand[2];
        literal_result = LITERAL_DENORMAL;
        for (scan_step = 0; scan_step >= ieee_exponent; scan_step--) {
            shift_mantissa_right(result_mantissa);
        }
        if (rounding_option == ROUND_NEAREST && ROUND_SINGLE(result_mantissa)) {
            add_mantissa(result_mantissa, g_single_ulp);
            if (result_mantissa[0] & 0x80000000U) {
                ieee_exponent = 1;
                out[0] = ((unsigned int)ieee_exponent << 23) & 0x7f800000U;
                literal_result = 0;
            }
        }
        if (ieee_exponent == SINGLE_LEAST &&
            !((result_mantissa[0] >> 8) & 0x7fffff)) {
            literal_result = LITERAL_UNDERFLOW;
            goto finish;
        }
        out[0] |= ((result_mantissa[0] >> 8) & 0x7fffff);
    } else {
        literal_result = LITERAL_UNDERFLOW;
    }
finish:
    if (negative) {
        out[0] |= 0x80000000U;
    }
    return literal_result;
}

int SHC_CDECL scan_float(const char *text, int length, const char *marker,
                         asmsh_mantissa mantissa, int *binary_exponent,
                         int *negative)
{
    int power_of_ten, exponent_sign;
    UNUSED_LOCAL(int unused_slot);
    int fraction_scale;

#if !defined(_MSC_VER)
    // The original leaves exponent_sign unset without a written exponent,
    // where it multiplies a power of 0.
    exponent_sign = 1;
#endif
    *binary_exponent = 0;
    *negative = 0;
    mantissa[0] = 0;
    mantissa[1] = 0;
    mantissa[2] = 0;
    // Only an F and a quote both wrong refuse the prefix.
    if (FOLD(*text) != 'f' && text[1] != '\'') {
        return LITERAL_INVALID;
    }
    text += 2;
    length -= 2;
    if (length < 1) {
        return LITERAL_EMPTY;
    }
    if (*text == '+') {
        text++;
        length--;
    } else if (*text == '-') {
        text++;
        length--;
        *negative = 1;
    }
    if (*text != '.') {
        if (!CTYPE_IS((int)*text, CTYPE_DIGIT)) {
            return LITERAL_INVALID;
        }
        while (length > 0) {
            if (CTYPE_IS((int)*text, CTYPE_DIGIT)) {
                if (scale_ten(mantissa, binary_exponent)) {
                    goto overflow;
                }
                accumulate_digit(mantissa, binary_exponent, *text - '0');
                text++;
                length--;
            } else {
                break;
            }
        }
    } else if (!CTYPE_IS((int)text[1], CTYPE_DIGIT)) {
        return LITERAL_INVALID;
    }
    fraction_scale = 0;
    if (*text == '.' && length > 0) {
        text++;
        length--;
        while (length > 0) {
            if (CTYPE_IS((int)*text, CTYPE_DIGIT)) {
                if (scale_ten(mantissa, binary_exponent)) {
                    goto overflow;
                }
                accumulate_digit(mantissa, binary_exponent, *text - '0');
                fraction_scale--;
                text++;
                length--;
            } else {
                break;
            }
        }
    }
    if (*marker == FOLD(*text)) {
        text++;
        length--;
    } else if (*++marker != ' ') {
        return LITERAL_INVALID;
    }
    if (length >= 1) {
        exponent_sign = 1;
        if (*text == '+') {
            text++;
            length--;
        } else if (*text == '-') {
            exponent_sign = -1;
            text++;
            length--;
        }
        if (length < 1) {
            return LITERAL_INVALID;
        }
    }
    power_of_ten = 0;
    while (length > 0) {
        if (CTYPE_IS((int)*text, CTYPE_DIGIT)) {
            power_of_ten = power_of_ten * 10 + (*text - '0');
            if (power_of_ten > EXPONENT_LIMIT) {
                if (exponent_sign > 0) {
                    goto overflow;
                } else {
                    goto underflow;
                }
            }
            text++;
            length--;
        } else {
            break;
        }
    }
    if (length != 0) {
        return LITERAL_INVALID;
    }
    power_of_ten = exponent_sign * power_of_ten + fraction_scale;
    if (power_of_ten > 0) {
        while (power_of_ten >= 4) {
            power_of_ten -= 4;
            if (scale_four_digits(mantissa, binary_exponent)) {
                goto overflow;
            }
        }
        while (power_of_ten--) {
            if (scale_ten(mantissa, binary_exponent)) {
                goto overflow;
            }
        }
    } else if (power_of_ten < 0) {
        while (power_of_ten <= -4) {
            power_of_ten += 4;
            if (divide_four_digits(mantissa, binary_exponent)) {
                goto underflow;
            }
        }
        while (power_of_ten++) {
            if (divide_ten(mantissa, binary_exponent)) {
                goto underflow;
            }
        }
    }
    return 0;
    // Both originals leave through these two returns. With a return at each
    // goto instead, the code of each release is 20 bytes longer.
overflow:
    return LITERAL_RANGE;
underflow:
    return LITERAL_UNDERFLOW;
}

int SHC_CDECL scale_ten(asmsh_mantissa mantissa, int *exponent)
{
    asmsh_mantissa quarter;

    // 10x is (x + x/4) * 8. The shift drops the two lowest bits of x.
    quarter[0] = mantissa[0];
    quarter[1] = mantissa[1];
    quarter[2] = mantissa[2];
    quarter[2] >>= 2;
    quarter[2] |= quarter[1] << 30;
    quarter[1] >>= 2;
    quarter[1] |= quarter[0] << 30;
    quarter[0] >>= 2;
    if (add_mantissa(mantissa, quarter)) {
        *exponent += 4;
        shift_mantissa_right(mantissa);
        mantissa[0] |= 0x80000000U;
    } else {
        *exponent += 3;
    }
    normalize_mantissa(mantissa, exponent, MANTISSA_WORDS);
    if (*exponent > MAX_EXPONENT) {
        return 1;
    }
    return 0;
}

// The halves of the mantissa's words, the high half of word 0 first.
typedef unsigned int asmsh_half_products[6];

int SHC_CDECL scale_four_digits(asmsh_mantissa mantissa, int *exponent)
{
    asmsh_half_products part;

    // Each halfword times 10000 fits a word. The carries go up from the
    // low end before the exponent is chosen.
    part[0] = (mantissa[0] >> 16) * 10000;
    part[1] = (mantissa[0] & 0xffff) * 10000;
    part[2] = (mantissa[1] >> 16) * 10000;
    part[3] = (mantissa[1] & 0xffff) * 10000;
    part[4] = (mantissa[2] >> 16) * 10000;
    part[5] = (mantissa[2] & 0xffff) * 10000;
    part[4] += part[5] >> 16;
    part[3] += part[4] >> 16;
    part[2] += part[3] >> 16;
    part[1] += part[2] >> 16;
    part[0] += part[1] >> 16;
    if (part[0] & 0x80000000U) {
        *exponent += 16;
        mantissa[0] = part[0];
        mantissa[1] = (part[1] << 16) | (part[2] & 0xffff);
        mantissa[2] = (part[3] << 16) | (part[4] & 0xffff);
    } else if (part[0] & 0x40000000U) {
        *exponent += 15;
        mantissa[0] = (part[0] << 16) | (part[1] & 0xffff);
        mantissa[1] = (part[2] << 16) | (part[3] & 0xffff);
        mantissa[2] = (part[4] << 16) | (part[5] & 0xffff);
        mantissa[2] = (mantissa[2] >> 15) | (mantissa[1] << 17);
        mantissa[1] = (mantissa[1] >> 15) | (mantissa[0] << 17);
        mantissa[0] = ((part[0] << 1) & 0xffff0000U) | (mantissa[0] >> 15);
    } else if (part[0] & 0x20000000U) {
        *exponent += 14;
        mantissa[0] = (part[0] << 16) | (part[1] & 0xffff);
        mantissa[1] = (part[2] << 16) | (part[3] & 0xffff);
        mantissa[2] = (part[4] << 16) | (part[5] & 0xffff);
        mantissa[2] = (mantissa[1] << 18) | (mantissa[2] >> 14);
        mantissa[1] = (mantissa[1] >> 14) | (mantissa[0] << 18);
        mantissa[0] = ((part[0] << 2) & 0xffff0000U) | (mantissa[0] >> 14);
    } else {
        *exponent += 13;
        mantissa[0] = (part[0] << 16) | (part[1] & 0xffff);
        mantissa[1] = (part[2] << 16) | (part[3] & 0xffff);
        mantissa[2] = (part[4] << 16) | (part[5] & 0xffff);
        mantissa[2] = (mantissa[2] >> 13) | (mantissa[1] << 19);
        mantissa[1] = (mantissa[1] >> 13) | (mantissa[0] << 19);
        mantissa[0] = ((part[0] << 3) & 0xffff0000U) | (mantissa[0] >> 13);
    }
    normalize_mantissa(mantissa, exponent, MANTISSA_WORDS);
    if (*exponent > MAX_EXPONENT) {
        return 1;
    }
    return 0;
}

int SHC_CDECL accumulate_digit(asmsh_mantissa mantissa, int *exponent,
                               int digit)
{
    int power, i;
    asmsh_mantissa add_value;

    if (!digit) {
        return 0;
    }
    // At power 7, bit 24 of add_value[0] is worth 1.
    power = 7;
    add_value[0] = (unsigned int)(digit & 0xff) << 24;
    add_value[1] = 0;
    add_value[2] = 0;
    normalize_mantissa(add_value, &power, MANTISSA_WORDS);
    // The sum is taken at the larger exponent.
    if (*exponent > power) {
        for (i = *exponent - power; i > 0; i--) {
            shift_mantissa_right(add_value);
        }
    } else if (*exponent < power) {
        for (i = power - *exponent; i > 0; i--) {
            shift_mantissa_right(mantissa);
        }
        *exponent = power;
    }
    if (add_mantissa(mantissa, add_value)) {
        (*exponent)++;
        shift_mantissa_right(mantissa);
        mantissa[0] |= 0x80000000U;
    }
    return 0;
}

int SHC_CDECL add_mantissa(asmsh_mantissa a, const asmsh_mantissa b)
{
    unsigned int right, left, carry;
    unsigned int parts[6];

    // parts[2 * k] sums the low halves of a[k] and b[k], and
    // parts[2 * k + 1] their high halves. Bit 16 of each sum is its carry
    // into the half above.
    right = b[2] & 0xffff;
    left = a[2] & 0xffff;
    parts[4] = left + right;
    carry = parts[4] >> 16;
    right = b[2] >> 16;
    left = a[2] >> 16;
    parts[5] = carry + left + right;
    carry = parts[5] >> 16;
    right = b[1] & 0xffff;
    left = a[1] & 0xffff;
    parts[2] = carry + left + right;
    carry = parts[2] >> 16;
    right = b[1] >> 16;
    left = a[1] >> 16;
    parts[3] = carry + left + right;
    carry = parts[3] >> 16;
    right = b[0] & 0xffff;
    left = a[0] & 0xffff;
    parts[0] = carry + left + right;
    carry = parts[0] >> 16;
    right = b[0] >> 16;
    left = a[0] >> 16;
    parts[1] = carry + left + right;
    carry = parts[1] >> 16;
    a[2] = parts[4] & 0xffff;
    a[2] |= parts[5] << 16;
    a[1] = parts[2] & 0xffff;
    a[1] |= parts[3] << 16;
    a[0] = parts[0] & 0xffff;
    a[0] |= parts[1] << 16;
    return carry;
}

int SHC_CDECL divide_ten(asmsh_mantissa mantissa, int *exponent)
{
    unsigned int part;
    asmsh_mantissa quotient;

    // Each halfword below the high word joins the remainder before it in a
    // 32-bit dividend, and the last remainder is dropped.
    quotient[0] = mantissa[0] / 10;
    part = (mantissa[0] % 10) << 16;
    part |= mantissa[1] >> 16;
    quotient[1] = (part / 10) << 16;
    part = (part % 10) << 16;
    mantissa[1] = (mantissa[1] & 0xffff) | part;
    quotient[1] |= mantissa[1] / 10;
    part = (mantissa[1] % 10) << 16;
    part |= mantissa[2] >> 16;
    quotient[2] = (part / 10) << 16;
    part = (part % 10) << 16;
    mantissa[2] = (mantissa[2] & 0xffff) | part;
    quotient[2] |= mantissa[2] / 10;
    mantissa[0] = quotient[0];
    mantissa[1] = quotient[1];
    mantissa[2] = quotient[2];
    if (normalize_mantissa(mantissa, exponent, MANTISSA_WORDS)) {
        return -1;
    }
    return 0;
}

int SHC_CDECL divide_four_digits(asmsh_mantissa mantissa, int *exponent)
{
    unsigned int part;
    asmsh_mantissa quotient;

    // The division goes by halfwords as divide_ten's does.
    quotient[0] = mantissa[0] / 10000;
    part = (mantissa[0] % 10000) << 16;
    part |= mantissa[1] >> 16;
    quotient[1] = (part / 10000) << 16;
    part = (part % 10000) << 16;
    mantissa[1] = (mantissa[1] & 0xffff) | part;
    quotient[1] |= mantissa[1] / 10000;
    part = (mantissa[1] % 10000) << 16;
    part |= mantissa[2] >> 16;
    quotient[2] = (part / 10000) << 16;
    part = (part % 10000) << 16;
    mantissa[2] = (mantissa[2] & 0xffff) | part;
    quotient[2] |= mantissa[2] / 10000;
    // A normalized value divided by 10000 has its top bit at bit 18 or 17.
    // A smaller one moves up 16 places here, and normalize_mantissa moves
    // it the rest of the way.
    if (quotient[0] & 0x40000) {
        *exponent -= 13;
        mantissa[0] = (quotient[0] << 13) | (quotient[1] >> 19);
        mantissa[1] = (quotient[1] << 13) | (quotient[2] >> 19);
        mantissa[2] = quotient[2] << 13;
    } else if (quotient[0] & 0x20000) {
        *exponent -= 14;
        mantissa[0] = (quotient[0] << 14) | (quotient[1] >> 18);
        mantissa[1] = (quotient[1] << 14) | (quotient[2] >> 18);
        mantissa[2] = quotient[2] << 14;
    } else if (quotient[0] & 0x10000) {
        *exponent -= 15;
        mantissa[0] = (quotient[0] << 15) | (quotient[1] >> 17);
        mantissa[1] = (quotient[1] << 15) | (quotient[2] >> 17);
        mantissa[2] = quotient[2] << 15;
    } else {
        *exponent -= 16;
        mantissa[0] = (quotient[0] << 16) | (quotient[1] >> 16);
        mantissa[1] = (quotient[1] << 16) | (quotient[2] >> 16);
        mantissa[2] = quotient[2] << 16;
    }
    if (normalize_mantissa(mantissa, exponent, MANTISSA_WORDS)) {
        return -1;
    }
    return 0;
}

void SHC_CDECL shift_mantissa_right(asmsh_mantissa mantissa)
{
    mantissa[2] >>= 1;
    if (mantissa[1] & 1) {
        mantissa[2] |= 0x80000000U;
    }
    mantissa[1] >>= 1;
    if (mantissa[0] & 1) {
        mantissa[1] |= 0x80000000U;
    }
    mantissa[0] >>= 1;
}

void SHC_CDECL shift_mantissa_left(asmsh_mantissa mantissa)
{
    mantissa[0] <<= 1;
    if (mantissa[1] & 0x80000000U) {
        mantissa[0] |= 1;
    }
    mantissa[1] <<= 1;
    if (mantissa[2] & 0x80000000U) {
        mantissa[1] |= 1;
    }
    mantissa[2] <<= 1;
}

// The exponent below which a normalized mantissa underflows.
#define MIN_EXPONENT (-32836)

int SHC_CDECL normalize_mantissa(asmsh_mantissa mantissa, int *exponent,
                                 int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if (mantissa[i] != 0) {
            break;
        }
    }
    if (i >= count) {
        *exponent = 0;
        return 0;
    }
    if (mantissa[0] & 0x80000000U) {
        // The leading one is in place.
    } else if (mantissa[0] & 0x40000000U) {
        mantissa[0] <<= 1;
        mantissa[0] |= mantissa[1] >> 31;
        mantissa[1] <<= 1;
        mantissa[1] |= mantissa[2] >> 31;
        mantissa[2] <<= 1;
        *exponent -= 1;
    } else if (mantissa[0] & 0x20000000U) {
        mantissa[0] <<= 2;
        mantissa[0] |= mantissa[1] >> 30;
        mantissa[1] <<= 2;
        mantissa[1] |= mantissa[2] >> 30;
        mantissa[2] <<= 2;
        *exponent -= 2;
    } else if (mantissa[0] & 0x10000000U) {
        mantissa[0] <<= 3;
        mantissa[0] |= mantissa[1] >> 29;
        mantissa[1] <<= 3;
        mantissa[1] |= mantissa[2] >> 29;
        mantissa[2] <<= 3;
        *exponent -= 3;
    } else {
        mantissa[0] <<= 4;
        mantissa[0] |= mantissa[1] >> 28;
        mantissa[1] <<= 4;
        mantissa[1] |= mantissa[2] >> 28;
        mantissa[2] <<= 4;
        *exponent -= 4;
        while (!(mantissa[0] & 0x80000000U)) {
            shift_mantissa_left(mantissa);
            (*exponent)--;
        }
    }
    if (*exponent < MIN_EXPONENT) {
        return -1;
    }
    return 0;
}

int SHC_CDECL parse_double(const char *text, int length, int *out)
{
    int ieee_exponent, negative, scan_step;
    UNUSED_LOCAL(int unused_value);
    int literal_result;
    char rounding_option, subnormal_setting;
    asmsh_mantissa unrounded_significand, result_mantissa;

    rounding_option = g_round_mode;
    if (!rounding_option) {
        if ((signed char)g_cpu == CPU_SH3E || (signed char)g_cpu == CPU_SH2E) {
            rounding_option = ROUND_ZERO;
        } else {
            rounding_option = ROUND_NEAREST;
        }
    }
    subnormal_setting = g_denormal_mode;
    if (!subnormal_setting) {
        if ((signed char)g_cpu == CPU_SH3E || (signed char)g_cpu == CPU_SH2E) {
            subnormal_setting = DENORMALIZE_OFF;
        } else {
            subnormal_setting = DENORMALIZE_ON;
        }
    }
    out[0] = 0;
    out[1] = 0;
    literal_result = scan_float(text, length, g_double_marker, result_mantissa,
                                &ieee_exponent, &negative);
    switch (literal_result) {
    case 0:
        if (ieee_exponent == 0) {
            for (scan_step = 0; scan_step < MANTISSA_WORDS; scan_step++) {
                if (result_mantissa[scan_step]) {
                    break;
                }
            }
            if (scan_step >= MANTISSA_WORDS) {
                if (negative) {
                    out[0] |= 0x80000000U;
                }
                return 0;
            }
        }
        unrounded_significand[0] = result_mantissa[0];
        unrounded_significand[1] = result_mantissa[1];
        unrounded_significand[2] = result_mantissa[2];
        if (rounding_option == ROUND_NEAREST && ROUND_DOUBLE(result_mantissa)) {
            if (add_mantissa(result_mantissa, g_double_ulp)) {
                ieee_exponent++;
                shift_mantissa_right(result_mantissa);
                result_mantissa[0] |= 0x80000000U;
            }
        }
        ieee_exponent += DOUBLE_BIAS;
        if (ieee_exponent <= 0) {
            goto denormal;
        } else if (ieee_exponent >= DOUBLE_INFINITY) {
            goto overflow;
        }
        out[0] = ((unsigned int)ieee_exponent << 20) & 0x7ff00000U;
        out[0] |= ((result_mantissa[0] >> 11) & 0xfffff);
        out[1] |= ((result_mantissa[0] << 21) & 0xffe00000U);
        out[1] |= ((result_mantissa[1] >> 11) & 0x1fffff);
        break;
    case LITERAL_RANGE:
        // The dead break builds the originals' second jump, as in
        // parse_single.
        goto overflow;
        break;
    default:
        goto finish;
    }
    if (negative) {
        out[0] |= 0x80000000U;
    }
    return literal_result;
overflow:
    literal_result = LITERAL_FLOAT_OVERFLOW;
    out[0] = 0x7ff00000U;
    if (negative) {
        out[0] |= 0x80000000U;
    }
    return literal_result;
denormal:
    if (subnormal_setting == DENORMALIZE_ON) {
        if (ieee_exponent < DOUBLE_LEAST) {
            literal_result = LITERAL_UNDERFLOW;
            goto finish;
        }
        // A denormal rounds once, as in parse_single.
        result_mantissa[0] = unrounded_significand[0];
        result_mantissa[1] = unrounded_significand[1];
        result_mantissa[2] = unrounded_significand[2];
        literal_result = LITERAL_DENORMAL;
        for (scan_step = 0; scan_step >= ieee_exponent; scan_step--) {
            shift_mantissa_right(result_mantissa);
        }
        if (rounding_option == ROUND_NEAREST && ROUND_DOUBLE(result_mantissa)) {
            add_mantissa(result_mantissa, g_double_ulp);
            if (result_mantissa[0] & 0x80000000U) {
                ieee_exponent = 1;
                out[0] = ((unsigned int)ieee_exponent << 20) & 0x7ff00000U;
                literal_result = 0;
            }
        }
        if (ieee_exponent == DOUBLE_LEAST && !result_mantissa[0] &&
            !((result_mantissa[1] >> 11) & 0x1fffff)) {
            literal_result = LITERAL_UNDERFLOW;
            goto finish;
        }
        out[0] |= ((result_mantissa[0] >> 11) & 0xfffff);
        out[1] |= ((result_mantissa[0] << 21) & 0xffe00000U);
        out[1] |= ((result_mantissa[1] >> 11) & 0x1fffff);
    } else {
        literal_result = LITERAL_UNDERFLOW;
    }
finish:
    if (negative) {
        out[0] |= 0x80000000U;
    }
    return literal_result;
}

int SHC_CDECL parse_hex_double(const char *text, int length, unsigned int *out)
{
    int invalid, result, word, discard;
    int first_pos[2], end_pos[2];
    unsigned int *dst;

    invalid = 0;
    result = 0;
    *out = 0;
    dst = out;
    while (*text == '0') {
        text++;
        length--;
    }
    if (length > 16) {
        discard = length - 16;
        text += discard;
        result = LITERAL_RANGE;
        length = 16;
    }
    // The digits of each word run from first_pos up to end_pos, counted
    // from 1. A word without digits runs from 0 to 0. The originals test
    // the length again for the second arm, and VC4.0 at /Od builds those 10
    // bytes only while the test is written.
    if (length > 8) {
        first_pos[1] = length - 7;
        end_pos[1] = length + 1;
        first_pos[0] = 1;
        end_pos[0] = first_pos[1];
    } else if (length <= 8) {
        first_pos[1] = 1;
        end_pos[1] = length + 1;
        first_pos[0] = end_pos[0] = 0;
    }
    for (word = 0; word < 2; word++) {
        *out = 0;
        for (; first_pos[word] < end_pos[word] && !invalid; first_pos[word]++) {
            if (CTYPE_IS((int)*text, CTYPE_HEX)) {
                *out = (*out << 4) + HEX_VALUE(*text);
            } else {
                invalid = 1;
            }
            text++;
        }
        out++;
    }
    if (invalid) {
        dst[0] = 0;
        dst[1] = 0;
        result = LITERAL_INVALID;
    }
    return result;
}
