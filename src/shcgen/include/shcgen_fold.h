// Constant folding and software floating-point arithmetic. The two words
// of a double are always passed most significant first.
#ifndef SHCGEN_FOLD_H
#define SHCGEN_FOLD_H

#include "shcgen_state.h"

// The classes unpacking gives an operand. A FINITE operand is nonzero,
// since zero has a class of its own.
#define SHCGEN_FP_FINITE 0
#define SHCGEN_FP_ZERO 1
#define SHCGEN_FP_INF 2
#define SHCGEN_FP_NAN 3
#define SHCGEN_FP_CLASSES 4
// The classes classify_add_operands gives a sum that is one operand's packed
// words as they stand, since the other operand is zero.
#define SHCGEN_FP_USE_LEFT (-1)
#define SHCGEN_FP_USE_RIGHT (-2)

// The class of a sum, a product or a quotient, indexed by the left operand's
// class, then the right's. Two entries need more than the classes, and their
// classifiers settle them. SHCGEN_FP_ADD_INFINITIES stands for the sum of two
// infinities, which their signs make an infinity or a NaN.
// SHCGEN_FP_DIV_BY_ZERO stands for a FINITE dividend over zero, which is an
// infinity and an error.
#define SHCGEN_FP_ADD_INFINITIES 4
#define SHCGEN_FP_DIV_BY_ZERO 4
extern short g_add_operand_class[SHCGEN_FP_CLASSES][SHCGEN_FP_CLASSES];
extern short g_mul_operand_class[SHCGEN_FP_CLASSES][SHCGEN_FP_CLASSES];
extern short g_div_operand_class[SHCGEN_FP_CLASSES][SHCGEN_FP_CLASSES];

// The mantissa widths count the leading one of a normalized mantissa.
#define SHCGEN_FLOAT_BITS 24
#define SHCGEN_DOUBLE_BITS 53
#define SHCGEN_FLOAT_BIAS 127
#define SHCGEN_DOUBLE_BIAS 1023

// Bit 31 of a packed value's first word is the sign. In a mantissa of
// several words, a shift carries it from one word to the next.
#define SHCGEN_FP_TOP_BIT 0x80000000U
#define SHCGEN_FP_LOW_BITS 0x7fffffff

// A packed float's exponent and fraction bits, and those of a double's high
// word. EXP_SHIFT is the exponent's lowest bit. An exponent of EXP_MAX, all
// ones, marks an infinity or a NaN.
#define SHCGEN_FLOAT_EXPONENT_MASK 0x7f800000U
#define SHCGEN_FLOAT_FRACTION_MASK 0x007fffffU
#define SHCGEN_FLOAT_EXP_SHIFT 23
#define SHCGEN_FLOAT_EXP_MAX 0xff
#define SHCGEN_DOUBLE_EXPONENT_MASK 0x7ff00000U
#define SHCGEN_DOUBLE_FRACTION_MASK 0x000fffffU
#define SHCGEN_DOUBLE_EXP_SHIFT 20
#define SHCGEN_DOUBLE_EXP_MAX 0x7ff

// An unpacked mantissa's leading one takes the place of the exponent's lowest
// bit in the first word. Packing drops it. A carry past it sets the bit above,
// and the exponent rises by 1.
#define SHCGEN_FLOAT_LEADING_BIT 0x00800000
#define SHCGEN_DOUBLE_LEADING_BIT 0x00100000
#define SHCGEN_FLOAT_CARRY_BIT 0x01000000
#define SHCGEN_DOUBLE_CARRY_BIT 0x00200000

// The packed infinities, without a sign, and the NaN that every fold gives:
// positive, with a fraction of 1.
#define SHCGEN_FLOAT_INFINITY SHCGEN_FLOAT_EXPONENT_MASK
#define SHCGEN_DOUBLE_INFINITY_HI SHCGEN_DOUBLE_EXPONENT_MASK
#define SHCGEN_FLOAT_NAN 0x7f800001U
#define SHCGEN_DOUBLE_NAN_HI SHCGEN_DOUBLE_EXPONENT_MASK
#define SHCGEN_DOUBLE_NAN_LO 1

