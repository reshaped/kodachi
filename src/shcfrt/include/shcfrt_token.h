// Canonical front-end token record, punctuator and character dispatch
// descriptors, keyword initialization table entry, and token classification
// codes shared across the scanner, preprocessor, parser, and semantic
// analyzer.
#ifndef SHCFRT_TOKEN_H
#define SHCFRT_TOKEN_H

#include "shcfrt_types.h"

struct shcfrt_sym;
union shcfrt_binding;
union shcfrt_identifier;
struct shcfrt_macro;

// Binding kinds tested directly on token bindings by the scanner and
// preprocessor. shcfrt_sym.h lists the remaining C symbol binding kinds.
#define SHCFRT_BIND_MACRO 1
#define SHCFRT_BIND_KEYWORD 2

// Punctuator dispatch modes in shcfrt_char_entry.op_mode.
#define SHCFRT_OP_NONE 0
#define SHCFRT_OP_DIRECT 1
#define SHCFRT_OP_SCAN 2

// Indexes of the 45 punctuator descriptors in g_op_table. Semicolon uses its
// own private descriptor outside g_op_table; before R04 g_op_table appends a
// 46th all-zero entry, which from R04 on lives separately in g_empty_op.
#define SHCFRT_OP_COLON 0
#define SHCFRT_OP_COMMA 1
#define SHCFRT_OP_RBRACE 2
#define SHCFRT_OP_LBRACE 3
#define SHCFRT_OP_RPAREN 4
#define SHCFRT_OP_LPAREN 5
#define SHCFRT_OP_LBRACKET 6
#define SHCFRT_OP_RBRACKET 7
#define SHCFRT_OP_DOT 8
#define SHCFRT_OP_COMPLEMENT 9
#define SHCFRT_OP_NOT 10
#define SHCFRT_OP_QUESTION 11
#define SHCFRT_OP_ASSIGN 12
#define SHCFRT_OP_OR 13
#define SHCFRT_OP_STAR 14
#define SHCFRT_OP_AND 15
#define SHCFRT_OP_MINUS 16
#define SHCFRT_OP_PLUS 17
#define SHCFRT_OP_XOR 18
#define SHCFRT_OP_GT 19
#define SHCFRT_OP_LT 20
#define SHCFRT_OP_PERCENT 21
#define SHCFRT_OP_SLASH 22
#define SHCFRT_OP_ARROW 23
#define SHCFRT_OP_DEC 24
#define SHCFRT_OP_INC 25
#define SHCFRT_OP_OR_ASSIGN 26
#define SHCFRT_OP_XOR_ASSIGN 27
#define SHCFRT_OP_AND_ASSIGN 28
#define SHCFRT_OP_SUB_ASSIGN 29
#define SHCFRT_OP_ADD_ASSIGN 30
#define SHCFRT_OP_MOD_ASSIGN 31
#define SHCFRT_OP_DIV_ASSIGN 32
#define SHCFRT_OP_MUL_ASSIGN 33
#define SHCFRT_OP_LOGICAL_OR 34
#define SHCFRT_OP_LOGICAL_AND 35
#define SHCFRT_OP_SHR 36
#define SHCFRT_OP_SHL 37
#define SHCFRT_OP_NE 38
#define SHCFRT_OP_EQ 39
#define SHCFRT_OP_GE 40
#define SHCFRT_OP_LE 41
#define SHCFRT_OP_ELLIPSIS 42
#define SHCFRT_OP_SHL_ASSIGN 43
#define SHCFRT_OP_SHR_ASSIGN 44
#define SHCFRT_OP_COUNT 45

// Character classes returned by classify_cur_char and stored in
// shcfrt_char_entry.char_class.
#define SHCFRT_CHAR_LETTER 1
#define SHCFRT_CHAR_DIGIT 2
#define SHCFRT_CHAR_PUNCT 3
#define SHCFRT_CHAR_SPACE 4
// check_mb_or_invalid_char's class for the hide marker, which no table entry
// has.
#define SHCFRT_CHAR_HIDE_MARKER 5

// Bitmask classes in g_ctype_table[256] used by parse_int_str.
#define SHCFRT_CTYPE_UPPER 0x01
#define SHCFRT_CTYPE_LOWER 0x02
#define SHCFRT_CTYPE_DIGIT 0x04
#define SHCFRT_CTYPE_ALNUM 0x07
#define SHCFRT_CTYPE_SPACE 0x40

