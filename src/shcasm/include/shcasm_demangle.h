// The C++ demangler, which writes a C++ program's mangled symbols as C++ in
// the comments beside their labels: the codes of a mangled name, the tables
// that spell them, and the buffers, pools and stacks its two passes work in
// (platform/demangle_*.c and r32/decimal.c). R10 has no demangler.
//
// A mangled name is a name, "__" and a form. A function's form is 'F' and
// its argument types, as "f__Fi" for f(int). A class before the 'F' makes
// it a member function, 'C' and 'V' before the 'F' make it const and
// volatile, and a class alone is a data member.
//
// A type is its declarators, then its qualifiers, then its base: "PCc" is
// const char*. A function type is 'F', its argument types, '_' and its
// return type, so "PFi_v" is void(*)(int).
#ifndef SHCASM_DEMANGLE_H
#define SHCASM_DEMANGLE_H

#include "shcasm_crt.h"

#if SHC_RELEASE >= 5026
#define SHCASM_HAS_DEMANGLER 1
#else
#define SHCASM_HAS_DEMANGLER 0
#endif

#if SHCASM_HAS_DEMANGLER

// From R31 on, the original checks no allocation of the demangler's, and
// the functions that allocate a buffer return nothing. Earlier releases
// check each one, and so does every native build.
#if SHC_RELEASE >= 5031 && defined(_MSC_VER)
#define SHCASM_DM_CHECK_ALLOC 0
#define SHCASM_DM_ALLOC_RESULT void
#else
#define SHCASM_DM_CHECK_ALLOC 1
#define SHCASM_DM_ALLOC_RESULT int
#endif

// Make a call that may allocate a buffer. Where allocations are checked, a
// call that fails returns -1 from the function that makes it.
#if SHCASM_DM_CHECK_ALLOC
#define SHCASM_DM_TRY(call)                                                    \
    if ((call) == -1) {                                                        \
        return -1;                                                             \
    }
#else
#define SHCASM_DM_TRY(call) call
#endif

// demangle_function_args's result where pool 3 can't be allocated.
#define SHCASM_DM_NO_MEMORY 2
// The most bytes a function type's return type, or the rest of it, may
// format to.
#define SHCASM_DM_FUNC_PART_MAX 1024
// The bytes of a saved type's "$$nnn".
#define SHCASM_DM_SAVED_TAG_LEN 5

// The type of a mangled name's bytes. From R31 on, demangle_function_args
// cuts the name where its arguments end, so they aren't const.
#if SHC_RELEASE >= 5031
#define SHCASM_DM_MANGLED char
#else
#define SHCASM_DM_MANGLED const char
#endif

// The rows of each table. R31 adds the type code 'b', for bool, to the
// codes and the builtins.
#if SHC_RELEASE >= 5031
#define SHCASM_DM_TYPE_COUNT 34
#define SHCASM_DM_BUILTIN_COUNT 11
#else
#define SHCASM_DM_TYPE_COUNT 33
#define SHCASM_DM_BUILTIN_COUNT 10
#endif
#define SHCASM_DM_QUAL_COUNT 4
#define SHCASM_DM_DECL_COUNT 4
#define SHCASM_DM_OP_COUNT 42
#define SHCASM_DM_SPECIAL_OP_COUNT 2

// The kinds of code in a mangled type. g_dm_code_table gives each code's.
// 'U', 'C', 'V' or 'S': unsigned, const, volatile or signed.
#define SHCASM_DM_CODE_QUALIFIER 1
// A builtin type's letter, as 'i' for int, or 'm' and an enum's name.
#define SHCASM_DM_CODE_BUILTIN 2
// 'P' or 'R', a pointer or a reference.
#define SHCASM_DM_CODE_POINTER 3
// 'F', which starts a function's argument types.
#define SHCASM_DM_CODE_FUNCTION 4
// A digit, which starts a name's length, as "3Foo".
#define SHCASM_DM_CODE_NAME 5
// 'A', which starts an array's dimension, as "A10_".
#define SHCASM_DM_CODE_ARRAY 6
// 'M', which starts a member pointer's class, as "M3Foo".
#define SHCASM_DM_CODE_MEMBER_POINTER 7
// 'T', which names an earlier argument's type, as "T1" for the first.
#define SHCASM_DM_CODE_BACKREF 8
// '$', which starts the "$$nnn" that names a saved type. No mangled name
// has one: demangle_function_args writes it.
#define SHCASM_DM_CODE_SAVED 9
// '_', which ends a function type's arguments.
#define SHCASM_DM_CODE_ARGS_END 10
// 'Q', which starts a qualified name, as "Q2__1A1B" for A::B.
#define SHCASM_DM_CODE_QUALIFIED_NAME 11

