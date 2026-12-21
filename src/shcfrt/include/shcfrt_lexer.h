// Source file include stack, physical-to-logical line reader, trigraph and
// Shift-JIS / EUC-JP multibyte scanners, punctuator/number/literal tokenizers,
// and parser token lookahead ring.
#ifndef SHCFRT_LEXER_H
#define SHCFRT_LEXER_H

#include "shcfrt_sym.h"
#include "shcfrt_token.h"

// Logical line refill return codes stored in g_line_read_status.
#define SHCFRT_LINE_EOF (-1)
#define SHCFRT_LINE_TEXT 0
#define SHCFRT_LINE_DIRECTIVE 1

// Active scanner state codes in g_lex_mode. scan_string_lit_tok leaves
// g_lex_mode at SHCFRT_LEX_STRING when returning early under nonzero
// g_kw_suppress_flag, causing the next high byte outside a string to classify
// as whitespace rather than reporting 2404.
#define SHCFRT_LEX_NORMAL 0
#define SHCFRT_LEX_SPACE 1
#define SHCFRT_LEX_COMMENT 2
#define SHCFRT_LEX_STRING 3
#define SHCFRT_LEX_CHAR 4
#define SHCFRT_LEX_IDENT 5
#define SHCFRT_LEX_NUMBER 6
#define SHCFRT_LEX_PUNCTUATOR 7
#define SHCFRT_LEX_HEADER_NAME 8

// Numeric radix and floating-point component flags in g_num_kind and
// g_float_flags, plus g_fp_err_code sentinels from parse_int_str.
#define SHCFRT_NUM_DECIMAL 1
#define SHCFRT_NUM_OCTAL 2
#define SHCFRT_NUM_HEX 3
#define SHCFRT_NUM_FLOAT 4

#define SHCFRT_FLOAT_POINT 0x01
#define SHCFRT_FLOAT_EXPONENT 0x02
#define SHCFRT_FLOAT_EXP_SIGN 0x04

#define SHCFRT_INT_ERR_RANGE 0x44c
#define SHCFRT_INT_ERR_BAD_BASE 0x4b0

// #include header delimiter forms stored in g_inc_hdr_kind (negated when the
// closing '"' or '>' was missing on the line).
#define SHCFRT_HDR_NONE 0
#define SHCFRT_HDR_QUOTED 1
#define SHCFRT_HDR_ANGLED 2
#define SHCFRT_HDR_EOF 3

// Maximum identifier length retained by scan_ident before warning 1008, and
// the 16-bit line number saturation ceiling used from R26 on.
#define SHCFRT_IDENT_MAX 250
#define SHCFRT_LINE_NO_MAX 0xffff

// Test whether scan pointer p lies inside g_input_line_buf (as opposed to a
// macro-expansion buffer). Native builds compare unsigned integer addresses to
// avoid undefined cross-object pointer relational comparisons.
#if defined(_MSC_VER)
#define SHCFRT_IN_INPUT_LINE(p)                                                \
    ((p) >= g_input_line_buf && (p) < g_input_line_buf + SHCFRT_LINE_SIZE)
#else
#define SHCFRT_IN_INPUT_LINE(p)                                                \
    ((size_t)(p) - (size_t)g_input_line_buf < (size_t)SHCFRT_LINE_SIZE)
#endif

// Punctuator, character-dispatch, ctype, trigraph, and keyword initialization
// tables. From R04 on, the trailing all-zero punctuator row stands apart in
// g_empty_op.
#if SHC_RELEASE >= 5104
extern shcfrt_op_desc g_op_table[SHCFRT_OP_COUNT];
extern shcfrt_op_desc g_empty_op;
#define SHCFRT_EMPTY_OPERATOR (&g_empty_op)
#else
extern shcfrt_op_desc g_op_table[SHCFRT_OP_COUNT + 1];
#define SHCFRT_EMPTY_OPERATOR (&g_op_table[SHCFRT_OP_COUNT])
#endif
extern shcfrt_char_entry g_char_table[128];
extern unsigned char g_ctype_table[256];
extern shcfrt_trigraph g_trigraph_table[10];
extern shcfrt_keyword_init g_kw_init_table[SHCFRT_KEYWORD_COUNT];

