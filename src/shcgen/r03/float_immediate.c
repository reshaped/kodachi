// Double immediates that are whole numbers from -128 to 127, which R03 and
// later load as a signed byte and convert, by the template ald049. A double
// immediate holds the double's high word in disp and its low word in labels.
// Such a number's low word is 0.
#include "shcgen_emit.h"
#include "shcgen_fold.h"

// word's bits in mask, shifted down. VC6 builds the original's arithmetic
// shift only with the cast before it. Each mask leaves bit 31 clear, so the
// shift copies no sign.
#define FIELD_BITS(word, mask, shift) ((int)((word) & (mask)) >> (shift))

// The exponent of a double whose high word is upper, and the high word of
// -128.0.
#define DOUBLE_EXPONENT(upper)                                                 \
    (FIELD_BITS(upper, SHCGEN_DOUBLE_EXPONENT_MASK, SHCGEN_DOUBLE_EXP_SHIFT) - \
     SHCGEN_DOUBLE_BIAS)
#define DOUBLE_MINUS_128 0xc0600000U

int SHC_CDECL double_fits_signed_byte(shcgen_ea *value)
{
    unsigned int upper;
    int exponent;
    int fits;

    fits = 0;
    upper = (unsigned int)value->disp;
    exponent = DOUBLE_EXPONENT(upper);
    if (value->labels == 0) {
        // A whole magnitude from 1 to 127 has an exponent from 0 to 6. Its
        // high word, shifted left by the exponent, has no fraction bit set.
        // Zero and -128 fail that test, so the first test matches them.
        if (upper == 0 || upper == SHCGEN_FP_TOP_BIT ||
            upper == DOUBLE_MINUS_128) {
            fits = 1;
        } else if (exponent >= 0 && exponent <= 6 &&
                   ((upper << exponent) & SHCGEN_DOUBLE_FRACTION_MASK) == 0) {
            fits = 1;
        }
    }
    return fits;
}

// The magnitude, from 1 to 127, of a whole number, from its high word and
// exponent. It is the leading one and the top six fraction bits, shifted
// right to the binary point.
#define BYTE_MAGNITUDE(upper, exponent)                                        \
    ((64 + FIELD_BITS(upper, 0xfc000, 14)) >> (6 - (exponent)))

int SHC_CDECL signed_byte_of_double(shcgen_ea *value)
{
    unsigned int upper;
    int exponent;

    upper = (unsigned int)value->disp;
    exponent = DOUBLE_EXPONENT(upper);
    if ((upper == 0 || upper == SHCGEN_FP_TOP_BIT) && value->labels == 0) {
        return 0;
    }
    if ((upper & SHCGEN_FP_TOP_BIT) == 0) {
        return BYTE_MAGNITUDE(upper, exponent);
    }
    if (upper == DOUBLE_MINUS_128) {
        return -128;
    }
    // The originals negate by complement and increment. With unary minus,
    // VC4.1's function has 102 bytes, not 103, in R03. In VC6's, 3 of its 108
    // bytes differ.
    return ~BYTE_MAGNITUDE(upper, exponent) + 1;
}
