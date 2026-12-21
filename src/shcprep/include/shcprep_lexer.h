// Tokens: the source token stream and the single-token scan that
// directives and macro expansion use (lexer/tokens.c), character classes
// and keyword installation (lexer/characters.c), the token scanners
// (lexer/scanners.c) and the header-name scanner (directive/include.c).
#ifndef SHCPREP_LEXER_H
#define SHCPREP_LEXER_H

#include "shcprep_operators.h"
#include "shcprep_token.h"

extern shcprep_token g_tok_buf_a;
extern shcprep_token g_tok_buf_b;
extern shcprep_token *g_cur_tok;
extern shcprep_token *g_prev_tok;
extern unsigned char g_unget_tok_flag;

// A run of strings ends one token beyond the last literal. This slot
// keeps that token across calls, independently of g_prev_tok.
extern shcprep_token g_saved_tok;
extern unsigned char g_has_saved_tok;

// Make the current token the previous one and read into the other
// buffer. With g_unget_tok_flag set, just swap the buffers and clear
// the flag.
void SHC_CDECL advance_token_stream(void);

// If g_eof_flag is 1, set g_cur_tok->eof_flag to -1 without taking
// the saved token. Otherwise fill *g_cur_tok from the saved token, the
// current macro expansion or the source, in that order. Named operators
// and digraphs take their ordinary spellings.
//
// Adjacent strings form one token at the first literal's location.
// The token owns the text. From R03 on, move it to a fresh allocation
// of len + 1 bytes and free the original.
void SHC_CDECL get_next_token(void);

// Read into *g_cur_tok, passing a macro through g_macro_tok for
// expansion. Take the first token it yields. An empty expansion ends
// here and the search continues at g_line_ptr. With SHCPREP_DEBUG_TOKENS
// set, print each macro's name, class fields and position before
// expanding it.
void SHC_CDECL fetch_and_expand_token(void);

// Read one unexpanded token into *g_cur_tok. Skip comments and blanks
// and leave g_line_ptr past the token. Its file and both line numbers
// refer to the start. Debug or cross-reference output also sets attr
// and g_last_tok_attr to its column. At EOF test eof_flag for -1.
// The native build looks up the scan's end then. The original can use
// the last rejected byte, or, if none, a null pointer from R01 on and an
// unset pointer before R01.
void SHC_CDECL scan_next_raw_token(void);

// scan_token has independent switches for lookup and spelling.
#define SHCPREP_FIND_MACROS 0
#define SHCPREP_NO_MACROS 1
#define SHCPREP_SCAN_VALUE 0
#define SHCPREP_SCAN_SPELLING 1

// Scan at pos into *tok without expanding macros. Return the first
// byte left. A newline gives SHCPREP_NEWLINE and stays under the
// cursor. A comment gives SHCPREP_SPACE even across lines, or
// SHCPREP_EOF if the input runs out. The end marker of an expansion
// gives SHCPREP_EXPANSION_END and consumes both bytes.
//
// mode selects whether a macro can hide a keyword. SHCPREP_SCAN_SPELLING
// in kw_suppress recognizes directive names and defined, skips string
// decoding and suppresses selected literal and length diagnostics.
// Token text can borrow pos, a symbol's name or the identifier buffer.
// Copy a borrowed spelling before its source is reused.
//
// Copied source in a macro expansion keeps its original position. With
// columns enabled, replacement tokens other than SHCPREP_SPACE take
// the invocation's column and set macro_origin. An unrecognized byte
// class reports SHCPREP_MSG_BAD_CHARACTER_CLASS and ends the run with
// SHC_STAGE_STATUS_INTERNAL. The scanners read mode from g_scan_lookup
// and kw_suppress from g_scan_form. The scan clears both on return.
char *SHC_CDECL scan_token(char *pos, shcprep_token *tok,
                           unsigned char mode,
                           unsigned char kw_suppress);

// These point at the delimiters of the name after #include.
extern char *g_inc_hdr_start;
extern char *g_inc_hdr_end;
extern short g_inc_hdr_kind;

// Skip leading blanks and comments at pos. Set g_inc_hdr_kind and the
// two delimiter pointers. An unclosed name ends at the newline. When
// no name starts here the pointers coincide.
//
// A failed check of the name leaves the kind and both pointers intact.
// Through R28 it reports SHCPREP_MSG_INVALID_CHARACTER for the closing
// delimiter and blanks it. From R31 on it calls
// handle_mb_or_invalid_char at the first refused byte. In either case
// the #include handler still looks for the file.
void SHC_CDECL scan_include_header_name(char *pos);