// Built-in keyword table size and entry flags. R01 adds aligndata32 as the
// 64th entry.
#if SHC_RELEASE >= 5101
#define SHCFRT_KEYWORD_COUNT 64
#else
#define SHCFRT_KEYWORD_COUNT 63
#endif

#define SHCFRT_KW_C 0x01
#define SHCFRT_KW_DIRECTIVE 0x02
#define SHCFRT_KW_FLOAT 0x04
#define SHCFRT_KW_DOUBLE 0x08
#define SHCFRT_KW_LONG_DOUBLE 0x10

// Separator codes in shcfrt_token.tok_class. Comments classify as space unless
// they hit end-of-input; ordinary end-of-input sets eof_flag to -1.
#define SHCFRT_SPACE 1
#define SHCFRT_NEWLINE 2
#define SHCFRT_COMMENT_EOF 3

// Identifier classification in shcfrt_token.kind (wd->varc). Keywords and
// non-identifiers carry kind 0, distinguished by SHCFRT_IS_KEYWORD.
#define SHCFRT_NAME 1
#define SHCFRT_MACRO_NAME 2

// Literal constant representations in shcfrt_token.lit_kind (wd->conc).
#define SHCFRT_FLOAT 1
#define SHCFRT_INTEGER 2
#define SHCFRT_CHAR 3
#define SHCFRT_STRING 4

// Delimiter codes in shcfrt_token.delim_kind (wd->delc). SHCFRT_STAR is a
// '*', which can start a pointer declarator.
#define SHCFRT_LBRACKET 1
#define SHCFRT_RBRACKET 2
#define SHCFRT_LPAREN 3
#define SHCFRT_RPAREN 4
#define SHCFRT_LBRACE 5
#define SHCFRT_RBRACE 6
#define SHCFRT_COMMA 7
#define SHCFRT_COLON 8
#define SHCFRT_ELLIPSIS 9
#define SHCFRT_SEMICOLON 10
#define SHCFRT_STAR 11

// Operator codes in shcfrt_token.arith_op (wd->artc).
#define SHCFRT_MUL 1
#define SHCFRT_DIV 2
#define SHCFRT_MOD 3
#define SHCFRT_PLUS 4
#define SHCFRT_MINUS 5

// Operator codes in shcfrt_token.rel_op (wd->cmpc).
#define SHCFRT_LT 1
#define SHCFRT_GT 2
#define SHCFRT_LE 3
#define SHCFRT_GE 4
#define SHCFRT_EQ 5
#define SHCFRT_NE 6

// Operator codes in shcfrt_token.shift_op (wd->sftc).
#define SHCFRT_SHL 1
#define SHCFRT_SHR 2

// Operator codes in shcfrt_token.logic_op (wd->logc).
#define SHCFRT_BIT_AND 1
#define SHCFRT_BIT_XOR 2
#define SHCFRT_BIT_OR 3
#define SHCFRT_LOGICAL_AND 4
#define SHCFRT_LOGICAL_OR 5

// Operator codes in shcfrt_token.assign_op (wd->assc).
#define SHCFRT_ASSIGN 1
#define SHCFRT_MUL_ASSIGN 2
#define SHCFRT_DIV_ASSIGN 3
#define SHCFRT_MOD_ASSIGN 4
#define SHCFRT_ADD_ASSIGN 5
#define SHCFRT_SUB_ASSIGN 6
#define SHCFRT_SHL_ASSIGN 7
#define SHCFRT_SHR_ASSIGN 8
#define SHCFRT_AND_ASSIGN 9
#define SHCFRT_XOR_ASSIGN 10
#define SHCFRT_OR_ASSIGN 11

// Codes in shcfrt_token.punct_op (wd->othc). A '*', '&', '+' or '-' takes
// the code of its unary use.
#define SHCFRT_PUNCT_QUESTION 1
#define SHCFRT_PUNCT_INC 2
#define SHCFRT_PUNCT_DEC 3
#define SHCFRT_PUNCT_SIZEOF 4
#define SHCFRT_PUNCT_NOT 5
#define SHCFRT_PUNCT_COMPLEMENT 6
#define SHCFRT_PUNCT_COMMA 7
#define SHCFRT_PUNCT_DOT 8
#define SHCFRT_PUNCT_ARROW 9
#define SHCFRT_PUNCT_COLON 10
#define SHCFRT_PUNCT_STAR 11
#define SHCFRT_PUNCT_AMP 12
#define SHCFRT_PUNCT_PLUS 13
#define SHCFRT_PUNCT_MINUS 14

