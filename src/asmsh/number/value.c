// The 64-bit arithmetic of expressions. The additions and subtractions work
// a word at a time and a word a halfword at a time, as the original does,
// with its faults.
#include "asmsh_number.h"

int SHC_CDECL value_sign_extend(asmsh_value *value, int width)
{
    switch (width) {
    case 1:
        if (value->low & 0x80) {
            value->high = ~0U;
            value->low |= 0xffffff00U;
        } else {
            value->high = 0;
            value->low &= 0xffU;
        }
        break;
    case 2:
        if (value->low & 0x8000) {
            value->high = ~0U;
            value->low |= 0xffff0000U;
        } else {
            value->high = 0;
            value->low &= 0xffffU;
        }
        break;
    case 4:
        value->high = ((int)value->low < 0) ? ~0U : 0;
        break;
    case 8:
        break;
    default:
        return -1;
    }
    return 0;
}

int SHC_CDECL value_add(const asmsh_value *a, const asmsh_value *b,
                        asmsh_value *out)
{
    asmsh_value left, right, result;
    int status;

    left.high = a->high;
    left.low = a->low;
    right.high = b->high;
    right.low = b->low;
    result.high = right.high;
    result.low = right.low;
    status = add_word(&result.low, left.low);
    if (status & ARITHMETIC_CARRY) {
        status = add_word(&result.high, 1);
    } else {
        status = 0;
    }
    status |= add_word(&result.high, left.high);
    out->high = result.high;
    out->low = result.low;
    status &= ARITHMETIC_OVERFLOW;
    return status;
}

int SHC_CDECL add_word(unsigned int *word, unsigned int addend)
{
    unsigned int low, high;
    int status;

    low = *word;
    high = (int)*word >> 16;
    status = add_half(&low, addend);
    if (status & ARITHMETIC_CARRY) {
        status = add_half(&high, 1);
    } else {
        status = 0;
    }
    status |= add_half(&high, (int)addend >> 16);
    *word = (high << 16) | low;
    return status;
}

int SHC_CDECL add_half(unsigned int *half, unsigned int addend)
{
    int lhs, rhs, sum;
    int status;

    rhs = (addend & 0x8000) == 0x8000;
    lhs = (*half & 0x8000) == 0x8000;
    *half = (*half + addend) & 0xffff;
    sum = (*half & 0x8000) == 0x8000;
    if ((rhs && lhs && !sum) || (!rhs && !lhs && sum)) {
        status = ARITHMETIC_OVERFLOW;
    } else {
        status = 0;
    }
    if ((rhs && lhs) || (!sum && lhs) || (rhs && !sum)) {
        status |= ARITHMETIC_CARRY;
    } else {
        // R10's original jumps past this empty arm. VC4.0 at /Od builds the
        // jump only while the arm is written.
    }
    return status;
}

int SHC_CDECL value_subtract(const asmsh_value *a, const asmsh_value *b,
                             asmsh_value *out)
{
    asmsh_value left, right, result;
    int status;

    left.high = a->high;
    left.low = a->low;
    right.high = b->high;
    right.low = b->low;
    result.high = left.high;
    result.low = left.low;
    status = subtract_word(&result.low, right.low);
    if (status & ARITHMETIC_CARRY) {
        status = subtract_word(&result.high, 1);
    } else {
        status = 0;
    }
    status |= subtract_word(&result.high, right.high);
    out->high = result.high;
    out->low = result.low;
    return status & ARITHMETIC_OVERFLOW;
}

int SHC_CDECL subtract_half(unsigned int *half, unsigned int subtrahend)
{
    int lhs, rhs, difference;
    int status;

    rhs = (subtrahend & 0x8000) == 0x8000;
    lhs = (*half & 0x8000) == 0x8000;
    *half = (*half - subtrahend) & 0xffff;
    difference = *half & 0x8000;
    if ((!rhs && lhs && !difference) || (rhs && !lhs && difference)) {
        status = ARITHMETIC_OVERFLOW;
    } else {
        status = 0;
    }
    if ((rhs && !lhs) || (difference && !lhs) || (rhs && difference)) {
        status |= ARITHMETIC_CARRY;
    } else {
        // R10's original jumps past this empty arm. VC4.0 at /Od builds the
        // jump only while the arm is written.
    }
    return status;
}

int SHC_CDECL subtract_word(unsigned int *word, unsigned int subtrahend)
{
    unsigned int low, high;
    int status;

    low = *word;
    high = (int)*word >> 16;
    status = subtract_half(&low, subtrahend);
    if (status & ARITHMETIC_CARRY) {
        status = subtract_half(&high, 1);
    } else {
        status = 0;
    }
    status |= subtract_half(&high, (int)subtrahend >> 16);
    *word = (high << 16) | low;
    return status;
}

