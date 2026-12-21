// The ASCII dispatch table and the punctuators its scanners recognize
// (lexer/operators.c, lexer/scanners.c).
#ifndef SHCPREP_OPERATORS_H
#define SHCPREP_OPERATORS_H

#include "shcprep_types.h"

// Indices in g_op_table. The code in an 'o' record comes from op_code.
// The six digraph rows retain their own spelling indices even where the
// code equals that of the plain punctuator.
#define SHCPREP_PUNCT_COLON 0
#define SHCPREP_PUNCT_COMMA 1
#define SHCPREP_PUNCT_RBRACE 2
#define SHCPREP_PUNCT_LBRACE 3
#define SHCPREP_PUNCT_RPAREN 4
#define SHCPREP_PUNCT_LPAREN 5
#define SHCPREP_PUNCT_LBRACKET 6
#define SHCPREP_PUNCT_RBRACKET 7
#define SHCPREP_PUNCT_DOT 8
#define SHCPREP_PUNCT_TILDE 9
#define SHCPREP_PUNCT_NOT 10
#define SHCPREP_PUNCT_QUESTION 11
#define SHCPREP_PUNCT_ASSIGN 12
#define SHCPREP_PUNCT_PIPE 13
#define SHCPREP_PUNCT_STAR 14
#define SHCPREP_PUNCT_AMP 15
#define SHCPREP_PUNCT_MINUS 16
#define SHCPREP_PUNCT_PLUS 17
#define SHCPREP_PUNCT_XOR 18
#define SHCPREP_PUNCT_GT 19
#define SHCPREP_PUNCT_LT 20
#define SHCPREP_PUNCT_PERCENT 21
#define SHCPREP_PUNCT_SLASH 22
#define SHCPREP_PUNCT_ARROW 23
#define SHCPREP_PUNCT_DEC 24
#define SHCPREP_PUNCT_INC 25
#define SHCPREP_PUNCT_OR_ASSIGN 26
#define SHCPREP_PUNCT_XOR_ASSIGN 27
#define SHCPREP_PUNCT_AND_ASSIGN 28
#define SHCPREP_PUNCT_SUB_ASSIGN 29
#define SHCPREP_PUNCT_ADD_ASSIGN 30
#define SHCPREP_PUNCT_MOD_ASSIGN 31
#define SHCPREP_PUNCT_DIV_ASSIGN 32
#define SHCPREP_PUNCT_MUL_ASSIGN 33
#define SHCPREP_PUNCT_LOGICAL_OR 34
#define SHCPREP_PUNCT_LOGICAL_AND 35
#define SHCPREP_PUNCT_SHR 36
#define SHCPREP_PUNCT_SHL 37
#define SHCPREP_PUNCT_NE 38
#define SHCPREP_PUNCT_EQ 39
#define SHCPREP_PUNCT_GE 40
#define SHCPREP_PUNCT_LE 41
#define SHCPREP_PUNCT_ELLIPSIS 42
#define SHCPREP_PUNCT_SHL_ASSIGN 43
#define SHCPREP_PUNCT_SHR_ASSIGN 44
#define SHCPREP_PUNCT_ALT_LBRACE 45
#define SHCPREP_PUNCT_ALT_RBRACE 46
#define SHCPREP_PUNCT_ALT_LBRACKET 47
#define SHCPREP_PUNCT_ALT_RBRACKET 48
#define SHCPREP_PUNCT_ALT_HASH 49
#define SHCPREP_PUNCT_ALT_NE 50
#define SHCPREP_PUNCT_SCOPE 51
#define SHCPREP_PUNCT_DOT_STAR 52
#define SHCPREP_PUNCT_ARROW_STAR 53
#define SHCPREP_PUNCT_SINGLE 54

// The scanner copies the twelve bytes from artc and, except for # and
// ##, the four from sidc into the corresponding parts of shcprep_token.
// Bytes 8 and 9 vary by operator. The scanner copies both even though
// the preprocessor never tests them.
typedef struct shcprep_op_desc {
    signed char artc;
    signed char cmpc;
    signed char sftc;
    signed char logc;
    signed char assc;
    signed char othc;
    signed char delc;
    unsigned char pad_07;
    unsigned char field_08;
    unsigned char field_09;
    signed char conc;
    signed char codc;
    signed char sidc;
    signed char pcdc;
    signed char keyc;
    signed char mrec;
    short kw_index;
    short op_code;
    int pad_14;
} shcprep_op_desc;

