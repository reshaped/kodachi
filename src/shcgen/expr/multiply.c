// What a multiply or a shift by a constant costs: how the constant splits into
// shifts and adds, whether the multiply can take halfwords, and how many
// instructions a shift takes.
#include "shcgen_expr.h"
#include "shcgen_reg_choice.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

short SHC_CDECL single_bit_position(int value)
{
    short position;
    short bit;
    short found;

    found = 0;
    position = -1;
    // value >> 1 copies the sign bit down, so value can't end the loop.
    for (bit = 0; bit < 32; bit++) {
        if ((value & 1) != 0) {
            if (found != 0) {
                position = -1;
                break;
            }
            position = bit;
            found++;
        }
        value >>= 1;
    }
    return position;
}

short SHC_CDECL multiplier_shift_count(unsigned int value)
{
    short shift;

    shift = single_bit_position(value);
    if (shift == -1) {
        shift = single_bit_position(value - 1);
    }
    if (shift == -1) {
        shift = single_bit_position(value + 1);
    }
    if (shift == -1) {
        shift = two_bit_mask_bit_position((int)value, 1);
    }
    return shift;
}

int SHC_CDECL is_16bit_multiplier_constant(shcgen_node *node, int is_unsigned)
{
    int fits;

    fits = 0;
    if (node->op == SHCGEN_IL_CONST) {
        if (is_unsigned != 0) {
            if (node->val >= 0 && node->val <= 0xffff) {
                fits = 1;
            }
        } else {
            if (node->val >= -0x8000 && node->val <= 0x7fff) {
                fits = 1;
            }
        }
        // The values that multiplier_shift_count takes, in its order.
        if (fits == 1) {
            if (single_bit_position((unsigned int)node->val) != -1 ||
                single_bit_position((unsigned int)(node->val - 1)) != -1 ||
                single_bit_position((unsigned int)(node->val + 1)) != -1 ||
                two_bit_mask_bit_position((int)node->val, 1) != -1) {
                fits = 0;
            }
        }
    }
    return fits;
}

int SHC_CDECL mul_fits_16bit_multiply(shcgen_node *node)
{
    int left_narrow;
    int right_narrow;
    shcgen_node *left;
    shcgen_node *right;
    shcgen_node *left_source;
    shcgen_node *right_source;

    SHCGEN_HOST_INIT(left_source, 0);
    SHCGEN_HOST_INIT(right_source, 0);
    right_narrow = 0;
    left_narrow = 0;
    left = node->child;
    right = SHCGEN_SECOND_CHILD(node);
    if (left->op == SHCGEN_IL_CAST) {
        left_source = left->child;
        if ((left_source->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR ||
            (left_source->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT) {
            left_narrow = 1;
        }
    }
    if (right->op == SHCGEN_IL_CAST) {
        right_source = right->child;
        if ((right_source->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR ||
            (right_source->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT) {
            right_narrow = 1;
        }
    }
    if (left_narrow && right_narrow) {
        if (SHCGEN_UNSIGNED_OPERAND(left_source->type) ==
            SHCGEN_UNSIGNED_OPERAND(right_source->type)) {
            return 1;
        }
    }
    // Two narrow operands of mixed signedness go to MULS. Its signed halfword
    // holds any unsigned char but not every unsigned short. The originals test
    // left_narrow and right_narrow again. With one test around both returns,
    // VC4.1's function is 6 to 33 bytes shorter. VC6's is 3 bytes shorter.
    if (left_narrow && right_narrow) {
        // VC4.1 builds R32, R01 and R03 only with left_source->type held in
        // left_type across both tests. From the plain tests, the function has
        // 509 bytes for 508.
#if SHC_VC4 && SHC_RELEASE >= 5031
        signed char left_type;
        if (SHCGEN_UNSIGNED_OPERAND(left_type =
                                        (signed char)left_source->type) !=
                SHCGEN_UNSIGNED_OPERAND(right_source->type) &&
            ((left_type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_SHORT ||
             !SHCGEN_UNSIGNED_OPERAND(left_type)) &&
#else
        if (SHCGEN_UNSIGNED_OPERAND(left_source->type) !=
                SHCGEN_UNSIGNED_OPERAND(right_source->type) &&
            ((left_source->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_SHORT ||
             !SHCGEN_UNSIGNED_OPERAND(left_source->type)) &&
#endif
            ((right_source->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_SHORT ||
             !SHCGEN_UNSIGNED_OPERAND(right_source->type))) {
            return 1;
        }
    }
    if (left_narrow &&
#if defined(SHC_SATURN) || defined(SHC_SF3)
        (shcgen_mul_l() & 1) == 0 &&
#endif
        is_16bit_multiplier_constant(
            right, SHCGEN_UNSIGNED_OPERAND(left_source->type)) != 0) {
        return 1;
    }
    if (right_narrow &&
        is_16bit_multiplier_constant(
            left, SHCGEN_UNSIGNED_OPERAND(right_source->type)) != 0) {
        return 1;
    }
    return 0;
}

short SHC_CDECL count_constant_shift_steps(int amount)
{
    int ones;
    int sixteens;
    int eights;
    int twos;

    // Each remainder is taken only where its quotient is nonzero, as in the
    // originals. With the remainders alone, VC4.1's function has 101 bytes,
    // not 116. In VC6's, 77 of its 93 bytes differ.
    sixteens = amount / 16;
    if (sixteens != 0) {
        amount = amount % 16;
    }
    eights = amount / 8;
    if (eights != 0) {
        amount = amount % 8;
    }
    ones = amount;
    twos = ones / 2;
    if (twos != 0) {
        ones = ones % 2;
    }
    return (short)(sixteens + eights + twos + ones);
}

#define SHORT_SHIFT_STEPS 3

short SHC_CDECL is_short_constant_shift(int amount)
{
    short fits;

    // VC6 builds the originals of R04 and later only by returning fits.
    // Returning the comparison directly gives 26 bytes, not 25.
    if (count_constant_shift_steps(amount) <= SHORT_SHIFT_STEPS) {
        fits = 1;
    } else {
        fits = 0;
    }
    return fits;
}
