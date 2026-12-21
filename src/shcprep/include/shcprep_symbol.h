// The two lists a lookup walks. A hash chain holds one bucket for each
// spelling. A bucket holds the symbols that share that spelling, with
// macros ahead of keywords.
#ifndef SHCPREP_SYMBOL_H
#define SHCPREP_SYMBOL_H

#include "shcprep_types.h"

// Macro names, keywords and the .id file's names all hash with
// hash_identifier, into this many slots.
#define SHCPREP_HASH_SLOTS 1024

// A lookup sees at most this many bytes of an identifier.
#define SHCPREP_MACRO_NAME_LIMIT 250

// A symbol's kind is also its bit in lookup_symbol's mask.
#define SHCPREP_SYM_MACRO 1
#define SHCPREP_SYM_KEYWORD 2
#define SHCPREP_SYM_BOTH (SHCPREP_SYM_MACRO | SHCPREP_SYM_KEYWORD)

// A fresh symbol has subkind zero. Only an object-like macro gets
// SHCPREP_MACRO_EMPTY. A function-like macro keeps its parameters even
// when the replacement list is empty.
#define SHCPREP_MACRO_UNDEFINED 0
#define SHCPREP_MACRO_EMPTY 1
#define SHCPREP_MACRO_OBJECT 2
#define SHCPREP_MACRO_FUNCTION 3
#define SHCPREP_MACRO_PREDEFINED 4

// With ENABLED clear the word can scan as an identifier. COPY_NAME
// gives that identifier its own text instead of borrowing g_ident_buf.
#define SHCPREP_KW_ENABLED 1
#define SHCPREP_KW_COPY_NAME 2

typedef struct shcprep_symbol shcprep_symbol;

// prev_or_slot points at the link to this bucket, either the hash table
// slot or the previous bucket's next. is_head records insertion at the
// head. Removing that bucket sets flag_08 in its successor, which leaves
// is_head clear. No code reads flag_08.
typedef struct shcprep_symbol_bucket {
    struct shcprep_symbol_bucket *next;
    struct shcprep_symbol_bucket **prev_or_slot;
    unsigned char flag_08;
    unsigned char is_head;
    short name_len;
    char *name; // The bucket owns name_len bytes, without a required NUL.
    shcprep_symbol *sym_list;
} shcprep_symbol_bucket;

// A macro call borrows each formal parameter's name for its argument.
typedef struct shcprep_macro_param {
    char *name; // The name takes name_len bytes with no NUL.
    struct shcprep_macro_param *next;
    short name_len;
    short pad_0a;
} shcprep_macro_param;

// The first symbol links back to its bucket. Each later symbol links
// to its predecessor. init_keywords preserves both links but overwrites
// is_head with the table byte.
typedef union shcprep_symbol_link {
    shcprep_symbol_bucket *bucket;
    shcprep_symbol *prev;
} shcprep_symbol_link;

// A macro's body_len excludes the newline that #define appends or the
// NUL that a command-line definition appends. An empty replacement has
// a null body. A predefined macro borrows its name from g_predef_macros
// as its body. A keyword shares the fields through dir_op.
struct shcprep_symbol {
    shcprep_symbol *next;
    shcprep_symbol_link back;
    signed char kind;
    unsigned char is_head;
    signed char subkind;
    unsigned char dir_op;
    char *body;
    short body_len;
    short param_cnt;
    shcprep_macro_param *params;
};

// init_keywords copies four words from the keyword table over kind
// through u. The keyword copy in lookup_ident puts kw_word0 at varc and
// kw_words at assc, leaving the word at artc untouched. A named operator
// in a value scan takes three words from its descriptor starting at artc.
// Neither test that leads to ident.rec can succeed after lookup_symbol
// returns.
typedef struct shcprep_keyword {
    shcprep_symbol *next;
    shcprep_symbol_link back;
    signed char kind;
    unsigned char is_head;
    unsigned char flags;
    signed char dir_op;
    int kw_word0;
    union {
        int kw_words[2];
        struct {
#if defined(_M_IX86) || defined(__i386__)
            int pad_10;
#endif
            shcprep_symbol_bucket *rec;
        } ident;
    } u;
    short kw_index;
    short kw_code;
} shcprep_keyword;

// Only keywords come from this pool. The hash chain sees the symbol
// prefix and the scanner reads the full keyword.
typedef union shcprep_keyword_slot {
    shcprep_symbol symbol;
    shcprep_keyword keyword;
} shcprep_keyword_slot;

SHC_STATIC_ASSERT(SHC_OFFSETOF(shcprep_keyword, kind) ==
                          SHC_OFFSETOF(shcprep_symbol, kind) &&
                      SHC_OFFSETOF(shcprep_keyword, kw_index) ==
                          SHC_OFFSETOF(shcprep_keyword, kind) + 16,
                  shcprep_keyword_copy);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcprep_symbol_bucket) == 0x14 &&
                      SHC_OFFSETOF(shcprep_symbol_bucket, name) == 0x0c &&
                      SHC_OFFSETOF(shcprep_symbol_bucket, sym_list) == 0x10 &&
                      sizeof(shcprep_macro_param) == 0x0c &&
                      SHC_OFFSETOF(shcprep_macro_param, name_len) == 0x08 &&
                      sizeof(shcprep_symbol) == 0x18 &&
                      SHC_OFFSETOF(shcprep_symbol, kind) == 0x08 &&
                      SHC_OFFSETOF(shcprep_symbol, body) == 0x0c &&
                      SHC_OFFSETOF(shcprep_symbol, params) == 0x14,
                  shcprep_symbol_layout);
SHC_STATIC_ASSERT(sizeof(shcprep_keyword_slot) == 0x1c &&
                      SHC_OFFSETOF(shcprep_keyword, flags) == 0x0a &&
                      SHC_OFFSETOF(shcprep_keyword, dir_op) == 0x0b &&
                      SHC_OFFSETOF(shcprep_keyword, kw_word0) == 0x0c &&
                      SHC_OFFSETOF(shcprep_keyword, u) == 0x10 &&
                      SHC_OFFSETOF(shcprep_keyword, kw_code) == 0x1a,
                  shcprep_keyword_layout);
#endif

#endif // SHCPREP_SYMBOL_H