// The token being filled belongs to the caller. g_lex_ptr scans its
// text in the source line or a macro buffer.
extern shcprep_token *g_scan_tok;
extern char *g_lex_ptr;
extern unsigned short g_last_tok_attr;
extern signed char g_cur_char_class;
extern unsigned char g_lex_mode;
extern unsigned char g_scan_sub_mode;
extern signed char g_scan_lookup;
extern unsigned char g_scan_form;
// A comment or a rejected punctuator can leave the scan without a
// token. A set flag asks the caller to try again at g_lex_ptr.
extern unsigned char g_rescan_flag;

// g_lex_mode distinguishes contexts where the same byte has different
// meanings. g_scan_sub_mode is SHCPREP_SCAN_SUBTOKEN in scan_token and
// while a header name scan passes a comment.
#define SHCPREP_LEX_WHITESPACE 1
#define SHCPREP_LEX_COMMENT 2
#define SHCPREP_LEX_STRING 3
#define SHCPREP_LEX_CHAR 4
#define SHCPREP_LEX_IDENT 5
#define SHCPREP_LEX_NUMBER 6
#define SHCPREP_LEX_PUNCTUATOR 7
#define SHCPREP_LEX_HEADER_NAME 8
#define SHCPREP_SCAN_SUBTOKEN 1

// Return the ASCII table class at g_lex_ptr, or SHCPREP_CLASS_OTHER
// for a byte above 0x7f. Leave g_cur_char_class unchanged.
int SHC_CDECL classify_cur_char(void);

// Classify the byte at g_lex_ptr in g_cur_char_class. The lexer delegates
// class zero here. It also calls after leaving a refused #include name.
// In that case the pointer is on the offending byte from R31 on and on
// the closing quote or '>' before R31.
//
// In a comment, string or header name, treat a multibyte lead byte as
// space, even for a marker. When a byte below 0x80 interrupts an EUC-JP
// character, report the lead byte and blank the bytes before the break.
// Leave g_lex_ptr on the lead byte.
//
// Outside these cases accept FF 7F as a hide marker while g_hide_marker_cnt
// is nonzero and decrement the count. Accept FE 7F as an expansion end
// while g_end_markers_enabled is nonzero.
//
// Report any other byte in hex as SHCPREP_MSG_INVALID_CHARACTER and
// replace it with a space. For a run of bytes with the high bit set,
// report only the first and blank the whole run. In Shift JIS a byte
// outside 0xa0 through 0xdf takes the following byte too, even LF. Leave
// g_lex_ptr on the last space of that run.
void SHC_CDECL handle_mb_or_invalid_char(void);

// Classify the byte already at g_lex_ptr. A byte of class zero goes to
// handle_mb_or_invalid_char. A newline inside a comment advances to the
// next nonempty line. In white space outside a subtoken scan, also skip
// the next lines' leading blanks and comments and run intervening
// directives. Lines left behind go to the expansion listing outside a
// macro, or to preprocessed output when selected. A subtoken scan defers
// the newline in preprocessed output.
// Return -1 if a read reaches final EOF, otherwise 0.
int SHC_CDECL advance_lex_char(void);

// Move to the next byte of the line and classify it.
#define NEXT_BYTE()                                                            \
    do {                                                                       \
        ++g_lex_ptr;                                                           \
        advance_lex_char();                                                    \
    } while (0)

// Depth 256 reports SHCPREP_MSG_COMMENT_DEPTH. The count stops there
// and the next close takes it down to 254. Thus 256 opens need only 255
// closes.
#define SHCPREP_COMMENT_OVERFLOW 256
extern int g_comment_depth;
extern char g_str_comment_open[];
extern char g_str_comment_close[];
// The first newline a comment crosses in a subtoken scan sets this
// flag and saves its address in g_comment_newline_ptr for the argument scan.
extern int g_comment_newline_flag;

// g_lex_ptr must point to a comment opener. Stop past a block comment
// or on the newline of a line comment. A nested opener counts only
// with -comment=nest. Otherwise it reports
// SHCPREP_MSG_COMMENT_DELIMITER. Either block delimiter in a line
// comment reports the same message. Outside a macro the preprocessed
// text gets a space in place of the comment. Return 0 on success or -1
// at final EOF. An unfinished block comment reports
// SHCPREP_MSG_UNCLOSED_COMMENT.
int SHC_CDECL skip_comment(void);

// Leave g_lex_ptr on the next nonblank byte. A newline ends the scan
// only in scan_token. Return 0 there or at a token, -1 at final EOF.
int SHC_CDECL skip_whitespace(void);

extern char g_hex_alpha[];

// Put two uppercase hex digits for *src in dst, without a NUL.
void SHC_CDECL format_byte_hex(const char *src, char *dst);

