// SHCFRT's soft float, which converts a floating literal and folds constant
// arithmetic the way the target computes it (softfloat and
// r10/bigint_sub.c). A float is one word and a double two, most significant
// first.
#ifndef SHCFRT_FP_H
#define SHCFRT_FP_H

#include "shcfrt_ast.h"

// The bit of g_cmn_info->double_as_float that -double=float sets.
#define SHCFRT_DOUBLE_AS_FLOAT 0x01

// The decimal exponents that convert_dec_to_ieee_float and
// convert_dec_to_ieee_double accept, both bounds included. The FLUSH bounds
// replace the MIN ones while SHC_FPU_FLUSH_DENORMALS is set.
#define SHCFRT_FLOAT_MAX_EXP10 38
#define SHCFRT_DOUBLE_MAX_EXP10 308
#define SHCFRT_FLOAT_MIN_EXP10 (-45)
#define SHCFRT_DOUBLE_MIN_EXP10 (-324)
#define SHCFRT_FLOAT_FLUSH_EXP10 (-39)
#define SHCFRT_DOUBLE_FLUSH_EXP10 (-309)

// The significant digits a literal keeps, as the converters read them.
#define SHCFRT_FP_DIGITS 17
// The sign bit of a float's or a double's first byte.
#define SHCFRT_FP_SIGN_BIT 0x80

// The codes the converters store in g_fp_err_code. The caller clears it
// before a literal, and a later code replaces an earlier one.
// A positive exponent of four or more significant digits.
#define SHCFRT_FP_RANGE 0x44c
// More than SHCFRT_FP_DIGITS significant digits.
#define SHCFRT_FP_TOO_MANY_DIGITS 0x4b2
// A value of 10^1000 or more whose exponent has at most three significant
// digits.
#define SHCFRT_FP_EXP_RANGE 0x4b6
// A value too large for its format, which becomes an infinity.
#define SHCFRT_FP_OVERFLOW 0x4ce
// A value too small for its format, which becomes a zero, or a negative
// exponent of four or more significant digits.
#define SHCFRT_FP_UNDERFLOW 0x4d8

// The kind of an unpacked operand, as unpack_float and unpack_double give
// it, and of a fold's result.
#define SHCFRT_FP_KIND_FINITE 0
#define SHCFRT_FP_KIND_ZERO 1
#define SHCFRT_FP_KIND_INF 2
#define SHCFRT_FP_KIND_NAN 3
// The kinds classify_add_operands gives a sum that is one operand as it
// stands: lhs, the first, or rhs.
#define SHCFRT_FP_KIND_LHS (-1)
#define SHCFRT_FP_KIND_RHS (-2)

// The status a fold returns.
#define SHCFRT_FP_STATUS_OK 0
#define SHCFRT_FP_STATUS_INVALID 1
#define SHCFRT_FP_STATUS_OVERFLOW 2
#define SHCFRT_FP_STATUS_UNDERFLOW 3
#define SHCFRT_FP_STATUS_DIV_ZERO 4
#define SHCFRT_FP_STATUS_INEXACT 5
#define SHCFRT_FP_STATUS_INT_DIV_ZERO 6

// What compare_float_constants and compare_double_constants return.
#define SHCFRT_FP_CMP_NAN (-1)
#define SHCFRT_FP_CMP_LESS 0
#define SHCFRT_FP_CMP_EQUAL 1
#define SHCFRT_FP_CMP_GREATER 2

// SHCPRM records an SH2E or an SH3E under its base CPU's number. From R31 on,
// SHC_FPU_PRESENT marks the FPU. Before R31, an SH3E is the SH3 whose
// fpu_flags are exactly SHC_FPU_FLUSH_DENORMALS | SHC_FPU_ROUND_TO_ZERO.
#if SHC_RELEASE >= 5031
#define SHCFRT_IS_SH2E(info)                                                   \
    ((info)->cpu == SHCFRT_CPU_SH2 &&                                          \
     ((info)->fpu_flags & SHC_FPU_PRESENT) != 0)
