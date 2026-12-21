// SHCMDL's soft float, which converts constants and folds constant
// arithmetic the way the target computes it. A float is one word, a double
// two and a long double three, most significant first.
#ifndef SHCMDL_FP_H
#define SHCMDL_FP_H

#include "shcmdl_crt.h"
#include "shcmdl_il.h"

// The significand widths include the leading one. A product shifts right
// once per bit, one place further than the fraction width. Subtracting
// bias - 1 from the sum of the exponents allows for it.
#define SINGLE_BITS 24
#define DOUBLE_BITS 53
#define LDOUBLE_BITS 64

#define SINGLE_BIAS 127
#define DOUBLE_BIAS 1023
#define LDOUBLE_BIAS 16383

// The all-ones exponent marks an infinity or a NaN. EXP_MASK selects the
// exponent in the first word, and EXP_SHIFT is its low bit's place there.
// The rest of a double's fraction fills the second word.
#define SINGLE_EXP_MAX 0xff
#define DOUBLE_EXP_MAX 0x7ff
#define LDOUBLE_EXP_MAX 0x7fff
#define SINGLE_EXP_SHIFT 23
#define DOUBLE_EXP_SHIFT 20
#define SINGLE_EXP_MASK 0x7f800000U
#define DOUBLE_EXP_MASK 0x7ff00000U
#define LDOUBLE_EXP_MASK 0x7fff0000U
#define SINGLE_FRAC_MASK 0x007fffff
#define DOUBLE_FRAC_MASK 0x000fffff

// In an unpacked significand the leading one takes the low exponent bit's
// place in the first word. A carry into the bit above it raises the exponent
// by one.
#define SINGLE_LEADING_BIT 0x00800000
#define DOUBLE_LEADING_BIT 0x00100000
#define SINGLE_CARRY_BIT 0x01000000
#define DOUBLE_CARRY_BIT 0x00200000

// An infinity has only the exponent and perhaps the sign set. For a NaN the
// folders set the exponent and the low bit. A long double NaN has the leading
// one of its middle word set as well.
#define SINGLE_INFINITY SINGLE_EXP_MASK
#define DOUBLE_INFINITY_HI DOUBLE_EXP_MASK
#define LDOUBLE_INFINITY_HI LDOUBLE_EXP_MASK
#define SINGLE_NAN 0x7f800001U
#define DOUBLE_NAN_HI DOUBLE_EXP_MASK
#define DOUBLE_NAN_LO 1
#define LDOUBLE_NAN_HI LDOUBLE_EXP_MASK
#define LDOUBLE_NAN_MID 0x80000000U
#define LDOUBLE_NAN_LO 1

// The word below the significand holds the guard bit at bit 31 and the
// round bit at bit 30. Any one below them sets STICKY_BIT. After a right
// shift, a one that reached SHIFTED_STICKY_BIT moves back onto it.
#define GUARD_ROUND_BITS 2
#define BELOW_ROUND_MASK 0x3fffffff
#define STICKY_BIT 0x20000000
#define SHIFTED_STICKY_BIT (STICKY_BIT >> 1)

// Shift a normalized significand this far right and its leading one
// reaches STICKY_BIT. Any longer shift gives the same result.
#define SINGLE_STICKY_SHIFT (SINGLE_BITS + GUARD_ROUND_BITS)
#define DOUBLE_STICKY_SHIFT (DOUBLE_BITS + GUARD_ROUND_BITS)
#define LDOUBLE_STICKY_SHIFT (LDOUBLE_BITS + GUARD_ROUND_BITS)

// The kind of an unpacked operand, as unpack_float and unpack_double give
// it, and of a fold's result.
#define UNPACK_FINITE 0
#define UNPACK_ZERO 1
#define UNPACK_INFINITY 2
#define UNPACK_NAN 3
// The kinds classify_add_operands gives a sum that is one operand as it
// stands: lhs, the first, or rhs.
#define KIND_LHS (-1)
#define KIND_RHS (-2)

// The status a conversion or a fold returns.
#define SHCMDL_FP_STATUS_OK 0
#define SHCMDL_FP_STATUS_INVALID 1
#define SHCMDL_FP_STATUS_OVERFLOW 2
#define SHCMDL_FP_STATUS_UNDERFLOW 3
#define SHCMDL_FP_STATUS_DIV_ZERO 4
#define SHCMDL_FP_STATUS_INEXACT 5
#define SHCMDL_FP_STATUS_INT_DIV_ZERO 6

