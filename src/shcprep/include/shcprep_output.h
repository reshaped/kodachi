// SHCPREP's token and identifier files (output/token_stream.c), debug
// traces (output/debug.c), preprocessed text (output/text.c) and source
// listing (output/listing.c). shcprep_pragma_output.h has the token
// stream's pragma records. shcprep_xref.h has the browser and debugger
// files.
#ifndef SHCPREP_OUTPUT_H
#define SHCPREP_OUTPUT_H

#include "shcprep_token.h"

// Write the identifier table to g_id_stream in order of registration.
// A 2-byte count precedes the names. Each name has a 1-byte length and
// no trailing NUL. An empty table writes nothing.
void SHC_CDECL write_id_table(void);

// The token writers borrow their inputs and flush each record to
// g_tkn_stream. Integer fields use host byte order. Lengths, identifiers,
// codes and attributes take two bytes unless specified otherwise.

// Write an 'r' record for the tokens that follow. Only the low 16 bits
// of line_num go out, followed by file_num.
void SHC_CDECL emit_line_rec_token(int line_num, int file_num);

// Write an 'i' record with the identifier's number and this use's
// attribute.
void SHC_CDECL emit_id_ref_token(int id_no, int attr);

// Write a keyword, operator, constant or string literal. The 'o' record
// gives the operator code and attribute, even for a word such as bitand.
// An invalid constant gets SHCPREP_MSG_INVALID_CONSTANT before its
// record. A stray character or the hash digraph gets only a diagnostic.
// Other tokens write nothing.
void SHC_CDECL emit_token_record(shcprep_token *tok);

// Write a 'k' record with the keyword code and attribute. A rejected
// keyword gets a diagnostic in its place. Without -ecpp, wchar_t, asm,
// template, try, catch and throw get SHCPREP_MSG_UNSUPPORTED_KEYWORD.
// With -ecpp, wchar_t, asm and explicit get it too. In that dialect
// template, try, catch, throw, the named casts, typeid, mutable,
// namespace, typename and using get SHCPREP_MSG_EXCLUDED_FROM_ECPP.
void SHC_CDECL emit_keyword_token(shcprep_token *tok);

// Write a 'c' record with the type byte, value, spelling length, spelling
// and attribute. An integer or character takes four bytes. A double or
// long double takes eight, high word first, each word little-endian.
// A float takes four bytes. With -fpu=double the scanner gives it a
// double's value. The record keeps the float type byte and carries only
// the high word through R01 and both words from R03 on.
//
// codc must name one of the four integer types or three floating types
// for the corresponding class. An unknown integer type leaves the type
// byte unset. An unknown floating type omits both type and value. A
// constant class other than integer, floating or character reports
// SHCPREP_MSG_BAD_CONSTANT_CLASS at g_cur_tok and ends the run with
// SHC_STAGE_STATUS_INTERNAL after the tag.
void SHC_CDECL emit_const_token(shcprep_token *tok);

// Write an 's' record with the literal's length, text and attribute.
// Both length and text exclude the final NUL. Other tokens write nothing.
void SHC_CDECL emit_string_token(shcprep_token *tok);

// Report SHCPREP_MSG_STRAY_PUNCTUATOR at tok's position. The argument is
// the first byte of the token, except that the hash digraph gives "%%".
void SHC_CDECL emit_bad_token_diag(shcprep_token *tok);

// Trace the current token's classes, invalid flag and position to stdout.
// The trace includes four bytes for float, eight for double and twelve
// for long double, regardless of the token record's width.
void SHC_CDECL dump_cur_token_debug(void);

// The trace uses uppercase hexadecimal digits.
extern char g_hex_digits[];

// Print count bytes in hex to stdout, sixteen per line. Each line opens
// with its address and has a space after every eight bytes. count must
// be nonnegative. A starting address at or below 0x100 prints a warning
// before the same trace.
void SHC_CDECL dump_buf_write_debug(const unsigned char *buf,
                                    int count);

// Preprocessed text. g_pp_line_ptr points at the next free byte. The
// last byte of the array lies beyond the limit for a line.
#define SHCPREP_PP_LINE_BYTES (SHCPREP_LINE_ROOM - 1)
extern char g_pp_line_buf[SHCPREP_LINE_ROOM];
extern char *g_pp_line_ptr;
extern int g_deferred_nl_cnt;
extern char g_str_pp_newline[];

