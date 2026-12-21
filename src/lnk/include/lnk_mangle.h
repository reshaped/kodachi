// The mangler, which encodes a C++ declaration as its mangled name
// (mangle/mangle.c, parser.c, scanner.c, specifiers.c), and its tables.
#ifndef LNK_MANGLE_H
#define LNK_MANGLE_H
#include "lnk_abi.h"
// A name and its translation: a keyword's code, or a code's text.
typedef struct lnk_keyword {
    const char *name;
    const char *encoding;
} lnk_keyword;
LNK_RECORD_SIZE(lnk_keyword, 8);
// A lone modifier, the encoding of int with it, and that encoding's length.
typedef struct lnk_default_type {
    const char *name;
    const char *encoding;
    int length;
} lnk_default_type;
LNK_RECORD_SIZE(lnk_default_type, 12);
// An encoded type, and the mark its stack or list gives it.
typedef struct lnk_type_argument {
    short mark;
    const char *encoding;
} lnk_type_argument;
LNK_RECORD_SIZE(lnk_type_argument, 8);
// A piece of a mangled name in a list: its kind, text and text's length.
typedef struct lnk_mangle_node {
    short kind;
    const char *text;
    int length;
    struct lnk_mangle_node *prev, *next;
} lnk_mangle_node;
LNK_RECORD_SIZE(lnk_mangle_node, 20);

// R10's grammar has one more rule and state, for bool.
#if SHC_RELEASE == 5010
#define LNK_BOOL_RULE 1
#else
#define LNK_BOOL_RULE 0
#endif

// A node's kind: the specifier or token that made it, or KIND_QUALIFIED for a
// qualified name. R10's bool is kind 13, so each kind after it is
// LNK_BOOL_RULE higher there.
#define KIND_CHAR 1
#define KIND_SHORT 2
#define KIND_INT 3
#define KIND_LONG 4
#define KIND_SIGNED 5
#define KIND_UNSIGNED 6
#define KIND_FLOAT 7
#define KIND_DOUBLE 8
#define KIND_VOID 9
#define KIND_QUALIFIED 10
#define KIND_CONST 11
#define KIND_VOLATILE 12
#define KIND_BOOL 13
#define KIND_OPERATOR (13 + LNK_BOOL_RULE)
#define KIND_NEW (14 + LNK_BOOL_RULE)
#define KIND_DELETE (15 + LNK_BOOL_RULE)
#define KIND_LBRACKET (16 + LNK_BOOL_RULE)
#define KIND_RBRACKET (17 + LNK_BOOL_RULE)
#define KIND_LPAREN (18 + LNK_BOOL_RULE)
#define KIND_RPAREN (19 + LNK_BOOL_RULE)
#define KIND_ELLIPSIS (20 + LNK_BOOL_RULE)
#define KIND_SCOPE (21 + LNK_BOOL_RULE)
#define KIND_MEMBER_POINTER (22 + LNK_BOOL_RULE)
#define KIND_COMMA (23 + LNK_BOOL_RULE)
#define KIND_TILDE (24 + LNK_BOOL_RULE)
#define KIND_STAR (25 + LNK_BOOL_RULE)
#define KIND_AMPERSAND (26 + LNK_BOOL_RULE)
#define KIND_OPERATOR_SYMBOL (27 + LNK_BOOL_RULE)
#define KIND_NUMBER (28 + LNK_BOOL_RULE)
#define KIND_IDENTIFIER (29 + LNK_BOOL_RULE)
#define KIND_ENUM (30 + LNK_BOOL_RULE)

// g_type_arguments marks the argument that opens a parameter list.
#define MARK_LIST_START 1

// A parser state: where its row starts in g_parser_actions, or -1000 or less
// for none, the symbol that enters it, negated for a goto, and its default
// rule.
typedef struct parse_state {
    short base, check, reduction;
} parse_state;

// A grammar rule: the symbol it reduces to, and the symbols it pops.
typedef struct production {
    short symbol, length;
} production;

// "v", a lone void's code.
extern const char g_void_code[];

// The token yylex read last: a keyword's encoding, or a copy of its text.
extern const char *g_token_value;

// The name being mangled.
extern char g_mangle_input[1024];

// The node and text pools, and the bytes used in each.
extern int g_mangle_used, g_text_used;
extern lnk_mangle_node g_mangle_nodes[500];
extern char g_mangle_text[10000];

// The text of the program error for a full pool.
extern const char g_mangle_error[];

// mangle_name's and read_function_qualifiers' result: a short in R10.
#if SHC_RELEASE == 5010
#define LNK_MANGLE_RESULT short
#else
#define LNK_MANGLE_RESULT int
#endif

// The lone modifiers, which modify int.
#define DEFAULT_TYPE_COUNT 4
extern const lnk_default_type g_default_types[DEFAULT_TYPE_COUNT];

// The arguments of the open parameter lists, and the next one's index.
#define ARGUMENT_ENTRIES 256
extern lnk_type_argument g_type_arguments[ARGUMENT_ENTRIES];
extern int g_argument_index;