// The forms demangle_classify_suffix finds after a mangled name's "__". A
// const form's 'C' may be any run of 'C' and 'V', as "CV" or "V".
// A function in no class, as "Fi".
#define SHCASM_DM_FUNC 0
// A member function of A::B, as "Q2__1A1BFi".
#define SHCASM_DM_Q_METHOD 1
// A member function of A, as "1AFi".
#define SHCASM_DM_METHOD 2
// A data member of A, as "1A".
#define SHCASM_DM_DATA 3
// A data member of A::B, as "Q2__1A1B".
#define SHCASM_DM_Q_DATA 4
// A const function in no class, as "CFi".
#define SHCASM_DM_CV_FUNC 5
// A const member function of A::B, as "Q2__1A1BCFi".
#define SHCASM_DM_Q_CV_METHOD 6
// A const member function of A, as "1ACFi".
#define SHCASM_DM_CV_METHOD 7

// The bytes of each local buffer that holds a mangled name or a part of
// one. Nothing checks a name against it.
#define SHCASM_DM_NAME_SIZE 256

// From R31 on, the most digits a name's length or a qualified name's count
// may have. Earlier releases write a longer one past the bytes that hold
// it.
#define SHCASM_DM_MAX_DIGITS 19

// The bytes of the buffer that holds a back-reference's index, or a saved
// type's, as digits.
#define SHCASM_DM_INDEX_SIZE 12

// A row of g_dm_code_table: a code of a mangled type and its kind.
typedef struct shcasm_demangle_code {
    // The code as a string of one byte.
    const char *code;
    short kind;
    short pad_06;
} shcasm_demangle_code;

// A row of the other tables: a mangled code and the C++ text it stands
// for, as "U" and "unsigned".
typedef struct shcasm_demangle_pair {
    const char *code;
    const char *text;
} shcasm_demangle_pair;

extern shcasm_demangle_code g_dm_code_table[];
extern shcasm_demangle_pair g_dm_qual_table[];
extern shcasm_demangle_pair g_dm_builtin_table[];
// The declarators 'P', 'R', 'F' and 'M'. 'F' is ")(", which closes a
// function type's declarators and opens its arguments.
extern shcasm_demangle_pair g_dm_decl_table[];
// The operators, each by its whole mangled name, as "__pl" for operator+.
extern shcasm_demangle_pair g_dm_op_table[];
// "__ct" and "__dt", with what a constructor's and a destructor's name put
// before their class's: nothing and "~".
extern shcasm_demangle_pair g_dm_special_op_table[];

// A demangle buffer: a string that grows as it is appended to.
typedef struct shcasm_demangle_buf {
    char *data;
    // The capacity, which doubles until an appended text and its NUL fit.
    int cap;
    // The text's length, without its NUL.
    int len;
} shcasm_demangle_buf;

// The demangle buffers, by the number that selects each. Any number but the
// first two selects g_dm_func_part_buf.
// demangle_cpp_symbol's result.
#define SHCASM_DM_BUF_NAME 1
extern shcasm_demangle_buf g_dm_name_buf;
// A function's argument types or a conversion's type, in C++.
#define SHCASM_DM_BUF_TYPES 2
extern shcasm_demangle_buf g_dm_types_buf;
// A function type's return type, then the rest of it, in C++.
#define SHCASM_DM_BUF_FUNC_PART 3
extern shcasm_demangle_buf g_dm_func_part_buf;
// A buffer's first capacity.
#define SHCASM_DM_BUF_FIRST_CAP 1024

// The bytes of strings in a pool's block. No string is split between two
// blocks, and nothing checks that one fits in a block of its own.
#define SHCASM_DM_POOL_BLOCK_SIZE 2048

// A block of pool 1 or pool 2.
typedef struct shcasm_demangle_pool_block {
    struct shcasm_demangle_pool_block *next;
    // The bytes of data that the block's strings fill.
    int used;
    char data[SHCASM_DM_POOL_BLOCK_SIZE];
} shcasm_demangle_pool_block;