// What compare_float_constants, compare_double_constants and
// compare_long_double_constants return. Each but SHCMDL_FP_CMP_NAN is
// compare_multiword's -1, 0 or 1 plus one.
#define SHCMDL_FP_CMP_NAN (-1)
#define SHCMDL_FP_CMP_LESS 0
#define SHCMDL_FP_CMP_EQUAL 1
#define SHCMDL_FP_CMP_GREATER 2

// The kind of a sum, product or quotient, indexed by its operands' kinds.
// In the sum's table, KIND_LHS or KIND_RHS gives back an operand. 4 marks two
// infinities, which make a NaN if their signs differ and an infinity if not. In
// the quotient's, 4 marks a finite nonzero value over zero. The classifiers
// resolve each 4.
extern short g_add_operand_class[4][4];
extern short g_mul_operand_class[4][4];
extern short g_div_operand_class[4][4];

// Add the count words at src to those at dst, or subtract them from those at
// dst, most significant first. The carry or borrow out of the first word is
// lost.
void SHC_CDECL add_multiword(unsigned int *dst,
                             const unsigned int *src, int count);
void SHC_CDECL sub_multiword(unsigned int *dst,
                             const unsigned int *src, int count);
// Compare the sign-magnitude numbers of count words at lhs and rhs, with the
// sign in bit 31 of the first. count is at most 4. Return -1, 0 or 1. A
// negative zero compares below a positive zero. Two negatives are changed
// for the comparison and restored before the return.
short SHC_CDECL compare_multiword(int *lhs, int *rhs,
                                  int count);
// Replace the count words at words with their two's complement.
void SHC_CDECL negate_multiword(int *words, int count);

// Split the float or double at src, high word first. *out_sign gets 0 or
// 0x80000000 and *out_exp the biased exponent. For UNPACK_FINITE, out_mant
// gets the significand with its leading one set, and for the other kinds the
// stored fraction. A subnormal comes back normalized, with an exponent of 0
// or less. SHC_FPU_FLUSH_DENORMALS makes it UNPACK_ZERO instead, with a
// significand of 0. A double flushes only on an SH-4, from R26 on. Both
// return 0.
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

// Normalize and round the significand at mant, with the biased exponent exp.
// Store the float or double it makes, with sign, at dst. sign holds only
// bit 31. mant holds the significand, with its leading one at
// SINGLE_LEADING_BIT or DOUBLE_LEADING_BIT of the first word, then a word of
// the bits that round. The loop normalizes leftward only, so no bit above the
// leading one's place may be set. mant is left changed. Return
// SHCMDL_FP_STATUS_OVERFLOW for an overflow, which stores an infinity. Return
// SHCMDL_FP_STATUS_UNDERFLOW when rounding leaves a zero, which keeps the
// sign. Return 0 otherwise. A subnormal that SHC_FPU_FLUSH_DENORMALS stores
// as a signed zero returns 0, though for a double only on an SH-4, from R26
// on. A zero significand stores +0 whatever the sign. A subnormal that rounds
// up into the leading one's place stores a signed zero, not the smallest
// normal value, and returns 0. The definitions take exp as a short.
short SHC_CDECL pack_round_float(unsigned int sign, short exp, int *mant,
                                 unsigned int *dst);
short SHC_CDECL pack_round_double(unsigned int sign, short exp, int *mant,
                                  unsigned int *dst);

// Round the significand at mant, high word first, to nearest even. The word
// past it holds the bits that round, the first at bit 31, and stays as it
// was. A carry out of the significand shifts it back and adds one to *exp.
// SHC_FPU_ROUND_TO_ZERO skips the rounding, though for a double only on
// an SH-4, from R26 on.
void SHC_CDECL round_float_mantissa(short *exp, int *mant);
void SHC_CDECL round_double_mantissa(short *exp, int *mant);

// Set *out_kind to the sum's kind and *out_sign to its sign, from each
// operand's sign and kind. UNPACK_FINITE means the caller computes the sum.
// KIND_LHS means the sum is the first operand, finite with a zero second,
// and KIND_RHS the second. Two zeros give a zero that is negative only when
// both are. Opposite infinities give UNPACK_NAN. *out_sign is 0 for a NaN,
// and for UNPACK_FINITE, KIND_LHS and KIND_RHS.
void SHC_CDECL classify_add_operands(unsigned int sign_a,
                                     int kind_a,
                                     unsigned int sign_b,
                                     int kind_b, int *out_kind,
                                     unsigned int *out_sign);
