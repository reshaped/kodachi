// The token that passes from the scanner through macro expansion to the
// front end's token writer. The short field names are the ones SHCPREP
// prints in its token dump.
#ifndef SHCPREP_TOKEN_H
#define SHCPREP_TOKEN_H

#include "shcprep_symbol.h"

// The room for a logical line in g_input_line_buf, including its NUL.
#define SHCPREP_LINE_ROOM 0x8002

// varc classifies a word. Other tokens also start with varc zero, so a
// keyword test must check the symbol too.
#define SHCPREP_WORD_KEYWORD 0
#define SHCPREP_WORD_IDENT 1
#define SHCPREP_WORD_MACRO 2
#define SHCPREP_WORD_ALT_OP 3
#define SHCPREP_WORD_DIGRAPH 4

// artc distinguishes unary + and - at the start of a #if operand.
#define SHCPREP_ARITH_PLUS 4
#define SHCPREP_ARITH_MINUS 5

// The pragma parsers read assignment through assc and address-of
// through othc. The delimiters in delc also bound macro arguments.
#define SHCPREP_ASSIGN 1
#define SHCPREP_AMPERSAND 12

#define SHCPREP_LPAREN 3
#define SHCPREP_RPAREN 4
#define SHCPREP_LBRACE 5
#define SHCPREP_RBRACE 6
#define SHCPREP_COMMA 7
#define SHCPREP_SEMICOLON 10

// conc selects the constant's representation. codc gives its type.
// Character constants have type int.
#define SHCPREP_CONST_FLOAT 1
#define SHCPREP_CONST_INT 2
#define SHCPREP_CONST_CHAR 3
#define SHCPREP_CONST_STRING 4

#define SHCPREP_TYPE_UNSIGNED 0x04
#define SHCPREP_TYPE_INT 0x10
#define SHCPREP_TYPE_UINT 0x14
#define SHCPREP_TYPE_LONG 0x18
#define SHCPREP_TYPE_ULONG 0x1c
#define SHCPREP_TYPE_FLOAT 0x28
#define SHCPREP_TYPE_DOUBLE 0x30
#define SHCPREP_TYPE_LONG_DOUBLE 0x38

// sidc identifies a separator. A comment counts as a space. The last
// code returns control to the loop that rescans replacement text.
#define SHCPREP_SPACE 1
#define SHCPREP_NEWLINE 2
#define SHCPREP_EOF 3
#define SHCPREP_EXPANSION_END 4

// pcdc singles out a directive name, defined, # or ##.
#define SHCPREP_DIRECTIVE_NAME 2
#define SHCPREP_DEFINED 3
#define SHCPREP_STRINGIZE 4
#define SHCPREP_PASTE 5
#define SHCPREP_STRAY 6

// SHCPREP reads %% as '#'. The scope operator :: introduces the
// next component of a qualified name.
#define SHCPREP_DIGRAPH_HASH 5
#define SHCPREP_OP_SCOPE 0x180

// For a directive name, lookup_ident copies the keyword's dir_op to
// keyc. A skipped group still recognizes the six directives from #if
// through #endif. The word defined gets its own pcdc instead.
#define SHCPREP_DIR_INCLUDE 1
#define SHCPREP_DIR_DEFINE 2
#define SHCPREP_DIR_UNDEF 3
#define SHCPREP_DIR_IF 4
#define SHCPREP_DIR_IFDEF 5
#define SHCPREP_DIR_IFNDEF 6
#define SHCPREP_DIR_ELIF 7
#define SHCPREP_DIR_ELSE 8
#define SHCPREP_DIR_ENDIF 9
#define SHCPREP_DIR_LINE 10
#define SHCPREP_DIR_PRAGMA 11
#define SHCPREP_DIR_ERROR 12
#define SHCPREP_DIR_DEFINED 13

// g_inc_hdr_kind is the form of an #include name. Its negative means
// the line ended before the closing quote or angle bracket. NONE means
// neither form matched. EOF means the input ended first.
#define SHCPREP_HDR_NONE 0
#define SHCPREP_HDR_QUOTED 1
#define SHCPREP_HDR_ANGLED 2
#define SHCPREP_HDR_EOF 3

typedef struct shcprep_token {
    char *text; // The len bytes need no trailing NUL.
    int len;
    int hash;
    shcprep_symbol *symbol;
    signed char varc;
    unsigned char pad_11[3];
    signed char artc;
    signed char cmpc;
    signed char sftc;
    signed char logc;
    signed char assc;
    signed char othc;
    signed char delc;
    unsigned char pad_1b;
    unsigned char field_1c;
    unsigned char field_1d;
    signed char conc;
    signed char codc;
    int int_val;
    unsigned char fp_bytes[12];
    short file_no;
    unsigned short line_no;
    signed char invalf;   // A nonzero value marks a malformed constant.
    signed char eof_flag; // The scanner sets this to -1 at end of input.
    signed char sidc;
    signed char pcdc;
    signed char keyc;
    signed char mrec; // The operator code the #if evaluator reads.
    short kw_index;   // The spelling's row for a named operator or digraph.
    int list_no;
    unsigned short attr; // The column for debug and cross-reference output.
    short kw_code;       // The code in a 'k' record.
    short op_code;       // The code in an 'o' record.
    short macro_origin;  // 1 when attr came from the call.
    int raw_len;         // The macro name's length before truncation.
} shcprep_token;