#define SHCFRT_IS_SH3E(info)                                                   \
    ((info)->cpu == SHCFRT_CPU_SH3 &&                                          \
     ((info)->fpu_flags & SHC_FPU_PRESENT) != 0)
#else
#define SHCFRT_IS_SH3E(info)                                                   \
    ((info)->cpu == SHCFRT_CPU_SH3 &&                                          \
     (info)->fpu_flags == (SHC_FPU_FLUSH_DENORMALS | SHC_FPU_ROUND_TO_ZERO))
#endif

// shcfrt_request.h also declares g_installed_cmn_info. The declarations of
// g_fp_err_code and g_ctype_table below also appear in shcfrt_lexer.h. Most
// sources read the copies here first. Keeping one copy of each would change
// where the names are first read. VC4's counts would then need a refit.
extern shc_cmn_info *g_installed_cmn_info;

// Whether a constant of type code tb is stored as a double, a long double or
// a float, under the request's fpu_precision and double_as_float. A folder
// tests SHCFRT_IS_FLT first and SHCFRT_DBL_AFTER_FLT after it. R10 has no
// -fpu=single or -fpu=double, and reads double_as_float alone.
#if SHC_RELEASE == 5010
#define SHCFRT_IS_DBL(tb)                                                      \
    (TB_BASE(tb) == TB_DOUBLE &&                                               \
     (g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) == 0)
#define SHCFRT_IS_LDBL(tb) (TB_BASE(tb) == TB_LDOUBLE)
#define SHCFRT_IS_FLT(tb)                                                      \
    (TB_BASE(tb) == TB_FLOAT ||                                                \
     ((g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) != 0 &&           \
      TB_BASE(tb) == TB_DOUBLE))
#define SHCFRT_DBL_AFTER_FLT(tb) (TB_BASE(tb) == TB_DOUBLE)
#else
#define SHCFRT_IS_DBL(tb)                                                      \
    ((g_cmn_info->fpu_precision != SHCFRT_PRECISION_SINGLE &&                  \
      (g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) == 0 &&           \
      TB_BASE(tb) == TB_DOUBLE) ||                                             \
     (g_cmn_info->fpu_precision == SHCFRT_PRECISION_DOUBLE &&                  \
      TB_BASE(tb) == TB_FLOAT))
#define SHCFRT_IS_LDBL(tb)                                                     \
    (g_cmn_info->fpu_precision != SHCFRT_PRECISION_SINGLE &&                   \
     TB_BASE(tb) == TB_LDOUBLE)
#define SHCFRT_IS_FLT(tb)                                                      \
    ((g_cmn_info->fpu_precision != SHCFRT_PRECISION_DOUBLE &&                  \
      TB_BASE(tb) == TB_FLOAT) ||                                              \
     ((g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) != 0 &&           \
      TB_BASE(tb) == TB_DOUBLE) ||                                             \
     (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE &&                  \
      TB_BASE(tb) == TB_DOUBLE) ||                                             \
     (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE &&                  \
      TB_BASE(tb) == TB_LDOUBLE))
#define SHCFRT_DBL_AFTER_FLT(tb) SHCFRT_IS_DBL(tb)
#endif

// The SHCFRT_FP_ code of the last literal's conversion. A conversion that
// goes well leaves it as it was.
extern int g_fp_err_code;

// The character classes parse_int_str and parse_float_literal read. From R31
// on, the original parse_float_literal reads its own copy,
// g_fp_ctype_table.
extern unsigned char g_ctype_table[256];
#if SHC_RELEASE >= 5031 && (SHC_VC4 || SHC_VC6)
extern unsigned char g_fp_ctype_table[256];
#endif

