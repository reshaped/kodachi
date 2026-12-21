// Numeric constants, which the scanner takes as a 32-bit integer or the
// words of an IEEE float or double: their parsers (expr/integer_literal.c,
// expr/float_literal.c), the decimal conversion (expr/float_convert.c) and
// the integer arithmetic under it (expr/bigint.c). All the arithmetic
// here uses integers.
#ifndef SHCPREP_FP_H
#define SHCPREP_FP_H

#include "shcprep_types.h"

// Clear g_fp_err_code before either parse. A successful conversion
// leaves it alone. A later range error replaces an earlier error
// for excess digits. The scanner chooses the diagnostic.
extern int g_fp_err_code;
#define SHCPREP_FP_RANGE 1100
#define SHCPREP_FP_BAD_BASE 1200
#define SHCPREP_FP_TOO_MANY_DIGITS 1202
#define SHCPREP_FP_EXP_OVERFLOW 1206
#define SHCPREP_FP_OVERFLOW 1230
#define SHCPREP_FP_UNDERFLOW 1240
// No conversion in SHCPREP sets these. The scanner takes the first two
// for an overflow and the third for an underflow.
#define SHCPREP_FP_OVERFLOW_1204 1204
#define SHCPREP_FP_OVERFLOW_1210 1210
#define SHCPREP_FP_UNDERFLOW_1220 1220

// Both parsers skip white space and an optional sign. Unless end is
// null, *end receives the first byte left unread. Tracing requires a
// newline after the input. parse_int_str tests the first byte of
// g_debug_flags and parse_float_literal tests the whole word.

// Return the low 32 bits of the integer at str. Base 0 selects hex
// for 0x or 0X, octal for any other leading zero and decimal otherwise.
// Base 16 accepts either prefix too. Any other base outside 2 through
// 36 sets SHCPREP_FP_BAD_BASE and returns 0, with *end just after the
// sign. The parser first accepts U optionally followed by L. It then
// accepts L with an optional U. Both letters can be lower case.
//
// Overflow sets SHCPREP_FP_RANGE. Positive input keeps its low
// bits. Negative input gives 0x80000000. On the negative path
// the bound for a zero digit wraps to zero, so even -10 overflows.
// Conversely -4294967296 gives 0 without a range error.
int SHC_CDECL parse_int_str(char *str, char **end,
                            int base);

#define SHCPREP_FP_EXPONENT_LIMIT 1000

// Return g_fp_endian_buf. The next floating constant overwrites it.
// Each 32-bit word is little-endian. A float occupies the first word
// and a double the first two, high word first. Remaining bytes may
// belong to an earlier constant. Unless fpu_precision decides, F or f
// gives a float and L or l a double. Without a suffix the result is
// a double unless double_as_float has bit 0 set.
//
// A zero keeps its sign and ignores its exponent. With no digit at
// all the parser returns signed zero and leaves any exponent and
// suffix unread. Count every digit from the first nonzero digit,
// including trailing zeros. The parser keeps 17. Further digits set
// SHCPREP_FP_TOO_MANY_DIGITS and through R01 give signed infinity.
// From R03 on, an 18th digit of 5 or more rounds the magnitude up
// unless rounding toward zero. A carry through all 17 digits raises
// the decimal exponent.
//
// Four or more exponent digits after leading zeros set SHCPREP_FP_RANGE
// for a positive exponent. A decimal exponent reaching
// SHCPREP_FP_EXPONENT_LIMIT after adjustment sets SHCPREP_FP_EXP_OVERFLOW.
// Both give positive infinity. The corresponding negative exponents set
// SHCPREP_FP_UNDERFLOW and give positive zero. An earlier infinity for
// excess digits keeps its sign and value even if the written exponent
// changes the error code.
unsigned char *SHC_CDECL parse_float_literal(char *str,
                                             char **end);