// copy_dwords and zero_dwords count 4-byte words in both builds.
#define SHCPREP_TOKEN_WORDS ((int)(sizeof(shcprep_token) / 4))

// A keyword or named operator can name a macro or a parameter. A name
// already bound to a macro goes through redefinition first. Both tests
// can read t more than once.
#define SHCPREP_IS_KEYWORD(t)                                                  \
    ((t).varc == SHCPREP_WORD_KEYWORD && (t).symbol != 0 &&                    \
     (t).symbol->kind == SHCPREP_SYM_KEYWORD)
#define SHCPREP_IS_MACRO_NAME(t)                                               \
    ((t).varc == SHCPREP_WORD_IDENT || (t).varc == SHCPREP_WORD_ALT_OP ||      \
     SHCPREP_IS_KEYWORD(t))

// The expansion buffer ends with a copy of the unconsumed input. A
// position at or past buf_pos maps to the same offset from src_pos.
// Replacement text before buf_pos takes the column of the call.
typedef struct shcprep_macro_span {
    char *src_pos;
    char *buf_pos;
    int active;
    unsigned short invocation_col;
    short pad_0e;
} shcprep_macro_span;

// The token position kept across scans, even when reading a macro's
// arguments has carried the input into another line.
extern int g_tok_file_id;
extern int g_tok_line_no;
extern int g_tok_list_no;

// Report a diagnostic at that position.
#define REPORT_WITH(code, text)                                                \
    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, (code), (text))
#define REPORT(code) REPORT_WITH(code, 0)

// The mark the listing gives a line: E where a macro call spans it, X in a
// skipped branch. SHCPREP_LIST_KEEP_MARK leaves the mark as it is.
#define SHCPREP_LIST_KEEP_MARK 0
#define SHCPREP_LIST_EXPANDED 1
#define SHCPREP_LIST_SKIPPED 2

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcprep_token) == 0x4c &&
                      SHC_OFFSETOF(shcprep_token, hash) == 0x08 &&
                      SHC_OFFSETOF(shcprep_token, symbol) == 0x0c &&
                      SHC_OFFSETOF(shcprep_token, varc) == 0x10 &&
                      SHC_OFFSETOF(shcprep_token, artc) == 0x14 &&
                      SHC_OFFSETOF(shcprep_token, delc) == 0x1a &&
                      SHC_OFFSETOF(shcprep_token, conc) == 0x1e &&
                      SHC_OFFSETOF(shcprep_token, int_val) == 0x20,
                  shcprep_token_value);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcprep_token, file_no) == 0x30 &&
                      SHC_OFFSETOF(shcprep_token, line_no) == 0x32 &&
                      SHC_OFFSETOF(shcprep_token, invalf) == 0x34 &&
                      SHC_OFFSETOF(shcprep_token, eof_flag) == 0x35 &&
                      SHC_OFFSETOF(shcprep_token, sidc) == 0x36 &&
                      SHC_OFFSETOF(shcprep_token, pcdc) == 0x37 &&
                      SHC_OFFSETOF(shcprep_token, keyc) == 0x38 &&
                      SHC_OFFSETOF(shcprep_token, mrec) == 0x39 &&
                      SHC_OFFSETOF(shcprep_token, kw_index) == 0x3a &&
                      SHC_OFFSETOF(shcprep_token, list_no) == 0x3c &&
                      SHC_OFFSETOF(shcprep_token, attr) == 0x40 &&
                      SHC_OFFSETOF(shcprep_token, kw_code) == 0x42 &&
                      SHC_OFFSETOF(shcprep_token, op_code) == 0x44 &&
                      SHC_OFFSETOF(shcprep_token, macro_origin) == 0x46 &&
                      SHC_OFFSETOF(shcprep_token, raw_len) == 0x48,
                  shcprep_token_location);
SHC_STATIC_ASSERT(sizeof(shcprep_macro_span) == 0x10 &&
                      SHC_OFFSETOF(shcprep_macro_span, src_pos) == 0 &&
                      SHC_OFFSETOF(shcprep_macro_span, buf_pos) == 4 &&
                      SHC_OFFSETOF(shcprep_macro_span, invocation_col) == 0x0c,
                  shcprep_macro_span);
#endif

#endif // SHCPREP_TOKEN_H