// As classify_add_operands, for a product, which is never one operand as it
// stands. *out_sign is the product's sign in every case. A zero times an
// infinity gives UNPACK_NAN.
void SHC_CDECL classify_mul_operands(unsigned int sign_a,
                                     int kind_a,
                                     unsigned int sign_b,
                                     int kind_b, int *out_kind,
                                     unsigned int *out_sign);
// As classify_mul_operands, for a quotient. A zero over a zero, or an
// infinity over an infinity, gives UNPACK_NAN. A finite nonzero value over a
// zero gives UNPACK_INFINITY and returns SHCMDL_FP_STATUS_DIV_ZERO. Every
// other case returns 0.
short SHC_CDECL classify_div_operands(unsigned int sign_a,
                                      int kind_a,
                                      unsigned int sign_b,
                                      int kind_b, int *out_kind,
                                      unsigned int *out_sign);

// Compare the float or double at lhs with the one at rhs. Return
// SHCMDL_FP_CMP_NAN if either is a NaN. Otherwise return SHCMDL_FP_CMP_LESS,
// SHCMDL_FP_CMP_EQUAL or SHCMDL_FP_CMP_GREATER. The two zeros compare equal.
// A subnormal compares as it stands,
// whatever SHC_FPU_FLUSH_DENORMALS says.
short SHC_CDECL compare_float_constants(const unsigned int *lhs,
                                        const unsigned int *rhs);
short SHC_CDECL compare_double_constants(const unsigned int *lhs,
                                         const unsigned int *rhs);
// Compare two long double constants by their first two words, which
// unpack_double classes as a double's, and return a code as
// compare_double_constants does. A NaN, two zeros or an infinity decides the
// result without packing. Any other pair compares through
// pack_round_double, over three words of each result. The packer never
// writes the third: the original reads what the stack held there, and the
// native build zeroes it.
short SHC_CDECL compare_long_double_constants(const unsigned int *lhs,
                                              const unsigned int *rhs);

// g_convert_table[from][to] holds the conversion between two ARITH_*
// classes. It is null where the value's words are copied as they stand:
// between int and unsigned int, and within a class. Each conversion reads a
// constant's words at src and writes the converted words at dst. An integer
// or a float takes one word, a double two and a long double three. No caller
// reads a conversion's status.
typedef short(SHC_CDECL *shcmdl_convert_fn)(const unsigned int *src,
                                            unsigned int *dst);
extern shcmdl_convert_fn *g_convert_table[5];

// Convert the int or unsigned int at src to the float at dst, rounded as
// pack_round_float rounds. Return SHCMDL_FP_STATUS_INEXACT if the magnitude
// has a set bit below its leading 24, and 0 otherwise.
short SHC_CDECL convert_int_to_float(const unsigned int *src,
                                     unsigned int *dst);
short SHC_CDECL convert_uint_to_float(const unsigned int *src,
                                      unsigned int *dst);
// Convert the int or unsigned int at src to the double at dst. A double
// holds every such value exactly, so the return is 0.
short SHC_CDECL convert_int_to_double(const unsigned int *src,
                                      unsigned int *dst);
short SHC_CDECL convert_uint_to_double(const unsigned int *src,
                                       unsigned int *dst);
// Convert the value at src to the long double at dst, which none of the four
// does for a finite nonzero value. A zero stores three zero words, keeping a
// float's or a double's sign. An infinity or a NaN stores the long double
// one, and a NaN returns SHCMDL_FP_STATUS_INVALID. A finite nonzero value
// goes to pack_round_double with a long double's exponent, past every
// double's. That stores the double infinity of the value's sign in dst[0]
// and dst[1], leaves dst[2] as it was, and returns
// SHCMDL_FP_STATUS_OVERFLOW.
short SHC_CDECL convert_int_to_ldouble(const unsigned int *src,
                                       unsigned int *dst);
short SHC_CDECL convert_uint_to_ldouble(const unsigned int *src,
                                        unsigned int *dst);
short SHC_CDECL convert_float_to_ldouble(const unsigned int *src,
                                         unsigned int *dst);
short SHC_CDECL convert_double_to_ldouble(const unsigned int *src,
                                          unsigned int *dst);