// '#' and '##' share an empty descriptor, g_hash_op. Through R03 it is
// g_op_table's last row, and from R04 on an object of its own.
#if SHC_RELEASE >= 5104
extern shcprep_op_desc g_op_table[55];
extern shcprep_op_desc g_hash_op;
#else
#define SHCPREP_PUNCT_HASH 55
extern shcprep_op_desc g_op_table[56];
#define g_hash_op g_op_table[SHCPREP_PUNCT_HASH]
#endif

// Only the first five classes occur in g_char_table. A letter includes
// underscore. White space includes newline. Outside comments, strings
// and header names, a macro marker can acquire either of the last two
// classes in handle_mb_or_invalid_char.
#define SHCPREP_CLASS_OTHER 0
#define SHCPREP_CLASS_LETTER 1
#define SHCPREP_CLASS_DIGIT 2
#define SHCPREP_CLASS_PUNCT 3
#define SHCPREP_CLASS_SPACE 4
#define SHCPREP_CLASS_HIDE_MARK 5
#define SHCPREP_CLASS_EXPANSION_END 6

#define SHCPREP_OP_NONE 0
#define SHCPREP_OP_DIRECT 1
#define SHCPREP_OP_SCAN 2

typedef struct shcprep_char_entry {
    signed char char_class;
    unsigned char op_mode;
    unsigned char pad_02[2];
    shcprep_op_desc *op_desc;
    shcprep_op_desc *(SHC_CDECL *op_fn)(void);
} shcprep_char_entry;

extern shcprep_char_entry g_char_table[128];

// Advance past the punctuator at g_lex_ptr and put its codes in
// *g_scan_tok. A byte without an operator entry, or '#' outside
// scan_token, consumes one byte, sets g_rescan_flag and leaves the
// token untouched.
void SHC_CDECL scan_punctuator(void);

// Each op_fn starts on the byte that selected it, consumes the longest
// matching punctuator and returns its descriptor. g_lex_ptr then points
// at the next byte.
shcprep_op_desc *SHC_CDECL scan_op_colon(void);
shcprep_op_desc *SHC_CDECL scan_op_pipe(void);
shcprep_op_desc *SHC_CDECL scan_op_gt(void);
shcprep_op_desc *SHC_CDECL scan_op_lt(void);
shcprep_op_desc *SHC_CDECL scan_op_slash(void);
shcprep_op_desc *SHC_CDECL scan_op_minus(void);
shcprep_op_desc *SHC_CDECL scan_op_dot(void);
shcprep_op_desc *SHC_CDECL scan_op_multiply(void);
shcprep_op_desc *SHC_CDECL scan_op_amp(void);
shcprep_op_desc *SHC_CDECL scan_op_xor(void);
shcprep_op_desc *SHC_CDECL scan_op_pct(void);
shcprep_op_desc *SHC_CDECL scan_op_equals(void);
shcprep_op_desc *SHC_CDECL scan_op_plus(void);
shcprep_op_desc *SHC_CDECL scan_op_exclamation(void);

// Return g_hash_op. In scan_token, '#' and '##' set the token's pcdc
// to SHCPREP_STRINGIZE and SHCPREP_PASTE respectively. Outside it,
// consume one '#', report SHCPREP_MSG_STRAY_PUNCTUATOR and set
// g_rescan_flag.
shcprep_op_desc *SHC_CDECL scan_op_hash(void);

// '$', '@', backslash and grave accent share SHCPREP_PUNCT_SINGLE.
shcprep_op_desc *SHC_CDECL scan_op_single(void);

// Return the operator descriptor for row kw_index of g_alt_word_table,
// from 1 for bitand to 11 for not_eq. Only the native build defines the
// result for other indices. It returns null.
shcprep_op_desc *SHC_CDECL get_alt_op_desc(int kw_index);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcprep_char_entry) == 0x0c &&
                      SHC_OFFSETOF(shcprep_char_entry, op_desc) == 0x04 &&
                      SHC_OFFSETOF(shcprep_char_entry, op_fn) == 0x08 &&
                      sizeof(shcprep_op_desc) == 0x18 &&
                      SHC_OFFSETOF(shcprep_op_desc, sidc) == 0x0c &&
                      SHC_OFFSETOF(shcprep_op_desc, kw_index) == 0x10 &&
                      SHC_OFFSETOF(shcprep_op_desc, op_code) == 0x12,
                  shcprep_operator_layouts);
#endif

#endif // SHCPREP_OPERATORS_H