#define SHCPREP_PP_TEXT 0
#define SHCPREP_PP_BLANK_LINE 1
#define SHCPREP_PP_DROP_DEFERRED 2

// Append len bytes from buf. Only a newline at the end of the piece
// finishes the line. A nonzero defer_nl removes that newline and counts
// it for later. Otherwise write the line. SHCPREP_PP_TEXT then writes
// the deferred newlines and SHCPREP_PP_DROP_DEFERRED discards them.
//
// SHCPREP_PP_BLANK_LINE ignores buf and defer_nl. It discards the partial
// line and writes a blank line followed by the deferred newlines. A len
// below one has no effect in any mode. Beyond SHCPREP_PP_LINE_BYTES the
// last byte that fit becomes a newline. The shortened line goes out
// before SHCPREP_MSG_LINE_TOO_LONG, and the run ends with
// SHC_STAGE_STATUS_FATAL.
void SHC_CDECL emit_pp_raw_line(const char *buf, int len,
                                short defer_nl, short mode);

#if !defined(_MSC_VER)
#define SHCPREP_PP_MARKER_ROOM sizeof("#line 65535 \"")
#elif SHC_RELEASE >= 5101
#define SHCPREP_PP_MARKER_ROOM 268
#else
#define SHCPREP_PP_MARKER_ROOM 256
#endif

// Write a #line directive for the current file, quoting its name. A
// line number of zero before the first line goes out as one. In the
// original the marker including its NUL must fit in
// SHCPREP_PP_MARKER_ROOM bytes. The native build writes the name
// separately, so it has only the line limit of emit_pp_raw_line.
void SHC_CDECL emit_pp_line_marker(void);

// The first row gives the sequence number, file name, line number and
// mark before the text. Each continuation fills the columns before
// SHCPREP_LIST_TEXT_COL with spaces and a final plus sign. Columns count
// from zero.
#define SHCPREP_LIST_TEXT_COL 26
#define SHCPREP_LIST_TAB_WIDTH 8

extern char g_list_line_buf[];
extern char *g_list_buf_ptr;
extern int g_list_phys_line;
extern int g_list_mark_mode;
// SHCPREP_LIST_TAB_WIDTH spaces, enough for any tab.
extern char *g_list_spaces;

// The page and its next line count from one. A page number of zero
// means no page has started. From R04 on the line counter occupies a
// 4-byte slot just before the line buffer. flush_listing_page tests
// the signed low half of the slot.
extern short g_list_page_no;
#if SHC_RELEASE >= 5104
typedef struct shcprep_listing_slot {
    short line;
    short reserved_02;
} shcprep_listing_slot;
extern shcprep_listing_slot g_list_line_no;
#define SHCPREP_LIST_LINE g_list_line_no.line
SHC_STATIC_ASSERT(sizeof(shcprep_listing_slot) == 4, shcprep_list_slot);
#else
extern short g_list_line_no;
#define SHCPREP_LIST_LINE g_list_line_no
#endif

// A listing write failure reports SHC_MSG_WRITE_FAILED and ends the run
// with SHC_STAGE_STATUS_FATAL.

// Append len bytes from buf. The first nonzero line_no and last positive
// mode count even with len zero and buf null. SHCPREP_LIST_EXPANDED
// marks lines a macro call spans with E. SHCPREP_LIST_SKIPPED marks a
// skipped branch with X. SHCPREP_LIST_KEEP_MARK leaves the mark alone.
// The piece ending in a newline supplies list_no and clears the line
// and its mark. Tracing stops until this call returns.
//
// SHC_LIST_INCLUDE and SHC_LIST_OBJECT each admit included files. With
// SHC_LIST_OBJECT the sequence stays blank and a 2-byte file tag and
// 4-byte line number precede every row. Through R03 text mode expands
// even a 0x0a in these fields to CR LF.
//
// list_width zero leaves rows unbounded. A multibyte character moves
// whole to the next row. A tab split across rows repeats its remaining
// spaces on every continuation up to the next tab. A vertical tab or
// form feed lists as one space. Beyond SHCPREP_LINE_ROOM bytes the last
// byte that fit becomes a newline. The run reports
// SHCPREP_MSG_LINE_TOO_LONG and ends with SHC_STAGE_STATUS_FATAL even
// for an unlisted line.
void SHC_CDECL emit_source_listing_line(char *buf, int len,
                                        int line_no, int mode,
                                        int list_no);