// parse_float_literal's scratch, most significant byte first, and the value
// it returns, in words of the host's byte order. The g_fp_trunc_ arrays hold
// the positive infinities that it copies for too many digits through R01,
// and the g_fp_inf_ arrays those the converters copy. Nothing reads the
// extended format's. The others hold each converter's result.
extern unsigned char g_fp_work_buf[12];
extern unsigned char g_fp_ret_buf[12];
extern char g_fp_trunc_f32[4];
extern char g_fp_trunc_f64[8];
extern unsigned char g_fp_trunc_ext[12];
extern unsigned char g_fp_inf_f32[4];
extern unsigned char g_fp_inf_f64[8];
extern unsigned char g_fp_inf_ext[12];
extern unsigned char g_fp_out_f32[4];
extern unsigned char g_fp_out_f64[8];
extern unsigned char g_fp_enc_f32_out[4];
extern unsigned char g_fp_enc_f64_out[8];
extern unsigned char g_enc_float_buf[4];
extern unsigned char g_enc_double_buf[8];

// Row 0 holds the normalized 64-bit mantissas and the binary exponents of
// 10^(27 * 2^i), and row 1 those of their reciprocals.
// g_small_pow10_table[r] holds 5^r as a big-endian 64-bit integer, for r
// from 0 to 27.
extern unsigned char g_pow10_mant_table[2][8][8];
extern short g_pow10_exp_table[2][8];
extern unsigned char g_small_pow10_table[28][8];

// The kind of a sum, product or quotient, indexed by its operands' kinds. 4
// marks an infinity plus an infinity, or a nonzero value over zero, which
// the classifier resolves.
extern short g_add_operand_class[4][4];
extern short g_mul_operand_class[4][4];
extern short g_div_operand_class[4][4];

// Parse the floating literal at str, after any white space and sign, and
// return its value in g_fp_ret_buf, which the next call overwrites. The value
// fills the first four or eight bytes, high word first, in words of the
// host's byte order. If endptr isn't null, *endptr receives the first byte
// past the literal's suffix. The caller clears g_fp_err_code first and finds
// any code there afterward.
//
// An F suffix makes the literal a float, and an L suffix or none a double.
// From R26 on, fpu_precision overrides the suffix. Without it,
// double_as_float makes an unsuffixed literal a float. While g_debug_flags
// is set, the trace prints str up to its first '\n', which str must hold.
//
// A literal whose digits are all zero is a zero of its sign, and its
// exponent and suffix are read and ignored. Input with no digit is a zero
// too, and nothing after its sign and point is read.
//
// More than 17 digits set SHCFRT_FP_TOO_MANY_DIGITS. Through R01, the result
// is then the signed infinity of g_fp_trunc_f32 or g_fp_trunc_f64, even where
// a large negative exponent later stores SHCFRT_FP_UNDERFLOW. From R03 on,
// an 18th digit of 5 or more rounds the 17 digits up, unless
// SHC_FPU_ROUND_TO_ZERO is set. In R10, fpu_flags truncates and flushes a
// float literal, but a double literal rounds to nearest and keeps its
// denormals.
//
// An exponent of four or more significant digits sets SHCFRT_FP_RANGE, or
// SHCFRT_FP_UNDERFLOW when negative. With fewer digits, an exponent that
// comes to 1000 or more sets SHCFRT_FP_EXP_RANGE, and one of -1000 or less
// SHCFRT_FP_UNDERFLOW. A positive one makes the result a positive infinity,
// whatever the sign: 0x7f in byte 0 of g_fp_work_buf, then 0x80 or 0xf0 in
// byte 1. A negative one makes it a positive zero. When fpu_precision is
// SHCFRT_PRECISION_DOUBLE, the 0xf0 goes to byte i instead. After at most
// three exponent digits, i counts the significant ones, and byte 1 keeps the
// previous literal's value unless that count is 1. After more, i is what the
// trace loop left, or unset.
unsigned char *SHC_CDECL parse_float_literal(char *str,
                                             char **endptr);