// A partial product, read as its product shifted left 32 bits: the
// product's low word lands in shifted.high, shifted.low stays 0, and the
// product's high word, upper, falls off the top.
typedef union asmsh_partial_product {
    asmsh_value product;
    struct {
        unsigned int upper;
        asmsh_value shifted;
    } cross;
} asmsh_partial_product;

int SHC_CDECL value_multiply(const asmsh_value *a, const asmsh_value *b,
                             asmsh_value *out)
{
    int status_flags, sign, status;
    asmsh_value input_b, input_a;
    asmsh_partial_product partial;
    asmsh_value abs_y, *yptr;
    asmsh_value abs_x, *xptr;

    input_a.high = a->high;
    input_a.low = a->low;
    input_b.high = b->high;
    input_b.low = b->low;
    partial.product.high = partial.product.low = partial.cross.shifted.low =
        out->high = out->low = 0;
    sign = 1;
    // Nothing reads xptr or yptr. R10's original stores them, and VC4.0 at
    // /Od builds the stores only while they are written.
    xptr = &input_a;
    if (input_a.high & 0x80000000U) {
        abs_x.high = abs_x.low = 0;
        value_negate(&input_a, &abs_x);
        xptr = &abs_x;
        sign *= -1;
    } else {
        abs_x.high = input_a.high;
        abs_x.low = input_a.low;
    }
    yptr = &input_b;
    if (input_b.high & 0x80000000U) {
        abs_y.high = abs_y.low = 0;
        value_negate(&input_b, &abs_y);
        yptr = &abs_y;
        sign *= -1;
    } else {
        abs_y.high = input_b.high;
        abs_y.low = input_b.low;
    }
    (void)xptr;
    (void)yptr;
    status_flags = multiply_words(&abs_x.low, &abs_y.low, &partial.product);
    if (status_flags & ARITHMETIC_CARRY) {
        status = ARITHMETIC_OVERFLOW;
        return status;
    } else {
        out->high = partial.product.high;
        out->low = partial.product.low;
    }
    if (abs_x.high && abs_y.high) {
        status = ARITHMETIC_OVERFLOW;
        return status;
    }
    status_flags = multiply_words(&abs_x.high, &abs_y.low, &partial.product);
    if ((status_flags & ARITHMETIC_CARRY) ||
        value_compare(&partial.product, &g_cross_limit) > 0) {
        status = ARITHMETIC_OVERFLOW;
        return status;
    }
    status_flags = value_add(out, &partial.cross.shifted, out);
    if (status_flags & ARITHMETIC_CARRY) {
        status = 0;
        return status;
    }
    status_flags = multiply_words(&abs_x.low, &abs_y.high, &partial.product);
    if ((status_flags & ARITHMETIC_CARRY) ||
        value_compare(&partial.product, &g_cross_limit) > 0) {
        status = ARITHMETIC_OVERFLOW;
        return status;
    }
    status_flags = value_add(out, &partial.cross.shifted, out);
    if (status_flags & ARITHMETIC_CARRY) {
        status = ARITHMETIC_OVERFLOW;
        return status;
    }
    if (out->high & 0x80000000U) {
        status = ARITHMETIC_OVERFLOW;
        return status;
    }
    if (sign == -1) {
        status_flags |= value_negate(out, out);
    }
    if (status_flags & ARITHMETIC_OVERFLOW) {
        out->high = out->low = 0;
    }
    return status_flags;
}

// The bits of a value, one quotient bit for each.
#define VALUE_BITS 64

int SHC_CDECL value_divide(const asmsh_value *a, const asmsh_value *b,
                           asmsh_value *out)
{
    asmsh_value dividend, magnitude, rem, x, y;
    asmsh_value *divisor_pointer;
    int sign, j, bit;

    x.high = a->high;
    x.low = a->low;
    y.high = b->high;
    y.low = b->low;
    sign = 1;
    dividend.high = x.high;
    dividend.low = x.low;
    if (x.high & 0x80000000U) {
        value_negate(&dividend, &dividend);
        sign = -sign;
    }
    divisor_pointer = &y;
    if (y.high & 0x80000000U) {
        magnitude.high = magnitude.low = 0;
        value_negate(&y, &magnitude);
        divisor_pointer = &magnitude;
        sign = -sign;
    }
    if (!divisor_pointer->high && !divisor_pointer->low) {
        return ARITHMETIC_DIVIDE_BY_ZERO;
    }
    rem.high = rem.low = 0;
    out->high = out->low = 0;
    // Each pass brings the dividend's next bit down into rem, and appends
    // one quotient bit to out.
    for (j = 1; j <= VALUE_BITS; j++) {
        value_shift_left_one(&rem, &rem);
        rem.low |= (dividend.high & 0x80000000U) == 0x80000000U;
        value_shift_left_one(&dividend, &dividend);
        bit = 0;
        if (value_compare(&rem, divisor_pointer) >= 0) {
            value_subtract(&rem, divisor_pointer, &rem);
            bit = 1;
        }
        value_shift_left_one(out, out);
        out->low |= bit;
    }
    if (sign == -1) {
        value_negate(out, out);
    }
    return 0;
}