#define SHCPREP_FP_LITERAL_BYTES 12
extern unsigned char g_fp_raw_buf[SHCPREP_FP_LITERAL_BYTES];
extern char g_fp_endian_buf[SHCPREP_FP_LITERAL_BYTES];
// The positive infinities parse_float_literal gives for excess digits,
// through R01. The Windows build declares them before R01 only, since its
// R01 takes that function as R26 builds it. The native build declares
// them in every release.
#if SHC_RELEASE < 5101 || !defined(_MSC_VER)
extern char g_fp_lit_inf_f32[4];
extern char g_fp_lit_inf_f64[8];
#endif

// The character classes of both parsers. No class contains a byte above
// 0x7f.
//
// From R31 on, the Windows build's parse_int_str reads a second copy of
// the table, g_num_ctype_table. R28's image has that copy too, since it
// takes parse_int_str as R32 builds it.
#define SHCPREP_CTYPE_UPPER 0x01
#define SHCPREP_CTYPE_LOWER 0x02
#define SHCPREP_CTYPE_DIGIT 0x04
#define SHCPREP_CTYPE_ALNUM                                                    \
    (SHCPREP_CTYPE_UPPER | SHCPREP_CTYPE_LOWER | SHCPREP_CTYPE_DIGIT)
#define SHCPREP_CTYPE_SPACE 0x40
#define SHCPREP_CTYPE_HEX 0x80
extern unsigned char g_ctype_table[256];
#if SHC_RELEASE >= 5031 && (SHC_VC4 || SHC_VC6)
extern unsigned char g_num_ctype_table[256];
#endif
extern char g_fmt_strtol_start[];
extern char g_fmt_strtol_char[];
extern char g_trace_close[];
extern char g_fmt_strtol_ret[];
extern char g_fmt_strtol_val[];

// The converters use big-endian bytes. Six of them return a buffer of
// their own, which their next call overwrites. They are
// convert_dec_to_ieee_float, pack_bigint_to_float, encode_ieee_float
// and their _double forms.
//
// The decimal input is sign (+1 or -1) times d.dddd times 10^exp10.
// Supply exactly 17 ASCII digits starting with a nonzero digit.
#define SHCPREP_FP_DIGITS 17
#define SHCPREP_FP_SIGN_BIT 0x80
extern unsigned char g_fp_inf_f32[4];
extern unsigned char g_fp_inf_f64[8];
extern unsigned char g_fp_out_f32[4];
extern unsigned char g_fp_out_f64[8];

// Return the signed float in g_fp_out_f32, including the sign on
// zero and infinity. Before R31, exp10 above 38 gives infinity and
// SHCPREP_FP_OVERFLOW. Below -45 it gives zero and
// SHCPREP_FP_UNDERFLOW. Any other exponent goes through
// pack_bigint_to_float. Its encoder rounds the value and sets the
// error for a result out of range.
//
// From R31 on the infinity test uses the lower bound. An exponent
// below -45, or below -39 when denormals flush, gives infinity and
// SHCPREP_FP_OVERFLOW. Thus -1e-46f becomes negative infinity. The
// encoder handles the upper bound.
unsigned char *SHC_CDECL convert_dec_to_ieee_float(int sign,
                                                   char *digits,
                                                   int exp10);

// Return the eight bytes of the signed double in g_fp_out_f64. An
// exp10 above 308 gives infinity and SHCPREP_FP_OVERFLOW. An exp10
// below -324 gives zero and SHCPREP_FP_UNDERFLOW. From R31 on the
// latter cutoff is -309 when denormals flush, except on the SH2E and
// SH3E. Both results keep the sign. Any other exponent goes through
// pack_bigint_to_double. Its encoder rounds the value and sets the
// error for a result out of range.
unsigned char *SHC_CDECL convert_dec_to_ieee_double(int sign,
                                                    char *digits,
                                                    int exp10);

// A binary mantissa has its most significant bit first. Bit 0 has
// weight 2^exp2. A normalized mantissa has that bit set. A sticky
// bit records whether any bit at or below its weight was set.
#define SHCPREP_FP_HIGH_BIT 0x80

extern unsigned char g_fp_pack_f32[4];
extern unsigned char g_fp_pack_f64[8];

// Scale the nonzero 8-byte integer at accum by 10^exp10. Shift
// accum in place. Return four bytes with sign clear in
// g_fp_pack_f32. encode_ieee_float handles rounding and range.
unsigned char *SHC_CDECL pack_bigint_to_float(unsigned char *accum,
                                              int exp10);

