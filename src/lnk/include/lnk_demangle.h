// The C++ demangler (mangle/demangle.c, demangle_types.c, demangle_text.c).
#ifndef LNK_DEMANGLE_H
#define LNK_DEMANGLE_H
#include "lnk_mangle.h"
#define DEMANGLE_BLOCK_BYTES 2048 // The text a chain's block holds.
// A byte that begins a type code, and the class tag_class gives it.
typedef struct lnk_mangle_tag {
    const char *code;
    short category;
} lnk_mangle_tag;
LNK_RECORD_SIZE(lnk_mangle_tag, 8);
// A text that grows: its bytes, their allocated size, and its length.
typedef struct lnk_demangle_buffer {
    char *text;
    int capacity, length;
} lnk_demangle_buffer;
LNK_RECORD_SIZE(lnk_demangle_buffer, 12);
// A block of the declarator or argument type chain, and the bytes it uses.
typedef struct lnk_demangle_block {
    struct lnk_demangle_block *next;
    int used;
    char text[DEMANGLE_BLOCK_BYTES];
} lnk_demangle_block;
LNK_RECORD_SIZE(lnk_demangle_block, 2056);
// A block of the names save_demangle_name saves.
typedef struct lnk_demangle_names {
    struct lnk_demangle_names *next;
    char text[DEMANGLE_BLOCK_BYTES];
} lnk_demangle_names;
LNK_RECORD_SIZE(lnk_demangle_names, 2052);

// The pools hold DEMANGLE_POOL_BYTES each, and the stacks
// DEMANGLE_STACK_ENTRIES entries. A buffer starts at
// DEMANGLE_INITIAL_CAPACITY bytes. A saved name's reference, $$ and three
// digits, is DEMANGLE_REFERENCE_LENGTH bytes. A type format_parameters
// folds may take DEMANGLE_TEXT_BYTES.
#define DEMANGLE_POOL_BYTES 1024
#define DEMANGLE_STACK_ENTRIES 256
#define DEMANGLE_INITIAL_CAPACITY 1024
#define DEMANGLE_REFERENCE_LENGTH 5
#define DEMANGLE_TEXT_BYTES 1024

// The operators' codes and texts, and the constructor's and destructor's.
#define LNK_OPERATOR_COUNT 42
#define LNK_SPECIAL_COUNT 2
extern const lnk_keyword g_operators[LNK_OPERATOR_COUNT],
    g_specials[LNK_SPECIAL_COUNT];

// The three buffers a which selects.
extern lnk_demangle_buffer g_demangle_result, g_demangle_function,
    g_demangle_type;
#define DEMANGLE_RESULT 1
#define DEMANGLE_FUNCTION 2
#define DEMANGLE_TYPE 3

// The first and last blocks of the declarator and argument type chains.
extern lnk_demangle_block *g_declarator_head, *g_declarator_tail;
extern lnk_demangle_block *g_argument_type_head, *g_argument_type_tail;

// The block save_demangle_name saves into, and the bytes used in it.
extern lnk_demangle_names *g_demangle_names;
extern int g_demangle_name_pos;

// The pools save_component_text and save_parameter_text copy into, their next
// free bytes, and the entries of g_argument_types in use.
extern char g_component_text[DEMANGLE_POOL_BYTES];
extern char g_parameter_text[DEMANGLE_POOL_BYTES];
extern int g_parameter_pos, g_component_pos, g_argument_type_count;

// The stacks of a parameter list's types, a type's declarators, and the
// arguments a T can repeat.
extern lnk_type_argument g_parameters[DEMANGLE_STACK_ENTRIES],
    g_declarators_stack[DEMANGLE_STACK_ENTRIES],
    g_argument_types[DEMANGLE_STACK_ENTRIES];

// format_parameters marks the entries of g_parameters that hold a function's
// F, the _ before its result, and the code that ends a type. format_type marks
// the entries of g_declarators_stack that hold a builtin or named type, and a
// member pointer. g_argument_types and g_saved_names mark each entry in use.
#define MARK_FUNCTION 1
#define MARK_RESULT 2
#define MARK_TYPE_END 3
#define MARK_BASE_TYPE 2
#define MARK_MEMBER_POINTER 7
#define MARK_IN_USE 1
extern const char g_demangle_space[];

// The function types format_parameters folds, by their $$nnn number.
extern lnk_type_argument g_saved_names[DEMANGLE_STACK_ENTRIES];