// Store at dst the integer part of the float or double at src, reduced
// modulo 2^32. A magnitude of 2^55 or more, or 2^84 or more for a double,
// stores 0. An infinity or a NaN stores 0 and returns
// SHCMDL_FP_STATUS_INVALID. Any other value returns 0. An unsigned int takes
// the same word, so the conversions to unsigned are these.
short SHC_CDECL convert_float_to_int(const unsigned int *src,
                                     unsigned int *dst);
short SHC_CDECL convert_float_to_uint(const unsigned int *src,
                                      unsigned int *dst);
short SHC_CDECL convert_double_to_int(const unsigned int *src,
                                      unsigned int *dst);
short SHC_CDECL convert_double_to_uint(const unsigned int *src,
                                       unsigned int *dst);
// Read the first two words of the long double at src as a double, through
// unpack_double. Every exponent that reading gives lies below LDOUBLE_BIAS,
// so a finite value stores 0. A long double whose exponent is
// 0x7ff0 or more reads as an infinity or a NaN, and stores 0 with
// SHCMDL_FP_STATUS_INVALID. Any other value returns 0.
short SHC_CDECL convert_ldouble_to_int(const unsigned int *src,
                                       unsigned int *dst);
short SHC_CDECL convert_ldouble_to_uint(const unsigned int *src,
                                        unsigned int *dst);
// Widen the float at src to the double at dst. A NaN becomes the positive
// NaN 0x7ff00000 00000001 and returns SHCMDL_FP_STATUS_INVALID. Any other
// float returns 0, since a double holds it exactly.
short SHC_CDECL convert_float_to_double(const unsigned int *src,
                                        unsigned int *dst);
// Narrow the double at src to the float at dst. A NaN becomes the positive
// NaN 0x7f800001 and returns SHCMDL_FP_STATUS_INVALID. A finite nonzero
// value returns pack_round_float's status, and any other 0.
short SHC_CDECL convert_double_to_float(const unsigned int *src,
                                        unsigned int *dst);
// Narrow the long double at src to a float or a double, which neither does.
// Each reads src's first two words through unpack_double, as a double. A
// long double whose exponent is 0x7ff0 or more reads as an infinity or a
// NaN, and converts as a double's would. Each shifts three words, of which
// unpack_double writes two: the original shifts in what the stack held in
// the third, and the native build zeroes it. Any other finite nonzero source
// gives a zero and the packer's status, or makes the packer's normalizing
// loop run forever. The native build loops so on 0x3ff00001 00000000.
short SHC_CDECL convert_ldouble_to_float(const unsigned int *src,
                                         unsigned int *dst);
short SHC_CDECL convert_ldouble_to_double(const unsigned int *src,
                                          unsigned int *dst);

// g_fold_op_table[op][cls] holds the folder for an IL operator and an
// ARITH_* class. Each folder writes its result at dst and returns a status.
// fold_constants reads only a binary folder's status, and warns only for
// SHCMDL_FP_STATUS_INVALID, SHCMDL_FP_STATUS_DIV_ZERO and
// SHCMDL_FP_STATUS_INT_DIV_ZERO. shcmdl_fold_fn only stores folders. A call
// casts one back to the type below that it has.
typedef void(SHC_CDECL *shcmdl_fold_fn)(void);
extern shcmdl_fold_fn *g_fold_op_table[IL_OP_CODES];

typedef short SHC_CDECL fold_int_unary(const int *src, int *dst);
typedef short SHC_CDECL fold_word_unary(const unsigned int *src,
                                        unsigned int *dst);
typedef short SHC_CDECL fold_word_test(const unsigned int *src,
                                       int *dst);
typedef short SHC_CDECL fold_int_binary(const int *lhs,
                                        const int *rhs, int *dst);
typedef short SHC_CDECL fold_word_binary(const unsigned int *lhs,
                                         const unsigned int *rhs,
                                         unsigned int *dst);
typedef short SHC_CDECL fold_word_compare(const unsigned int *lhs,
                                          const unsigned int *rhs,
                                          int *dst);

// Call the folder for op and cls. MSVC passes every folder's pointer
// arguments alike, so one type for each arity calls them all. Elsewhere each
// folder is called through its own type, and op and cls are evaluated more
// than once.
#if defined(_MSC_VER)
#define shcmdl_fold_unary(op, cls, src, dst)                                   \
    ((short(SHC_CDECL *)(const int *, int *))g_fold_op_table[(op)][(cls)])(    \
        (src), (dst))