// Parser current/previous token ring and active scanner token pointers.
extern shcfrt_token *g_cur_tok;
extern shcfrt_token *g_peek_tok;
extern shcfrt_token *g_scan_tok;
extern shcfrt_token *g_macro_tok;
extern shcfrt_token g_tok_buf_0;
extern shcfrt_token g_tok_buf_1;
extern shcfrt_token g_saved_tok;
extern shcfrt_token g_macro_tok_storage;
extern unsigned char g_has_saved_tok;
extern unsigned char g_unget_tok_flag;

// Source file stack, closed-ancestor reopen stack, and logical line buffers.
extern shcfrt_file_context g_root_file_ctx[SHCFRT_INCLUDE_STACK_SIZE];
extern shcfrt_file_context *g_cur_file_ctx;
extern shcfrt_file_context *g_file_stack_base;
extern shcfrt_reopen_entry g_reopen_stack[SHCFRT_REOPEN_STACK_SIZE];
extern shcfrt_reopen_entry *g_reopen_stack_base;
extern shcfrt_reopen_entry *g_cur_reopen;
extern int g_reopen_flag;
extern short g_include_depth;
// While g_include_depth is from SHCFRT_SAVED_DEPTH_FIRST to
// SHCFRT_SAVED_DEPTH_LAST, open_include_file saves the includer's stream,
// record and offset in g_reopen_stack.
#define SHCFRT_SAVED_DEPTH_FIRST 2
#define SHCFRT_SAVED_DEPTH_LAST 26
// While it is from SHCFRT_CLOSING_DEPTH_FIRST to SHCFRT_CLOSING_DEPTH_LAST,
// open_include_file also closes the stream saved four levels below. The
// included file's end reopens that stream at its offset.
#define SHCFRT_CLOSING_DEPTH_FIRST SHCFRT_REOPEN_DEPTH
#define SHCFRT_CLOSING_DEPTH_SECOND (SHCFRT_REOPEN_DEPTH + 1)
#define SHCFRT_CLOSING_DEPTH_LAST (SHCFRT_MAX_INCLUDE_DEPTH - 1)

extern char g_input_line_buf[0x8004];
extern char *g_line_ptr;
extern char *g_cur_line_buf;
extern char *g_lex_ptr;
extern char g_tok_buf[0x10004];
extern char *g_tok_buf_ptr;
extern shcfrt_line_node g_line_node_head;
extern shcfrt_line_node *g_line_map_cur;
extern int g_total_lines_read;
extern int g_line_read_status;
extern signed char g_eof_flag;
extern shc_cmn_sized_str *g_preinc_cur;
extern unsigned char g_preinc_first_flag;

// Scanner mode flags, token location latches, and literal/header scratch
// state.
extern int g_tok_file_id;
extern int g_tok_line_no;
extern int g_tok_list_no;
extern signed char g_cur_char_class;
extern unsigned char g_lex_mode;
extern unsigned char g_scan_sub_mode;
extern signed char g_scan_macro_mode;
extern unsigned char g_kw_suppress_flag;
extern unsigned char g_in_macro_expansion;
extern unsigned char g_rescan_flag;
extern unsigned char g_macro_origin_flag;
extern int g_comment_depth;
extern char *g_char_esc_dst;
// g_scan_sub_mode while scan_token reads a buffer.
#define SHCFRT_SCAN_SUBTOKEN 1
// The comment depth that reports SHCFRT_MSG_COMMENT_DEPTH, where
// g_comment_depth stops counting.
#define SHCFRT_COMMENT_OVERFLOW 256

extern char g_ident_buf[260];
extern short g_ident_len;
extern char *g_num_start;
extern char *g_num_end;
extern unsigned char g_num_kind;
extern unsigned char g_float_flags;
extern int g_fp_err_code;