extern char g_list_title_banner[];
extern char g_list_filename_label[];
extern char g_list_indent_spaces[];
extern char g_list_col_ruler[];

// Finish the previous page, if any, and start the next with a title and
// column ruler. Only page one includes the source file heading. The row
// writer starts a new page with four or fewer lines left, unless
// list_length is zero. It starts no pages under -show=object.
void SHC_CDECL start_listing_page(void);

// Pad through list_length with blank lines. The line counter stays put.
// The first page must have begun and -show=object must be off for any
// padding to go out.
void SHC_CDECL flush_listing_page(void);

// The listing title uses a common compiler name from R31 on.
#if SHC_RELEASE >= 5031
extern char *g_title_shared;
#else
extern char *g_title_c;
extern char *g_title_cpp;
#endif
extern char g_str_two_spaces[];
extern char g_page_prefix[];
extern char g_page_num_buf[];
extern short g_page_num_len;

#define SHCPREP_PAGE_NUM_LIMIT 19

// Format val in signed decimal in g_page_num_buf. Return the length and
// store it in g_page_num_len. val must not be INT_MIN: negating it would
// overflow. No other int reaches the SHCPREP_PAGE_NUM_LIMIT characters
// that would make the function return -1.
short SHC_CDECL format_decimal_recursive(int val);

// Write the title through LF and NUL in buf. Return its length before LF.
// Pad the compiler name to list_width less 31 columns, taking a zero
// width as 128. The timestamp, two spaces, "PAGE " and at least four
// columns for the page number follow. The line is never truncated, so buf
// must hold the full title, LF and NUL.
//
// The padding for page_no temporarily appends up to three blanks to
// g_page_prefix. In R26 and R28 the original's array holds only "PAGE "
// and its NUL, so the blanks run past its end. The native build leaves
// room for them in every release.
//
// Treat page_no as a signed short. A negative value reports
// SHC_MSG_TITLE_FAILED and exits with SHCPREP_EXIT_INTERNAL.
short SHC_CDECL format_listing_title(char *buf, short page_no);

// g_list_col_ruler's length. A title may be as wide, plus its newline.
#define SHCPREP_LIST_RULER_WIDTH 132
#define SHCPREP_LIST_TITLE_LIMIT (SHCPREP_LIST_RULER_WIDTH + 1)

// Write the title and a blank line. A title longer than
// SHCPREP_LIST_TITLE_LIMIT bytes with its newline reports
// SHCPREP_MSG_TITLE_TOO_LONG and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL write_listing_title_line(void);

// Write the banner, the labeled source path and a blank line. A nonzero
// list_width wraps the path and indents it by the width of the label.
void SHC_CDECL write_listing_header(void);

// Write list_width bytes of the ruler, or SHCPREP_LIST_RULER_WIDTH for a
// width of zero.
void SHC_CDECL write_listing_ruler(void);

// Return the spaces from text column col to the next tab stop. Stops
// fall every SHCPREP_LIST_TAB_WIDTH columns after SHCPREP_LIST_TEXT_COL.
int SHC_CDECL calc_tab_spaces(int col);

// Right-align the name after the last slash, backslash or colon in
// width bytes. Pad with spaces and keep the first width bytes of a
// longer name. No NUL goes to out_buf. The name including its NUL must
// fit in 256 bytes. A null path reports SHCPREP_MSG_BAD_LISTING_PATH and
// ends the run with SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL format_padded_filename(const char *path,
                                      char *out_buf, int width);

// Right-align val in decimal with leading spaces. buf must hold width
// columns or the full signed number, whichever is longer, and a NUL.
void SHC_CDECL format_int_padded(int val, char *buf,
                                 int width);

// Right-align val in decimal with leading spaces. Keep the last width
// digits of a wider number, always at least one, and append a NUL.
void SHC_CDECL format_uint_padded_trunc(unsigned int val,
                                        char *dst, int width);

// Reverse the bytes of the NUL-terminated string s in place.
void SHC_CDECL reverse_string(char *s);

// Return the byte count before s's first NUL.
int SHC_CDECL c_strlen(const char *s);

#endif // SHCPREP_OUTPUT_H
