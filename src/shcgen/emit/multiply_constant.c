// A multiplication by a constant as shifts, adds and subtracts.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_psd.h"

// The most instructions the expansion may take, for a multiplier that fits in a
// word and for a wider one.
#define WORD_MULTIPLY_BUDGET 25
#define LONG_MULTIPLY_BUDGET 45

int SHC_CDECL count_leading_bits_equal(unsigned int value, int max_bits,
                                       int bit)
{
    // VC4.0 and VC4.1 give this function's registers to its locals in the order
    // they are declared, and the originals have three orders. Through copies of
    // the parameters each release gets its own. VC6 builds the originals of R04
    // and later only from the plain loop.
#if SHC_VC4
#if SHC_RELEASE == 5010
    unsigned int high_bit;
    unsigned int input;
    int remaining;
    unsigned int expected;
    int count;
#elif SHC_RELEASE < 5031
    int count;
    unsigned int input;
    unsigned int high_bit;
    int remaining;
    unsigned int expected;
#else
    int count;
    unsigned int input;
    int remaining;
    unsigned int expected;
    unsigned int high_bit;
#endif

    count = 0;
    if (max_bits != 0) {
        remaining = max_bits;
        input = value;
        expected = (unsigned int)bit;
        do {
            if ((input & 0x80000000U) != 0) {
                high_bit = 1;
            } else {
                high_bit = 0;
            }
            if (expected != high_bit) {
                break;
            }
            ++count;
            input <<= 1;
            --remaining;
        } while (remaining != 0);
    }
#else
    int count;

    for (count = 0; max_bits != 0; max_bits--) {
        if (((value & 0x80000000U) ? 1 : 0) != bit) {
            break;
        }
        count++;
        value <<= 1;
    }
#endif
    return count;
}

short SHC_CDECL expand_multiply_by_constant(unsigned int multiplier,
                                            shcgen_ea *accumulator,
                                            shcgen_ea **scratch, short emit)
{
    int cost;
    int negate;
    int budget;
    int run_length;
    int max_bits;

    budget =
        (multiplier > 0xffffU) ? LONG_MULTIPLY_BUDGET : WORD_MULTIPLY_BUDGET;
    negate = 0;
    if (multiplier != 0) {
        if ((int)multiplier < 0) {
            multiplier = 0U - multiplier;
            negate = 1;
        }
        if (emit != 0) {
            emit_psd_for_node(SHC_OP_MOV, -1, 0, SHC_SIZE_LONG,
                              copy_ea(accumulator), copy_ea(scratch[0]), 0);
        }
    } else {
        if (emit != 0) {
            emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG,
                              new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, 0, 0, 0),
                              copy_ea(accumulator), 0);
        }
        // The scan below would shift multiplier by 32, which C leaves
        // undefined. The original goes on, and returns 1 too.
#if !defined(_MSC_VER)
        return 1;
#endif
    }
    // cost starts at the MOV above. The scan walks the multiplier's magnitude
    // from its top bit. Each pass takes a run of ones, then a run of zeros.
    cost = 1;
    max_bits = 32;
    run_length = count_leading_bits_equal(multiplier, 32, 0);
    multiplier <<= run_length;
    max_bits -= run_length;
    while (max_bits != 0) {
        run_length = count_leading_bits_equal(multiplier, max_bits, 1);
        multiplier <<= run_length;
        max_bits -= run_length;
        // accumulator always ends in one multiplicand, x: the one it starts
        // with, or the one that the ADD after a run of zeros put there. Before
        // a run of n ones, n at least 3, x stands for the bit just above the
        // run. Shifting by n and subtracting x leaves x * (2^n - 1). Before a
        // shorter run, x is the run's first one. A run of 2 shifts by 1 and
        // adds x for its second.
        if (run_length >= 3) {
            if (emit != 0) {
                emit_constant_shift_steps(accumulator, SHCGEN_SHIFT_LEFT,
                                          run_length);
                emit_psd_for_node(SHC_OP_SUB, -1, 0, SHC_SIZE_LONG,
                                  copy_ea(scratch[0]), copy_ea(accumulator), 0);
            }
            cost += count_constant_shift_steps(run_length);
            cost++;
        } else if (run_length == 2) {
            if (emit != 0) {
                emit_constant_shift_steps(accumulator, SHCGEN_SHIFT_LEFT, 1);
                emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG,
                                  copy_ea(scratch[0]), copy_ea(accumulator), 0);
            }
            // The originals add 1 twice. With cost += 2, VC4.1's function has
            // 734 bytes, not 732. VC6 builds from either.
            cost++;
            cost++;
        }
        run_length = count_leading_bits_equal(multiplier, max_bits, 0);
        multiplier <<= run_length;
        max_bits -= run_length;
        // Before a run of 3 or more ones, the shift stops at the bit above it,
        // where the ADD puts x. Before a shorter run it goes one bit further,
        // so that the ADD is the run's first one.
        if (max_bits == 0) {
            if (emit != 0) {
                emit_constant_shift_steps(accumulator, SHCGEN_SHIFT_LEFT,
                                          run_length);
            }
            cost += count_constant_shift_steps(run_length);
        } else {
            if (count_leading_bits_equal(multiplier, max_bits, 1) >= 3) {
                if (emit != 0) {
                    emit_constant_shift_steps(accumulator, SHCGEN_SHIFT_LEFT,
                                              run_length);
                    emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG,
                                      copy_ea(scratch[0]), copy_ea(accumulator),
                                      0);
                }
                cost += count_constant_shift_steps(run_length);
                cost++;
            } else {
                if (emit != 0) {
                    emit_constant_shift_steps(accumulator, SHCGEN_SHIFT_LEFT,
                                              run_length + 1);
                    emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG,
                                      copy_ea(scratch[0]), copy_ea(accumulator),
                                      0);
                }
                run_length++;
                cost += count_constant_shift_steps(run_length);
                cost++;
            }
        }
    }
    if (negate) {
        if (emit != 0) {
            emit_psd_for_node(SHC_OP_NEG, -1, 0, SHC_SIZE_LONG,
                              copy_ea(accumulator), copy_ea(accumulator), 0);
        }
        cost++;
    }
    return (short)(cost <= budget);
}