extern char *g_str_lit_buf;
extern char *g_str_lit_ptr;
#if SHC_RELEASE >= 5101
extern int g_str_lit_len;
#else
extern short g_str_lit_len;
#endif
extern short g_str_len_word;
extern short g_str_file_no;
extern unsigned short g_str_line_no;
extern int g_str_col_no;

extern char *g_inc_hdr_start;
extern char *g_inc_hdr_end;
extern short g_inc_hdr_kind;

// Advance the parser token stream by swapping g_cur_tok and g_peek_tok and
// scanning the next expanded token unless g_unget_tok_flag is set. Prints the
// token when SHCFRT_DBG_TOKENS is set in g_debug_flags.
void SHC_CDECL next_parser_tok(void);

// Step the parser token stream back by one token so the next next_parser_tok
// restores g_peek_tok as g_cur_tok without rescanning.
void SHC_CDECL unget_parser_tok(void);

// Read the next token into g_cur_tok, after macro expansion. A token held in
// g_saved_tok comes first. A run of string literals joins into one token, and
// the token that ends the run waits in g_saved_tok. Once g_eof_flag is set,
// each call gives a token whose eof_flag is -1. From R03 on, the Windows
// builds move a string literal's text to a buffer of its exact length. A
// failed allocation there reports SHC_MSG_MEMORY_OVERFLOW and ends the run.
void SHC_CDECL get_next_token(void);

// Scan the next token into g_cur_tok. A macro's name is copied to g_macro_tok
// and expanded. When expand_macro_token returns 0, g_macro_tok holds the
// token to give. Otherwise the scan goes on.
void SHC_CDECL fetch_and_expand_token(void);

// Scan the next token at g_line_ptr into g_cur_tok, and move g_line_ptr past
// it. White space, comments and bytes that start no token are skipped. A
// token other than a name or a string literal takes its spelling as its text.
// At the end of input, eof_flag is -1.
void SHC_CDECL scan_next_raw_token(void);

// Scan one token at pos into tok, for the preprocessor, and return the
// position after it. A nonzero mode leaves macros out of the lookup. A
// kw_suppress of 1 silences the number, character, string and identifier
// scanners. It also skips building a string or a new name's copy, and gives
// a directive's name its codes.
//
// White space or a comment is a SHCFRT_SPACE token, and a newline a
// SHCFRT_NEWLINE token. A comment still open at the end of input makes a
// SHCFRT_COMMENT_EOF token. A token with no text of its own takes its
// spelling at pos. A byte of any other class reports message 4150 and ends
// the run.
char *SHC_CDECL scan_token(char *pos, shcfrt_token *tok,
                           unsigned char mode,
                           unsigned char kw_suppress);

// Find the header name of an #include at pos. White space and comments
// before it are skipped, and from R01 on a // comment ends the search.
// g_inc_hdr_start points at the first byte after them. When that byte opens a
// name, g_inc_hdr_end points at the closing delimiter or at the line's end.
// Otherwise g_inc_hdr_end equals g_inc_hdr_start. g_inc_hdr_kind says what
// was found.
//
// A name that validate_basename_chars rejects goes to
// check_mb_or_invalid_char, which reports and blanks its bad byte. In R10,
// R26 and R28 that byte is the closing delimiter.
void SHC_CDECL scan_include_header_name(char *pos);

// Skip the comment at g_lex_ptr, and leave g_lex_ptr past its closer. A //
// comment leaves it on the newline that ends it. Return -1 if the input ends
// first, else 0. From R01 on, g_lex_ptr starts on the comment's first slash.
// Earlier releases start past the opener, and know no // comment.
//
// With nested_comments set, comments nest up to SHCFRT_COMMENT_OVERFLOW - 1
// levels deep, and the opener past that reports SHCFRT_MSG_COMMENT_DEPTH.
// Without it, an opener inside a comment reports
// SHCFRT_MSG_COMMENT_DELIMITER. So does an opener or a closer inside a //
// comment. A comment still open at the end of an #include file runs on into
// the file that included it. Only the end of the main file reports
// SHCFRT_MSG_UNCLOSED_COMMENT.
int SHC_CDECL skip_comment_body(void);