#define shcmdl_fold_binary(op, cls, lhs, rhs, dst)                             \
    ((short(SHC_CDECL *)(const int *, const int *,                             \
                         int *))g_fold_op_table[(op)][(cls)])((lhs), (rhs),    \
                                                              (dst))
#else
#define shcmdl_fold_unary(op, cls, src, dst)                                   \
    ((cls) == ARITH_INT                                                        \
         ? ((fold_int_unary *)g_fold_op_table[(op)][(cls)])((src), (dst))      \
         : (((op) == IL_NOT && (cls) >= ARITH_FLOAT)                           \
                ? ((fold_word_test *)g_fold_op_table[(op)][(cls)])(            \
                      (const unsigned int *)(src), (dst))                      \
                : ((fold_word_unary *)g_fold_op_table[(op)][(cls)])(           \
                      (const unsigned int *)(src), (unsigned int *)(dst))))
#define shcmdl_fold_binary(op, cls, lhs, rhs, dst)                             \
    ((cls) == ARITH_INT                                                        \
         ? ((fold_int_binary *)g_fold_op_table[(op)][(cls)])((lhs), (rhs),     \
                                                             (dst))            \
         : (((op) >= IL_EQ && (op) <= IL_GE)                                   \
                ? ((fold_word_compare *)g_fold_op_table[(op)][(cls)])(         \
                      (const unsigned int *)(lhs),                             \
                      (const unsigned int *)(rhs), (dst))                      \
                : ((fold_word_binary *)g_fold_op_table[(op)][(cls)])(          \
                      (const unsigned int *)(lhs),                             \
                      (const unsigned int *)(rhs), (unsigned int *)(dst))))
#endif

// The folds of int constants. A comparison or a logical not stores 1 when it
// holds and 0 when it doesn't. Addition, subtraction, multiplication and
// negation wrap modulo 2^32: they compute in unsigned int, where C defines
// the wrap. A division or remainder by zero returns
// SHCMDL_FP_STATUS_INT_DIV_ZERO. fold_int_div then stores 0, but fold_int_mod
// leaves dst as it was. Nothing guards INT_MIN / -1 or INT_MIN % -1. A shift
// count of 32 or more, or a negative one, gives 0, or the sign's fill for a
// right shift. Every other fold returns 0.
short SHC_CDECL fold_int_neg(const int *src, int *dst);
short SHC_CDECL fold_int_not(const int *src, int *dst);
short SHC_CDECL fold_int_cmpl(const int *src, int *dst);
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
short SHC_CDECL fold_shl_signed(const int *lhs, const int *rhs,
                                int *dst);
short SHC_CDECL fold_shr_signed(const int *lhs, const int *rhs,
                                int *dst);
short SHC_CDECL fold_and_signed(const int *lhs, const int *rhs,
                                int *dst);
short SHC_CDECL fold_xor_signed(const int *lhs, const int *rhs,
                                int *dst);
short SHC_CDECL fold_or_signed(const int *lhs, const int *rhs,
                               int *dst);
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

// The folds of unsigned int and pointer constants. A comparison or a logical
// not stores 1 when it holds and 0 when it doesn't. A zero divisor returns
// as it does for an int: fold_div_unsigned stores 0, and fold_mod_unsigned
// leaves dst as it was. A shift count of 32 or more gives 0. Every other
// fold returns 0.
short SHC_CDECL fold_neg_unsigned(const unsigned int *src,
                                  unsigned int *dst);
short SHC_CDECL fold_lnot_unsigned(const unsigned int *src,
                                   unsigned int *dst);
short SHC_CDECL fold_bnot_unsigned(const unsigned int *src,
                                   unsigned int *dst);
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
short SHC_CDECL fold_shl_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_shr_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_and_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_xor_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_or_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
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

// Flip the sign of the float, double or long double at src. A NaN becomes
// the positive NaN of its format and returns SHCMDL_FP_STATUS_INVALID. Any
// other value returns 0.
short SHC_CDECL fold_neg_float(const unsigned int *src,
                               unsigned int *dst);
short SHC_CDECL fold_neg_double(const unsigned int *src,
                                unsigned int *dst);
short SHC_CDECL fold_neg_ldouble(const unsigned int *src,
                                 unsigned int *dst);
// Store 1 for a zero of either sign, and 0 for any other value, a NaN
// included. Each returns 0.
short SHC_CDECL fold_lnot_float(const unsigned int *src,
                                int *dst);