// Scale the nonzero 8-byte integer at accum by 10^exp10. Shift
// accum in place. Return eight bytes with sign clear in
// g_fp_pack_f64. encode_ieee_double handles rounding and range.
unsigned char *SHC_CDECL pack_bigint_to_double(unsigned char *accum,
                                               int exp10);

extern unsigned char g_fp_enc_f32[4];
extern unsigned char g_fp_enc_f64[8];

// Encode the nonzero 4-byte mantissa at mant with exponent biased
// by 127. With a zero mantissa, the shift that sets its top bit never
// ends. The encoder reads the low 16 bits of exponent as a signed
// number and changes mant. Return four bytes in g_fp_enc_f32
// with the sign clear. Round to 24 bits, nearest even unless fpu_flags
// requests truncation. A denormal that rounds up to normal survives
// flushing. Overflow gives infinity and SHCPREP_FP_OVERFLOW. A zero
// result, including a flushed denormal, sets SHCPREP_FP_UNDERFLOW.
unsigned char *SHC_CDECL encode_ieee_float(short exponent, unsigned char *mant);

// Encode the nonzero 7-byte mantissa at mant with exponent biased
// by 1023. Bit 55 is sticky. The reading of exponent, the changes to
// mant and the range errors follow encode_ieee_float. Return eight bytes
// in g_fp_enc_f64 with the sign clear. Round to 53 bits. The SH3E
// and, from R31 on, the SH2E always round doubles to nearest even and
// keep denormals regardless of the two mode bits.
unsigned char *SHC_CDECL encode_ieee_double(short exponent,
                                            unsigned char *mant);

// Row 0 holds powers of ten and row 1 their reciprocals. Column i
// uses the decimal exponent 27 * 2^i. The binary exponent gives the
// weight of the high bit of the corresponding 8-byte mantissa.
extern short g_pow10_exp_table[2][8];
extern unsigned char g_pow10_mant_table[2][8][8];

// Compute 10^exp10 as a normalized 8-byte mantissa at mant and
// a binary exponent in *exp2. Only the low eight bits of the
// quotient abs(exp10) / 27 select table entries. Each multiplication
// rounds to 64 bits, nearest even. A negative exponent with nonzero
// remainder r uses 10^-27 times 10^(27-r) for the factor 10^-r.
void SHC_CDECL compute_pow10_binary(int exp10, short *exp2,
                                    unsigned char *mant);

// Row r is 5^r as an 8-byte big-endian integer. 5^27 is the last
// power of five that fits.
extern unsigned char g_pow5_table[28][8];

// For r from 0 through 27, write 10^r exactly as a normalized 8-byte
// mantissa at mant and a binary exponent in *exp2. The mantissa's top bit
// stands for 2^*exp2.
void SHC_CDECL get_small_pow10(int r, short *exp2,
                               unsigned char *mant);

// Copy 5^r, the odd part of 10^r, to the eight bytes at dst. The table
// covers r from 0 through 27.
void SHC_CDECL copy_pow5(int r, unsigned char *dst);

// Multiply the normalized numbers (*exp, mant) and (exp2, mant2).
// Each input uses eight mantissa bytes. Replace *exp and the nine
// bytes at mant with the normalized product, 66 bits and a sticky
// bit. The original debug trace prints nine bytes of each operand,
// even though the second input has only eight.
void SHC_CDECL fp_mul_norm(short *exp, unsigned char *mant,
                           short exp2, unsigned char *mant2);

// Divide (dividend_exp, dividend) by (*quotient_exp, quotient). Both
// mantissas start with eight normalized bytes. The result overwrites
// the divisor and needs nine bytes at quotient. The division produces
// 66 bits followed by a sticky bit for a nonzero remainder. If the
// dividend mantissa is smaller, normalization shifts that bit left too.
void SHC_CDECL fp_div_norm(short *quotient_exp,
                           unsigned char *quotient,
                           short dividend_exp,
                           unsigned char *dividend);