// Convert d0.d1...d16 * 10^exp10 to a float, where digits holds the 17
// ASCII digits d0 to d16, not all '0'. A sign of -1 makes it negative. Return
// g_fp_out_f32, which holds the float most significant byte first. exp10
// above 38 stores a signed infinity and sets g_fp_err_code to
// SHCFRT_FP_OVERFLOW. exp10 below -45, or below -39 while
// SHC_FPU_FLUSH_DENORMALS is set, stores a signed zero and sets
// SHCFRT_FP_UNDERFLOW. Between them, encode_ieee_float may still set
// either.
unsigned char *SHC_CDECL convert_dec_to_ieee_float(int sign,
                                                   char *digits,
                                                   int exp10);

// Convert d0.d1...d16 * 10^exp10 to a double as convert_dec_to_ieee_float
// converts to a float, and return g_fp_out_f64. exp10 above 308 stores a
// signed infinity and sets SHCFRT_FP_OVERFLOW. exp10 below -324 stores a
// signed zero and sets SHCFRT_FP_UNDERFLOW. From R26 on, so does exp10 below
// -309 while SHC_FPU_FLUSH_DENORMALS is set, except on an SH3E and, from R31
// on, an SH2E.
unsigned char *SHC_CDECL convert_dec_to_ieee_double(int sign,
                                                    char *digits,
                                                    int exp10);

// Convert accum * 10^exp10 to a float, where accum holds a nonzero 8-byte
// big-endian integer. Return g_fp_enc_f32_out, which holds the float without
// its sign, most significant byte first. encode_ieee_float rounds the float
// and may set g_fp_err_code. The conversion shifts accum's bytes in place.
unsigned char *SHC_CDECL pack_bigint_to_float(unsigned char *accum,
                                              int exp10);
// As pack_bigint_to_float, for a double. Return g_fp_enc_f64_out.
unsigned char *SHC_CDECL pack_bigint_to_double(unsigned char *accum,
                                               int exp10);

// Encode the float of biased exponent exp2 and the 4-byte big-endian
// mantissa at mant, which is not zero, in g_enc_float_buf without its sign.
// Return g_enc_float_buf. The definition takes exp2 as a short, and mant
// serves as scratch. The float rounds to nearest even at 24 bits, unless
// SHC_FPU_ROUND_TO_ZERO is set. An exponent too large stores an infinity and
// sets g_fp_err_code to SHCFRT_FP_OVERFLOW. A result of zero, or a denormal
// that SHC_FPU_FLUSH_DENORMALS flushes, sets SHCFRT_FP_UNDERFLOW.
unsigned char *SHC_CDECL encode_ieee_float(short exp2, unsigned char *mant);
// As encode_ieee_float, for a double from a 7-byte mantissa whose bit 55 is
// sticky, in g_enc_double_buf. R10, an SH3E and, from R31 on, an SH2E round a
// double to nearest even and keep its denormals, whatever fpu_flags say.
unsigned char *SHC_CDECL encode_ieee_double(short exp2, unsigned char *mant);

// Store the mantissa of 10^exp10 at out_mant and its binary exponent at
// *out_exp2. The mantissa is 64 bits, big-endian, with its integer bit on
// top. The magnitude of exp10 must be below 27 * 256. Each multiplication
// rounds to nearest even at 64 bits.
void SHC_CDECL compute_pow10_binary(int exp10, short *out_exp2,
                                    unsigned char *out_mant);

// Store the mantissa of 10^r at out_mant and its binary exponent at
// *out_exp2, for r from 0 to 27. The result is exact: 5^r normalized, with r
// added to the exponent.
void SHC_CDECL get_small_pow10(int r, short *out_exp2,
                               unsigned char *out_mant);

// Copy 5^r, an 8-byte big-endian integer, to dst, for r from 0 to 27.
void SHC_CDECL copy_small_pow10_mant(int r, unsigned char *dst);

