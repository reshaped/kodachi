// A directive's operands: the readers of its fields (directive/fields.c),
// the rounding of an alignment (directive/sections.c, directive/location.c),
// and the values the first pass leaves for the second to evaluate
// (directive/values.c).
#ifndef ASMSH_FIELD_H
#define ASMSH_FIELD_H

#include "asmsh_expression.h"

// What a field's value is: a number, an address in a section, a symbol
// not yet defined, or an import. A floating constant is a single, a
// double, or FIELD_EXTENDED, three words, which no literal makes.
// FIELD_FAILED is a field whose error has been reported, and
// FIELD_MISSING an empty or unreadable one.
#define FIELD_IMPORTED 1
#define FIELD_UNDEFINED 2
#define FIELD_RELOCATABLE 4
#define FIELD_ABSOLUTE 8
#define FIELD_SINGLE 0x10
#define FIELD_DOUBLE 0x20
#define FIELD_EXTENDED 0x40
#define FIELD_FLOAT 0x70
#define FIELD_FAILED 0x100
#define FIELD_MISSING 0x200

// The field read last, where R26's originals read its part from memory at
// each use. VC4.0 at /O2 reads a global twice only if it is volatile.
#if SHC_VC4
#define FIELD_TEXT (*(char *volatile *)&g_field_text)
#define FIELD_LENGTH (*(volatile short *)&g_field_length)
#define FIELD_STATUS (*(volatile char *)&g_field_status)
#define FIELD_SEPARATOR (*(volatile char *)&g_field_separator)
#else
#define FIELD_TEXT g_field_text
#define FIELD_LENGTH g_field_length
#define FIELD_STATUS g_field_status
#define FIELD_SEPARATOR g_field_separator
#endif

// The letter a floating constant must have, where the originals reach it
// through the parser's block.
#if defined(_MSC_VER)
#define REQUIRED_SUFFIX g_entry_context.required_suffix
#else
#define REQUIRED_SUFFIX g_required_suffix
#endif

// Read the statement's next operand into g_field_text and its companions.
// With join set, the words that blanks divide are read as one field,
// blanks and all, and its trailing blanks are cut. An empty field at a
// line's end goes on to the '+' line that continues the statement. Without
// a further operand, g_field_status is READ_END.
void SHC_CDECL read_operand_field(int join);

// Check that nothing but a comment follows the field read last. Return 0,
// or 1 after reporting ASMSH_TOO_MANY_OPERANDS_OR_ILLEGAL_COMMENT at the
// field.
int SHC_CDECL check_field_end(void);

// Set *option to value if it is still 0. If it holds another value, report
// ASMSH_EXCLUSIVE_DIRECTIVES.
void SHC_CDECL set_exclusive_option(char *option, char value);

// Return how many of text's length bytes follow its '=' and the blanks
// around it, or 0 if anything but blanks comes before the '=' or nothing
// comes after it.
int SHC_CDECL assignment_length(const char *text, int length);

// Put the value of a parsed field in out, which holds three words, and
// return its FIELD_ class. status is its parse's. An EXPR_VALUE gives two
// words, and its flags give its class. A floating constant gives one, two or
// three. A status with a bit of STATUS_FAULTS returns FIELD_FAILED. So does
// any other kind of expression, an immediate among them, after reporting
// ASMSH_ILLEGAL_OPERAND_506 at detail. Both leave out as it was.
short SHC_CDECL extract_operand_value(short status,
                                      const asmsh_expression *expression,
                                      int *out,
                                      const char *detail);

// Read the next field as an integer expression in numbers of width bytes,
// set *out to it, and return its FIELD_ class. An empty or unreadable
// field reports ASMSH_SYNTAX_ERROR_IN_DIRECTIVE and returns FIELD_MISSING.
// An unreadable one also sets g_field_text to NULL and g_field_separator to
// 0, which ends a list. A field of .XDATA is read in fixed-point numbers.
// One that names an undefined symbol reports ASMSH_SYNTAX_ERROR_IN_DIRECTIVE
// and returns FIELD_FAILED. *out is left unset for that and for
// FIELD_MISSING.
short SHC_CDECL parse_integer_field(asmsh_expression **out,
                                    int width);

// Read the next field as parse_integer_field does. Return 1 for
// FIELD_MISSING, and else 0. A floating constant reports
// ASMSH_ILLEGAL_OPERAND_506. That and a failed field set *out to NULL.
int SHC_CDECL read_integer_field(asmsh_expression **out,
                                 int width);

// Read the next field, set *out to its expression and words to its value,
// and return its FIELD_ class. With integer set it is an expression.
// Otherwise it is one floating constant, whose precision is first made to
// agree with g_required_suffix. An empty or unreadable field is as
// parse_integer_field's.
short SHC_CDECL parse_value_field(asmsh_expression **out,
                                  int *words, int integer);

// Read the next field as a floating constant into words, which holds
// three. Return 1 for FIELD_MISSING, and else 0. A field that is no
// floating constant clears the words and reports
// ASMSH_ILLEGAL_OPERAND_506, unless it failed with a report already. H'
// may give the constant's bits.
int SHC_CDECL read_float_field(int *words);

// Read the next field as a number that scale must be able to multiply
// within 32 bits, into value. Return 0, SCALED_REFUSED after a report, or
// SCALED_MISSING for FIELD_MISSING. A floating constant reports
// ASMSH_ILLEGAL_OPERAND_506, and a value that isn't a plain number
// ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502. check_scaled_value reports the rest.
#define SCALED_REFUSED 1
#define SCALED_MISSING 2
int SHC_CDECL read_scaled_field(asmsh_field_result *value,
                                int scale, int allow_zero);