// A block of pool 3, which keeps only its newest block's fill, in
// g_pool3_used.
typedef struct shcasm_demangle_pool3_block {
    struct shcasm_demangle_pool3_block *next;
    char data[SHCASM_DM_POOL_BLOCK_SIZE];
} shcasm_demangle_pool3_block;

// Pool 1 holds the texts of g_fmt_stack, and pool 2 those of g_arg_types.
// demangle_type_list starts both and frees both. A call of its that fails
// leaves them allocated, and the next call drops them unfreed.
extern shcasm_demangle_pool_block *g_pool1_head;
extern shcasm_demangle_pool_block *g_pool2_head;
// The newest block of each. VC4.1, R26 to R03, builds intern_pool1_string
// and intern_pool2_string only with the two volatile. With them plain, it
// reads the cursor twice for the copy's address, where the original reads it
// once, into EBP. VC6, R04 to R13, builds them only with the two plain. With
// them volatile, it reads the cursor again after the test for a new block,
// where the original keeps it in EAX.
#if SHC_VC4
#define SHCASM_VC4_VOLATILE volatile
#else
#define SHCASM_VC4_VOLATILE
#endif
extern shcasm_demangle_pool_block *SHCASM_VC4_VOLATILE g_pool1_cur;
extern shcasm_demangle_pool_block *SHCASM_VC4_VOLATILE g_pool2_cur;
// Pool 3 holds the texts of g_saved_types. demangle_function_args starts
// it and frees it. A return before its list is formatted leaves it
// allocated.
extern shcasm_demangle_pool3_block *g_pool3_head;
extern shcasm_demangle_pool3_block *g_pool3_cur;
extern int g_pool3_used;

// The text the demangler puts between and around the parts of a name. VC6,
// R04 to R13, builds demangle_cpp_symbol only with these below the buffers.
// Above them, it reloads two registers after a strcat in the other order.
extern char g_str_comma[];
extern char g_str_const[];
extern char g_str_enum_sp[];
extern char g_str_lparen[];
extern char g_str_memptr_sep[];
extern char g_str_operator_sp[];
extern char g_str_rparen[];
// The format of a saved type's tag, "$$%03d".
extern char g_str_saved_fmt[];
extern char g_str_scope_sep[];
extern char g_str_space_dm[];
extern char g_str_volatile[];

// A slot of a stack or a table: a text its pool or buffer holds, and a
// kind.
typedef struct shcasm_demangle_slot {
    short kind;
    short pad_02;
    char *text;
} shcasm_demangle_slot;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcasm_demangle_code) == 0x08 &&
                      SHC_OFFSETOF(shcasm_demangle_code, kind) == 0x04 &&
                      sizeof(shcasm_demangle_pair) == 0x08 &&
                      SHC_OFFSETOF(shcasm_demangle_pair, text) == 0x04 &&
                      sizeof(shcasm_demangle_buf) == 0x0c &&
                      SHC_OFFSETOF(shcasm_demangle_buf, cap) == 0x04 &&
                      SHC_OFFSETOF(shcasm_demangle_buf, len) == 0x08 &&
                      sizeof(shcasm_demangle_pool_block) == 0x808 &&
                      SHC_OFFSETOF(shcasm_demangle_pool_block, used) == 0x04 &&
                      SHC_OFFSETOF(shcasm_demangle_pool_block, data) == 0x08 &&
                      sizeof(shcasm_demangle_pool3_block) == 0x804 &&
                      SHC_OFFSETOF(shcasm_demangle_pool3_block, data) == 0x04 &&
                      sizeof(shcasm_demangle_slot) == 0x08 &&
                      SHC_OFFSETOF(shcasm_demangle_slot, text) == 0x04,
                  shcasm_demangle_layouts);
#endif

// The slots of each stack and table. Nothing checks an index against it.
#define SHCASM_DM_SLOT_COUNT 256
// The kind of a slot of g_arg_types or g_saved_types that holds a type.
#define SHCASM_DM_SLOT_FILLED 1
// The kinds flush_fmt_stack tells apart in g_fmt_stack. A slot of any
// other token has kind 0, except slot 0, which may keep an earlier one.
// A builtin, enum or class, with its qualifiers.
#define SHCASM_DM_FMT_BASE_TYPE 2
// A member pointer's class and "::*".
#define SHCASM_DM_FMT_MEMBER_SCOPE 7