// Set bit bit_idx of the len bytes at buf when any bit after it is set.
// Bit 0 is the high bit of buf[0]. The operation never clears a bit.
void SHC_CDECL bigint_set_sticky_bit(unsigned char *buf, int len,
                                     int bit_idx);

// Round to nearest even, retaining bit_pos bits from the high end
// of buf. The next three bits must share a byte. Supply the OR of
// all remaining bits in the third. The discarded bits stay in buf.
// Return 1 if the carry cleared every retained bit, otherwise 0.
int SHC_CDECL bigint_round_even(unsigned char *buf, int bit_pos);

// Append digit, 0 through 9, to the decimal integer in the eight bytes
// at accum. idx is the number of digits already accumulated, 0 through
// 16. Start with zero. Only the low 2 + 2 * ((idx + 1) / 5) bytes take
// part in the multiplication by ten.
void SHC_CDECL bigint_mul10_add(unsigned char *accum, int digit,
                                int idx);

// Store the full product of the 8-byte integers a and b in the
// 16 bytes at out. The output must be separate from both inputs.
void SHC_CDECL bigint_mul8x8(const unsigned char *a,
                             const unsigned char *b,
                             unsigned char *out);

// Add src to dst in place, keeping the low len bytes.
void SHC_CDECL bigint_add(unsigned char *dst,
                          const unsigned char *src, int len);

#if SHC_RELEASE >= 5031
extern char g_trace_sub[];
extern char g_trace_a[];
extern char g_trace_byte[];
extern char g_trace_b[];
extern char g_trace_n[];
extern char g_trace_d99[];
extern char g_trace_zero_flag[];

// Subtract b from a in place, keeping the low len bytes. Return 0
// for equality, -1 for a borrow with mode zero and 1 otherwise. A
// nonzero g_debug_flags traces the operands, borrow and zero flag.
int SHC_CDECL bigint_sub(int mode, unsigned char *a,
                         const unsigned char *b, int len);
#else
// Subtract b from a in place, keeping the low 12 bytes. Return -1
// for a borrow, 0 for equality and 1 when a was greater.
int SHC_CDECL bigint_sub(unsigned char *a,
                         const unsigned char *b);
#endif

// Shift the len bytes at buf left one place. Return the bit lost
// from the high end as 0 or 1.
int SHC_CDECL bigint_shl1(unsigned char *buf, int len);

// Shift the len bytes at buf right one place. Return the bit lost
// from the low end.
int SHC_CDECL bigint_shr1(unsigned char *buf, int len);

#if SHC_RELEASE < 5031
// Shift 12 bytes left one place and return the high bit shifted out.
int SHC_CDECL bigint12_shl1(unsigned char *buf);

// Shift nine bytes left one place and return the high bit shifted out.
int SHC_CDECL bigint9_shl1(unsigned char *buf);

// Shift 16 bytes right one place and return the low bit shifted out.
int SHC_CDECL bigint16_shr1(unsigned char *buf);
#endif

// Shift the len bytes at buf left by 0 through 7 places. Return 1 if
// any bit shifted out was set, otherwise 0. A count of 8 leaves buf
// alone and returns 0. In R28 and from R04 on, the original leaves the
// result unspecified in that case. Callers discard it.
short SHC_CDECL bigint_shl_bits(unsigned char *buf, int len, short shift);

// Shift the len bytes at buf right by 1 through 7 places. Return 1 if
// any bit shifted out was set, otherwise 0. A count of 8 leaves buf
// alone and returns 0.
short SHC_CDECL bigint_shr_bits(unsigned char *buf, int len,
                                int shift);

// Fill len bytes at dst with the low byte of val. Return dst.
unsigned char *SHC_CDECL bigint_fill(unsigned char *dst, int val,
                                     unsigned int len);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(SHC_OFFSETOF(shc_cmn_info, cpu) == 0x18 &&
                      SHC_OFFSETOF(shc_cmn_info, fpu_flags) == 0x37 &&
                      SHC_OFFSETOF(shc_cmn_info, double_as_float) == 0x148 &&
                      SHC_OFFSETOF(shc_cmn_info, fpu_precision) == 0x157,
                  shcprep_fp_modes);
#endif

#endif // SHCPREP_FP_H