int SHC_CDECL value_shift_left_one(const asmsh_value *a, asmsh_value *out)
{
    int carry;

    carry = (a->high & 0x80000000U) == 0x80000000U;
    out->high = (a->high << 1) | ((a->low & 0x80000000U) == 0x80000000U);
    out->low = a->low << 1;
    return carry;
}

int SHC_CDECL value_compare(const asmsh_value *a, const asmsh_value *b)
{
    // R10's original orders the low words through copies of a and b, and
    // returns through sign. R26's tests the low words for equality as int,
    // then loads them again as unsigned to order them. VC4.0 builds both
    // only from the copies and the casts.
    int sign;
    const asmsh_value *x;
    const asmsh_value *y;

    if (a->high == b->high) {
        x = a;
        y = b;
        if (*(const int *)&a->low == *(const int *)&b->low) {
            sign = 0;
        } else if (x->low > y->low) {
            sign = 1;
        } else {
            sign = -1;
        }
    } else if ((int)a->high > (int)b->high) {
        sign = 1;
    } else {
        sign = -1;
    }
    return sign;
}

int SHC_CDECL value_negate(const asmsh_value *a, asmsh_value *out)
{
    return value_subtract(&g_zero, a, out);
}

int SHC_CDECL value_not(const asmsh_value *a, asmsh_value *out)
{
    unsigned int ah, al;

    ah = a->high;
    al = a->low;
    out->high = ~ah;
    out->low = ~al;
    return 0;
}

int SHC_CDECL value_and(const asmsh_value *a, const asmsh_value *b,
                        asmsh_value *out)
{
    unsigned int hi_a, lo_a, hi_b, lo_b;

    hi_a = a->high;
    lo_a = a->low;
    hi_b = b->high;
    lo_b = b->low;
    out->high = hi_a & hi_b;
    out->low = lo_a & lo_b;
    return 0;
}

int SHC_CDECL value_or(const asmsh_value *a, const asmsh_value *b,
                       asmsh_value *out)
{
    unsigned int hi_a, lo_a, hi_b, lo_b;

    hi_a = a->high;
    lo_a = a->low;
    hi_b = b->high;
    lo_b = b->low;
    out->high = hi_a | hi_b;
    out->low = lo_a | lo_b;
    return 0;
}

int SHC_CDECL value_xor(const asmsh_value *a, const asmsh_value *b,
                        asmsh_value *out)
{
    unsigned int hi_a, lo_a, hi_b, lo_b;

    hi_a = a->high;
    lo_a = a->low;
    hi_b = b->high;
    lo_b = b->low;
    out->high = hi_a ^ hi_b;
    out->low = lo_a ^ lo_b;
    return 0;
}

// Keep the low width bytes of *value. Both narrowings pass a width of 4,
// which only clears the high word, and VC4.0 builds the switch all the same,
// in both releases.
#define CUT_TO_WIDTH(value, width)                                             \
    switch (width) {                                                           \
    case 1:                                                                    \
        (value)->high = 0;                                                     \
        (value)->low &= 255;                                                   \
        break;                                                                 \
    case 2:                                                                    \
        (value)->high = 0;                                                     \
        (value)->low &= 65535;                                                 \
        break;                                                                 \
    case 4:                                                                    \
        (value)->high = 0;                                                     \
        break;                                                                 \
    }

int SHC_CDECL narrow_signed(const asmsh_value *value, asmsh_value *out,
                            int width)
{
    int overflow;

    out->high = value->high;
    out->low = value->low;
    overflow = 0;
    CUT_TO_WIDTH(out, 4);
    if ((int)value->low >= 0) {
        switch (width) {
        case 1:
            if (value->low & 0xffffff80U) {
                overflow = 1;
            }
            out->low &= 255;
            break;
        case 2:
            if (value->low & 0xffff8000U) {
                overflow = 1;
            }
            out->low &= 65535;
            break;
        default:
            break;
        }
    } else {
        switch (width) {
        case 1:
            if ((value->low & 0xffffff80U) != 0xffffff80U) {
                overflow = 1;
            }
            out->low &= 255;
            break;
        case 2:
            if ((value->low & 0xffff8000U) != 0xffff8000U) {
                overflow = 1;
            }
            out->low &= 65535;
            break;
        default:
            break;
        }
    }
    return overflow;
}