// demangle_function_args's tokens, each as the mangled name spells it. The
// texts are in g_parse_str_buf, but for a saved type's tag, which is in
// g_tag_str_buf.
extern shcasm_demangle_slot g_parse_stack[];
// The C++ texts of one argument's declarators and base, which
// flush_fmt_stack writes from the top down.
extern shcasm_demangle_slot g_fmt_stack[];
// The C++ text of each function type that demangle_function_args has
// formatted, by the index its "$$nnn" gives. The kinds outlive pool 3, so
// a tag read after that function returns names freed text.
extern shcasm_demangle_slot g_saved_types[];
extern int g_saved_type_count;
// The C++ text of each argument that one call of demangle_type_list has
// recorded, which a 'T' in a later argument names by its place here.
extern shcasm_demangle_slot g_arg_types[];
extern int g_arg_type_count;

// The fixed buffers. Nothing bounds what is written to any of them.
// The texts of g_parse_stack's tokens, each with its NUL, and where the
// next one goes.
extern char g_parse_str_buf[];
extern int g_parse_str_pos;
// The saved types' tags, likewise.
extern char g_tag_str_buf[];
extern int g_tag_str_pos;
// demangle_function_args's current token, then a function type's C++ text
// as its two parts are joined.
extern char g_dm_tok_buf[];
// The mangled text demangle_function_args hands to demangle_type_list.
extern char g_dm_expr_buf[];
// demangle_type_list's current token in C++, as "*", "[10]", "Foo::*" or
// "const int".
extern char g_dm_fmt_tok[];
// The argument that flush_fmt_stack has written for demangle_type_list.
extern char g_dm_fmt_out[];
// An array's declarators in parentheses, as "(*)".
extern char g_dm_arr_buf[];
// format_member_ptr_scope's class.
extern char g_dm_memptr_buf[];
// format_qualified_name's current part.
extern char g_dm_qual_part_buf[];
// demangle_class_prefix's current part.
extern char g_dm_cls_part_buf[];
// demangle_cpp_symbol's class as a scope, as "A::B::".
extern char g_dm_scope_str_buf[];
// demangle_cpp_symbol's "const" and "volatile" for a function.
extern char g_dm_qual_str_buf[];

// Set the demangle buffers unallocated, each with a capacity of
// SHCASM_DM_BUF_FIRST_CAP bytes. It must run before any other function
// here: append_demangle_buf never ends on a capacity of 0.
void SHC_CDECL init_demangler(void);

// Free the demangle buffers. Their data pointers stay set, so only
// init_demangler may follow.
void SHC_CDECL cleanup_demangler(void);

// Write mangled in C++ to the name buffer. Return 0 with *out_ptr pointing
// at the text, which is good until the next call. Return -1, and leave
// *out_ptr as it was, where mangled doesn't start with "__", has no form
// after a later "__", or has a class or a type that fails to format.
//
// A caller puts a '_' of its own before a symbol that has one. The name
// runs from mangled[1] to the form's "__". As "__ct" or "__dt" in a member
// function it is the class's constructor or destructor. As a code of
// g_dm_op_table it is an operator, and as "__op" and a type a conversion.
// Any other name is written without its first byte. So "__f__Fi" gives
// "f(int)", and "___pl__1AFi" gives "A::operator+(int)".
//
// From R31 on, a "__" that starts no form is passed by one byte, so
// "__a___Fv" gives "a_(void)". Earlier releases pass both underscores, and
// find no form in it. From R31 on, too, demangle_function_args may cut
// mangled, and the cut stays where the call then fails.
//
// mangled and its NUL must fit in SHCASM_DM_NAME_SIZE bytes. A conversion's
// type isn't scanned before it is formatted. So a name in it is read by
// its length alone, even past the end of the local copy it is read from.
// Where allocations are checked, a buffer that can't be allocated returns
// -1. Before R31, pool 3 failing returns SHCASM_DM_NO_MEMORY.
short SHC_CDECL demangle_cpp_symbol(SHCASM_DM_MANGLED *mangled,
                                    char **out_ptr);

// Format the mangled class at src, as "Q2__1A1B" for A::B or "1B" for B.
// scope_out gets each part with "::" after it, as "A::B::", and last_out
// the last part, as "B". Return 0. Return -1 for a count of 0 or a part
// whose length is 0, and from R31 on for a count of more than
// SHCASM_DM_MAX_DIGITS digits.
//
// src must have passed scan_qualified_name_raw or
// scan_length_prefixed_ident. The two bytes after a 'Q' and its count are
// skipped unread, and each part is copied by its length alone.
short SHC_CDECL demangle_class_prefix(const unsigned char *src,
                                      char *scope_out,
                                      char *last_out);