// Texts the demangled names are built from.
extern const char g_str_const[], g_str_volatile[], g_str_operator_sp[];
extern const char g_str_lparen[], g_str_rparen[];

// decode_qualified_name's component and decode_member_type's class.
extern char g_decoded_component[256], g_decoded_class[512];
extern const char g_demangle_separator[], g_member_suffix[];

// decode_class_scope's component.
extern char g_scope_component[512];

// The qualifiers and scope demangle_symbol decodes.
extern char g_symbol_qualifiers[1024];
extern char g_symbol_scope[1024];

// Demangle name, a C++ symbol name that begins with __, into
// g_demangle_result. Return 0 with *result at the result's text. Return -1
// and leave *result unchanged when the name doesn't demangle.
// init_demangle_buffers must have run. The originals cut a numeric suffix
// after the parameters off name in place, though it is const.
short SHC_CDECL demangle_symbol(const char *name,
                                const char **result);

// Decode text, a class as classify_suffix leaves it, into out as a scope
// prefix. Each component in out is followed by ::. Copy the innermost component
// to leaf. Return 0, or -1 when text is malformed.
short SHC_CDECL decode_class_scope(const char *text, char *out,
                                   char *leaf);

// Classify src, the text after a symbol name's __, by its class and what
// follows the class. Return its SUFFIX_ kind, or -1 for anything else. A class
// is qualified, as in Q2__3Foo3Bar, or counted, as in 3Foo. A _FUNCTION has no
// class, and a _METHOD's class is followed by F. A _CV_ kind has C and V
// qualifiers before its F. A _MEMBER, a data member, has nothing after its
// class.
//
// The byte after F must begin a type: a modifier, a builtin, P, R, A, M, Q or
// a digit. class_out gets the class as it stands, length prefixes and all,
// for decode_class_scope. qual_out gets the C and V qualifiers. *len_out
// counts the class and qualifiers, and not the F the caller parses next.
short SHC_CDECL classify_suffix(const char *src, char *class_out,
                                char *qual_out, int *len_out);
#define SUFFIX_FUNCTION 0
#define SUFFIX_QUALIFIED_METHOD 1
#define SUFFIX_COUNTED_METHOD 2
#define SUFFIX_COUNTED_MEMBER 3
#define SUFFIX_QUALIFIED_MEMBER 4
#define SUFFIX_CV_FUNCTION 5
#define SUFFIX_CV_QUALIFIED_METHOD 6
#define SUFFIX_CV_COUNTED_METHOD 7

// The SUFFIX_ kinds with a class, with a class and an F, with C or V
// qualifiers, and with parameters after an F. Each test lists its kinds in the
// originals' order.
#define HAS_CLASS(kind)                                                        \
    ((kind) == SUFFIX_QUALIFIED_METHOD || (kind) == SUFFIX_COUNTED_METHOD ||   \
     (kind) == SUFFIX_COUNTED_MEMBER || (kind) == SUFFIX_QUALIFIED_MEMBER ||   \
     (kind) == SUFFIX_CV_QUALIFIED_METHOD ||                                   \
     (kind) == SUFFIX_CV_COUNTED_METHOD)
#define IS_METHOD(kind)                                                        \
    ((kind) == SUFFIX_QUALIFIED_METHOD || (kind) == SUFFIX_COUNTED_METHOD ||   \
     (kind) == SUFFIX_CV_QUALIFIED_METHOD ||                                   \
     (kind) == SUFFIX_CV_COUNTED_METHOD)
#define HAS_QUALIFIERS(kind)                                                   \
    ((kind) == SUFFIX_CV_FUNCTION || (kind) == SUFFIX_CV_QUALIFIED_METHOD ||   \
     (kind) == SUFFIX_CV_COUNTED_METHOD)
#define HAS_PARAMETERS(kind)                                                   \
    ((kind) == SUFFIX_FUNCTION || (kind) == SUFFIX_QUALIFIED_METHOD ||         \
     (kind) == SUFFIX_COUNTED_METHOD || (kind) == SUFFIX_CV_FUNCTION ||        \
     (kind) == SUFFIX_CV_QUALIFIED_METHOD ||                                   \
     (kind) == SUFFIX_CV_COUNTED_METHOD)

// Decode the counted name at text, as in 3Foo, into out as Foo. Set *used to
// the bytes read, prefix included, and return 0. Return -1 when the length is
// missing or 0. The originals copy that many bytes even past text's end.
short SHC_CDECL decode_counted_name(const char *text, char *out,
                                    int *used);