// The word after a mantissa's last, the rounding word, holds the bits below
// it: the guard bit at 31 and the round bit at 30. Any one below those sets
// SHCGEN_FP_STICKY. A right shift moves that bit to SHCGEN_FP_SHIFTED_STICKY,
// and it is then put back.
#define SHCGEN_FP_GUARD_ROUND_BITS 2
#define SHCGEN_FP_BELOW_ROUND 0x3fffffff
#define SHCGEN_FP_STICKY 0x20000000
#define SHCGEN_FP_SHIFTED_STICKY (SHCGEN_FP_STICKY >> 1)

// A right shift this long takes the leading one to SHCGEN_FP_STICKY. A
// longer one gives the same mantissa.
#define SHCGEN_FLOAT_STICKY_SHIFT                                              \
    (SHCGEN_FLOAT_BITS + SHCGEN_FP_GUARD_ROUND_BITS)
#define SHCGEN_DOUBLE_STICKY_SHIFT                                             \
    (SHCGEN_DOUBLE_BITS + SHCGEN_FP_GUARD_ROUND_BITS)

// Whether a packed float v, or a double's high word v[0] and low word
// v[1], is a NaN. A NaN has every exponent bit set and a nonzero
// fraction.
#define SHCGEN_FLOAT_IS_NAN(v)                                                 \
    (((v) & SHCGEN_FLOAT_EXPONENT_MASK) == SHCGEN_FLOAT_EXPONENT_MASK &&       \
     ((v) & SHCGEN_FLOAT_FRACTION_MASK) != 0)
#define SHCGEN_DOUBLE_IS_NAN(v)                                                \
    (((v)[0] & SHCGEN_DOUBLE_EXPONENT_MASK) == SHCGEN_DOUBLE_EXPONENT_MASK &&  \
     (((v)[0] & SHCGEN_DOUBLE_FRACTION_MASK) != 0 || (v)[1] != 0))

// Statuses a fold returns in place of 0. Overflow packs an infinity.
// Underflow is a nonzero value that rounds to zero. A fold whose
// subnormal result the FPU option flushes to zero returns 0.
#define SHCGEN_FP_STATUS_INVALID 1
#define SHCGEN_FP_STATUS_OVERFLOW 2
#define SHCGEN_FP_STATUS_UNDERFLOW 3

// SHCGEN_FP_STATUS_DIV_ZERO comes with a signed infinity. With
// SHCGEN_FP_STATUS_INT_DIV_ZERO, integer division writes 0 and remainder writes
// nothing. fold_constant_node reports SHCGEN_FP_STATUS_INVALID and the two
// division statuses as messages, and leaves the node folded. The other statuses
// draw no message.
#define SHCGEN_FP_STATUS_DIV_ZERO 4
#define SHCGEN_FP_STATUS_INEXACT 5
#define SHCGEN_FP_STATUS_INT_DIV_ZERO 6

#define SHCGEN_FPU_FLAGS(info) ((info)->fpu_flags)
// The folding bits of fpu_flags. SHCGEN_FPU_FLUSH turns subnormals into zeros,
// and SHCGEN_FPU_TRUNCATE rounds toward zero. They apply to every float, and to
// doubles only on an SH-4 from R26 on. With both clear, subnormals stay and
// rounding goes to nearest, ties to even.
#define SHCGEN_FPU_FLUSH 1
#define SHCGEN_FPU_TRUNCATE 2
#if SHC_RELEASE == 5010
#define SHCGEN_DOUBLE_OPTION(info, flag) 0
#else
#define SHCGEN_DOUBLE_OPTION(info, flag)                                       \
    ((info)->cpu == SHCGEN_CPU_SH4 && (SHCGEN_FPU_FLAGS(info) & (flag)) != 0)
#endif