// Return the form of src, the part of a mangled name after its "__", or -1
// for none. A form with a class copies the class to class_out as src
// spells it, and any other form leaves class_out empty. A const form
// copies its 'C' and 'V' codes to qual_out, which a call that returns -1
// may write too. *len_out gets the bytes of the class and those codes,
// which end at a function's 'F'.
//
// A function's first argument must be a type code other than 'F', 'T', '$'
// or '_'. A data member's class must end src.
short SHC_CDECL demangle_classify_suffix(const char *src,
                                         char *class_out,
                                         char *qual_out,
                                         int *len_out);

// Copy the run of 'C' and 'V' at the start of src to dst, as "CV" of
// "CVFi", and store its length in *consumed_out. Return 0 where an 'F'
// follows the run, and -1 where not. Both outputs are set either way.
short SHC_CDECL scan_func_qualifiers(const char *src, char *dst,
                                     int *consumed_out);

// Write the argument types at src, the part of a function's name after its
// 'F', to demangle buffer buf_id in C++, as "int,char*" for "iPc".
//
// Each function type among them is formatted first and saved in
// g_saved_types. Its "$$nnn", the index there, takes its place in the
// list, which demangle_type_list then formats. So "PFi_v" becomes "$$000",
// which gives "void(*)(int)". A function type ends at the first builtin,
// enum or class after its '_'. So one whose return type is a
// back-reference fails, as "PFi_T1" does. One whose return type is itself
// a function type is cut short: "PFi_PFv_v" gives "void(*)(int,(*)(void))".
// "PFi_PFPFv_v_v" looks for a '_' that an earlier fold has cleared, and
// reads on through slots of g_parse_stack that hold no token.
//
// buf_id must hold data, as ensure_demangle_buf leaves it. Return
// demangle_type_list's result for the list. Return -1 where src holds a
// code that is no type code or a token that fails to scan, as "3Fo" does.
// Return -1 too where a part of a function type fails to format or takes
// more than SHCASM_DM_FUNC_PART_MAX bytes. Where allocations are checked,
// pool 3 failing returns SHCASM_DM_NO_MEMORY, and the function-part buffer
// failing -1. A return before the list is formatted leaves pool 3
// allocated, and the next call drops it unfreed.
//
// From R31 on, a '_' with nothing but digits after it ends the list, and
// src is cut there: "i_42" reads as "i".
short SHC_CDECL demangle_function_args(SHCASM_DM_MANGLED *src,
                                       int buf_id);

// Write the types at src to demangle buffer buf_id in C++, with a comma
// between two, as "int,char*" for "iPc". The buffer is emptied first, and
// so is g_arg_types: each type written is recorded there for the
// back-references after it, a saved type as one argument. Before R31, a
// type that is itself a back-reference isn't recorded. So "iT1cT2" gives
// "int,int,char,char", and from R31 on "int,int,char,int".
//
// An 'F' writes "(", the declarators before it and ")(", and nothing
// closes its arguments: "PFi" gives "(*)(int". demangle_function_args adds
// the ")". An 'F' with no declarator before it fails.
//
// buf_id must hold data, as ensure_demangle_buf leaves it. Return 0. Return
// -1 where a type fails to format or src holds a '_' or a byte that is no
// type code. That return leaves pools 1 and 2 allocated, and the next call
// drops them unfreed.
short SHC_CDECL demangle_type_list(const char *src, int buf_id);

#if SHC_RELEASE >= 5031
// Return 1 where str is one or more decimal digits and nothing else, and 0
// where not.
int SHC_CDECL demangle_is_decimal(const unsigned char *str);
#endif

// Store the decimal value of str in *val_out and its length in
// *digits_out. str must hold digits alone: every byte before its NUL
// counts as one. Nothing checks the value against an int's range, and the
// readers below refuse only a length or count of 0: one that wraps to a
// negative number passes.
void SHC_CDECL parse_decimal_len(const unsigned char *str,
                                 int *val_out, int *digits_out);

// demangle_function_args's readers. Each copies the token at src to dst as
// src spells it, stores the bytes it read in *consumed_out and returns 0.
// Each returns -1 where src holds no such token, with *consumed_out as it
// was.