int SHC_CDECL multiply_words(const unsigned int *a, const unsigned int *b,
                             asmsh_value *out)
{
    const unsigned int *pa, *pb;
    unsigned int left_high, low_a, right_high, low_b, product_word;
    asmsh_value prod, initial;
    int add_status;

    pa = a;
    pb = b;
    left_high = *pa >> 16;
    low_a = *pa & 0xffff;
    right_high = *pb >> 16;
    low_b = *pb & 0xffff;
    out->low = low_a * low_b;
    out->high = left_high * right_high;
    product_word = left_high * low_b;
    prod.high = product_word >> 16;
    prod.low = product_word << 16;
    add_status = value_add(out, &prod, &initial);
    if (add_status & ARITHMETIC_OVERFLOW) {
        out->high = out->low = 0;
        return add_status;
    }
    product_word = low_a * right_high;
    prod.high = product_word >> 16;
    prod.low = product_word << 16;
    add_status = value_add(&initial, &prod, out);
    if (add_status & ARITHMETIC_OVERFLOW) {
        out->high = out->low = 0;
    }
    return add_status;
}

int SHC_CDECL narrow_unsigned(const asmsh_value *value, asmsh_value *out,
                              int width)
{
    int overflow;

    out->high = value->high;
    out->low = value->low;
    overflow = 0;
    if (width == 4) {
        return overflow;
    }
    CUT_TO_WIDTH(out, 4);
    if ((int)value->low >= 0) {
        switch (width) {
        case 1:
            if (out->low & 0xffffff00U) {
                overflow = 1;
            }
            out->low &= 255;
            break;
        case 2:
            if (out->low & 0xffff0000U) {
                overflow = 1;
            }
            out->low &= 65535;
            break;
        default:
            break;
        }
    } else {
        overflow = 1;
    }
    return overflow;
}

int SHC_CDECL value_shift_right(const asmsh_value *a, const asmsh_value *b,
                                asmsh_value *out)
{
    unsigned int hi_a, lo_a, count;
    unsigned int shifted_high, shifted_low, overflow;

    hi_a = a->high;
    lo_a = a->low;
    count = b->low;
    shifted_high = hi_a >> count;
    overflow = hi_a << (32 - count);
    shifted_low = (lo_a >> count) | overflow;
    out->high = shifted_high;
    out->low = shifted_low;
    return 0;
}

int SHC_CDECL value_shift_left(const asmsh_value *a, const asmsh_value *b,
                               asmsh_value *out)
{
    unsigned int hi_a, lo_a, count;
    unsigned int shifted_high, shifted_low, overflow;

    hi_a = a->high;
    lo_a = a->low;
    count = b->low;
    shifted_low = lo_a << count;
    // overflow holds the bits lo_a passes to the high word. The original
    // shifts them signed, so a set bit 31 sets every bit of the high word
    // from count up.
    overflow = (int)lo_a >> (32 - count);
    shifted_high = (hi_a << count) | overflow;
    out->high = shifted_high;
    out->low = shifted_low;
    return 0;
}

int SHC_CDECL value_asr(const asmsh_value *a, const asmsh_value *b,
                        asmsh_value *out)
{
    asmsh_value input, acc;
    int count;

    input.high = a->high;
    input.low = a->low;
    count = (int)b->low;
    if (count >= 0 && count <= 31) {
        acc.high = input.high;
        acc.low = (int)input.low >> count;
    } else if (!(input.low & 0x80000000U)) {
        acc.high = 0;
        acc.low = 0;
    } else {
        acc.high = ~0U;
        acc.low = ~0U;
    }
    out->high = acc.high;
    out->low = acc.low;
    return 0;
}

int SHC_CDECL value_asl(const asmsh_value *a, const asmsh_value *b,
                        asmsh_value *out)
{
    asmsh_value input, acc;
    int count;

    // Nothing reads input.high. R10's original copies both of a's words, as
    // value_asr does, and VC4.0 at /Od builds the copy only while it is
    // written.
    input.high = a->high;
    input.low = a->low;
    count = (int)b->low;
    if (count >= 0 && count <= 31) {
        acc.low = input.low << count;
        if (!(acc.low & 0x80000000U)) {
            acc.high = 0;
        } else {
            acc.high = ~0U;
        }
    } else {
        acc.high = 0;
        acc.low = 0;
    }
    out->high = acc.high;
    out->low = acc.low;
    return 0;
}