// Each encoder's scratch text: encode_argument's, encode_next_argument's two
// keys, qualify_name's three, length_name's, member_name's, and the
// underscore and separator appenders'.
extern char g_argument_text[], g_type_key[], g_reference_key[];
extern char g_qualified_name[], g_component[], g_component_list[],
    g_length_name[];
extern char g_wrapped_name[], g_suffix_buffer[], g_separator_buffer[];

// The texts and formats the encoders build names from.
extern const char g_reference_format[];
extern const char g_constructor[], g_name_sep[], g_underscore[];
extern const char g_depth_format[];
extern const char g_destructor[];

// The mangled name, as emit_mangled_name appends it.
extern char g_mangled_name[1024];

// next_mangle_char's place in g_mangle_input.
extern int g_mangle_pos;

// Return a new node of kind, alone in its list, for text. The node points at
// text without copying it. Only combine_types reads a kind, to join type
// specifiers such as unsigned and int.
lnk_mangle_node *SHC_CDECL make_node(short kind, const char *text);

// Return the next node of g_mangle_nodes without setting its fields.
// g_mangle_used counts the pool's bytes, not its nodes. A full pool reports
// LNK_PROGRAM_ERROR with g_mangle_error, as PROGRAM ERROR(800), and exits.
lnk_mangle_node *SHC_CDECL allocate_node(void);

// Copy text into g_mangle_text and return the copy. A full pool reports
// LNK_PROGRAM_ERROR with g_mangle_error, as PROGRAM ERROR(800), and exits.
char *SHC_CDECL save_text(const char *text);

// Link tail after the last node of head's list, and return head.
lnk_mangle_node *SHC_CDECL append_node(lnk_mangle_node *head,
                                       lnk_mangle_node *tail);

// Link tail after the last node of head's list, and return head. *is_void is
// set to 1 if head was the lone node "v", and to 0 otherwise. parse_mangle
// appends an ellipsis this way, and refuses one after a lone void.
lnk_mangle_node *SHC_CDECL append_argument(lnk_mangle_node *head,
                                           lnk_mangle_node *tail,
                                           int *is_void);

// Save the encoding of the argument at node as a new parameter list's first,
// and return node. A lone modifier modifies int, so g_default_types encodes
// it with i. C becomes Ci, and S, signed int, becomes i.
lnk_mangle_node *SHC_CDECL encode_argument(lnk_mangle_node *node);

// Save a copy of text as the next argument in g_type_arguments.
void SHC_CDECL save_argument(const char *text);

// Append the argument listed at node after the last node of list, and return
// list. A lone modifier modifies int, as in encode_argument. An argument that
// repeats an earlier one of its parameter list becomes one node. That node is
// T and the earlier one's place, counted from 1, as in FPiT1 for f(int*,int*).
// The T counts as an argument too: FPiT1PcT3 repeats Pc as T3.
lnk_mangle_node *SHC_CDECL encode_next_argument(lnk_mangle_node *list,
                                                lnk_mangle_node *node);

// Encode the qualified name whose components are listed at node. Return node
// holding it, alone in its list, with kind KIND_QUALIFIED. One component
// becomes its length and text, as in 3Foo. More become Q, their count and __,
// then each in that form, as in Q2__1A1B.
lnk_mangle_node *SHC_CDECL qualify_name(lnk_mangle_node *node);

// Prefix node's text with its length, as in 3Foo, and return node, alone in
// its list.
lnk_mangle_node *SHC_CDECL length_name(lnk_mangle_node *node);

// Encode a member's name from the components listed at node, and return the
// member's node. The last component is the member, and those before it are
// its class. The member's text gains __ on each side, as in __bar__. A member
// that spells the class's last component, as a constructor does, becomes
// ___ct__ instead. The class follows the member in qualify_name's form. A
// lone component is a member with no class.
lnk_mangle_node *SHC_CDECL member_name(lnk_mangle_node *node);

// Append _ to the text of the last node of node's list, and return node.
lnk_mangle_node *SHC_CDECL append_underscore(lnk_mangle_node *node);

// Append __ to the text of the last node of node's list, and return node.
lnk_mangle_node *SHC_CDECL append_separator(lnk_mangle_node *node);

// Encode the destructor node::~name, where node lists the class's components
// and name is the one after the tilde. When name is one component that
// spells node's last, the function returns name with *error 0. name's text
// is then "___dt__", and its next is the class in qualify_name's one-node
// form. Otherwise it sets *error to 1 and returns node unchanged.
lnk_mangle_node *SHC_CDECL destructor_name(lnk_mangle_node *node,
                                           lnk_mangle_node *name,
                                           int *error);

// Append the text of node, and of each node after it, to g_mangled_name.
void SHC_CDECL emit_mangled_name(lnk_mangle_node *node);

// Empty g_mangled_name, the node and text pools and the argument lists, and
// rewind the input. The scanner's pushback stays. Bytes that a failed parse
// left there are read before the next name's.
void SHC_CDECL reset_mangler(void);