// Each spelling table leaves row zero empty. text and len describe
// the punctuator. Its C++ alternative appears in word, as in "bitand"
// for "&". The digraphs in order are <% %> <: :> %% and <>. Their
// last two spellings stand for # and != in this compiler.
typedef struct shcprep_named_operator {
    char *text;
    int len;
    char *word;
} shcprep_named_operator;

typedef struct shcprep_digraph {
    char *text;
    int len;
} shcprep_digraph;

extern shcprep_named_operator g_alt_word_table[12];
extern shcprep_digraph g_digraph_table[7];

// Look up the len bytes at name among the alternative operator names,
// such as "and". Return an index from 1 to 11 in g_alt_word_table, or
// zero for no match.
int SHC_CDECL lookup_alt_word(const char *name, int len);

// Spell the current operator word as its punctuator, such as '&' for
// bitand. Borrow the text at kw_index in g_alt_word_table and set len.
void SHC_CDECL load_alt_word_text(void);

// Spell the current digraph as its punctuator, such as '{' for '<%'.
// Borrow the text at kw_index in g_digraph_table and set len.
void SHC_CDECL load_digraph_text(void);

// The dialect checks in emit_keyword_token use these 'k' record codes.
#define SHCPREP_KW_WCHAR_T 297
#define SHCPREP_KW_ASM 310
#define SHCPREP_KW_TEMPLATE 315
#define SHCPREP_KW_TRY 316
#define SHCPREP_KW_CATCH 317
#define SHCPREP_KW_THROW 318
#define SHCPREP_KW_DYNAMIC_CAST 323
#define SHCPREP_KW_TYPEID 324
#define SHCPREP_KW_CONST_CAST 325
#define SHCPREP_KW_MUTABLE 326
#define SHCPREP_KW_NAMESPACE 327
#define SHCPREP_KW_REINTERPRET_CAST 328
#define SHCPREP_KW_STATIC_CAST 329
#define SHCPREP_KW_TYPENAME 330
#define SHCPREP_KW_USING 331
#define SHCPREP_KW_EXPLICIT 332

#if SHC_RELEASE >= 5103
#define SHCPREP_INIT_KEYWORDS 97
#elif SHC_RELEASE >= 5101
#define SHCPREP_INIT_KEYWORDS 96
#elif SHC_RELEASE >= 5031
#define SHCPREP_INIT_KEYWORDS 95
#else
#define SHCPREP_INIT_KEYWORDS 93
#endif

// The sixteen bytes starting at kind go into a keyword symbol after
// its two links. A name such as "if" carries both a directive number
// and a keyword code. A name such as "endif" has only the former.
typedef struct shcprep_keyword_init {
    int len;
    char *name;
    unsigned char kind;
    unsigned char is_head;
    unsigned char flags;
    unsigned char dir_op;
    unsigned char varc;
    unsigned char ecpp_only;
    unsigned char reserved[10];
    short kw_index;
    short kw_code;
} shcprep_keyword_init;

extern shcprep_keyword_init g_kw_init_table[SHCPREP_INIT_KEYWORDS];

// Enter the table in the symbol hash chains. Entries marked ecpp_only
// participate only under -ecpp, where they enable dialect diagnostics.
void SHC_CDECL init_keywords(void);

extern char g_ident_buf[260];
extern short g_ident_len;
extern shcprep_symbol *g_lookup_sym;

// Consume the whole identifier at g_lex_ptr. Keep at most
// SHCPREP_MACRO_NAME_LIMIT bytes in g_ident_buf, padding with zeros to
// a multiple of four. g_ident_len excludes the padding. Truncation
// reports SHCPREP_MSG_IDENTIFIER_TRUNCATED except in a spelling scan.
void SHC_CDECL scan_ident(void);

// Classify the name in g_ident_buf in *g_scan_tok. Leave g_lookup_sym
// on the binding, or null. A macro borrows its bucket's name. A new
// identifier in a value scan gets a copy. A disabled keyword used as
// an identifier borrows g_ident_buf unless SHCPREP_KW_COPY_NAME calls
// for a copy. In a spelling scan even a disabled keyword keeps its
// keyword fields. Running out of space for a copy ends the run with
// SHC_STAGE_STATUS_FATAL.
void SHC_CDECL lookup_ident(void);

extern char *g_num_start;
extern char *g_num_end;
extern unsigned char g_num_kind;
extern unsigned char g_float_flags;

