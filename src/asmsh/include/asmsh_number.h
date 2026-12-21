// Numbers: the 64-bit arithmetic of expressions (number/value.c), the
// literals' digits (number/literal.c), the fixed-point and floating-point
// literals (number/float.c), and the digit fields the listing and the
// options read and write (number/fields.c, number/radix.c).
#ifndef ASMSH_NUMBER_H
#define ASMSH_NUMBER_H

#include "asmsh_types.h"

// What the additions and subtractions return. ARITHMETIC_CARRY is a carry
// or a borrow out of the top bit, and ARITHMETIC_OVERFLOW a signed
// overflow. value_divide alone returns ARITHMETIC_DIVIDE_BY_ZERO.
#define ARITHMETIC_CARRY 1
#define ARITHMETIC_OVERFLOW 2
#define ARITHMETIC_DIVIDE_BY_ZERO 4

// What the literal parsers return besides 0. convert_literal passes the
// code to the expression's reader, which reports it.
#define LITERAL_INVALID 1
#define LITERAL_RANGE 2
#define LITERAL_EMPTY 3
#define LITERAL_UNDERFLOW 4
#define LITERAL_STRING_TOO_LONG 5
#define LITERAL_FIXED_OVERFLOW 6
#define LITERAL_DENORMAL 7
#define LITERAL_FLOAT_OVERFLOW 8

// An upper-case letter in lower case. Any other byte up to 'Z' moves by the
// same 32 and lands on no lower-case letter.
#define FOLD(c) ((c) > 'Z' ? (c) : (c) + ('a' - 'A'))

// A hex digit's value. A letter is read in either case.
#define HEX_VALUE(c)                                                           \
    (CTYPE_IS((int)(c), CTYPE_DIGIT)                                           \
         ? (c) - '0'                                                           \
         : ((c) < 'a' ? stock_tolower(c) : (c)) - ('a' - 10))

// Each of the four digit parsers reads the length digits at src, which
// carry no radix prefix, and sets *out to their value modulo 2^32. It
// returns LITERAL_RANGE when the value needs more than 32 bits, and else 0.
// A byte that is no digit of the radix returns LITERAL_INVALID with *out 0,
// even among digits too many. A length of 0 or less returns LITERAL_EMPTY
// with *out 0. Leading '0' bytes are skipped even past length, so a byte
// other than '0' must follow the digits.
//
// Of more than 32 digits, parse_binary reads only the last 32.
int SHC_CDECL parse_binary(const char *src, int length,
                           unsigned int *out);
int SHC_CDECL parse_octal(const char *src, int length,
                          unsigned int *out);

// parse_decimal takes values up to 4294967295, or up to 2147483648 where
// after_minus is nonzero, as it is for a literal after a unary minus.
int SHC_CDECL parse_decimal(const char *src, int length,
                            unsigned int *out, int after_minus);

// parse_hex reads the letters A to F in either case.
int SHC_CDECL parse_hex(const char *src, int length,
                        unsigned int *out);

// parse_decimal's two limits, as digits.
extern const char g_decimal_limit[], g_alt_decimal_limit[];

// Pack the character constant at src into *out, its first character in the
// highest byte used. length counts both quotes and must be at least 1. A
// doubled quote inside stands for one quote character. Text that doesn't
// start and end with a quote returns LITERAL_INVALID with *out 0. So does a
// lone quote inside, the fifth character included. Any other fifth
// character returns LITERAL_STRING_TOO_LONG with the first four packed.
// Otherwise the result is 0.
int SHC_CDECL pack_quoted(const char *src, int length,
                          unsigned int *out);

// Sign-extend the low width bytes of *value through both words, and return
// 0. A width of 8 leaves *value as it is. A width other than 1, 2, 4 or 8
// returns -1 with *value unchanged.
int SHC_CDECL value_sign_extend(asmsh_value *value, int width);