// Close the innermost argument list. g_argument_index steps back to the
// list's first argument, which encode_argument marked MARK_LIST_START. That
// mark is cleared, and the next argument saved overwrites the entry. A list
// must be open, since the search has no lower bound.
void SHC_CDECL pop_arguments(void);

// Copy name's mangled form into output and return 0. Return -1 and leave
// output unchanged when name doesn't parse. name must fit g_mangle_input with
// its NUL, and output must hold as many bytes as g_mangled_name. A full node
// or text pool exits through fatal_exit instead of returning.
LNK_MANGLE_RESULT SHC_CDECL mangle_name(const char *name,
                                        char *output);

// Return the next byte of g_mangle_input, or -1 at its NUL. Where char is
// signed, a byte from 0x80 up comes back negative, and 0xFF comes back as -1.
// Every call advances g_mangle_pos, the one that returns -1 included. So a
// call after the -1 reads the byte past the NUL.
int SHC_CDECL next_mangle_char(void);

// The token yylook scanned.
extern char g_token_text[512];

// The keywords and their codes. R10's also have bool.
#if SHC_RELEASE == 5010
#define LNK_KEYWORD_COUNT 59
#else
#define LNK_KEYWORD_COUNT 58
#endif
extern const lnk_keyword g_keywords[LNK_KEYWORD_COUNT];

// Where yylex reports a rule it has no case for, and the report's format.
extern void *g_lex_output;
extern const char g_bad_rule[];

// save_identifier's result for the identifier yylex read last.
extern short g_identifier_status;

// Return 1: the scanner has no input past g_mangle_input, so yylex ends the
// token stream at its NUL.
int SHC_CDECL yywrap(void);

// Ignore message. parse_mangle's result is the mangler's only report of a
// syntax error or of stacks it can't allocate.
void SHC_CDECL yyerror(const char *message);

// Return the next token of g_mangle_input, or 0 at its end. Spaces and tabs
// separate tokens. A keyword sets g_token_value to its encoding, and a number
// or an identifier to a saved copy. Other tokens leave it as it was.
int SHC_CDECL yylex(void);

// Point g_token_value at the encoding g_keywords gives the keyword in
// g_token_text. Leave g_token_value as it was when g_token_text is no
// keyword.
void SHC_CDECL lookup_keyword(void);

// Point g_token_value at a copy of the identifier in g_token_text and return
// 0. Return -1 and empty g_token_text when the identifier is longer than
// LONGEST_IDENTIFIER bytes.
#define LONGEST_IDENTIFIER 256
short SHC_CDECL save_identifier(void);

// Point g_token_value at a copy of g_token_text.
void SHC_CDECL save_token(void);

// Scan the next token, the longest match a rule accepts, into g_token_text.
// Return the first rule that accepts the token, or 0 at the input's end. The
// native build returns -1 for a token too long for g_token_text. yylex treats
// -1 as the end of input.
int SHC_CDECL yylook(void);

// Return 1 if rule is in list, a stop list ended by 0. Return 0 if it isn't, or
// if list is NULL. The scanner passes a rule's negated number to find the state
// where that rule's trailing context begins.
int SHC_CDECL yyback(int *list, int rule);

// The parser's tables. R10's have bool's rule and state.
#if SHC_RELEASE == 5010
#define LNK_ACTION_COUNT 213
#else
#define LNK_ACTION_COUNT 200
#endif
extern const parse_state g_parser_states[113 + LNK_BOOL_RULE];
extern const short g_parser_actions[LNK_ACTION_COUNT];
extern const short g_parser_goto_base[38];
extern const production g_parser_rules[91 + LNK_BOOL_RULE];
// g_yy_exceptions holds pairs of ints. A state's list opens with the pair -1
// and the state. Each pair after it is a token and its action. The list ends
// with a negative token, whose action is the default. A negative action
// accepts, and 0 is a syntax error. The one list is state 1's. It maps token
// 0 to -1, which accepts, and gives any other token 0.
extern int g_yy_exceptions[];

// The parser's messages, which yyerror ignores, and the codes its actions
// write.
extern const char g_yy_out_of_memory[], g_yy_stack_error[], g_yy_syntax_error[];
extern const char g_yy_ptr_code[], g_yy_ref_code[], g_yy_call_code[],
    g_yy_bracket_code[], g_yy_new_code[], g_yy_delete_code[];

// Join the specifiers listed at right to those listed at left. Return the
// joined list with *error 0. g_type_actions picks the join by the kinds of the
// two lists' last nodes. A pair it refuses sets *error to 1 and returns left
// unchanged.
lnk_mangle_node *SHC_CDECL combine_types(lnk_mangle_node *left,
                                         lnk_mangle_node *right,
                                         int *error);

// Parse g_mangle_input and append its mangled name to g_mangled_name. Return
// 0 when the input is a whole name. Return 1 on a syntax error, or on stacks
// it can't allocate. An action that refuses its operands returns 1 too. Rule
// 17 does so for a destructor not named after its class. A full node or text
// pool exits through fatal_exit.
int SHC_CDECL parse_mangle(void);

#endif // LNK_MANGLE_H