// Skip the white space at g_lex_ptr. Return -1 if the input ends first, else
// 0. Under scan_token, a newline stops the skip. Elsewhere refill_src_line
// reads on past it, and processes any directive line on the way.
int SHC_CDECL skip_whitespace(void);

// Scan the number at g_lex_ptr into g_scan_tok, as a SHCFRT_FLOAT or
// SHCFRT_INTEGER constant. A floating constant's value comes from
// parse_float_literal, and its suffix makes it a float, double or long
// double. An integer's value comes from parse_int_str. Its suffixes and its
// top bit make it an int, unsigned int, long or unsigned long.
//
// An integer with a leading 0 ends before its first 8 or 9, unless a point or
// an exponent makes it floating. So 089 scans as 0 and then 89, and 089.5 as
// one floating constant. A bare 0x ends before its x.
//
// A floating constant too large reports message 1012, and one too small
// message 1015. One with too many digits reports SHCFRT_MSG_FLOAT_DIGITS. An
// integer too large for 32 bits reports SHCFRT_MSG_INTEGER_OVERFLOW. A
// g_kw_suppress_flag of 1 silences them all.
void SHC_CDECL scan_number(void);

// Scan the fraction and exponent that may follow a number's digits, and set
// g_float_flags. A point or exponent digits make the number SHCFRT_NUM_FLOAT,
// and g_num_end then marks their end. An e with no digits after it, or after
// its sign, is left unscanned.
void SHC_CDECL scan_float_part(void);

// Scan the character constant at g_lex_ptr into g_scan_tok, as a SHCFRT_CHAR
// constant of type int. Up to four characters pack into int_val, the last in
// the lowest byte, and the value is sign-extended from the first character's
// byte. An empty constant reports SHCFRT_MSG_EMPTY_CHAR_CONST, and one of
// several characters SHCFRT_MSG_MULTICHAR_CONST. More than four characters
// report SHCFRT_MSG_CHAR_CONST_TOO_LONG, and a missing closing quote
// SHCFRT_MSG_UNCLOSED_CHAR_CONST. A g_kw_suppress_flag of 1 silences them.
void SHC_CDECL scan_char_lit(void);

// Scan the identifier at g_lex_ptr into g_ident_buf and g_ident_len. NULs pad
// g_ident_buf to a multiple of 4 bytes, none when g_ident_len already is one.
// An identifier longer than SHCFRT_IDENT_MAX keeps its first SHCFRT_IDENT_MAX
// characters, and reports SHCFRT_MSG_IDENTIFIER_TRUNCATED unless
// g_kw_suppress_flag is 1.
void SHC_CDECL scan_ident(void);

// Resolve the identifier scan_ident left in g_ident_buf into g_scan_tok, and
// leave its binding in g_last_sym. A macro's name becomes a
// SHCFRT_MACRO_NAME token, unless g_scan_macro_mode leaves macros out. A
// built-in NaN or infinity becomes a floating constant.
//
// A C keyword takes its codes from its binding. Any other keyword does the
// same under scan_token with g_kw_suppress_flag set. In that mode, a
// directive's name also sets op_sub and dir_code, and defined sets op_sub.
// Both kinds of keyword have g_ident_buf as their text until the next
// identifier. Elsewhere, a keyword that is no C keyword, such as include, is
// looked up again among the declarations.
//
// Any other identifier is a SHCFRT_NAME token whose text is its
// declaration's spelling. For a name without one, the Windows builds copy it,
// NUL-padded to a multiple of 4 bytes. The native build copies only a
// spelling that has no hash bucket, and otherwise borrows the bucket's. A
// g_kw_suppress_flag of 1 leaves the text null instead. A failed copy reports
// SHC_MSG_MEMORY_OVERFLOW and ends the run.
void SHC_CDECL resolve_ident_tok(void);