// Decode the qualified name at text, as in Q2__3Foo3Bar, into out as
// Foo::Bar. Set *used to the bytes read and return 0. Return -1 when the
// count is missing or 0, or when a component is malformed. The two bytes after
// the count, where the __ stands, are skipped. The originals don't read them,
// and the native build checks only that the name doesn't end there. In a
// parameter list, copy_qualified_name has checked the __ on
// format_parameters' first pass. A conversion operator's type takes no such
// pass.
short SHC_CDECL decode_qualified_name(const char *text, char *out,
                                      int *used);

// Decode the array prefix at text, as in A3_A2_, into out as [3][2]. Set
// *used to the bytes read and return 0, or return copy_array_type's -1.
short SHC_CDECL decode_array_type(const char *text, char *out,
                                  int *used);

// Decode the argument reference at text, T and its index, into out. out gets
// the type g_argument_types holds at that index, counted from 1. In R10 that is
// the earlier argument the T repeats. R26 saves no T's type, so an index past
// an earlier T finds a later argument or none. Set *used to the bytes read and
// return 0. Return -1 for an index of 0 or for an entry of g_argument_types
// with no type saved. R10 reads one digit of the index. R26 reads up to 9, and
// returns -1 on a 10th.
short SHC_CDECL decode_type_index(const char *text, char *out,
                                  int *used);

// Decode the member pointer prefix at text, as in M3Foo, into out as Foo::*.
// Set *used to the bytes read and return 0, or return -1 when the class is
// malformed.
short SHC_CDECL decode_member_type(const char *text, char *out,
                                   int *used);

// Decode the saved name reference at text, $$ and three digits, into out as
// that name's text. Set *used to DEMANGLE_REFERENCE_LENGTH and return 0. Return
// -1 when the name isn't in use. format_parameters writes the references,
// numbering the saved names from $$000. The originals trust the digits, and
// the native build checks them.
short SHC_CDECL decode_saved_name(const char *text, char *out,
                                  int *used);

// Copy the run of C and V at text to out, and set *used to its length. Return
// 0 when an F follows the run, and -1 otherwise.
LNK_MANGLE_RESULT SHC_CDECL read_function_qualifiers(const char *text,
                                                     char *out,
                                                     int *used);

// Set *value to the decimal number text spells, and *used to its length.
// text must hold only digits. The value wraps as an unsigned int, which
// *value reads as an int.
void SHC_CDECL demangle_decimal(const char *text, int *value,
                                int *used);

// Copy the counted name at text, as in 3Foo, to out with its length prefix.
// Set *used to the bytes copied and return 0. Return -1 when the length is
// missing or 0, or when text ends first.
short SHC_CDECL copy_counted_name(const char *text, char *out,
                                  int *used);

// Copy the qualified name at text, as in Q2__3Foo3Bar, to out as it stands.
// The count after Q gives the counted components after the __. Set *used to
// the name's length and return 0. Return -1 when the count is missing or 0,
// the __ is missing, or a component is malformed.
short SHC_CDECL copy_qualified_name(const char *text, char *out,
                                    int *used);

// Copy the array prefix at text, as in A3_ or A3_A2_, to out as it stands. The
// prefix ends at the _ that no A follows. Set *used to its length and return 0.
// Return -1 when text ends before that _ or just after it.
short SHC_CDECL copy_array_type(const char *text, char *out,
                                int *used);

// Copy the argument reference at text, T and its index, to out as it stands.
// Set *used to its length and return 0, even with no digits after the T.
// Return -1 when T ends text. R10 reads one digit, so there a second digit
// begins the next token. R26 reads up to 8 and fails on a 9th.
short SHC_CDECL copy_type_index(const char *text, char *out,
                                int *used);

// Copy the member pointer prefix at text to out as it stands. The prefix is
// M and a counted or qualified class. Set *used to its length and return 0, or
// return -1 when the class is malformed.
short SHC_CDECL copy_member_type(const char *text, char *out,
                                 int *used);

// Copy text into g_parameter_text at g_parameter_pos, move g_parameter_pos
// past the copy's NUL, and return the copy's offset. The native build returns
// -1 when the copy and its NUL don't fit.
int SHC_CDECL save_parameter_text(const char *text);