// Copy the name at src with its length, so "3Foo" stays "3Foo". Return -1
// for a length of 0 or none, for a name shorter than its length, and from
// R31 on for a length of more than SHCASM_DM_MAX_DIGITS digits.
short SHC_CDECL scan_length_prefixed_ident(const unsigned char *src,
                                           char *dst,
                                           int *consumed_out);

// Copy the qualified name at src, as "Q2__1A1B". Return -1 for a count of
// 0 or none, for no "__" after the count, for a part that
// scan_length_prefixed_ident refuses, and from R31 on for a count of more
// than SHCASM_DM_MAX_DIGITS digits.
short SHC_CDECL scan_qualified_name_raw(const unsigned char *src,
                                        char *dst,
                                        int *consumed_out);

// Copy the array dimensions at src, so "A10_A20_i" gives "A10_A20_". Each
// dimension is whatever lies before its '_'. Return -1 where src ends
// before an element type follows a '_'.
short SHC_CDECL scan_array_dim_raw(const char *src, char *dst,
                                   int *consumed_out);

// Copy the back-reference at src, as "T2". From R31 on it is the 'T' and
// at most one digit, and a digit after that starts the next argument.
// Earlier releases copy every digit. Return -1 only where src ends after
// its 'T'.
short SHC_CDECL scan_backref_token(const unsigned char *src,
                                   char *dst, int *consumed_out);

// Copy the 'M' at src and the class after it, so "M3Fooi" gives "M3Foo".
// Return -1 where no class follows the 'M'.
short SHC_CDECL scan_member_ptr_raw(const unsigned char *src,
                                    char *dst, int *consumed_out);

// demangle_type_list's readers. Each writes the token at src to dst in
// C++, stores the bytes it read in *consumed_out and returns 0. Each
// returns -1 where it can't, with *consumed_out as it was.

// Copy the name at src without its length, so "3Foo" gives "Foo". Return
// -1 for a length of 0 or none, and from R31 on for a length of more than
// SHCASM_DM_MAX_DIGITS digits. The name is copied by its length alone,
// even past src's NUL.
short SHC_CDECL extract_length_prefixed_ident(const unsigned char *src,
                                              char *dst,
                                              int *consumed_out);

// Write the qualified name at src, so "Q2__1A1B" gives "A::B". Return -1
// for a count of 0 or none, for a part that extract_length_prefixed_ident
// refuses, and from R31 on for a count of more than SHCASM_DM_MAX_DIGITS
// digits. The two bytes after the count, where the "__" should be, are
// skipped unread. Each part is copied by its length alone, even past src's
// NUL. So where src ends inside those two bytes or a part, the next part
// starts past src's end. *consumed_out counts every byte the parts take,
// and can pass src's end.
short SHC_CDECL format_qualified_name(const unsigned char *src,
                                      char *dst,
                                      int *consumed_out);

// Write the array dimensions at src, so "A10_A20_" before an element type
// gives "[10][20]". Return scan_array_dim_raw's result.
short SHC_CDECL format_array_dims(const char *src, char *dst,
                                  int *consumed_out);

// Copy the text of the argument that the back-reference at src names:
// "T2" names the second in g_arg_types. Return -1 for a 'T' with no digit,
// for argument 0 and for an argument not yet recorded. From R31 on, the
// number is one digit. Earlier releases read every digit into
// SHCASM_DM_INDEX_SIZE bytes, and check no number against the table's
// end.
short SHC_CDECL resolve_arg_backref(const unsigned char *src,
                                    char *dst, int *consumed_out);

// Copy the saved type that the "$$nnn" at src names, nnn being its index
// in g_saved_types. *consumed_out gets SHCASM_DM_SAVED_TAG_LEN. Return -1
// where the slot is empty. Nothing checks that nnn are digits, or the
// index against the table's end.
short SHC_CDECL resolve_saved_type(const char *src, char *dst,
                                   int *consumed_out);

// Write the class of the member pointer at src as a scope, so "M3Foo"
// gives "Foo::*" and "MQ2__1A1B" gives "A::B::*". Return -1 where no class
// follows the 'M', with dst as it was.
short SHC_CDECL format_member_ptr_scope(const unsigned char *src,
                                        char *dst,
                                        int *consumed_out);

// Return the kind of the code at src[0], an SHCASM_DM_CODE_ number, or -1
// where g_dm_code_table has no such code.
short SHC_CDECL lookup_type_code_kind(const char *src);