// Set *out to a + b, modulo 2^64. out may be a or b. The high word takes
// the low words' carry, then a's high word, each through add_word. Return
// ARITHMETIC_OVERFLOW when either add_word reports it, and else 0. Every
// signed overflow is reported, and so are some sums in range, as add_word
// says. The carry out of the top bit is not returned.
int SHC_CDECL value_add(const asmsh_value *a,
                        const asmsh_value *b, asmsh_value *out);

// Add addend to *word, one 16-bit half at a time. Return the statuses of
// the two additions to the high half, ORed: the carry in, then addend's
// high half. The low half's own status is dropped. A carry into a high half
// of 0x7fff overflows. With a negative addend, that reports
// ARITHMETIC_OVERFLOW for a sum in range.
int SHC_CDECL add_word(unsigned int *word, unsigned int addend);

// Add addend's low 16 bits to the 16-bit *half, whose upper bits it clears,
// and return the addition's status.
int SHC_CDECL add_half(unsigned int *half, unsigned int addend);

// The subtractions mirror the additions, with ARITHMETIC_CARRY for a
// borrow. value_subtract sets *out to a - b.
int SHC_CDECL value_subtract(const asmsh_value *a,
                             const asmsh_value *b,
                             asmsh_value *out);
int SHC_CDECL subtract_half(unsigned int *half,
                            unsigned int subtrahend);
int SHC_CDECL subtract_word(unsigned int *word,
                            unsigned int subtrahend);

// The 0 that value_negate subtracts from. In R26 it is the eight bytes
// from g_cross_limit's low word on.
extern const asmsh_value g_zero;

// Set *out to a * b, and return 0 or ARITHMETIC_OVERFLOW. Both operands
// with a nonzero high word overflow, as does a product with its top bit
// set, whichever its sign. An overflow leaves *out the low words' product,
// that product and one cross term, the magnitude, or 0, by the test that
// caught it. A product is otherwise taken modulo 2^64, so one of 2^64 or
// more returns 0: 2^48 times 2^16 gives 0. The test of multiply_words'
// overflow reads ARITHMETIC_CARRY, which multiply_words never returns. So
// where it zeroed the low words' product, *out lacks that product, and
// 0xb504f334 squared returns 0 with *out 0.
int SHC_CDECL value_multiply(const asmsh_value *a,
                             const asmsh_value *b,
                             asmsh_value *out);

// The most a cross product may be in value_multiply: 0xffff in the high
// word.
extern const asmsh_value g_cross_limit;

// Set *out to a / b, rounded toward zero, and return 0. A zero b returns
// ARITHMETIC_DIVIDE_BY_ZERO and leaves *out alone. -2^63 / -1 wraps: it
// returns 0 with *out -2^63. The division orders unsigned magnitudes by
// value_compare, which is signed. So *out is wrong for a b of -2^63, as 5 /
// -2^63 gives 1. It is wrong too where a is -2^63 and b's magnitude is over
// 2^62: dividing by 2^62 + 1 then gives 0.
int SHC_CDECL value_divide(const asmsh_value *a,
                           const asmsh_value *b,
                           asmsh_value *out);

// Set *out to a shifted left one bit, and return the bit shifted out.
int SHC_CDECL value_shift_left_one(const asmsh_value *a,
                                   asmsh_value *out);

// Return -1, 0 or 1 as a is below, equal to or above b, both signed.
int SHC_CDECL value_compare(const asmsh_value *a,
                            const asmsh_value *b);

// Set *out to -a. Return ARITHMETIC_OVERFLOW when a is -2^63, which negates
// to itself, and else 0.
int SHC_CDECL value_negate(const asmsh_value *a,
                           asmsh_value *out);

// Set *out to NOT a, or to a AND, OR or XOR b. Each returns 0.
int SHC_CDECL value_not(const asmsh_value *a, asmsh_value *out);
int SHC_CDECL value_and(const asmsh_value *a,
                        const asmsh_value *b, asmsh_value *out);