// Return 0 if value and value times scale each fit in 32 bits, signed or
// unsigned. Return 1 otherwise, after reporting
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_508 at detail. A value of 0 is refused
// unless allow_zero is 1.
int SHC_CDECL check_scaled_value(const asmsh_value *value,
                                 unsigned int scale,
                                 const char *detail,
                                 int allow_zero);

// Return 0 if value fits in 32 bits, signed or unsigned, and 1 if not. A
// negative value that fits has its high word cleared.
int SHC_CDECL normalize_word(asmsh_value *value);

// Read the next field as a string into g_packet: its bytes from the third
// byte on, and their count in the second. Set *length to the count. Return
// 0, STRING_EMPTY for the empty string "", or STRING_REFUSED for a field
// that is missing or no string. A missing field, empty or unreadable, leaves
// both unset and is as parse_integer_field's.
#define STRING_REFUSED 1
#define STRING_EMPTY 2
int SHC_CDECL read_string_field(int *length);

// Read the string at g_field_text into g_packet and *length, as
// read_string_field does: parts in quotes, where "" is one quote, and
// <expressions>, each one byte from 0 to 255, in any order. The string
// ends at a ',' or a ';' outside quotes, or at the line's end. Return 0,
// or 1 for a field that doesn't start as a string, or that ends after a
// quoted part with no byte read.
//
// A part that is neither, a quote left open and an empty <> report
// ASMSH_SYNTAX_ERROR_IN_DIRECTIVE. An expression that is no plain number
// reports ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502 or ASMSH_ILLEGAL_OPERAND_506,
// and one out of range ASMSH_ILLEGAL_VALUE_IN_OPERAND_508. Each gives the
// byte 0, and the read goes on. An expression ends at its first '>', so it
// can hold none. Nothing checks that the bytes fit g_packet, but no line is
// long enough to fill it.
int SHC_CDECL parse_string_field(int *length);

// Read an operand that is a value into its parts: *value its low word,
// and *id and *section its section's, if it is an address in one, or 0 and
// NULL. The section is that of g_address_symbol, or the current one for
// the location.
void SHC_CDECL read_operand_value(const asmsh_expression *operand,
                                  asmsh_value *value, short *id,
                                  asmsh_section **section);

// Set *code to the statement's size code, and *letter to its letter unless
// the statement names no size. g_suffix must be set.
void SHC_CDECL read_suffix(int *code, char *letter);

// Round the alignment at words, a value's high word and then its low, up
// to a power of two. A value that changes reports
// ASMSH_ILLEGAL_BOUNDARY_VALUE_510. 0 and a negative value become 1, and a
// value above 2^62 becomes 2^63.
void SHC_CDECL normalize_alignment(unsigned int *words);

// Move the location up to a multiple of alignment, which must not be 0.
void SHC_CDECL align_location(const asmsh_value *alignment);

// Write count 32-bit words to bytes, or read them from bytes, the high
// byte first.
void SHC_CDECL encode_words(const int *words,
                            unsigned char *bytes, int count);
void SHC_CDECL decode_words(const unsigned char *bytes,
                            unsigned int *words, int count);

// Queue expression's terms for the second pass: a TAG_VALUE packet with
// their count and the expression's width, then a TAG_VALUE_TERM packet for
// each. NULL queues a count of 0. Each packet's first byte is g_packet's as
// the caller left it, the directive's code, which the reader checks. A
// full queue reports ASMSH_MEMORY_OVERFLOW_902.
void SHC_CDECL emit_value_group(const asmsh_expression *expression);

// Read what emit_value_group queued into expression and the pool's first
// terms. Return 0, VALUES_ENDED at the TAG_VALUE_END packet, or VALUE_EMPTY
// for a value without terms. An end packet among the terms is read as a
// term.
#define VALUES_ENDED 1
#define VALUE_EMPTY 2
int SHC_CDECL read_value_group(asmsh_expression *expression);

// Read the queue's next packet into g_packet, its data over its tag and its
// length. Return 0 for data that starts with code, the directive's code,
// which a caller takes from the data it read before. Return 1 for a
// TAG_VALUE_END without data. Any other packet, and any tag outside
// TAG_DIRECTIVE to TAG_VALUE_END, reports ASMSH_MEMORY_OVERFLOW_902. At the
// queue's end g_packet is taken as it stands: the test for a failed read is
// for -1, which next_record never returns.
int SHC_CDECL read_value_packet(int code);

// Read the next queued value into the expression at *out, evaluate it, and
// set words, the high word and then the low, to its value. Return
// VALUES_ENDED at the TAG_VALUE_END packet, and else 0. A plain number sets
// the words and *out to NULL. For a width of 1 or 2, one that fits width
// bytes neither signed nor unsigned reports
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_835. A relocatable or imported value keeps
// *out, with kind EXPR_IMMEDIATE, and clears the words. A value without
// terms, or any other, sets *out to NULL and clears the words.
int SHC_CDECL evaluate_value_packet(asmsh_expression **out,
                                    int *words, int width);

// Return a new term outside the pool: the decimal constant 0, 4 bytes
// wide, with a next of SAVED_END. Return NULL if it can't be allocated.
asmsh_term *SHC_CDECL new_constant_term(void);

#endif // ASMSH_FIELD_H