// Each returns the row of its table whose code is src[0], or -1 for none:
// g_dm_qual_table, g_dm_builtin_table and g_dm_decl_table.
short SHC_CDECL lookup_qualifier_index(const char *src);
short SHC_CDECL lookup_builtin_type_index(const char *src);
short SHC_CDECL lookup_declarator_index(const char *src);

// Each returns the row of its table whose code is all of src, or -1 for
// none: g_dm_op_table and g_dm_special_op_table.
short SHC_CDECL lookup_operator_index(const char *src);
short SHC_CDECL lookup_special_op_index(const char *src);

// Copy src, an argument's C++ text, into pool 2 and the next slot of
// g_arg_types. The back-references after it name that slot.
void SHC_CDECL record_arg_type(const char *src);

// Append src and its NUL to g_tag_str_buf, and return the copy's offset
// there.
int SHC_CDECL append_tag_str_buf(const char *src);

// Append src and its NUL to g_parse_str_buf, and return the copy's offset
// there.
int SHC_CDECL append_parse_str_buf(const char *src);

// Copy src into pool 1 and return the copy. A string that doesn't fit in
// the newest block starts a new block. Where allocations are checked, a
// block that can't be allocated frees pools 1 and 2 and returns null. No
// caller tests for null, and the cursors still point at the freed
// blocks.
char *SHC_CDECL intern_pool1_string(const char *src);

// Copy src into pool 2, as intern_pool1_string does into pool 1.
char *SHC_CDECL intern_pool2_string(const char *src);

// Copy src into pool 3 and return the copy. The caller allocates the
// pool's first block. A string that doesn't fit in the newest block
// starts a new block. Where allocations are checked, a block that can't
// be allocated frees pool 3 and returns null.
char *SHC_CDECL intern_pool3_string(const char *src);

// Push a copy of src in g_parse_str_buf onto g_parse_stack at *top_ptr,
// and step *top_ptr. The caller sets the slot's kind.
void SHC_CDECL push_parse_token(const char *src, short *top_ptr);

// Push a copy of src in pool 1 onto g_fmt_stack at *top_ptr, and step
// *top_ptr. The caller sets the slot's kind.
void SHC_CDECL push_fmt_token(const char *src, short *top_ptr);

// Append g_fmt_stack's texts to out_buf from the top down, and empty the
// stack.
//
// A base type on top gets a space before a member pointer's scope below
// it, so "M3Fooi" gives "int Foo::*". From R31 on, the scope may lie below
// declarators, and the space goes before it: "M3FooPi" gives
// "int* Foo::*". Earlier releases look only right below the top, and give
// "int*Foo::*". A back-reference or a saved type has no kind, so
// "iM3FooT1" gives "int,intFoo::*".
//
// Each kind is cleared one slot above the text written, so slot 0 keeps
// its kind. After a scope there, a declarator that starts a later argument
// gets the space: "M3FooiPi" gives "int Foo::*,int *".
void SHC_CDECL flush_fmt_stack(short *top_ptr, char *out_buf);

// Append src to demangle buffer buf_id, which must hold data. A buffer
// that grows moves to a new block, of its new capacity before R31 and of
// twice that from R31 on. Where allocations are checked, return 1, or -1
// where the new block can't be allocated. The capacity stays doubled
// then.
SHCASM_DM_ALLOC_RESULT SHC_CDECL append_demangle_buf(const char *src,
                                                     int buf_id);

// Empty demangle buffer buf_id, first allocating its capacity where it has
// no data. Where allocations are checked, return 1, or -1 where that
// fails.
SHCASM_DM_ALLOC_RESULT SHC_CDECL ensure_demangle_buf(int buf_id);

// Empty demangle buffer buf_id, which must hold data.
void SHC_CDECL reset_demangle_buf(int buf_id);

// Give pools 1 and 2 a first block each, where they have none. Where
// allocations are checked, a block that can't be allocated frees both
// pools. Nothing tells the caller, which goes on to use them.
void SHC_CDECL init_demangle_pools(void);

// Free every block of pools 1 and 2. The heads and cursors stay set, and
// demangle_type_list clears them before it uses the pools again.
void SHC_CDECL free_demangle_pools(void);

#endif // SHCASM_HAS_DEMANGLER

#endif // SHCASM_DEMANGLE_H