int SHC_CDECL value_or(const asmsh_value *a, const asmsh_value *b,
                       asmsh_value *out);
int SHC_CDECL value_xor(const asmsh_value *a,
                        const asmsh_value *b, asmsh_value *out);

// Set *out to value's low word, with its high word cleared. A width of 1
// or 2 keeps only that many low bytes. Return 1 when the low word doesn't
// fit those bytes as a signed number, and else 0. Only widths 1 and 2 are
// checked, and the high word never is.
int SHC_CDECL narrow_signed(const asmsh_value *value,
                            asmsh_value *out, int width);

// Set *out to the unsigned product of the two words, and return 0. out may
// overlap a or b. An addition of the partial products that passes 2^63 from
// below reports its overflow. The product is then discarded: *out is 0 and
// the return ARITHMETIC_OVERFLOW.
int SHC_CDECL multiply_words(const unsigned int *a,
                             const unsigned int *b,
                             asmsh_value *out);

// As narrow_signed, but a low word must fit unsigned. A width of 4 copies
// value whole and returns 0. With any other width, a low word of 2^31 or
// more returns 1, and *out keeps that low word whole.
int SHC_CDECL narrow_unsigned(const asmsh_value *value,
                              asmsh_value *out, int width);

// Set *out to a shifted right by b's low word, zero-filled, and return 0.
// The count must be 1 to 31: 0 would shift the high word left by 32.
// evaluate_operator, the one caller, passes 2.
int SHC_CDECL value_shift_right(const asmsh_value *a,
                                const asmsh_value *b,
                                asmsh_value *out);

// Set *out to a shifted left by b's low word, and return 0. The count must
// be 1 to 31. The bits carried into the high word are shifted as a signed
// number. So a low word with its top bit set fills the high word above them
// with ones. The result is right only where a is a sign-extended 32-bit
// value.
int SHC_CDECL value_shift_left(const asmsh_value *a,
                               const asmsh_value *b,
                               asmsh_value *out);

// The shifts of the operators '>>' and '<<', which work on the low word.
// value_asr shifts a's low word right by b's low word, copying its sign bit
// in, and keeps a's high word. A count outside 0 to 31 gives all zeros, or
// all ones when the low word is negative. value_asl shifts a's low word
// left, and fills the high word with the result's sign bit. A count outside
// 0 to 31 gives 0. Each returns 0.
int SHC_CDECL value_asr(const asmsh_value *a,
                        const asmsh_value *b, asmsh_value *out);
int SHC_CDECL value_asl(const asmsh_value *a,
                        const asmsh_value *b, asmsh_value *out);

// Read the length bytes at text as a fixed-point fraction, digits with at
// most one point, and set *out to it. The statement's size, g_suffix, picks
// the form: 15 fraction bits for .W, 31 for .L. *out is the magnitude, and
// the unary minus negates it later. A value of exactly 1 sets the largest
// number instead, or with negative set the smallest. Return 0. A value
// above 1 returns LITERAL_FIXED_OVERFLOW with *out as it was, and a byte
// that is neither a digit nor a point LITERAL_INVALID with *out 0. The 6th
// fraction digit of a .W, or the 11th of a .L, reports
// ASMSH_ILLEGAL_FIGURE_IN_OPERAND and ends the read there. g_suffix must be
// set.
int SHC_CDECL parse_fixed(const char *text, int length,
                          unsigned int *out, int negative);

// Multiply *v by 10 and return 0. The new high word is taken modulo 2^32.
// When it comes out below the old one, return 1 with *v unchanged. Other
// overflows wrap.
int SHC_CDECL unsigned_times_ten(asmsh_value *v);

// Add n to *v and return 0. A sum that needs more than 64 bits returns 1
// with *v unchanged.
int SHC_CDECL add_small(asmsh_value *v, unsigned int n);