// Scan the string literal at g_lex_ptr into g_scan_tok, as a SHCFRT_STRING
// token. While g_macro_origin_flag is set, the literal joins the pending one,
// over its NUL. Otherwise it starts a new buffer and sets the flag. Its file,
// line and listing line go to g_str_file_no, g_str_line_no and g_str_col_no.
//
// Escapes are decoded, and multibyte characters copied whole. The token's len
// counts the bytes and one NUL, and NULs pad the text to a multiple of 4
// bytes. Text past SHCFRT_STRING_MAX bytes, the pending literal's included,
// reports message 3009 and ends the run. So does a failed allocation, with
// SHC_MSG_MEMORY_OVERFLOW. A missing closing quote reports
// SHCFRT_MSG_UNCLOSED_STRING. With g_kw_suppress_flag at 1, the literal is
// only skipped. g_scan_tok is then left alone, and g_lex_mode stays
// SHCFRT_LEX_STRING.
void SHC_CDECL scan_string_lit_tok(void);

// Scan a character constant as scan_char_lit does. Nothing calls this copy.
void SHC_CDECL scan_char_lit_tok(void);

// Scan the punctuator at g_lex_ptr into g_scan_tok. A byte that starts no
// punctuator is skipped, and sets g_rescan_flag instead.
void SHC_CDECL scan_punctuator(void);

// Each scanner below starts on the character g_char_table hands it. It
// consumes the punctuator that starts there and returns that punctuator's
// descriptor. scan_op_invalid consumes one byte, which starts no punctuator,
// reports it as SHCFRT_MSG_STRAY_PUNCTUATOR, sets g_rescan_flag and returns
// SHCFRT_EMPTY_OPERATOR. While g_scan_sub_mode is SHCFRT_SCAN_SUBTOKEN,
// scan_op_hash consumes # or ## and sets op_sub to tell them apart. It
// returns SHCFRT_EMPTY_OPERATOR for both. Otherwise it treats # as
// scan_op_invalid treats its byte.
shcfrt_op_desc *SHC_CDECL scan_op_pipe(void);
shcfrt_op_desc *SHC_CDECL scan_op_gt(void);
shcfrt_op_desc *SHC_CDECL scan_op_lt(void);
shcfrt_op_desc *SHC_CDECL scan_op_slash(void);
shcfrt_op_desc *SHC_CDECL scan_op_minus(void);
shcfrt_op_desc *SHC_CDECL scan_op_dot(void);
shcfrt_op_desc *SHC_CDECL scan_op_multiply(void);
shcfrt_op_desc *SHC_CDECL scan_op_amp(void);
shcfrt_op_desc *SHC_CDECL scan_op_caret(void);
shcfrt_op_desc *SHC_CDECL scan_op_modulo(void);
shcfrt_op_desc *SHC_CDECL scan_op_equals(void);
shcfrt_op_desc *SHC_CDECL scan_op_plus(void);
shcfrt_op_desc *SHC_CDECL scan_op_exclamation(void);
shcfrt_op_desc *SHC_CDECL scan_op_hash(void);
shcfrt_op_desc *SHC_CDECL scan_op_invalid(void);

// Return the class of the byte at g_lex_ptr, from g_char_table: a
// SHCFRT_CHAR_* class, or 0 for a byte past 0x7f or one the table leaves out.
// From R03 on, $ is a letter while handle_pragma_section scans a section
// name.
int SHC_CDECL classify_cur_char(void);

// Write the byte at src as two uppercase hex digits to dst[0] and dst[1]. No
// NUL follows them.
void SHC_CDECL format_byte_hex(const char *src, char *dst);

// Decode the escape sequence whose backslash precedes g_lex_ptr, and leave
// g_lex_ptr on its last character. Return 0. The value goes to
// *g_char_esc_dst in a character constant, and to *g_str_lit_ptr otherwise.
// An unknown escape reports SHCFRT_MSG_UNKNOWN_ESCAPE and stores its
// character as written. A value above 0xff reports
// SHCFRT_MSG_ESCAPE_VALUE_OVERFLOW and stores its low byte.
int SHC_CDECL parse_escape_seq(void);