// Multiply the 8-byte mantissa at mant, of binary exponent *exp_io, by the
// one at mant2, of exponent exp2. Store the normalized product's 9 bytes at
// mant: 66 bits, then a sticky bit. Update *exp_io. The definition takes exp2
// as a short. While g_debug_flags is set, the trace prints 9 bytes of mant2,
// which holds 8.
void SHC_CDECL bigint_mul_norm(short *exp_io, unsigned char *mant, short exp2,
                               unsigned char *mant2);

// Divide the 8-byte mantissa at mant_b, of binary exponent exp_b, by the one
// at mant_a, of exponent *exp_a. Store the normalized quotient's 9 bytes at
// mant_a: 66 bits, then a sticky bit. Update *exp_a. The definition takes
// exp_b as a short.
void SHC_CDECL bigint_div_norm(short *exp_a, unsigned char *mant_a, short exp_b,
                               unsigned char *mant_b);

// Set bit bit_idx of the len bytes at buf when any later bit is set. Bit 0 is
// the top bit of buf[0]. The later bits keep their values.
void SHC_CDECL fp_set_sticky_bit(unsigned char *buf, int len,
                                 int bit_idx);

// Round the big-endian number at buf to nearest even, to its first bit_pos
// bits. Bit 0 is the top bit of buf[0]. Bits bit_pos to bit_pos + 2 decide
// the rounding, and they must lie in one byte. Return 1 when the carry runs
// out of buf[0], leaving the first bit_pos bits clear. Return 0 otherwise.
int SHC_CDECL bigint_round_even(unsigned char *buf, int bit_pos);

// Multiply the 8-byte big-endian integer at accum by 10, and add digit. idx
// is the digit's index in the literal, from 0. The multiply spans just the
// low ((idx + 1) / 5) * 2 + 2 bytes that idx + 1 digits can fill, so idx
// must be under 19.
void SHC_CDECL bigint_mul10_add(unsigned char *accum, int digit,
                                int idx);

// Store in out the 16-byte product of the 8-byte integers a and b, all
// big-endian. out must not overlap a or b, since it is cleared before either
// is read.
void SHC_CDECL bigint_mul8x8(const unsigned char *a,
                             const unsigned char *b,
                             unsigned char *out);

// Add the len-byte big-endian number at src to the one at dst. The carry out
// of the top byte is lost.
void SHC_CDECL bigint_add(unsigned char *dst,
                          const unsigned char *src, int len);

// Subtract b from a in place, both n-byte big-endian numbers. a keeps the
// difference modulo 256^n. Return -1 when b was greater and ignore_borrow is
// 0. Otherwise return 0 when the two were equal and 1 when they were not.
// While g_debug_flags is set, it prints the operands and the result. R10 and
// the Windows builds from R31 on link it, and the others the copy fixed at
// 12 bytes.
int SHC_CDECL bigint_sub(int ignore_borrow, unsigned char *a,
                         const unsigned char *b, int n);

// Subtract the 12-byte big-endian number at b from the one at a, in place.
// Return -1 if b was greater, 0 if the two were equal, and 1 otherwise.
int SHC_CDECL bigint12_sub(unsigned char *a,
                           const unsigned char *b);

// Shift the len-byte big-endian number at buf one bit, and return the bit
// shifted out. The others are copies fixed at their lengths, which R26's and
// R28's bigint_div_norm calls.
int SHC_CDECL bigint_shl1(unsigned char *buf, int len);
int SHC_CDECL bigint_shr1(unsigned char *buf, int len);
int SHC_CDECL bigint12_shl1(unsigned char *buf);
int SHC_CDECL bigint9_shl1(unsigned char *buf);
int SHC_CDECL bigint16_shr1(unsigned char *buf);