// Return the fraction that *value is of 10^10, which it must be below, in
// the form the statement's size asks for: 31 bits for .L and 15 for .W.
// Each is rounded to even below its last bit, 3 bits below for .L and 1 for
// .W, and then cut. Any other size gives the fraction's first three bits
// alone. *value is left holding a remainder. g_suffix must be set.
unsigned int SHC_CDECL binary_fraction(asmsh_value *value);

// Return 1 when a is at least b, both unsigned, and 0 otherwise.
int SHC_CDECL unsigned_ge(const asmsh_value *a,
                          const asmsh_value *b);

// Compare *v with 10^10. Return 2 above, 1 equal and 0 below.
int SHC_CDECL compare_ten_billion(const asmsh_value *v);

// Subtract b from *a, modulo 2^64.
void SHC_CDECL subtract_unsigned(asmsh_value *a,
                                 const asmsh_value *b);

// Shift *v left one bit.
void SHC_CDECL double_unsigned(asmsh_value *v);

// A floating literal's digits as MANTISSA_WORDS words, the most significant
// first, with a binary exponent beside them. The value is the 96 bits times
// 2^(exponent - 95), so in a normalized mantissa the top bit of word 0 is
// worth 2^exponent. The arithmetic drops the bits below the low word. So a
// division by 10000 can differ from four divisions by 10.
#define MANTISSA_WORDS 3
typedef unsigned int asmsh_mantissa[MANTISSA_WORDS];

// The letter that starts a single's exponent and a double's, each followed
// by a blank, which lets a literal leave the letter out.
extern const char g_single_marker[], g_double_marker[];

// The bit that rounds a single and a double to nearest.
extern const asmsh_mantissa g_single_ulp, g_double_ulp;

// Pack the floating literal of length bytes at text into *out, as a single,
// or into out[0] and out[1] as a double, high word first. The literal is
// F', a sign, digits with a point, and an exponent after S for a single or
// D for a double. g_round_mode picks the rounding and g_denormal_mode
// whether a denormal is kept. Unset, SH3E and SH2E cut the value and flush
// denormals to zero, and the other CPUs round to nearest and keep them.
//
// Return 0. A value too large returns LITERAL_FLOAT_OVERFLOW with *out an
// infinity. A denormal that is kept returns LITERAL_DENORMAL, unless it
// rounds up to a normal number. One too small or flushed returns
// LITERAL_UNDERFLOW with *out a zero. A literal that scan_float refuses
// returns its LITERAL_INVALID or LITERAL_EMPTY with *out a zero. Each *out
// has the literal's sign. The rounding reads four bits below the last kept,
// so a value just above a tie can round as the tie.
int SHC_CDECL parse_single(const char *text, int length,
                           int *out);
int SHC_CDECL parse_double(const char *text, int length,
                           int *out);

// Read the floating literal of length bytes at text into mantissa and
// *binary_exponent, normalized, and *negative. marker gives the exponent's
// letter, taken in either case. Where a blank follows the letter in marker,
// the literal may leave it out, so F'1.5-3 is 1.5 times 10^-3. E is no
// exponent letter. Return 0. A literal with nothing after its prefix
// returns LITERAL_EMPTY, and a malformed one LITERAL_INVALID. The prefix
// is refused only when its F and its quote are both wrong. An exponent
// that leaves the mantissa's range returns LITERAL_RANGE or
// LITERAL_UNDERFLOW by its sign. So does a written exponent past 5206,
// whatever the digits. The scan reads the byte after the text.
int SHC_CDECL scan_float(const char *text, int length,
                         const char *marker,
                         asmsh_mantissa mantissa,
                         int *binary_exponent, int *negative);

// Multiply the value by 10, and return 1 when *exponent passes 32767, else
// 0.
int SHC_CDECL scale_ten(asmsh_mantissa mantissa, int *exponent);

// Multiply the value by 10000, and return 1 when *exponent passes 32767,
// else 0.
int SHC_CDECL scale_four_digits(asmsh_mantissa mantissa,
                                int *exponent);