// How a constant of type t is folded: as a float's one word, or as a double's
// two. A long double folds with the same two words as a double.
#define SHCGEN_IS_FLOATING(t)                                                  \
    (((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_FLOATING)
#define SHCGEN_USES_FLOAT_WORD(t)                                              \
    (((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT)
#define SHCGEN_USES_DOUBLE_WORDS(t)                                            \
    (((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE ||                        \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_LONG_DOUBLE)

// Where node n's constant lies: an int, or the word of an unsigned int or a
// float.
#define SHCGEN_INT_VALUE(n) (&(n)->desc->value.disp)
#define SHCGEN_WORD_VALUE(n) ((unsigned int *)&(n)->desc->value.disp)

// A double constant's operand ea holds its high word in disp and its low word
// in labels, which then points to no label list. SHCGEN_READ_DOUBLE gives a
// pointer to the two words, high first, and SHCGEN_DOUBLE_RESULT one to where a
// fold writes them. SHCGEN_WRITE_DOUBLE follows the fold.
//
// In the original, disp and labels lie side by side, and both pointers are
// disp's. In the native build labels may be wider than a word. The words then
// pass through the array that SHCGEN_DOUBLE_LOCAL declares among the caller's
// locals, and SHCGEN_WRITE_DOUBLE stores them to ea.
#if !defined(_MSC_VER)
#define SHCGEN_DOUBLE_LOCAL(words) unsigned int words[2];
#define SHCGEN_READ_DOUBLE(words, ea)                                          \
    ((words)[0] = (unsigned int)(ea).disp,                                     \
     (words)[1] = (unsigned int)(unsigned long)(ea).labels,                    \
     (const unsigned int *)(words))
#define SHCGEN_DOUBLE_RESULT(words, ea) (words)
#define SHCGEN_WRITE_DOUBLE(ea, words)                                         \
    do {                                                                       \
        (ea).disp = (int)(words)[0];                                           \
        (ea).labels = (shcgen_label_ref *)(unsigned long)(words)[1];           \
    } while (0)
#else
#define SHCGEN_DOUBLE_LOCAL(words)
#define SHCGEN_READ_DOUBLE(words, ea) ((unsigned int *)&(ea).disp)
#define SHCGEN_DOUBLE_RESULT(words, ea) ((unsigned int *)&(ea).disp)
#define SHCGEN_WRITE_DOUBLE(ea, words) ((void)0)
#endif

// Each fold_constant_ function folds one family of operators. It reads the
// values of its operands' descriptors, writes the result to out->desc->value
// and returns the status of the fold that did the work, an SHCGEN_FP_STATUS_
// code or 0. op is the IL operator, of which the low byte counts. An op of
// another family returns 0 and writes nothing, but for
// fold_constant_logical's.

// Fold !operand, to 1 for a zero and 0 for anything else. Return 0.
short SHC_CDECL fold_constant_not(shcgen_node *operand,
                                  shcgen_node *out);

// Fold -operand for SHCGEN_IL_MINUS and ~operand for SHCGEN_IL_CMPL. Unary plus
// is another op, so it leaves out's value as it was. Only the - of a NaN
// returns a status, SHCGEN_FP_STATUS_INVALID.
short SHC_CDECL fold_constant_unary(int op, shcgen_node *operand,
                                    shcgen_node *out);

// Convert operand's value to target's type, and return the conversion's
// status. For an out of type char or short, the result is then cut to that
// size and extended to a word by out's signedness. fold_constant_node passes
// the cast node as both target and out.
short SHC_CDECL fold_constant_cast(shcgen_node *target,
                                   shcgen_node *operand,
                                   shcgen_node *out);

// Fold <<, >>, &, ^ or |, and return 0. left's type alone chooses the signed
// or the unsigned fold. So >> is arithmetic or logical by left's type,
// whatever the count's.
short SHC_CDECL fold_constant_bitwise(int op, shcgen_node *left,
                                      shcgen_node *right,
                                      shcgen_node *out);

// Fold && or || to 1 or 0, and return 0. A false left operand of && or a true
// one of || decides alone, and right isn't read. Any other op gives left's
// truth.
short SHC_CDECL fold_constant_logical(int op, shcgen_node *left,
                                      shcgen_node *right,
                                      shcgen_node *out);

// Fold +, -, *, / or %. left's type, not out's, chooses signed or unsigned
// integer, float or double arithmetic. Pointers and arrays count as unsigned.
// An integer % by zero returns SHCGEN_FP_STATUS_INT_DIV_ZERO and writes
// nothing, and an integer / by zero returns it and writes 0.
short SHC_CDECL fold_constant_arithmetic(int op, shcgen_node *left,
                                         shcgen_node *right,
                                         shcgen_node *out);

// Fold a comparison, SHCGEN_IL_EQ to SHCGEN_IL_GE, to 1 or 0. left's type
// chooses the comparison as it chooses fold_constant_arithmetic's arithmetic.
// The result is an int even where the operands are doubles. Only <, <=, > and
// >= of a NaN return a status, SHCGEN_FP_STATUS_INVALID.
short SHC_CDECL fold_constant_comparison(int op, shcgen_node *left,
                                         shcgen_node *right,
                                         shcgen_node *out);

// The folds of integers, each from the operands at lhs and rhs, or at src, to
// dst. Each returns 0, but for a division or a remainder by zero, which returns
// SHCGEN_FP_STATUS_INT_DIV_ZERO. That division stores 0, and that remainder
// nothing. A comparison and ! store 1 or 0. An int result wraps modulo 2^32.
// The quotient of INT_MIN and -1 is the exception, as fold_int_div and
// fold_int_mod divide in C, and x86's IDIV faults on it.
// fold_constant_arithmetic passes those operands unchecked.
short SHC_CDECL fold_int_add(const int *lhs, const int *rhs,
                             int *dst);
short SHC_CDECL fold_int_sub(const int *lhs, const int *rhs,
                             int *dst);
short SHC_CDECL fold_int_mul(const int *lhs, const int *rhs,
                             int *dst);
short SHC_CDECL fold_int_div(const int *lhs, const int *rhs,
                             int *dst);
short SHC_CDECL fold_int_mod(const int *lhs, const int *rhs,
                             int *dst);
short SHC_CDECL fold_int_neg(const int *src, int *dst);
short SHC_CDECL fold_int_not(const int *src, int *dst);
short SHC_CDECL fold_int_cmpl(const int *src, int *dst);
short SHC_CDECL fold_int_eq(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_int_ne(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_int_lt(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_int_le(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_int_gt(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_ge_signed(const int *lhs, const int *rhs,
                               int *dst);
short SHC_CDECL fold_or_signed(const int *lhs, const int *rhs,
                               int *dst);
short SHC_CDECL fold_xor_signed(const int *lhs, const int *rhs,
                                int *dst);
short SHC_CDECL fold_and_signed(const int *lhs, const int *rhs,
                                int *dst);

// A count of 32 or more, or a negative one, shifts every bit out. >> then gives
// -1 for a negative lhs and 0 for any other, and << gives 0.
short SHC_CDECL fold_shr_signed(const int *lhs, const int *rhs,
                                int *dst);
short SHC_CDECL fold_shl_signed(const int *lhs, const int *rhs,
                                int *dst);

// The unsigned folds wrap modulo 2^32 too. A shift by 32 or more gives 0.
short SHC_CDECL fold_add_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_sub_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_mul_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_div_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_mod_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_neg_unsigned(const unsigned int *src,
                                  unsigned int *dst);
short SHC_CDECL fold_lnot_unsigned(const unsigned int *src,
                                   unsigned int *dst);
short SHC_CDECL fold_bnot_unsigned(const unsigned int *src,
                                   unsigned int *dst);
short SHC_CDECL fold_eq_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_ne_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_lt_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_le_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_gt_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_ge_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_or_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 unsigned int *dst);
short SHC_CDECL fold_xor_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_and_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_shr_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_shl_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);

// Fold node, whose operands are constants, into node->desc->value: an
// SHCGEN_EA_DOUBLE_IMMEDIATE for a double, else an SHC_EA_IMMEDIATE. node
// becomes SHCGEN_OPND_CONSTANT and skips its template. Its operands' code is
// still emitted where node has side effects or cached registers. && and ||
// discard both operands' values, so both need descriptors.
//
// SHCGEN_FP_STATUS_INVALID reports SHCGEN_MSG_FLOAT_INVALID, and
// SHCGEN_FP_STATUS_DIV_ZERO SHCGEN_MSG_FLOAT_DIV_ZERO. Both are warnings.
// SHCGEN_FP_STATUS_INT_DIV_ZERO reports SHCGEN_MSG_DIV_ZERO, an error. node is
// still folded. An operator no fold takes ends the run with
// SHCGEN_MSG_BAD_FOLD_OPERATOR.
void SHC_CDECL fold_constant_node(shcgen_node *node);

// The folds of float and double arithmetic. The unpackers class each operand,
// so a subnormal that SHCGEN_FPU_FLUSH flushes counts as a zero. A zero and a
// finite nonzero operand sum to the nonzero one's packed words. Two zeros sum
// to -0 only when both are negative. A NaN operand gives SHCGEN_FLOAT_NAN, or
// SHCGEN_DOUBLE_NAN_HI and SHCGEN_DOUBLE_NAN_LO, and returns
// SHCGEN_FP_STATUS_INVALID. So do the sum of opposite infinities, a zero times
// an infinity, a zero over a zero and an infinity over an infinity. A finite
// nonzero value over a zero stores an infinity of the quotient's sign and
// returns SHCGEN_FP_STATUS_DIV_ZERO. Two finite nonzero operands return
// pack_round_float's or pack_round_double's status. Every other pair returns 0.
// A subtraction adds rhs with its sign flipped.
short SHC_CDECL fold_add_float(const unsigned int *lhs,
                               const unsigned int *rhs,
                               unsigned int *dst);
short SHC_CDECL fold_sub_float(const unsigned int *lhs,
                               const unsigned int *rhs,
                               unsigned int *dst);
short SHC_CDECL fold_mul_float(const unsigned int *lhs,
                               const unsigned int *rhs,
                               unsigned int *dst);
short SHC_CDECL fold_div_float(const unsigned int *lhs,
                               const unsigned int *rhs,
                               unsigned int *dst);
short SHC_CDECL fold_add_double(const unsigned int *lhs,
                                const unsigned int *rhs,
                                unsigned int *dst);
short SHC_CDECL fold_sub_double(const unsigned int *lhs,
                                const unsigned int *rhs,
                                unsigned int *dst);
short SHC_CDECL fold_mul_double(const unsigned int *lhs,
                                const unsigned int *rhs,
                                unsigned int *dst);
short SHC_CDECL fold_div_double(const unsigned int *lhs,
                                const unsigned int *rhs,
                                unsigned int *dst);

// Set *out_kind to a sum's class and *out_sign to its sign, from each
// operand's sign and class. For SHCGEN_FP_FINITE the caller computes the sum.
// SHCGEN_FP_USE_LEFT and SHCGEN_FP_USE_RIGHT name the operand that is the sum.
// Two zeros give a zero that is negative only when both are. Opposite
// infinities give SHCGEN_FP_NAN. *out_sign is 0 for every class but a zero and
// an infinity.
void SHC_CDECL classify_add_operands(unsigned int sign_a,
                                     int kind_a,
                                     unsigned int sign_b,
                                     int kind_b, int *out_kind,
                                     unsigned int *out_sign);
// As classify_add_operands, for a product, which is never one operand as it
// stands. *out_sign is the product's sign for every class. A zero times an
// infinity gives SHCGEN_FP_NAN.
void SHC_CDECL classify_mul_operands(unsigned int sign_a,
                                     int kind_a,
                                     unsigned int sign_b,
                                     int kind_b, int *out_kind,
                                     unsigned int *out_sign);
// As classify_mul_operands, for a quotient. A zero over a zero and an infinity
// over an infinity give SHCGEN_FP_NAN. A finite nonzero value over a zero gives
// SHCGEN_FP_INF and returns SHCGEN_FP_STATUS_DIV_ZERO. Every other pair returns
// 0.
short SHC_CDECL classify_div_operands(unsigned int sign_a,
                                      int kind_a,
                                      unsigned int sign_b,
                                      int kind_b, int *out_kind,
                                      unsigned int *out_sign);

// The folds of float and double comparisons, which store 1 when the comparison
// holds and 0 when it doesn't. The operands compare as compare_float_constants
// and compare_double_constants order them. With a NaN operand only != holds. <,
// <=, > and >= then return SHCGEN_FP_STATUS_INVALID. Every other comparison
// returns 0.
short SHC_CDECL fold_float_eq(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_float_ne(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_float_lt(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_float_le(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_float_gt(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_float_ge(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_eq(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_ne(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_lt(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_le(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_gt(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_ge(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);

// Compare the float or double at lhs with the one at rhs. Return
// SHCGEN_FP_CMP_NAN if either is a NaN. Otherwise return SHCGEN_FP_CMP_LESS,
// SHCGEN_FP_CMP_EQUAL or SHCGEN_FP_CMP_GREATER, which are compare_multiword's
// -1, 0 and 1 plus 1. The two zeros compare equal. A subnormal compares as it
// stands, whatever SHCGEN_FPU_FLUSH says.
#define SHCGEN_FP_CMP_NAN (-1)
#define SHCGEN_FP_CMP_LESS 0
#define SHCGEN_FP_CMP_EQUAL 1
#define SHCGEN_FP_CMP_GREATER 2
short SHC_CDECL compare_float_constants(const unsigned int *lhs,
                                        const unsigned int *rhs);
short SHC_CDECL compare_double_constants(const unsigned int *lhs,
                                         const unsigned int *rhs);

// Flip the sign of the float or double at src, and return 0. A NaN becomes the
// NaN that every fold gives, and returns SHCGEN_FP_STATUS_INVALID.
short SHC_CDECL fold_neg_float(const unsigned int *src,
                               unsigned int *dst);
short SHC_CDECL fold_neg_double(const unsigned int *src,
                                unsigned int *dst);
// Store 1 for a zero of either sign, and 0 for any other value, a NaN
// included. Each returns 0.
short SHC_CDECL fold_lnot_float(const unsigned int *src,
                                int *dst);
short SHC_CDECL fold_lnot_double(const unsigned int *src,
                                 int *dst);

// Convert the int or unsigned int at src to the float at dst, rounded as
// pack_round_float rounds. Return SHCGEN_FP_STATUS_INEXACT if the magnitude has
// a one below its leading 24 bits, and 0 otherwise.
short SHC_CDECL convert_int_to_float(const int *src,
                                     unsigned int *dst);
short SHC_CDECL convert_uint_to_float(const unsigned int *src,
                                      unsigned int *dst);
// Convert the int or unsigned int at src to the double at dst, which holds
// every such value exactly. Return 0.
short SHC_CDECL convert_int_to_double(const int *src,
                                      unsigned int *dst);
short SHC_CDECL convert_uint_to_double(const unsigned int *src,
                                       unsigned int *dst);

// Store the integer part of the float or double at src, reduced modulo 2^32,
// and return 0. The unsigned conversions store the same word. An infinity or a
// NaN stores 0 and returns SHCGEN_FP_STATUS_INVALID.
short SHC_CDECL convert_float_to_int(const unsigned int *src,
                                     int *dst);
short SHC_CDECL convert_float_to_uint(const unsigned int *src,
                                      int *dst_bits);
short SHC_CDECL convert_double_to_int(const unsigned int *src,
                                      int *dst);
short SHC_CDECL convert_double_to_uint(const unsigned int *src,
                                       int *dst_bits);

// Widen the float at src to the double at dst. A NaN becomes the double NaN
// that every fold gives, and returns SHCGEN_FP_STATUS_INVALID. Any other float
// returns 0, since a double holds it exactly.
short SHC_CDECL convert_float_to_double(const unsigned int *src,
                                        unsigned int *dst);
// Narrow the double at src to the float at dst. A NaN becomes SHCGEN_FLOAT_NAN
// and returns SHCGEN_FP_STATUS_INVALID. A finite nonzero value returns
// pack_round_float's status, and any other 0.
short SHC_CDECL convert_double_to_float(const unsigned int *src,
                                        unsigned int *dst);
// Meant to narrow a long double of three words, which it doesn't do. Nothing in
// SHCGEN calls it, since a long double folds in a double's two words. It reads
// src as a double. A zero, an infinity and a NaN convert as in
// convert_float_to_double. A finite value gives a zero of its sign and returns
// SHCGEN_FP_STATUS_UNDERFLOW if unpack_double gives its mantissa a nonzero
// second word. With a second word of 0, it gives +0 and returns 0 if the first
// word's low 11 bits are 0. If they aren't, pack_round_double's normalizing
// loop never ends.
short SHC_CDECL convert_ldouble_to_double(const unsigned int *src,
                                          unsigned int *dst);

// Split the float or double at src, high word first, and return 0. *out_sign
// gets 0 or SHCGEN_FP_TOP_BIT, *out_exp the biased exponent and *out_kind the
// class. out_mant gets one word of a float and two of a double. For
// SHCGEN_FP_FINITE they are the mantissa with its leading one, and for any
// other class the stored fraction. A subnormal comes back normalized, with an
// exponent of 0 or less. SHCGEN_FPU_FLUSH makes it a zero instead, with a
// mantissa of 0. A double's subnormals flush only on an SH-4, from R26 on.
short SHC_CDECL unpack_float(const unsigned int *src,
                             unsigned int *out_sign,
                             short *out_exp,
                             unsigned int *out_mant,
                             int *out_kind);
short SHC_CDECL unpack_double(const unsigned int *src,
                              unsigned int *out_sign,
                              short *out_exp,
                              unsigned int *out_mant,
                              int *out_kind);

// Normalize and round the mantissa at mant, with the biased exponent exp, and
// store the float or double it makes at dst. sign is 0 or SHCGEN_FP_TOP_BIT.
// The definitions take exp as a short. It may be zero or negative. mant holds
// one word of a float's mantissa or two of a double's, then the rounding word,
// and is left changed. The normalizing loop shifts only left, so mant must have
// no bit above its leading one's place.
//
// An overflow stores an infinity and returns SHCGEN_FP_STATUS_OVERFLOW. A
// nonzero mantissa that rounds to zero stores a zero of the sign and returns
// SHCGEN_FP_STATUS_UNDERFLOW. Anything else returns 0. That includes a
// subnormal which SHCGEN_FPU_FLUSH stores as a zero of the sign, for a double
// only on an SH-4, from R26 on. A mantissa of 0 stores +0 whatever the sign. A
// subnormal that rounds up to the smallest normal value stores a zero of the
// sign.
short SHC_CDECL pack_round_float(unsigned int sign, short exp, int *mant,
                                 unsigned int *dst);
short SHC_CDECL pack_round_double(unsigned int sign, short exp, int *mant,
                                  unsigned int *dst);

// Round the mantissa at mant, high word first, to nearest, a tie to even. The
// rounding word after it stays as it was. A carry past the leading one shifts
// the mantissa right and adds 1 to *exp. SHCGEN_FPU_TRUNCATE skips the
// rounding, for a double only on an SH-4, from R26 on.
void SHC_CDECL round_float_mantissa(short *exp, int *mant);
void SHC_CDECL round_double_mantissa(short *exp, int *mant);

// Add the count words at src to those at dst, or subtract them from those at
// dst, most significant first. The carry or borrow out of the first word is
// lost.
void SHC_CDECL add_multiword(unsigned int *dst,
                             const unsigned int *src, int count);
void SHC_CDECL sub_multiword(unsigned int *dst,
                             const unsigned int *src, int count);
// Compare the sign-magnitude numbers of nwords words at a and b, from one to
// four, with the sign in bit 31 of the first. Return -1, 0 or 1. A negative
// zero compares below a positive one. Two negatives are changed for the
// comparison and restored before the return.
short SHC_CDECL compare_multiword(unsigned int *a,
                                  unsigned int *b, int nwords);
// Replace the nwords words at value with their two's complement.
void SHC_CDECL negate_multiword(int *value, int nwords);

#endif // SHCGEN_FOLD_H