// Shift the len-byte big-endian number at buf by shift bits, under 8.
// Return 1 if a set bit was shifted out, else 0. A shift of 0 or 8 leaves
// buf as it is and returns 0.
short SHC_CDECL bigint_shl_bits(unsigned char *buf, int len,
                                int shift);
short SHC_CDECL bigint_shr_bits(unsigned char *buf, int len,
                                int shift);

// Fill the len bytes at dst with val, as memset does, and return dst.
unsigned char *SHC_CDECL fp_memset(unsigned char *dst, int val,
                                   unsigned int len);

// Split the float or double at src, high word first. *out_sign gets 0 or
// 0x80000000 and *out_exp the biased exponent. For SHCFRT_FP_KIND_FINITE,
// out_mant gets the mantissa with its hidden bit set, and for the other
// kinds the stored fraction. A denormal comes back normalized, with an
// exponent of 0 or less. SHC_FPU_FLUSH_DENORMALS makes it a zero instead,
// with a mantissa of 0. A double flushes only on an SH-4, from R26 on. Both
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

// Round the mantissa at mant, high word first, to nearest even at the bit
// below the format's width. The word past the width holds the bits that
// round. A carry out of the mantissa raises *exp. SHC_FPU_ROUND_TO_ZERO
// skips the rounding, though for a double only on an SH-4, from R26 on.
void SHC_CDECL round_float_mantissa(short *exp, int *mant);
void SHC_CDECL round_double_mantissa(short *exp, int *mant);

// Normalize and round the mantissa at mant, high word first, with the biased
// exponent exp. Store the float or double it makes, with sign, at dst. The
// word past the format's width holds the bits that round. The loop
// normalizes leftward only, so a caller shifts a carry above the hidden bit
// right first. Return SHCFRT_FP_STATUS_OVERFLOW for an infinity,
// SHCFRT_FP_STATUS_UNDERFLOW when rounding leaves zero, and 0 otherwise. A
// denormal that SHC_FPU_FLUSH_DENORMALS stores as a signed zero returns 0,
// though for a double only on an SH-4, from R26 on. A zero mantissa stores
// +0. A denormal that rounds up into the hidden bit stores +0 too, not the
// smallest normal value. The definitions take exp as a short.
short SHC_CDECL pack_round_float(unsigned int sign, short exp, int *mant,
                                 unsigned int *dst);
short SHC_CDECL pack_round_double(unsigned int sign, short exp, int *mant,
                                  unsigned int *dst);

// Classify the sum of the unpacked operands a and b by their kinds.
// *out_kind is 0 when the sum needs computing. It is SHCFRT_FP_KIND_LHS when
// the sum is a, and SHCFRT_FP_KIND_RHS when it is b. Otherwise it is the
// result's kind, and *out_sign its sign. Two zeros make -0 only if both are
// negative, and opposite infinities make a NaN.
void SHC_CDECL classify_add_operands(unsigned int sign_a,
                                     int kind_a,
                                     unsigned int sign_b,
                                     int kind_b, int *out_kind,
                                     unsigned int *out_sign);
// Classify the product of the unpacked operands a and b by their kinds.
// *out_kind is 0 when the product needs computing, else the result's kind.
// *out_sign is the product's sign in every case. Zero times infinity makes a
// NaN.
void SHC_CDECL classify_mul_operands(unsigned int sign_a,
                                     int kind_a,
                                     unsigned int sign_b,
                                     int kind_b, int *out_kind,
                                     unsigned int *out_sign);
// Classify the quotient as classify_mul_operands classifies the product. A
// finite nonzero a over a zero b gives an infinity and returns
// SHCFRT_FP_STATUS_DIV_ZERO. Every other case returns 0.
short SHC_CDECL classify_div_operands(unsigned int sign_a,
                                      int kind_a,
                                      unsigned int sign_b,
                                      int kind_b, int *out_kind,
                                      unsigned int *out_sign);

// Add or subtract the count words at src to or from those at dst, most
// significant first. The final carry or borrow is lost.
void SHC_CDECL add_multiword(unsigned int *dst,
                             const unsigned int *src, int count);