// Copy text into g_component_text at g_component_pos, move g_component_pos
// past the copy's NUL, and return the copy's offset. The native build returns
// -1 when the copy and its NUL don't fit.
int SHC_CDECL save_component_text(const char *text);

// Copy text into the declarator chain and return the copy, which stays until
// free_demangle_blocks. A text that doesn't fit the tail block starts a new
// one. A failed allocation reports LNK_MEMORY_OVERFLOW and exits. The native
// build returns NULL when text and its NUL take more than
// DEMANGLE_BLOCK_BYTES.
char *SHC_CDECL save_declarator(const char *text);

// Copy text into the block at g_demangle_names and return the copy, which stays
// until format_parameters frees the chain. A text that doesn't fit the block
// starts a new one. A failed allocation reports LNK_MEMORY_OVERFLOW and exits.
// The native build returns NULL when text and its NUL take more than
// DEMANGLE_BLOCK_BYTES.
char *SHC_CDECL save_demangle_name(const char *text);

// Copy text into the argument type chain, as save_declarator copies into the
// declarator chain.
char *SHC_CDECL save_argument_type(const char *text);

// Save text with save_parameter_text, push the copy on g_parameters at
// *depth, and advance *depth. The entry's mark is the caller's to set. The
// native build pushes nothing when the stack or the pool is full.
void SHC_CDECL push_parameter_text(const char *text,
                                   short *depth);

// Save text with save_declarator, push the copy on g_declarators_stack at
// *depth, and advance *depth. The entry's mark is the caller's to set. The
// native build pushes nothing when the stack is full or text won't fit in a
// block.
void SHC_CDECL push_declarator(const char *text, short *depth);

// Append the declarator stack's text to out, top entry first. Clear the marks
// on entries 1 through *depth, leave entry 0's mark intact, and set *depth
// to 0.
//
// format_type pushes a type's declarators and then its base type. If the top
// entry is marked MARK_BASE_TYPE, look below it for an entry marked
// MARK_MEMBER_POINTER. R26 checks only the entry immediately below the top.
// R10 searches down the stack for the nearest match.
//
// Insert a space entry just above the matching entry, if any. In R10, the
// intervening declarators move up with the base type. format_type leaves T
// and $$nnn names unmarked, so neither gets a space.
void SHC_CDECL write_declarators(short *depth, char *out);

// Save text, an argument's whole type, with save_argument_type. Append the copy
// to g_argument_types, marked MARK_IN_USE, where decode_type_index finds it by
// its place. The native build appends nothing when the list is full or text
// won't fit in a block.
void SHC_CDECL push_argument_type(const char *text);

// Leave the three demangle buffers empty and unallocated. Each gets a
// capacity of DEMANGLE_INITIAL_CAPACITY bytes, which begin_demangle allocates.
// The linker calls this once, before it demangles any symbol.
void SHC_CDECL init_demangle_buffers(void);

// Free the buffers' text. The pointers are left as they were, so only
// init_demangle_buffers makes the buffers usable again.
void SHC_CDECL free_demangle_buffers(void);

// Append text to the buffer selected by which: DEMANGLE_RESULT,
// DEMANGLE_FUNCTION, or any other value for g_demangle_type. The buffer must
// be begun. When the text doesn't fit, the buffer's capacity doubles until it
// does. A failed allocation reports LNK_MEMORY_OVERFLOW and exits.
void SHC_CDECL append_demangle(const char *text, int which);

// Empty the buffer selected by which, as append_demangle reads it, and allocate
// its text on first use. A failed allocation reports LNK_MEMORY_OVERFLOW and
// exits.
void SHC_CDECL begin_demangle(int which);

// Empty the buffer selected by which. The buffer must be begun.
void SHC_CDECL reset_demangle(int which);

// Give the declarator and argument type chains a first, empty block each. A
// chain whose head is already set keeps its blocks. A failed allocation reports
// LNK_MEMORY_OVERFLOW and exits.
void SHC_CDECL init_demangle_blocks(void);

// Free every block of both chains. The heads and tails still point at the
// freed blocks.
void SHC_CDECL free_demangle_blocks(void);

// Return 1 if text is one or more decimal digits and nothing else, and 0
// otherwise.
int SHC_CDECL demangle_digits(const char *text);