// Read up to three hex digits at g_lex_ptr and return their value. g_lex_ptr
// is left after the last digit. A value above 0xff reports
// SHCFRT_MSG_ESCAPE_VALUE_OVERFLOW. parse_octal_escape does the same for up
// to three octal digits.
int SHC_CDECL parse_hex_escape(void);
int SHC_CDECL parse_octal_escape(void);

// Report message 2014 at file_id and line_no if any conditional is still
// open. term_frontend passes the last input position, any #line included.
void SHC_CDECL report_open_conditional(int file_id, int line_no);

// Parse the integer at str in base, after any white space and a sign, and
// return its value. Base 0 takes 16 after 0x or 0X, 8 after another leading
// 0, and 10 otherwise. Base 16 skips a leading 0x or 0X. A u, l, ul or lu
// suffix is read past, in either case. *end_out gets the first byte not
// read, unless end_out is null.
//
// A base outside 2 to 36 sets g_fp_err_code to SHCFRT_INT_ERR_BAD_BASE, and
// no digit is read. Without a minus sign, a value past 32 bits sets
// SHCFRT_INT_ERR_RANGE and returns its low 32 bits. After a minus sign,
// SHCFRT_INT_ERR_RANGE returns 0x80000000. That test takes 2^32 as its bound,
// computed in 32 bits. So -4294967296 passes it, wraps to 0 and returns 0,
// and -10 sets SHCFRT_INT_ERR_RANGE. With any bit of g_debug_flags' low byte
// set, it prints the text to its newline, then the result.
int SHC_CDECL parse_int_str(const char *str, char **end_out,
                            int base);

// Return nonzero if ch leads a multibyte character in the request's input
// encoding: 0x80 for any byte with its high bit set under Shift JIS, and 1
// for one under EUC-JP. Under Shift JIS that takes in the half-width kana
// from 0xa0 to 0xdf, which get_mb_char_bytes counts as one byte.
int SHC_CDECL is_mb_lead_char(char ch);

// Return the bytes of the character that ch_arg's low byte leads: 1 for a
// byte below 0x80, and for a Shift JIS half-width kana from 0xa0 to 0xdf. An
// EUC-JP 0x8f lead takes 3, and any other lead 2.
int SHC_CDECL get_mb_char_bytes(int ch_arg);

// Return the listing columns, 1 or 2, of the multibyte character at p. A
// half-width kana takes 1, whether one Shift JIS byte or two EUC-JP bytes.
// Under Shift JIS, a 0x85 lead with a trail from 0x40 to 0xfc takes 1, and
// so does a 0x86 lead with one from 0x40 to 0x9e. Any other character takes
// 2, as an ASCII byte would. The listing passes only a lead byte.
int SHC_CDECL get_mb_char_columns(const char *p);

// Copy the character at g_lex_ptr, as many bytes as get_mb_char_bytes gives,
// to dst. g_lex_ptr stays where it is. copy_mb_char_tok does the same, and
// nothing calls it.
void SHC_CDECL copy_mb_char_esc(char *dst);
void SHC_CDECL copy_mb_char_tok(char *dst);

// Classify the byte at g_lex_ptr that classify_cur_char put in class 0, and
// set g_cur_char_class. Each report is SHCFRT_MSG_INVALID_CHARACTER, with the
// byte at g_lex_ptr in hex.
//
// In a comment, a string or a header name, a multibyte character is
// SHCFRT_CHAR_SPACE. Under EUC-JP, one whose trail byte lacks its high bit
// also reports, and its bytes before that trail become spaces. Outside those
// modes, the hide marker at g_lex_ptr is SHCFRT_CHAR_HIDE_MARKER while
// g_hide_marker_cnt is nonzero, and the count drops by one. Any other byte
// reports, becomes a space and is SHCFRT_CHAR_SPACE. If its high bit is set,
// the high-bit bytes after it become spaces too, and under Shift JIS each
// lead byte's trail as well. Only the first byte gets a report, and g_lex_ptr
// is left on the last space.
void SHC_CDECL check_mb_or_invalid_char(void);