void SHC_CDECL sub_multiword(unsigned int *dst,
                             const unsigned int *src, int count);
// Compare the sign-magnitude numbers of count words at a and b, such as
// floats. Return -1, 0 or 1. A negative zero compares below a positive zero.
// count is at most 4. Both numbers are restored before the return.
short SHC_CDECL compare_multiword(int *lhs, int *rhs,
                                  int count);
// Negate the count words at words in two's complement.
void SHC_CDECL negate_multiword(unsigned int *words, int count);

// The folds of int constants. Each stores its result in dst and returns a
// status. Addition, subtraction, multiplication and negation wrap modulo
// 2^32. A division or remainder by zero returns
// SHCFRT_FP_STATUS_INT_DIV_ZERO. fold_int_div then stores 0, but fold_int_mod
// leaves dst as it was. Nothing guards INT_MIN / -1 or INT_MIN % -1. A shift
// count of 32 or more, or a negative one, gives 0 or the sign's fill. Every
// other fold returns 0.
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
short SHC_CDECL fold_and_signed(const int *lhs, const int *rhs,
                                int *dst);
short SHC_CDECL fold_or_signed(const int *lhs, const int *rhs,
                               int *dst);
short SHC_CDECL fold_xor_signed(const int *lhs, const int *rhs,
                                int *dst);
short SHC_CDECL fold_shl_signed(const int *lhs, const int *rhs,
                                int *dst);
short SHC_CDECL fold_shr_signed(const int *lhs, const int *rhs,
                                int *dst);

// The folds of unsigned int constants. A zero divisor returns as it does
// for an int, and a shift count of 32 or more gives 0.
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
short SHC_CDECL fold_and_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_or_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 unsigned int *dst);
short SHC_CDECL fold_xor_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_shl_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);
short SHC_CDECL fold_shr_unsigned(const unsigned int *lhs,
                                  const unsigned int *rhs,
                                  unsigned int *dst);

// The folds of float and double constants. A NaN result is the positive NaN
// 0x7f800001, or 0x7ff00000 00000001 for a double, and returns
// SHCFRT_FP_STATUS_INVALID. A finite nonzero dividend over a zero divisor
// stores a signed infinity and returns SHCFRT_FP_STATUS_DIV_ZERO. A computed
// result returns the status of pack_round_float or pack_round_double, and
// any other 0. From R04 on, fold_neg_float returns an int, and before a
// short. Its caller reads neither.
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
#if SHC_RELEASE >= 5104
int SHC_CDECL fold_neg_float(const unsigned int *src,
                             unsigned int *dst);
#else
short SHC_CDECL fold_neg_float(const unsigned int *src,
                               unsigned int *dst);
#endif
// fold_lnot_float and fold_lnot_double store 1 for a zero of either sign,
// and 0 for any other value, a NaN included. Both return 0.
short SHC_CDECL fold_lnot_float(const unsigned int *src,
                                int *dst);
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
short SHC_CDECL fold_neg_double(const unsigned int *src,
                                unsigned int *dst);
short SHC_CDECL fold_lnot_double(const unsigned int *src,
                                 int *dst);