// Bits of shcfrt_token.decl_flags, which say where a token can stand in a
// declarator. SHCFRT_DECL_START is on '(', '*' and a name, and
// SHCFRT_DECL_DIRECT_START on '(' and a name. SHCFRT_DECL_FOLLOW is on what
// can follow a declarator: ',', ';', '=', ':' and '}'. SHCFRT_DECL_PARAM_END
// is on ',' and ')'. SHCFRT_DECL_ABSTRACT_START is on '(', '[' and '*',
// SHCFRT_DECL_SUFFIX_START on '(' and '[', and SHCFRT_DECL_PARAM_START on
// those three and a name.
#define SHCFRT_DECL_START 0x01
#define SHCFRT_DECL_DIRECT_START 0x04
#define SHCFRT_DECL_FOLLOW 0x08
#define SHCFRT_DECL_PARAM_END 0x10
#define SHCFRT_DECL_ABSTRACT_START 0x20
#define SHCFRT_DECL_SUFFIX_START 0x40
#define SHCFRT_DECL_PARAM_START 0x80

// Bits of shcfrt_token.unary_flags (wd->expc). SHCFRT_UNARY_POSTFIX is on
// what continues a postfix expression: '(', '[', '.', "->", "++" and "--".
// SHCFRT_UNARY_PREFIX is on what begins a unary one: "++", "--", sizeof,
// '!', '~', '*', '&', '+' and '-'.
#define SHCFRT_UNARY_POSTFIX 0x01
#define SHCFRT_UNARY_PREFIX 0x02

// Preprocessor subcodes in shcfrt_token.op_sub.
#define SHCFRT_DIRECTIVE 2
#define SHCFRT_DEFINED 3
#define SHCFRT_STRINGIZE 4
#define SHCFRT_PASTE 5

// Preprocessor directive codes in shcfrt_token.dir_code, copied from keyword
// bindings for #include through #error. For defined, the scanner sets op_sub
// to SHCFRT_DEFINED and leaves dir_code zero.
#define SHCFRT_DIR_INCLUDE 1
#define SHCFRT_DIR_DEFINE 2
#define SHCFRT_DIR_UNDEF 3
#define SHCFRT_DIR_IF 4
#define SHCFRT_DIR_IFDEF 5
#define SHCFRT_DIR_IFNDEF 6
#define SHCFRT_DIR_ELIF 7
#define SHCFRT_DIR_ELSE 8
#define SHCFRT_DIR_ENDIF 9
#define SHCFRT_DIR_LINE 10
#define SHCFRT_DIR_PRAGMA 11
#define SHCFRT_DIR_ERROR 12
#define SHCFRT_DIR_DEFINED 13

// Storage-class keyword codes in shcfrt_token.storage_class (wd->clsc) and the
// corresponding bitmask passed to sm_class.
#define SHCFRT_STORAGE_TYPEDEF 1
#define SHCFRT_STORAGE_EXTERN 2
#define SHCFRT_STORAGE_STATIC 3
#define SHCFRT_STORAGE_AUTO 4
#define SHCFRT_STORAGE_REGISTER 5

#define SHCFRT_CLASS_BIT_TYPEDEF 0x01
#define SHCFRT_CLASS_BIT_EXTERN 0x02
#define SHCFRT_CLASS_BIT_STATIC 0x04
#define SHCFRT_CLASS_BIT_AUTO 0x08
#define SHCFRT_CLASS_BIT_REGISTER 0x10

// Type-specifier and qualifier codes in shcfrt_token.type_spec (wd->typc) and
// the combined bitmask accumulated by tyspec and mk_btyp.
#define SHCFRT_SPEC_CHAR 1
#define SHCFRT_SPEC_SHORT 2
#define SHCFRT_SPEC_INT 3
#define SHCFRT_SPEC_LONG 4
#define SHCFRT_SPEC_SIGNED 5
#define SHCFRT_SPEC_UNSIGNED 6
#define SHCFRT_SPEC_FLOAT 7
#define SHCFRT_SPEC_DOUBLE 8
#define SHCFRT_SPEC_CONST 9
#define SHCFRT_SPEC_VOLATILE 10
#define SHCFRT_SPEC_VOID 11
#define SHCFRT_SPEC_TYPEDEF_NAME 12
#define SHCFRT_SPEC_ENUM 13
#define SHCFRT_SPEC_STRUCT 14
#define SHCFRT_SPEC_UNION 15