short SHC_CDECL fold_lnot_double(const unsigned int *src,
                                 int *dst);
short SHC_CDECL fold_lnot_ldouble(const unsigned int *src,
                                  int *dst);
// The folds of float and double arithmetic. The unpacker classes each operand.
// A subnormal that SHC_FPU_FLUSH_DENORMALS flushes therefore counts as a zero,
// though for a double only on an SH-4, from R26 on. A zero and a finite nonzero
// operand sum to the nonzero one's bits. Two zeros sum to -0 only when both are
// negative. A NaN operand gives the positive NaN 0x7f800001, or 0x7ff00000
// 00000001 for a double, and returns SHCMDL_FP_STATUS_INVALID. So do opposite
// infinities summed, a zero times an infinity, and a zero over a zero or an
// infinity over an infinity. A finite nonzero value over a zero stores an
// infinity of the quotient's sign and returns SHCMDL_FP_STATUS_DIV_ZERO. Two
// finite nonzero operands return the status of pack_round_float or
// pack_round_double, and any other pair 0. A subtraction adds rhs with its sign
// flipped.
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
// The folds of long double arithmetic, which read each operand's first two
// words as a double, through unpack_double. A long double infinity therefore
// reads as a NaN. A result that the operands' kinds decide, a zero, an
// infinity or a NaN, is stored as a long double. The NaN is 0x7fff0000
// 80000000 00000001, with SHCMDL_FP_STATUS_INVALID. Two finite nonzero
// operands give no true result. pack_round_double then packs a double into
// dst[0] and dst[1], leaves dst[2] as it was, and gives its status. A
// subtraction adds rhs with its sign flipped.
//
// fold_add_ldouble aligns and adds the second and third words, where a long
// double's significand lies. unpack_double wrote a double's significand to
// the first and second, and left the third as the stack held it. The packer
// can then loop forever instead of returning.
short SHC_CDECL fold_add_ldouble(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 unsigned int *dst);
short SHC_CDECL fold_sub_ldouble(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 unsigned int *dst);
// The product's exponent takes 0x3ffe from the sum of two double exponents,
// which leaves it below any double's. Two finite nonzero operands therefore
// give a zero. The multiplier is the second and third words of lhs's
// significand, and unpack_double writes no third.
short SHC_CDECL fold_mul_ldouble(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 unsigned int *dst);
// The quotient's exponent adds 0x3fff to the difference of two double
// exponents, which puts it above any double's. Two finite nonzero operands
// therefore give the double infinity of the quotient's sign, with
// SHCMDL_FP_STATUS_OVERFLOW. A finite nonzero value over a zero stores a long
// double infinity and returns SHCMDL_FP_STATUS_DIV_ZERO.
short SHC_CDECL fold_div_ldouble(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 unsigned int *dst);
// The folds of floating comparisons, which store 1 when the comparison holds
// and 0 when it doesn't. With a NaN operand, != holds and the others don't.
// <, <=, > and >= then return SHCMDL_FP_STATUS_INVALID, and == and != return
// 0. The long double folds order their operands as
// compare_long_double_constants does, by the first two words of each read as
// a double.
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
short SHC_CDECL fold_long_double_eq(const unsigned int *lhs,
                                    const unsigned int *rhs,
                                    int *dst);
short SHC_CDECL fold_long_double_ne(const unsigned int *lhs,
                                    const unsigned int *rhs,
                                    int *dst);
short SHC_CDECL fold_long_double_lt(const unsigned int *lhs,
                                    const unsigned int *rhs,
                                    int *dst);
short SHC_CDECL fold_long_double_le(const unsigned int *lhs,
                                    const unsigned int *rhs,
                                    int *dst);
short SHC_CDECL fold_long_double_gt(const unsigned int *lhs,
                                    const unsigned int *rhs,
                                    int *dst);
short SHC_CDECL fold_long_double_ge(const unsigned int *lhs,
                                    const unsigned int *rhs,
                                    int *dst);

// Return the IL_CONST that the variable use node is known to hold, or null.
// The constant is node's representative itself, or the right side of an
// assignment. That assignment is the representative, or the one definition
// that reaches it. overwrite_with_constant copies the constant's type and
// value as they stand. An assignment's constant must therefore have its
// target's type, qualifiers aside.
il_node *SHC_CDECL find_constant_value(il_node *node);

#endif // SHCMDL_FP_H