// The entries of g_mangle_tags and g_builtin_types. R10's tables also have
// bool, b.
#if SHC_RELEASE == 5010
#define LNK_TAG_COUNT 34
#define LNK_BUILTIN_COUNT 11
#else
#define LNK_TAG_COUNT 33
#define LNK_BUILTIN_COUNT 10
#endif
// The class of each byte that begins a type code, and the codes and texts of
// the modifiers, the builtin types and the declarators.
extern const lnk_mangle_tag g_mangle_tags[LNK_TAG_COUNT];
#define LNK_MODIFIER_COUNT 4
#define LNK_DECLARATOR_COUNT 4
extern const lnk_keyword g_modifiers[LNK_MODIFIER_COUNT],
    g_builtin_types[LNK_BUILTIN_COUNT], g_declarators[LNK_DECLARATOR_COUNT];

// The qualifiers and scope demangle_sidecar decodes.
extern char g_side_qualifiers[1024];
extern char g_side_scope[1024];

// "enum ", ",", and the format of a saved name's reference, "$$%03d".
extern const char g_enum_prefix[], g_arg_sep[];
extern const char g_saved_fmt[];
#define ENUM_PREFIX_LENGTH 5 // g_enum_prefix's length.

// Demangle text, a mangled parameter list, into the buffer selected by which,
// and return 0. Return -1 for a code it can't read, or when a fold formats a
// text longer than DEMANGLE_TEXT_BYTES. demangle_symbol and demangle_sidecar
// share this first pass. It folds a function type into a saved name, $$nnn.
// The fold comes once a builtin or named type follows the function's _.
// format_type then formats what is left. An _ followed only by digits is a
// numeric suffix, which ends the list. The originals cut the suffix off text in
// place, though text is const. The native build leaves text whole. For a $$nnn
// reference, the originals copy the list's first five bytes, and the native
// build the reference.
short SHC_CDECL format_parameters(const char *text, int which);

// Return the class g_mangle_tags gives the byte at text, the first of a type
// code, or -1 for a byte that begins none.
short SHC_CDECL tag_class(const char *text);
#define CODE_MODIFIER 1   // U, C, V or S.
#define CODE_BUILTIN 2    // A builtin type, such as i.
#define CODE_POINTER 3    // P or R.
#define CODE_FUNCTION 4   // F.
#define CODE_DIGIT 5      // A counted name's length.
#define CODE_ARRAY 6      // A.
#define CODE_MEMBER 7     // M.
#define CODE_REPEAT 8     // T, an earlier argument repeated.
#define CODE_SAVED_NAME 9 // $.
#define CODE_UNDERSCORE 10
#define CODE_QUALIFIED 11 // Q.

// Return the index in g_modifiers of the modifier the byte at text codes.
// Return -1 when it codes none.
short SHC_CDECL modifier_index(const char *text);

// Return the index in g_builtin_types of the type the byte at text codes.
// Return -1 when it codes none.
short SHC_CDECL builtin_index(const char *text);

// Return the index in g_declarators of the declarator the byte at text codes.
// Return -1 when it codes none.
short SHC_CDECL declarator_index(const char *text);

// Return the index in g_operators of the operator whose code is text, as __pl
// is operator+'s. Return -1 when text is no operator's code.
short SHC_CDECL operator_index(const char *text);

// Return text's index in g_specials: 0 for __ct, a constructor, and 1 for
// __dt, a destructor. Return -1 for any other text.
short SHC_CDECL special_index(const char *text);

// Format text, a run of encoded types, into the buffer selected by which. A
// comma separates the types. Return 0, or -1 for a code it can't read. A type's
// declarators go on g_declarators_stack, with its base type above them.
// write_declarators writes the stack out top first. Each type goes to
// g_argument_types too, where a later T finds it. R26 doesn't save a T's type
// there.
short SHC_CDECL format_type(const char *text, int which);

// Demangle name into g_demangle_result as demangle_symbol does. Its
// qualifiers and scope go to g_side_qualifiers and g_side_scope. *special is
// 1 for a data member, whose class has no F after it, and 0 otherwise. Return
// 0 with *result at the result's text. Return -1 when the name doesn't
// demangle, leaving *result unchanged. The originals cut a numeric suffix
// after the parameters off name in place, though it is const.
//
// The search for the __ before the suffix steps two bytes past each _, where
// demangle_symbol steps one. A ___ then hides the __ that its second byte
// begins: demangle_symbol reads __a___Fv as a_(void), and this returns -1.
short SHC_CDECL demangle_sidecar(const char *name,
                                 const char **result,
                                 short *special);

#endif // LNK_DEMANGLE_H