#define SHCFRT_TYPE_BIT_CHAR 0x0001
#define SHCFRT_TYPE_BIT_INT 0x0002
#define SHCFRT_TYPE_BIT_SHORT 0x0004
#define SHCFRT_TYPE_BIT_LONG 0x0008
#define SHCFRT_TYPE_BIT_SIGNED 0x0010
#define SHCFRT_TYPE_BIT_UNSIGNED 0x0020
#define SHCFRT_TYPE_BIT_FLOAT 0x0040
#define SHCFRT_TYPE_BIT_DOUBLE 0x0080
#define SHCFRT_TYPE_BIT_CONST 0x0100
#define SHCFRT_TYPE_BIT_VOLATILE 0x0200
#define SHCFRT_TYPE_BIT_QUALIFIERS 0x0300
#define SHCFRT_TYPE_BIT_VOID 0x0400
#define SHCFRT_TYPE_BIT_STRUCT 0x0800
#define SHCFRT_TYPE_BIT_UNION 0x1000
#define SHCFRT_TYPE_BIT_ENUM 0x2000
#define SHCFRT_TYPE_BIT_TYPEDEF_NAME 0x4000
#define SHCFRT_TYPE_BITS_OWN_TYPE                                              \
    (SHCFRT_TYPE_BIT_STRUCT | SHCFRT_TYPE_BIT_UNION | SHCFRT_TYPE_BIT_ENUM |   \
     SHCFRT_TYPE_BIT_TYPEDEF_NAME)
#define SHCFRT_TYPE_SPECIFIER_BITS 0xfcff

// Control-statement keyword codes in shcfrt_token.stmt_kw (wd->ctrc).
#define SHCFRT_STMT_DO 1
#define SHCFRT_STMT_WHILE 2
#define SHCFRT_STMT_FOR 3
#define SHCFRT_STMT_SWITCH 4
#define SHCFRT_STMT_CASE 5
#define SHCFRT_STMT_DEFAULT 6
#define SHCFRT_STMT_BREAK 7
#define SHCFRT_STMT_CONTINUE 8
#define SHCFRT_STMT_IF 9
#define SHCFRT_STMT_RETURN 10
#define SHCFRT_STMT_GOTO 11
#define SHCFRT_STMT_ELSE 12

// Bit 0 of shcfrt_token.flags_34 (wd->tokf): set when the token's spelling
// resides in g_sym_hash_tbl rather than a private aligned copy.
#define SHCFRT_TOK_HAS_BUCKET 0x01

// Bits of shcfrt_token.expr_flags (wd->stac), which say what a token can
// begin. SHCFRT_EXPR_START is on what can begin an expression. The others
// are on what begins each other kind of statement: case and default, '{',
// ';', if and switch, the loops, and the jumps. SHCFRT_EXPR_OTHER_STMT has
// all six.
#define SHCFRT_EXPR_START 0x01
#define SHCFRT_EXPR_LABEL_STMT 0x02
#define SHCFRT_EXPR_COMPOUND_STMT 0x04
#define SHCFRT_EXPR_EMPTY_STMT 0x08
#define SHCFRT_EXPR_SELECT_STMT 0x10
#define SHCFRT_EXPR_ITER_STMT 0x20
#define SHCFRT_EXPR_JUMP_STMT 0x40
#define SHCFRT_EXPR_OTHER_STMT 0x7e

// Punctuator attribute template in g_op_table. scan_punctuator copies the
// first 12 bytes onto shcfrt_token.arith_op..const_type and the trailing 4
// bytes onto shcfrt_token.tok_class..mrec.
typedef struct shcfrt_op_desc {
    signed char arith_op;
    signed char rel_op;
    signed char shift_op;
    unsigned char logic_op;
    unsigned char assign_op;
    unsigned char punct_op;
    unsigned char delim_kind;
    unsigned char decl_flags;
    unsigned char expr_flags;
    unsigned char unary_flags;
    unsigned char lit_kind;
    unsigned char const_type;
    unsigned char tok_class;
    unsigned char op_sub;
    signed char dir_code;
    signed char mrec;
} shcfrt_op_desc;

// ASCII dispatch row in g_char_table[128]. SHCFRT_OP_DIRECT copies op_desc
// directly; SHCFRT_OP_SCAN invokes op_fn to consume a single- or
// multi-character punctuator (or diagnose '$', '@', '\\', '`', and '#').
typedef struct shcfrt_char_entry {
    signed char char_class;
    unsigned char op_mode;
    unsigned char pad_02[2];
    shcfrt_op_desc *op_desc;
    shcfrt_op_desc *(SHC_CDECL *op_fn)(void);
} shcfrt_char_entry;