// Read a decimal, octal, hex or floating constant into *g_scan_tok.
// Start at a digit or a point followed by a digit. An integer with
// bit 31 set takes an unsigned type even without U. A value beyond
// 32 bits reports SHCPREP_MSG_INT_OVERFLOW except in a spelling scan.
// An F suffix keeps four bytes, or eight at double precision from
// R03 on.
//
// Trailing letters, digits, underscores and points set invalf.
// Consume them too, including a sign after e or E.
void SHC_CDECL scan_number(void);

// Scan the optional fraction and exponent at g_lex_ptr. A point or
// exponent digits make g_num_kind floating and set g_num_end just past
// them. Leave an exponent without digits, including its sign, unread.
void SHC_CDECL scan_float_part(void);

// While g_str_concat_open is set, each decoded string appends to
// g_str_concat_buf. g_str_lit_ptr points just past the NUL. A directive
// that consumes a string must clear the flag to end the run. Otherwise
// get_next_token ends it at the first nonstring. The first literal
// supplies the location for the whole run.
extern unsigned char g_str_concat_open;
extern char *g_str_concat_buf;
extern char *g_str_lit_ptr;
#if SHC_RELEASE >= 5103
extern int g_str_concat_len;
#else
extern short g_str_concat_len;
#endif
extern short g_str_concat_file_no;
extern unsigned short g_str_concat_line_no;
extern int g_str_concat_list_no;
extern unsigned short g_str_concat_attr;

#if SHC_RELEASE >= 5101
#define SHCPREP_STRING_LIMIT 32766
#else
#define SHCPREP_STRING_LIMIT 512
#endif

// Start at the opening quote. A spelling scan passes over the literal
// without decoding it or diagnosing a missing quote. It leaves the
// scanner in string mode unless an active expansion end marker follows
// the closing quote.
//
// A value scan allocates the buffer on the first literal. Append the
// decoded bytes in place of the preceding NUL. The token takes the
// whole buffer and its length through the new NUL. Padding zeros fill
// the last word. A missing quote reports SHCPREP_MSG_UNCLOSED_STRING. A
// joined string may hold SHCPREP_STRING_LIMIT data bytes. Exceeding
// that limit reports SHCPREP_MSG_STRING_TOO_LONG. A failed allocation
// reports SHC_MSG_MEMORY_OVERFLOW. Either ends the run with
// SHC_STAGE_STATUS_FATAL.
void SHC_CDECL scan_string_lit(void);

// Pack the first four bytes of a character constant in int_val, first
// byte highest, and sign-extend from that byte. Each escape contributes
// one byte. An empty constant reports SHCPREP_MSG_EMPTY_CHARACTER. Two
// to four bytes report SHCPREP_MSG_MULTIBYTE_CONSTANT. More than four
// report SHCPREP_MSG_CHARACTER_TOO_LONG. A missing closing quote reports
// SHCPREP_MSG_UNCLOSED_CHARACTER. A spelling scan suppresses these four
// diagnostics.
void SHC_CDECL scan_char_lit(void);

extern char *g_char_esc_dst;

// Start just past a backslash. Decode into g_char_esc_dst in a character
// constant and g_str_lit_ptr in a string. A numeric escape stores its
// low byte. An unknown escape reports SHCPREP_MSG_UNKNOWN_ESCAPE and
// keeps the character. Leave g_lex_ptr on the last character of the
// escape. Return 0.
int SHC_CDECL parse_escape_seq(void);

// Consume hex digits at g_lex_ptr through the last consecutive digit.
// Return the value before narrowing. A value above 0xff reports
// SHCPREP_MSG_ESCAPE_OVERFLOW.
int SHC_CDECL parse_hex_escape(void);

// Consume up to three octal digits at g_lex_ptr. Return the value
// before narrowing. A value above 0xff reports
// SHCPREP_MSG_ESCAPE_OVERFLOW.
int SHC_CDECL parse_octal_escape(void);

SHC_STATIC_ASSERT(SHC_OFFSETOF(shcprep_keyword_init, kw_index) ==
                      SHC_OFFSETOF(shcprep_keyword_init, kind) + 16,
                  shcprep_keyword_source);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcprep_named_operator) == 0x0c &&
                      SHC_OFFSETOF(shcprep_named_operator, word) == 0x08 &&
                      sizeof(shcprep_digraph) == 0x08 &&
                      sizeof(shcprep_keyword_init) == 0x1c &&
                      SHC_OFFSETOF(shcprep_keyword_init, kind) == 0x08 &&
                      SHC_OFFSETOF(shcprep_keyword_init, ecpp_only) == 0x0d &&
                      SHC_OFFSETOF(shcprep_keyword_init, kw_index) == 0x18 &&
                      SHC_OFFSETOF(shcprep_keyword_init, kw_code) == 0x1a,
                  shcprep_lexer_tables);
#endif

#endif // SHCPREP_LEXER_H