// Convert the len bytes of Shift JIS at src to EUC-JP at dst, and return the
// bytes written. A character that classify_sjis_char rejects becomes one
// space, and SHCFRT_MSG_INVALID_MULTIBYTE reports its bytes in hex at file_no
// and line_no.
int SHC_CDECL convert_sjis_to_euc(unsigned char *dst,
                                  unsigned char *src, int len,
                                  int file_no, int line_no);

// Read the next logical line, and skip the blanks and comments that open it.
// Return SHCFRT_LINE_DIRECTIVE for a directive, with g_lex_ptr after its #.
// Return SHCFRT_LINE_TEXT for any other line, with g_lex_ptr at its first
// token, and SHCFRT_LINE_EOF at the end of input. In SHCFRT_LEX_COMMENT mode,
// the line's opening is not skipped. In the main file, a call first returns
// SHCFRT_LINE_DIRECTIVE for each -preinclude file's #include line. While
// inline assembly is captured from the line that opened it, no line is read,
// and the skip starts at g_lex_ptr.
int SHC_CDECL refill_input_line(void);

#if SHC_RELEASE >= 5101
// Append g_input_line_buf to the assembly output. Before the block's first
// line, it writes g_asmb_tail's file, line and listing numbers, two bytes
// each. It then reserves four bytes at g_asmb_size_pos for the block's
// length, which g_asmb_body_len counts.
void SHC_CDECL write_asm_source_line(void);

// Do as write_asm_source_line does, for a line of inline assembly, whose
// numbers come from g_cur_inlasm. The first g_inlasm_skip_cnt bytes go out as
// spaces, and the count then clears, as does in_first_line.
void SHC_CDECL write_inlasm_source_line(void);
#endif

// Write the next -preinclude file's #include "name" line, with its newline
// and a NUL, to g_input_line_buf. Return the line's length, its newline
// counted. The first call takes g_preinc_cur as the driver set it, and each
// later call advances it first. Once the list is done, return 0 and leave the
// buffer as it was.
int SHC_CDECL format_preinclude_line(void);

// Read the next logical line into g_input_line_buf. Return 0, or -1 at the
// end of the main file. A physical line that ends in a backslash and newline
// splices onto the next, unless check_sjis_line_splice finds the backslash a
// Shift JIS trail byte. Each physical line gets a line map entry, has its
// trigraphs replaced before the splice, and goes to -show=source's listing.
//
// The end of an include file resumes the includer. Back in the main file,
// the line read can instead be the next -preinclude file's #include line, and
// g_preinc_cur then points to that file. At the end of the main file
// g_eof_flag is 1, and the buffer's first byte is a newline. Either way
// g_lex_ptr, g_line_ptr and g_cur_line_buf go to the buffer's start, and
// g_tok_buf_ptr to g_tok_buf.
//
// A failed read reports message 3020, a line too long
// SHCFRT_MSG_LINE_TOO_LONG, and a failed line map allocation
// SHC_MSG_MEMORY_OVERFLOW. In R10, a line past SHCFRT_LINE_NO_MAX reports
// SHCFRT_MSG_LINE_NUMBER_OVERFLOW. Each of these ends the run. A splice still
// open at the end of input reports message 2407.
int SHC_CDECL read_logical_line(void);

// Classify the byte at g_lex_ptr into g_cur_char_class, and pass a byte of
// class 0 to check_mb_or_invalid_char. Return SHCFRT_LINE_EOF at the end of
// input, else SHCFRT_LINE_TEXT.
//
// A newline in a comment moves the scan to the next line that isn't empty.
// So does a newline in white space, unless g_scan_sub_mode is
// SHCFRT_SCAN_SUBTOKEN. Under -show=expansion, each line left behind is
// listed, except during a macro expansion. A directive line met in white
// space is processed, and the scan resumes at g_line_ptr. g_scan_tok and
// g_lex_mode survive the directive.
int SHC_CDECL refill_src_line(void);