// The folds of comparisons, which store 1 or 0 in dst. A relational
// comparison returns SHCFRT_FP_STATUS_INVALID when a NaN leaves the operands
// unordered. Equality and inequality return 0 even then.
short SHC_CDECL fold_int_lt(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_int_gt(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_int_le(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_int_ge(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_int_eq(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_int_ne(const int *lhs, const int *rhs,
                            int *dst);
short SHC_CDECL fold_lt_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_gt_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_le_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_ge_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_eq_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_ne_unsigned(const unsigned int *lhs,
                                 const unsigned int *rhs,
                                 int *dst);
short SHC_CDECL fold_float_lt(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_float_gt(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_float_le(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_float_ge(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_float_eq(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_float_ne(const unsigned int *lhs,
                              const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_lt(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_gt(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_le(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_ge(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_eq(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);
short SHC_CDECL fold_double_ne(const unsigned int *lhs,
                               const unsigned int *rhs, int *dst);

// Compare the float or double at lhs with the one at rhs. Return
// SHCFRT_FP_CMP_NAN if either is a NaN. Otherwise return
// SHCFRT_FP_CMP_LESS, SHCFRT_FP_CMP_EQUAL or SHCFRT_FP_CMP_GREATER. The two
// zeros compare equal.
short SHC_CDECL compare_float_constants(const unsigned int *lhs,
                                        const unsigned int *rhs);
short SHC_CDECL compare_double_constants(const unsigned int *lhs,
                                         const unsigned int *rhs);

// Convert the int at src to the float or double at dst. From R04 on, return
// the status of convert_uint_to_float or convert_uint_to_double, which no
// caller reads.
#if SHC_RELEASE >= 5104
short SHC_CDECL convert_int_to_float(const int *src,
                                     unsigned int *dst);
short SHC_CDECL convert_int_to_double(const int *src,
                                      unsigned int *dst);
#else
void SHC_CDECL convert_int_to_float(const int *src,
                                    unsigned int *dst);
void SHC_CDECL convert_int_to_double(const int *src,
                                     unsigned int *dst);
#endif
// Convert the unsigned int at src to the float at dst. Return
// SHCFRT_FP_STATUS_INEXACT when the float cannot hold it exactly, and 0
// otherwise.
short SHC_CDECL convert_uint_to_float(const unsigned int *src,
                                      unsigned int *dst);
// Convert the unsigned int at src to the double at dst. A double holds every
// such value exactly, so the return is 0.
short SHC_CDECL convert_uint_to_double(const unsigned int *src,
                                       unsigned int *dst);
// Store at dst the integer part of the float or double at src, reduced
// modulo 2^32. An infinity or a NaN stores 0 and returns
// SHCFRT_FP_STATUS_INVALID, which sm_cnst and eval_const_cast don't read.
// Any other value returns 0. An unsigned int takes the same low word, so the
// conversions to unsigned are these without the status.
short SHC_CDECL convert_float_to_int(const unsigned int *src,
                                     int *dst);
void SHC_CDECL convert_float_to_uint(const unsigned int *src,
                                     int *dst);
short SHC_CDECL convert_double_to_int(const unsigned int *src,
                                      int *dst);
void SHC_CDECL convert_double_to_uint(const unsigned int *src,
                                      int *dst);
// Widen the float at src to the double at dst. A NaN becomes the positive
// NaN 0x7ff00000 00000001 and returns SHCFRT_FP_STATUS_INVALID. Any other
// float returns 0, since a double holds it exactly.
short SHC_CDECL convert_float_to_double(const unsigned int *src,
                                        unsigned int *dst);
// Narrow the double at src to the float at dst. A NaN becomes the positive
// NaN 0x7f800001 and returns SHCFRT_FP_STATUS_INVALID. A finite nonzero
// value returns pack_round_float's status.
short SHC_CDECL convert_double_to_float(const unsigned int *src,
                                        unsigned int *dst);
// Read src's first two words as a double, whose exponent has 11 bits, and
// take 0x3c00 from that exponent. Every finite value then lies far below a
// double's range, and becomes a zero or never returns. The narrowing of a
// long double that the name promises never happens. An infinity or a NaN
// converts as in convert_float_to_double. Only emit_il_node's trace of a
// constant calls it.
short SHC_CDECL convert_ldouble_to_double(const unsigned int *src,
                                          unsigned int *dst);
// Copy the double at src to dst unchanged, a NaN included. Return 0.
short SHC_CDECL copy_double_const(const unsigned int *src,
                                  unsigned int *dst);

#endif // SHCFRT_FP_H