// Add the digit to the value, and return 0. A digit far below the value's
// last bit is lost.
int SHC_CDECL accumulate_digit(asmsh_mantissa mantissa,
                               int *exponent, int digit);

// Add b to a and return the carry out of the top bit.
int SHC_CDECL add_mantissa(asmsh_mantissa a,
                           const asmsh_mantissa b);

// divide_ten divides the value by 10, and divide_four_digits by 10000.
// Each returns normalize_mantissa's result.
int SHC_CDECL divide_ten(asmsh_mantissa mantissa, int *exponent);
int SHC_CDECL divide_four_digits(asmsh_mantissa mantissa,
                                 int *exponent);

// Shift the mantissa right one bit, filling with zero, or left one bit,
// dropping the top bit.
void SHC_CDECL shift_mantissa_right(asmsh_mantissa mantissa);
void SHC_CDECL shift_mantissa_left(asmsh_mantissa mantissa);

// Move the leading one to the top bit of word 0 and take the shift from
// *exponent. If the first count words are zero, set *exponent to 0 instead.
// Return -1 once *exponent is below -32836, and else 0.
int SHC_CDECL normalize_mantissa(asmsh_mantissa mantissa,
                                 int *exponent, int count);

// Read the length hex digits at text as the bits of a double, and return
// 0: out[0] takes the high word and out[1] the low. Leading '0' bytes are
// skipped with no check against length. More than 16 digits return
// LITERAL_RANGE, with only the last 16 read. A byte that is no hex digit
// returns LITERAL_INVALID with both words 0.
int SHC_CDECL parse_hex_double(const char *text, int length,
                               unsigned int *out);

// The index of byte c in a table of every byte's entry. The originals index
// such a table with a signed char, so a byte from 0x80 up reads before it.
// The native build reads the byte's own entry.
#if defined(_MSC_VER)
#define BYTE_INDEX(c) ((int)(c))
#else
#define BYTE_INDEX(c) ((unsigned char)(c))
#endif

// The radixes that take each character as a digit: DIGIT_BINARY,
// DIGIT_OCTAL, DIGIT_DECIMAL and DIGIT_HEX. Only capital A to F count as
// hex digits.
#define DIGIT_BINARY 1
#define DIGIT_OCTAL 2
#define DIGIT_DECIMAL 4
#define DIGIT_HEX 8
extern signed char g_digit_flags[];

// Set *out to the value of text's digits in base 2, 8, 10 or 16, modulo
// 2^32. Nothing checks the digits. Each counts as its low four bits, and in
// read_hex any byte that is no decimal digit as 9 more. The text's length
// is taken as a signed short, so a text of 32768 bytes or more is
// misread.
void SHC_CDECL read_binary(const char *text, unsigned int *out);
void SHC_CDECL read_octal(const char *text, unsigned int *out);
void SHC_CDECL read_decimal(const char *text, unsigned int *out);
void SHC_CDECL read_hex(const char *text, unsigned int *out);

// Write value to out in decimal, with a terminator. Its top bit is a sign,
// so 0x80000000 gives -2147483648. out must hold 12 bytes.
void SHC_CDECL write_decimal(unsigned int value, char *out);

// Write the low width decimal digits of value at out, 10 at most, without a
// terminator. Leading zeros become blanks, but for the last digit.
void SHC_CDECL decimal_field(unsigned int value, int width,
                             char *out);

// Write the length bytes at src to out as two capital hex digits each,
// without a terminator.
void SHC_CDECL hex_bytes(const char *src, int length,
                         char *out);

// Write the low width hex digits of the value at words, 16 at most, to out
// in capitals, without a terminator. words[0] is the high word.
void SHC_CDECL hex_field(const int *words, int width,
                         char *out);

// Set *out to the value of the length decimal digits at text, and return 0.
// A length outside 1 to 9, or a byte that is no digit, returns 1 with *out
// as it was.
int SHC_CDECL parse_decimal_field(const char *text, int length,
                                  int *out);

#endif // ASMSH_NUMBER_H