// Replace each trigraph in the first len bytes of buf with its character.
// Return the new length. Each replacement moves the bytes after its trigraph
// two places left, through buf[len]. So buf[len] must be readable.
// g_trigraph_table ends at the entry whose trig is ' '.
int SHC_CDECL replace_trigraphs_short(char *buf, int len);

// Return 1 if name[0..len) is the name of a _builtin_ function, else 0. A
// null name or a len below 1 returns 0.
short SHC_CDECL is_reserved_keyword(char *name, int len);

// Open path, push it on the include stack, and read its first line. name_len
// is the length its file tag records. A first line that is a directive runs
// at once. Return 1 if path can't be opened, with nothing pushed. Otherwise
// return SHCFRT_LINE_TEXT for a line to scan, or SHCFRT_LINE_EOF at the end
// of input. From R31 on, append_include_log records each file past the main
// one while the request's dwi_enabled is set. A failed close of an ancestor's
// stream reports SHCFRT_MSG_SOURCE_CLOSE_FAILED and ends the run.
int SHC_CDECL open_include_file(char *path, int name_len);

// Return the file tag named name[0..len), appending one to the request's
// file_tags if none is. A new tag's number is one past the last tag's, or 1
// for the first. Its text holds the name and NULs up to the next multiple of
// 4 above len. A failed allocation reports SHC_MSG_MEMORY_OVERFLOW and ends
// the run.
shc_cmn_file_tag *SHC_CDECL intern_file_name(const char *name,
                                             int len);

// Open the request's source file as the main file, and read its first line.
// Return 1 if it can't be opened, or else open_include_file's status.
short SHC_CDECL init_source_file(void);

// Push name, len bytes long, as the current file, read from fp. Its line
// number starts at 0. Its listing number goes on from the includer's, or
// starts at 0 for the main file. A push past SHCFRT_MAX_INCLUDE_DEPTH files
// reports SHCFRT_MSG_INCLUDE_DEPTH and ends the run.
void SHC_CDECL push_file_ctx(const char *name, int len,
                             shc_file *fp);

// Resume the includer at its own source line and the included file's
// listing number. The final pop leaves g_cur_file_ctx at the main file's
// slot, so term_frontend can still report its last position.
void SHC_CDECL pop_file_ctx(void);

// Close the current file and pop it. While the includer's depth runs from
// SHCFRT_SAVED_DEPTH_FIRST to SHCFRT_SAVED_DEPTH_LAST, its stream comes back
// from g_reopen_stack. While it runs from SHCFRT_CLOSING_DEPTH_FIRST to
// SHCFRT_CLOSING_DEPTH_LAST, the ancestor that open_include_file closed
// reopens at its saved position. A failed close reports
// SHCFRT_MSG_SOURCE_CLOSE_FAILED, and a failed reopen message 4152. Either
// ends the run.
void SHC_CDECL pop_and_close_file(void);

// Return 1 if the backslash before g_input_line_buf's newline splices the
// line, and 0 if that byte is a Shift JIS trail byte. Outside Shift JIS the
// result is 1.
unsigned char SHC_CDECL check_sjis_line_splice(void);

// Free node and the line map entries after it. The current file takes the
// line and listing numbers of the entry at the list's end, and the next read
// counts on from them.
void SHC_CDECL free_line_nodes(shcfrt_line_node *node);

// Free node and the nodes after it. Only its own recursion calls it.
void SHC_CDECL free_list_recursive(shcfrt_line_node *node);

// Return the source line, or the listing line, of the last line map entry
// that starts at or before p, or the head's if none does.
unsigned short SHC_CDECL get_src_line_num(const char *p);
int SHC_CDECL get_list_line_num(const char *pos);

#if !defined(_MSC_VER)
// Native host lifetime tracking for heap-allocated string literal buffers
// whose array types can outlive the literal's AST leaf during parsing.
void SHC_CDECL bind_literal_array_type(char *text, void *type);
void SHC_CDECL retire_string_token(char *text);
void SHC_CDECL release_initializer_literals(void);
void SHC_CDECL release_expression_literals(void);
#endif

#endif // SHCFRT_LEXER_H