// Built-in keyword and predefined constant initializer row in g_kw_init_table.
// init_builtin_keywords adapts floating-point constants to the request's FPU
// mode and copies data[0..15] onto the keyword binding starting at kind.
typedef struct shcfrt_keyword_init {
    int len;
    char *name;
    unsigned char data[16];
} shcfrt_keyword_init;

// Unified front-end token record (0x44 bytes on 32-bit x86). dump_cur_tok_debug
// prints these fields under Hitachi's short trace labels: varc (kind), clsc
// (storage_class), typc (type_spec), ctrc (stmt_kw), artc (arith_op), cmpc
// (rel_op), sftc (shift_op), logc (logic_op), assc (assign_op), othc
// (punct_op), delc (delim_kind), stac (expr_flags), expc (unary_flags), conc
// (lit_kind), codc (const_type), and tokf (flags_34).
typedef struct shcfrt_token {
    char *text;
    int len;
    int hash;
    union {
        union shcfrt_binding *scanner;
        struct shcfrt_sym *symbol;
        union shcfrt_identifier *identifier;
        struct shcfrt_macro *macro;
    } sym;
    unsigned char kind;
    signed char storage_class;
    signed char type_spec;
    unsigned char stmt_kw;
    signed char arith_op;
    signed char rel_op;
    signed char shift_op;
    unsigned char logic_op;
    unsigned char assign_op;
    unsigned char punct_op;
    unsigned char delim_kind;
    unsigned char decl_flags;
    unsigned char expr_flags;
    unsigned char unary_flags;
    unsigned char lit_kind;
    unsigned char const_type;
    int int_val;
    union {
        unsigned char bytes[12];
        int words[3];
    } fp;
    short file_no;
    unsigned short line_no;
    unsigned char flags_34;
    signed char eof_flag;
    unsigned char tok_class;
    unsigned char op_sub;
    signed char dir_code;
    signed char mrec;
    short kw_index;
    int list_no;
    int raw_len;
} shcfrt_token;

// Four-byte word count passed to zero_dwords and copy_dwords for a token.
#define SHCFRT_TOKEN_WORDS ((int)(sizeof(shcfrt_token) / 4))

// True when token variable t holds an unshadowed C keyword or directive
// keyword. Evaluates t more than once.
#define SHCFRT_IS_KEYWORD(t)                                                   \
    ((t).kind == 0 && (t).sym.macro != 0 &&                                    \
     ((const signed char *)(t).sym.macro)[2 * (int)sizeof(void *)] ==          \
         SHCFRT_BIND_KEYWORD)

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcfrt_op_desc) == 0x10 &&
                      SHC_OFFSETOF(shcfrt_op_desc, tok_class) == 0x0c &&
                      SHC_OFFSETOF(shcfrt_op_desc, mrec) == 0x0f &&
                      sizeof(shcfrt_char_entry) == 0x0c &&
                      SHC_OFFSETOF(shcfrt_char_entry, op_desc) == 0x04 &&
                      SHC_OFFSETOF(shcfrt_char_entry, op_fn) == 0x08 &&
                      sizeof(shcfrt_keyword_init) == 0x18 &&
                      SHC_OFFSETOF(shcfrt_keyword_init, data) == 0x08 &&
                      sizeof(shcfrt_token) == 0x44 &&
                      SHC_OFFSETOF(shcfrt_token, sym) == 0x0c &&
                      SHC_OFFSETOF(shcfrt_token, kind) == 0x10 &&
                      SHC_OFFSETOF(shcfrt_token, arith_op) == 0x14 &&
                      SHC_OFFSETOF(shcfrt_token, int_val) == 0x20 &&
                      SHC_OFFSETOF(shcfrt_token, fp) == 0x24 &&
                      SHC_OFFSETOF(shcfrt_token, file_no) == 0x30 &&
                      SHC_OFFSETOF(shcfrt_token, flags_34) == 0x34 &&
                      SHC_OFFSETOF(shcfrt_token, tok_class) == 0x36 &&
                      SHC_OFFSETOF(shcfrt_token, kw_index) == 0x3a &&
                      SHC_OFFSETOF(shcfrt_token, list_no) == 0x3c &&
                      SHC_OFFSETOF(shcfrt_token, raw_len) == 0x40,
                  shcfrt_token_layout);
#endif

#endif // SHCFRT_TOKEN_H
