// Expressions: the scanner and the parser of one operand's text
// (expression/parse.c, expression/pool.c), the handlers of its tokens
// (expression/tokens.c), the operator stack (expression/stack.c), the
// evaluator (expression/evaluate.c) with its operators
// (expression/operators.c), and the terms the assembler appends
// (expression/append.c).
//
// An operand's text is scanned into atoms, names and numbers, and the
// tokens between them. A grammar accepts or refuses each token. The atoms
// become value terms and the operators go through a stack, which leaves
// the terms in postfix order. evaluate_expression then works the terms on a
// stack of values.
#ifndef ASMSH_EXPRESSION_H
#define ASMSH_EXPRESSION_H

#include "asmsh_types.h"

// The scanner's tokens. A byte's token is its entry in g_token_table.
// TOKEN_SUFFIX is a size suffix and TOKEN_FUNCTION a name that works as a
// prefix operator, which apply_size_suffix and process_name give the
// grammar. No byte scans as either, or as TOKEN_END, which ends an
// expression. TOKEN_NONE is no token.
#define TOKEN_NONE (-1)
#define TOKEN_BLANK 1
#define TOKEN_IMMEDIATE 2
#define TOKEN_AND 3
#define TOKEN_OPEN 4
#define TOKEN_CLOSE 5
#define TOKEN_MULTIPLY 6
#define TOKEN_PLUS 7
#define TOKEN_COMMA 8
#define TOKEN_MINUS 9
#define TOKEN_SUFFIX 10
#define TOKEN_DIVIDE 11
#define TOKEN_COLON 12
#define TOKEN_END 13
#define TOKEN_AT 14
#define TOKEN_XOR 15
#define TOKEN_OR 16
#define TOKEN_FUNCTION 19
#define TOKEN_SHIFT_RIGHT 33
#define TOKEN_SHIFT_LEFT 34

// The operators, as the operator stack and an operator term hold them. A
// binary operator has its token's number. OP_PLUS is the unary plus, OP_NOT
// the unary '^' or '~', and OP_NEGATE the unary minus. OP_SHIFT_RIGHT_2
// and OP_SHIFT_LEFT_2 shift by two bits, for the displacements the
// assembler builds. OP_END empties the stack.
#define OP_END 0
#define OP_AND 3
#define OP_OPEN 4
#define OP_CLOSE 5
#define OP_MULTIPLY 6
#define OP_ADD 7
#define OP_SUBTRACT 9
#define OP_DIVIDE 11
#define OP_XOR 15
#define OP_OR 16
#define OP_NEGATE 17
#define OP_NOT 18
#define OP_SIZEOF 19
#define OP_PLUS 20
#define OP_HIGH 21
#define OP_LOW 22
#define OP_STARTOF 24
#define OP_SHIFT_RIGHT_2 27
#define OP_SHIFT_LEFT_2 28
#define OP_EVEN 29
#define OP_ODD 30
#define OP_EVEN2 31
#define OP_ODD2 32
#define OP_SHIFT_RIGHT 33
#define OP_SHIFT_LEFT 34
#define OP_HWORD 35
#define OP_LWORD 36

// Each byte's token and its split flags. A byte that splits ends an atom
// and is a token. SPLITS_EXPRESSION bytes split in every scan, and
// SPLITS_OPERAND bytes, which add '#', ':', ';' and '@', in an
// instruction's operands. Any other byte is part of an atom. The originals
// read the table as signed bytes and index it with a signed char, so a byte
// from 0x80 up reads before it.
#define SPLITS_EXPRESSION 0x40
#define SPLITS_OPERAND 0x80
extern unsigned char g_token_table[256][2];

// A step of a grammar list: the class it takes, and the list that follows
// it, or the result that ends the walk in a row of class -1.
typedef struct asmsh_transition {
    char code;
    unsigned char pad_01[3];
    union {
        struct asmsh_transition *next;
        int result;
    } target;
} asmsh_transition;
ASMSH_RECORD_SIZE(asmsh_transition, 8);

// The grammar. g_grammar_classes gives the class of a token, in row
// GRAMMAR_TOKEN, and of a value's ATOM_ kind, in row GRAMMAR_ATOM, or -1.
// g_grammar_actions gives the action for a class in a state, which is the
// class before it. An action's low six bits are its result: 0 accepts the
// token and 1 refuses it. ACTION_PREFIX marks a place where an operand must
// follow, and ACTION_WALK starts a walk of g_grammar_lists, the lists of
// what may follow an '@'.
#define GRAMMAR_TOKEN 0
#define GRAMMAR_ATOM 1
#define ACTION_RESULT 0x3f
#define ACTION_WALK 0x40
#define ACTION_PREFIX 0x80
extern const char g_grammar_classes[][35];
extern const char g_grammar_actions[][26];
extern asmsh_transition g_grammar_lists[];

// The grammar's state, the state before the last token, and the list a
// walk is in, or NULL. g_prefix_position is 1 while an operand must follow:
// at the start, and after '#', '(', '@', ':' and a binary operator.
extern int g_grammar_state, g_previous_state;
extern asmsh_transition *g_grammar_path;
extern int g_prefix_position;

// Step the grammar with token, in row row of g_grammar_classes. Return 0
// for a token it accepts, with *state its class, *flag whether an operand
// must follow, and *path moved along a walk. Return 1 for a token it
// refuses and -1 for one without a class, each with all three as they
// were, but that a walk's refusal has already set *flag. The callers
// report a 1.
int SHC_CDECL advance_grammar(int row, int token, int *state,
                              asmsh_transition **path, int *flag);

// What an operator on the stack does to the one coming in, by the incoming
// operator and then the stack's top: nothing, push, pop and try again, pop
// the '(' a ')' closes, or empty the stack.
#define PRECEDENCE_PUSH 1
#define PRECEDENCE_POP 2
#define PRECEDENCE_CLOSE 3
#define PRECEDENCE_EMPTY 4
extern const unsigned char g_precedence[][37];

// The operator stack, g_operator_depth bytes of it in use.
#define OPERATOR_STACK_BYTES 501
extern int g_operator_depth;
extern signed char g_operator_stack[OPERATOR_STACK_BYTES];

// Push value on the operator stack and return 0, or return -1 when it is
// full.
int SHC_CDECL push_byte(signed char value);

// Pop the top byte and return it, or return 0 when the stack is empty.
int SHC_CDECL pop_byte(void);

// Return the top byte without popping it, or 0 when the stack is empty.
int SHC_CDECL peek_byte(void);

// The flags that tell open_expression how to start. PARSE_RECYCLE frees
// every expression and every term for reuse, and stays set until a
// statement's operands begin. PARSE_OPEN takes a new expression, and
// PARSE_RESET clears the depths and the grammar. A ',' sets PARSE_OPEN to
// end its expression, with PARSE_RESET outside parentheses. PARSE_DONE says
// the statement's operands are complete.
#define PARSE_RECYCLE 8
#define PARSE_DONE 0x10
#define PARSE_RESET 0x20
#define PARSE_OPEN 0x40
#define PARSE_START (PARSE_RESET | PARSE_OPEN)
#define PARSE_FINISHED (PARSE_RECYCLE | PARSE_DONE | PARSE_START)
extern unsigned char g_parse_flags;

// The text being parsed, where it ends, and where the scan has reached.
// Most reports name g_expression_text as their place.
extern const char *g_expression_text, *g_expression_end, *g_expression_cursor;

// EXPRESSION_PLAIN, or EXPRESSION_IMMEDIATE after a '#'. The originals
// test for the modes from EXPRESSION_UNUSED up, which nothing sets.
#define EXPRESSION_UNUSED 6
extern int g_expression_mode;

// The scan's last result: the token to handle next, the token read after
// the atom, and the atom, a name or a number, if g_has_atom is set.
extern int g_pending_token, g_saved_token, g_has_atom;
extern const char *g_atom_text;
extern int g_atom_length;

// The last token handled, blanks apart.
extern int g_dispatched_token;

// 1 from a unary minus until the atom after it is read. convert_literal
// then takes a decimal up to 2147483648, and a fixed-point 1 as the least
// fraction.
extern int g_unary_minus;

// The first byte of the operand that is neither a blank nor a ';'.
extern unsigned char g_operand_lead;

// The '(' still open, those of them that the operator stack holds, the '@'
// still open, and g_at_depth's value after the last expression. Nothing
// sets g_outer_depth or g_inner_depth but to 0.
extern int g_paren_depth, g_nested_depth, g_at_depth, g_prior_at_depth;
extern int g_outer_depth, g_inner_depth;

// 1 while an instruction's operands are parsed. The scanner then splits at
// the operand bytes, H' is no floating literal, and classify_operand makes
// the operand's displacement.
extern int g_operand_parse;

// 1 lets H' be a floating literal's bits, in a floating data field.
extern int g_hex_float;

// NUMBER_PARSE while evaluate_macro_number parses, which must find a plain
// number. process_name sets NUMBER_REFUSED at the first name or '$',
// without a report, and stops the parse.
#define NUMBER_PARSE 1
#define NUMBER_REFUSED 3
extern char g_number_parse;

// The symbol behind the last value that is an address in a section, or
// NULL for the location. read_operand_value takes its section.
extern const asmsh_symbol *g_address_symbol;

// The term count of the last operand that was a plain expression.
extern short g_operand_count;

// Written and never read, or never set to more than one value: the
// originals' leftovers. g_restored_terms counts the terms appended.
extern int g_atom_flags, g_operand_flags, g_atom_mode, g_restored_terms;
extern int g_restricted_atom, g_operand_pending, g_operand_state;

#if defined(_MSC_VER)
// The scanner's state and the parser's as the originals hold them, in two
// blocks. R10's code takes a member's address by adding its offset to its
// block's, as dispatch_token does for advance_grammar's three. VC4.0 at
// /Od makes that add only from a member of a struct.
// evaluate_macro_number saves and restores both blocks whole.
typedef struct asmsh_parse_state {
    int pending_token, saved_token, has_atom;
    const char *atom_text;
    int atom_length, atom_flags;
    asmsh_term *previous_term, *current_term;
    int operand_flags, operand_state, restricted_atom;
    int prefix_position, grammar_state;
    asmsh_transition *grammar_path;
} asmsh_parse_state;
extern asmsh_parse_state g_parse_state;

struct asmsh_operand_context;
struct asmsh_operand_node;
typedef struct asmsh_entry_context {
    const char *expression_text;
    int at_depth, paren_depth;
    unsigned char parse_flags, operand_lead;
    int term_capacity, term_count;
    asmsh_term *term_head, *term_tail;
    int expression_capacity, expression_count;
    asmsh_expression *expressions, *expression_tail;
    unsigned int field_30;
    struct asmsh_operand_context *operand_base;
    unsigned int field_38;
    int operand_capacity, operand_used;
    struct asmsh_operand_node *operand_storage, *operand_tail;
    const char *expression_end;
    char operand_marker, operand_rejected;
    asmsh_expression *current_expression;
    struct asmsh_operand_node *last_operand;
    int operand_end, expression_mode, outer_depth;
    char required_suffix;
} asmsh_entry_context;
extern asmsh_entry_context g_entry_context;
#endif

// A member of the scanner's and the parser's state, through g_parse_state
// where the Windows build has it, for the functions whose originals reach
// it there.
#if defined(_MSC_VER)
#define PARSE_STATE(member) g_parse_state.member
#else
#define PARSE_STATE(member) g_##member
#endif

// The symbol of a term of kind ATOM_SYMBOL, or of mode MODE_SYMBOL. The
// originals keep its address in the value's low word.
#if defined(_MSC_VER)
#define TERM_SYMBOL(term) ((asmsh_symbol *)(term)->value.low)
#else
// Return the symbol that term names, whose address fills its value in a
// native build. term must be a symbol's, as TERM_SYMBOL says.
asmsh_symbol *SHC_CDECL term_symbol(const asmsh_term *term);
#define TERM_SYMBOL(term) term_symbol(term)
#endif

// The last kind that evaluate_expression and reduce_operator take for a
// register. Nothing makes a term of the kinds between ATOM_EXTRA_CONTROL and
// ATOM_SYMBOL.
#define LAST_REGISTER_KIND 27

// The term pool: the terms allocated and those taken so far, the first
// block and the last term, and the term taken last and the one before. The
// readers of the second pass's records set g_current_term to NULL before
// each expression they read, and then g_term_count to its count of terms.
// VC4.0 compares a pool's count with its capacity in the original's order
// only while the capacity is declared first.
extern int g_term_capacity, g_term_count;
extern asmsh_term *g_term_head, *g_term_tail;
extern asmsh_term *g_current_term, *g_previous_term;

// The expressions: those allocated and those in use, the list, its last,
// and the one handed out last.
extern int g_expression_capacity, g_expression_count;
extern asmsh_expression *g_expressions, *g_expression_tail;
extern asmsh_expression *g_current_expression;

// The evaluator's stack of values, 100 of them. g_term_top is one past the
// last, or NULL for an empty stack.
#define TERM_STACK_SIZE 100
extern asmsh_term *g_term_top;
extern asmsh_term g_term_stack[TERM_STACK_SIZE];

#if defined(_MSC_VER)
// The stack as the originals hold it: they reach the values as the top's
// address plus 4.
typedef struct asmsh_evaluation_stack {
    asmsh_term *top;
    asmsh_term entries[TERM_STACK_SIZE];
} asmsh_evaluation_stack;
extern asmsh_evaluation_stack g_evaluation_stack;
#endif

// parse_expression's modes. PARSE_EXPRESSION parses one whole expression.
// PARSE_OPERAND parses one operand of an instruction, into the expression
// its caller holds unless a ',' has ended that one. PARSE_NUMBER is
// PARSE_EXPRESSION for evaluate_macro_number, which refuses names in
// silence. PARSE_FIELD is a directive's operand, whose '*', '/' and shifts
// may take addresses. PARSE_FIXED takes every number as a fixed-point
// fraction, and PARSE_FLOAT refuses every operator.
#define PARSE_EXPRESSION 0
#define PARSE_OPERAND 1
#define PARSE_NUMBER 2
#define PARSE_FIELD 3
#define PARSE_FIXED 4
#define PARSE_FLOAT 5

// The status bits that parse_expression returns. R10's originals OR and
// test STATUS_FAILED as a short in most places, which is OR ECX,0xffff8000.
// VC4.0 at /Od makes that only from the cast to short, and R26's code is
// the same either way.
#define STATUS_RETURNED                                                        \
    (STATUS_FAILED | STATUS_FLOAT_OPERAND | STATUS_NO_MEMORY |                 \
     STATUS_OPERAND_REFUSED | STATUS_DIVIDE_BY_ZERO | STATUS_REGISTER |        \
     STATUS_UNDEFINED)

// Parse the length bytes at text into an expression, evaluate it, and return
// its status under STATUS_RETURNED. *out is the expression: a new one, or in
// PARSE_OPERAND the one *out already names until a ',' ends it. width is the
// bytes each number is read in. An empty text returns 0, with g_number_parse
// and g_operand_parse set for the mode and nothing else done.
//
// The parse ends at the text's end, at a ',' or at a status that stops it.
// Every mode but PARSE_OPERAND then finishes the expression by
// finish_expression, unless a failure stopped it. It gives the grammar
// TOKEN_END, whose refusal reports
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, and sets PARSE_FINISHED.
//
// PARSE_OPERAND finishes the expression only where a ',' ends it. A text that
// ends without one returns 0 and leaves the expression unevaluated. The call
// made once g_operand_end is READ_END then finishes it. That call parses no
// text.
//
// With PARSE_RECYCLE set, the next expression opened takes this one's place
// and its terms'. So a caller reads the result, or saves its terms, before it
// parses again.
//
// text[length] must be readable. If no expression can be allocated, the
// originals write the failure through *out as the caller left it. In
// PARSE_EXPRESSION, the atom after a ',' joins the expression the ',' ended,
// which then fails to evaluate.
unsigned short SHC_CDECL parse_expression(int mode,
                                          const char *text,
                                          int length,
                                          asmsh_expression **out,
                                          int width);

// Start a parse as g_parse_flags asks, and return 0 or
// allocate_expression's status. PARSE_RECYCLE recycles the expressions and
// terms first. PARSE_OPEN takes a new expression into *out, empties the
// operator stack and the value stack, drops the tokens held, and sets
// g_expression_mode to EXPRESSION_PLAIN. PARSE_RESET clears the depths, the
// grammar and g_unary_minus. Each of those two bits is cleared as it is
// acted on. Without PARSE_OPEN, *out is untouched.
short SHC_CDECL open_expression(asmsh_expression **out);

// Take the next free expression into *out, cleared, and return 0. Its
// signature and its kind are -1. The first call allocates 25 expressions,
// and a call that finds none free one more. A failed allocation reports
// ASMSH_MEMORY_OVERFLOW_407 and returns STATUS_NO_MEMORY, with *out
// untouched.
short SHC_CDECL allocate_expression(asmsh_expression **out);

// Scan the next atom at *cursor and the token that ends it, move *cursor
// past them, and return 0. The token held from the last scan becomes
// g_pending_token. mode is 0 for an expression's splitting bytes and 1 for
// an operand's. A byte doesn't split inside a "..." string or an F'
// literal. A lone '<' or '>' is part of an atom, and two in a row are a
// shift. Blanks before a token are skipped, and blanks before an atom are
// TOKEN_BLANK. At the text's end the token is TOKEN_NONE. The first byte
// of the operand goes to g_operand_lead.
//
// end is one past the text, and *end must be readable: the scan reads it,
// though it joins no atom. A run of blanks that reaches a blank at *end
// leaves the token held as it was, so the token before is handled
// twice.
short SHC_CDECL scan_atom(int mode, const char **cursor,
                          const char *end);

// Handle what scan_atom found: g_pending_token through dispatch_token, then
// the atom through process_atom, with width the bytes a number is read in.
// A token's status that stops the scan is returned at once, and the atom is
// skipped. Otherwise return the atom's status, or the token's where there
// is no atom.
unsigned short SHC_CDECL process_scan(asmsh_expression *out,
                                      int width);

// Read the atom at g_atom_text into out as a term. A number, a quoted
// constant or a literal with a radix prefix goes to process_number, with
// width the bytes it is read in. A size suffix alone goes to
// apply_size_suffix, and any other atom to process_name. After a number or
// a name, out's indirection takes g_at_depth. Return the reader's
// status.
unsigned short SHC_CDECL process_atom(asmsh_expression *out,
                                      int width);

// A literal's kind, as classify_number tells them apart. NUMBER_PLAIN has
// no prefix and takes the default radix.
#define NUMBER_PLAIN 1
#define NUMBER_BINARY 2
#define NUMBER_OCTAL 3
#define NUMBER_DECIMAL 4
#define NUMBER_HEX 5
#define NUMBER_SINGLE 6
#define NUMBER_DOUBLE 7
#define NUMBER_STRING 9
#define NUMBER_FIXED 10

// The radix of a literal without a prefix, which .RADIX sets.
#define RADIX_BINARY 1
#define RADIX_OCTAL 2
#define RADIX_DECIMAL 3
#define RADIX_HEX 4
extern char g_default_radix;

// Append the number at g_atom_text to out as a value term, and return out's
// status. The term's kind is the literal's ATOM_ kind. The number must fit
// width bytes: a decimal as a signed number and any other as an unsigned
// one, but for a decimal 128 or 32768 right after a '-'. A size suffix
// after it goes to apply_size_suffix.
//
// A malformed literal, or a term the grammar refuses, reports
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 and sets STATUS_FAILED. A
// value out of range reports ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, and a
// character constant over four characters
// ASMSH_CHARACTER_CONSTANT_TOO_LONG. A floating literal out of range
// reports ASMSH_OPERAND_OVERFLOW, ASMSH_OPERAND_UNDERFLOW or
// ASMSH_OPERAND_DENORMALIZED. Each sets its STATUS_ bit. A fixed-point
// fraction above 1 reports ASMSH_ILLEGAL_VALUE_IN_OPERAND_402 and sets
// STATUS_FAILED. The term is appended after any of these. When the append
// fails, out still counts the term.
unsigned short SHC_CDECL process_number(asmsh_expression *out,
                                        int width);

// Return the NUMBER_ kind of the literal at g_atom_text, or 0 for none.
// Under OVERRIDE_FIXED every atom is NUMBER_FIXED. An F' literal is a
// single or a double by the S or D in it, or else by the statement's size.
// An H' literal is one too while g_hex_float is set, by the .S or .D that
// ends it. A kind that disagrees with the statement's size reports
// ASMSH_ILLEGAL_PRECISION and takes the size's. text must be g_atom_text,
// and length is unused. The byte after the atom is read. Without a size
// the originals test an unset local for the disagreement.
int SHC_CDECL classify_number(asmsh_expression *out,
                              const char *text, int length);

// Convert the n bytes of the literal at text by its *kind, and return the
// parser's LITERAL_ status, or -1 for a kind with no parser. A NUMBER_PLAIN
// literal takes g_default_radix's kind, and *kind is set to the kind
// converted. The text is cut at its first '.' outside quotes, where a size
// suffix starts, unless it starts with F or is a fixed-point fraction. out
// must hold two words for a double.
int SHC_CDECL convert_literal(const char *text, int n,
                              int *kind, unsigned int *out);

// A register name's term: its ATOM_ kind, its number and its width.
typedef struct asmsh_register_token {
    signed char operation, number, width;
} asmsh_register_token;
extern asmsh_register_token g_register_tokens[];

// Append the name at g_atom_text to out, and return out's status. A name
// that is an operator's returns the low byte of push_operator's status
// instead, sign-extended, and an EQU kept as terms returns 0. '$' is the
// location. A register's name, or a .REG or .FREG name, is a register term.
// HIGH, LOW, HWORD, LWORD, SIZEOF, STARTOF, $EVEN, $ODD, $EVEN2 and $ODD2
// are operators, which go on the operator stack. An EQU kept as terms gives
// those terms. Any other name is a symbol, looked up as an operand and so
// created if it is new: its term holds the symbol's address, and its flags
// say whether it is defined, imported, absolute or relocatable. A size
// suffix after the name goes to apply_size_suffix.
//
// A name that is no symbol, a register where none may stand and a term the
// grammar refuses report ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, and a
// name or '$' among fixed-point numbers ASMSH_SYNTAX_ERROR_IN_DIRECTIVE.
// Both set STATUS_FAILED. A name over NAME_LIMIT bytes reports
// ASMSH_SYMBOL_NAME_TOO_LONG and is cut. While g_number_parse is
// NUMBER_PARSE, a '$' or a well-formed name sets it to NUMBER_REFUSED and
// fails without a report. A register is refused in an operand that starts
// with '(', wherever the register stands in it. A0G, A1, A1G, M0 and M1
// have no register term, and evaluate as the constant 0.
unsigned short SHC_CDECL process_name(asmsh_expression *out);

// The size suffixes, B, W and L in either case, with the bytes of each. The
// originals keep the count right before the suffixes.
typedef struct asmsh_size_suffix {
    char name[4];
    int width, index;
} asmsh_size_suffix;
extern asmsh_size_suffix g_size_suffixes[];
extern int g_size_suffix_count;

// Give the last term of out the size that the suffix after the atom's '.'
// names, and return 0. The term must be a number or a character constant
// that no suffix has sized, and not follow a ')'. Its value must fit the
// size: a decimal as a positive number, or with after_minus 1, for one
// after a unary minus, as the negative one. Any other value fits as a
// signed or an unsigned number. The value is then extended from the size.
//
// A suffix that is not one letter of B, W and L reports
// ASMSH_ILLEGAL_CONSTANT_SIZE_808 and returns STATUS_BAD_SIZE. A value that
// doesn't fit reports ASMSH_ILLEGAL_CONSTANT_SIZE_836 and returns
// STATUS_OUT_OF_RANGE, with the term cut all the same. Anything else, a
// suffix on a name among them, reports
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 and sets STATUS_FAILED.
unsigned short SHC_CDECL apply_size_suffix(asmsh_expression *out,
                                           int after_minus);

// Copy entry into the pool's next term, keeping that term's link, and make
// it g_current_term. The term is linked to no expression: the caller counts
// it, and sets first for an expression's first. The pool grows by 100 terms
// at first and by 10 after. Return 0. A failed allocation reports
// ASMSH_MEMORY_OVERFLOW_407 and returns STATUS_NO_MEMORY.
short SHC_CDECL append_term(const asmsh_term *entry);

// Copy expression's terms into a new array at *out, and return how many.
// Each copy's next is NULL, and the last's SAVED_END. An expression without
// terms returns 0 and leaves *out alone. A failed allocation reports
// ASMSH_MEMORY_OVERFLOW_958, which ends the run.
short SHC_CDECL save_terms(const asmsh_expression *expression,
                           asmsh_term **out);

// Append the terms that save_terms saved at entries to out, and return how
// many. NULL appends none. A failed append reports
// ASMSH_MEMORY_OVERFLOW_407 and then ASMSH_MEMORY_OVERFLOW_958, which ends
// the run.
short SHC_CDECL restore_terms(const asmsh_term *entries,
                              asmsh_expression *out);

// Free every expression and every term for reuse, and return 0. Nothing is
// released: the next ones taken are the first again.
int SHC_CDECL reset_expressions(void);

// Handle token. Unless it is TOKEN_BLANK, step the grammar with it first,
// and report ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 with STATUS_FAILED
// if the grammar refuses it. Then call its handler from g_token_handlers,
// and return the handler's status. A token past TOKEN_OR, but for the
// shifts, has no handler and returns 0. Every token but TOKEN_BLANK
// becomes g_dispatched_token, and every one but TOKEN_BLANK and
// TOKEN_MINUS clears g_unary_minus.
unsigned short SHC_CDECL dispatch_token(asmsh_expression *out,
                                        int token);

// A token's handler, and the handlers by token. A token without one has
// NULL. R10's table starts at token 1.
typedef unsigned short SHC_CDECL
asmsh_token_handler(asmsh_expression *out, int token);
extern asmsh_token_handler *g_token_handlers[];

// The handlers. Each returns 0, or the status of a failure. A report of
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 comes with STATUS_FAILED.
//
// token_blank and token_end do nothing. token_immediate sets
// g_expression_mode to EXPRESSION_IMMEDIATE, and reports a '#' inside
// parentheses. token_indirect counts an '@', and reports a third.
// token_colon always reports. token_comma ends the expression, through
// PARSE_OPEN, and reports a ',' inside a '(' that the operator stack holds.
// token_open_paren counts a '('. After '#' or '@' it looks ahead: the '('
// goes on the operator stack only if its ')' comes before any ',' or ':',
// and a token other than a blank, a ',' or a ':' follows the ')'. The end
// of the text counts as such a token. A '(' after anything else always goes
// on the stack. token_close_paren pops the operators back to a '(' that the
// stack holds. Otherwise it ends an '@' level of an operand that starts
// with '@'. A ')' without a '(' reports.
//
// The others push their operator through push_operator.
asmsh_token_handler token_blank;
asmsh_token_handler token_immediate;
asmsh_token_handler token_and;
asmsh_token_handler token_open_paren;
asmsh_token_handler token_close_paren;
asmsh_token_handler token_multiply;
asmsh_token_handler token_plus;
asmsh_token_handler token_comma;
asmsh_token_handler token_minus;
asmsh_token_handler token_divide;
asmsh_token_handler token_colon;
asmsh_token_handler token_end;
asmsh_token_handler token_indirect;
asmsh_token_handler token_xor;
asmsh_token_handler token_or;
asmsh_token_handler token_shift_left;
asmsh_token_handler token_shift_right;

// Put the operator token on the operator stack through reduce_operator,
// and return its status. A '-', '+', '^' or '~' in prefix position, or in
// an expression without terms, becomes OP_NEGATE, OP_PLUS or OP_NOT. A '-'
// clears g_unary_minus, and sets it when it becomes OP_NEGATE.
asmsh_token_handler push_operator;

// Bring the operator token to the operator stack. While g_precedence says
// the stack's top goes first, pop it and append it to out as an operator
// term. Then push token, or for OP_CLOSE drop the '(' it closes. OP_END
// pops everything down to a '('. Return 0. A full stack or a failed append
// reports ASMSH_MEMORY_OVERFLOW_407 and returns STATUS_NO_MEMORY. An
// operator other than OP_ADD and OP_NEGATE popped onto a register is lost.
// It reports ASMSH_REGISTER_IN_EXPRESSION, sets STATUS_FAILED and returns
// out's status. Once an operator has been popped into out, a later failure
// returns 0, and only out's status records it.
asmsh_token_handler reduce_operator;

// Finish a parsed expression: empty the operator stack into it, evaluate
// it, and classify it as an operand. Return 0, or the status that stopped
// it. A '(' left on the stack, more '@' than the expression before it in
// the same operand had, or more than two '@' reports
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 and returns STATUS_FAILED. An
// instruction's operand of class CLASS_VALUE is evaluated again by
// classify_operand, which drops the status bits of the parse.
short SHC_CDECL finish_expression(asmsh_expression *expression);

// evaluate_expression's modes. The EVALUATE_QUIET ones report only a syntax
// error, a full value stack and what the two overrides refuse. The _FINAL
// ones first put an EQU's terms in place of its name, and resolve the symbols
// that were undefined when they were read. EVALUATE_FINAL also folds the
// terms: what comes to a number becomes one term, and what stays is left for
// the linker.
#define EVALUATE_LOUD 0
#define EVALUATE_FINAL 1
#define EVALUATE_QUIET 2
#define EVALUATE_QUIET_FINAL 3

// Work expression's terms out, and return its status, which this call sets
// anew. The result goes to its kind, flags, value and place. A register alone
// gives its number. Otherwise the terms must come to one value, which is 0
// where a fault made it meaningless. An operator's result and a symbol's
// value are cut to 32 bits and sign-extended, and a lone literal keeps the
// words it was read into. An expression after '#' has kind EXPR_IMMEDIATE,
// and any other EXPR_VALUE. numeric_override is read and cleared.
//
// An expression without terms, or one whose terms leave no value or several,
// reports ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 and sets STATUS_FAILED.
// In an _FINAL mode, a symbol still undefined reports
// ASMSH_UNDEFINED_SYMBOL_REFERENCE, sets STATUS_UNDEFINED and leaves the
// flags and the value 0. A register after '#' reports
// ASMSH_REGISTER_IN_EXPRESSION and sets STATUS_FAILED, alone or among other
// terms. Anywhere else, an operator beside a register finds an operand
// missing. evaluate_operator reports that and the operators' other faults. An
// expression that EVALUATE_FINAL has folded must not be evaluated again as it
// is.
short SHC_CDECL evaluate_expression(asmsh_expression *expression,
                                    int mode);

// Push a copy of entry on the value stack and return 0. A full stack
// reports ASMSH_MEMORY_OVERFLOW_407 and returns 1.
int SHC_CDECL push_term(const asmsh_term *entry);

// Pop the top of the value stack into entry and return 0. An empty stack
// reports ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 and returns 1.
int SHC_CDECL pop_term(asmsh_term *entry);

// What an operator leaves for the linker, which evaluate_operator returns
// through *operation. EVALUATE_FINAL rewrites the operator's term to the
// operator named, and drops the term for LINK_NONE. A shift keeps its count
// in the term.
#define LINK_NONE 0
#define LINK_SUBTRACT 1
#define LINK_ADD 2
#define LINK_NEGATE 3
#define LINK_SIZEOF 4
#define LINK_MULTIPLY 5
#define LINK_DIVIDE 6
#define LINK_STARTOF 8
#define LINK_SHIFT_RIGHT 9
#define LINK_SHIFT_LEFT 10
#define LINK_SHIFT_RIGHT_2 11
#define LINK_SHIFT_LEFT_2 12
#define LINK_HIGH 13
#define LINK_LOW 14
#define LINK_HWORD 15
#define LINK_LWORD 16

// The tables that say what a result is, and the evaluator's two operands.
// g_evaluation_classes gives each operator's class. g_evaluation_rules
// gives, for the right operand's class and then the left's, the result's
// mode bits by the operator's class, and the operand whose section the
// result takes. VC4.0 at /O2 orders R26's comparisons of the operands'
// sections as the original does only while the operands follow a table, the
// left before the right.
typedef struct asmsh_evaluation_rule {
    unsigned char flags[4];
    asmsh_term *source;
} asmsh_evaluation_rule;
extern const asmsh_evaluation_rule g_evaluation_rules[3][4];
extern const int g_evaluation_classes[];
extern asmsh_term g_eval_left, g_eval_right;

// Apply the operator token, an OP_ code, to the value stack: pop its operand,
// or two for a binary operator, and push the result. mode is one of
// evaluate_expression's. width is the expression's, and an odd one lets '*',
// '/' and the shifts take addresses. numeric is its numeric_override. Return
// the STATUS_ bits of what went wrong. A missing operand gives STATUS_FAILED,
// and pop_term reports it in every mode. The others are not reported in a
// quiet mode: STATUS_FLOAT_OPERAND and STATUS_REGISTER for an operand that is
// a floating literal or a register, STATUS_OPERAND_REFUSED,
// STATUS_OUT_OF_RANGE and STATUS_DIVIDE_BY_ZERO. The reports are
// ASMSH_ILLEGAL_OPERATION_FOR_RELATIVE_VALUE for an address where the
// operator takes none, ASMSH_INVALID_STARTOF_SIZEOF_OPERAND,
// ASMSH_ILLEGAL_SYMBOL_IN_EXPRESSION for the alignment tests and a shift's
// count, ASMSH_ILLEGAL_VALUE_IN_OPERAND_402 for an overflow, and
// ASMSH_DIVISION_BY_ZERO.
//
// Under OVERRIDE_FIXED any operator but OP_NEGATE reports
// ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, and under OVERRIDE_FLOAT every operator
// reports ASMSH_ILLEGAL_OPERAND_406. Both return STATUS_FAILED before any
// pop, in every mode. The difference of two addresses in one section is a
// number. In EVALUATE_FINAL a result that is a number folds into the right
// operand's term, and the left's is dropped. Every result is cut to 32 bits
// and sign-extended. A refused operator still pushes its right operand as the
// result.
int SHC_CDECL evaluate_operator(int token, int mode,
                                int *operation, char width,
                                char numeric);

// The classes of operand signatures. A register's class says which
// register it is: R0 or another general register, GBR or another control
// register, FPUL or another system register, and so on. An operand that is
// no register is CLASS_DISPLACEMENT after '@', CLASS_IMMEDIATE after '#',
// and else CLASS_VALUE. CLASS_POST_INCREMENT and CLASS_PRE_DECREMENT are
// the '+' after a register and the '-' before one.
#define CLASS_R0 0
#define CLASS_REGISTER 1
#define CLASS_GBR 2
#define CLASS_CONTROL 3
#define CLASS_SYSTEM 4
#define CLASS_PC 5
#define CLASS_IMMEDIATE 6
#define CLASS_DISPLACEMENT 7
#define CLASS_VALUE 8
#define CLASS_POST_INCREMENT 9
#define CLASS_PRE_DECREMENT 10
#define CLASS_INDIRECT 11
#define CLASS_FR0 13
#define CLASS_FLOAT_REGISTER 14
#define CLASS_FPUL 15
#define CLASS_DOUBLE_REGISTER 16
#define CLASS_PAIR_REGISTER 17
#define CLASS_VECTOR_REGISTER 18
#define CLASS_MATRIX 19
#define CLASS_EXTRA_CONTROL 20

// Give an evaluated expression its signature and its kind as an operand,
// and return 0. A register alone, with a '+' after it or a '-' before it,
// takes its classes and its EXPR_ kind. A floating constant takes the class
// of a double register or a pair register, by its precision, and
// EXPR_FLOAT. Any other expression is a displacement in an operand that
// starts with '@', an immediate in one that starts with '#', and else a
// value. A value's term count goes to g_operand_count. In an instruction's
// operand it is then made relative to the program counter by
// append_pc_subtraction, and evaluated again in EVALUATE_QUIET. An
// expression without terms, or one term that is no value, reports
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 and returns STATUS_FAILED. A
// failed append reports ASMSH_MEMORY_OVERFLOW_407. "-R0" is classed as
// CLASS_REGISTER, not CLASS_R0.
short SHC_CDECL classify_operand(asmsh_expression *expression);

// Append to out the terms that subtract the program counter: the location
// and PC_AHEAD_BYTES. In the delay slot of a branch whose target was saved,
// they are that target and DELAY_SLOT_BYTES instead. An instruction with
// INSTRUCTION_PC_DATA appends nothing: the second pass works out its
// displacement. Return 0, or the first failed append's status.
short SHC_CDECL append_pc_subtraction(asmsh_expression *out);

// Append to out a copy of the terms of the section's last delayed branch,
// which record_delayed_branch saved. out must hold a term already. Return
// 0, or STATUS_NO_MEMORY when an append fails.
short SHC_CDECL append_branch_target(asmsh_expression *out);

// The evaluators of the operators that work on one operand. item is the
// operand on the value stack, whose next is the term it came from. final is
// 1 in the _FINAL modes of evaluate_expression, and 0 in the others. Each
// returns 0, or 1 for an operand it refuses, which evaluate_operator
// reports.
//
// evaluate_sizeof and evaluate_startof take a section's name. Without final
// they check the name, unless it is undefined, and give 0 with
// VALUE_UNDEFINED. With final, a DUMMY section gives its size or its
// address, and the operand and its term lose their flags. Any other section
// is left to the linker, with *operation LINK_SIZEOF or LINK_STARTOF. The
// operand and its term then keep only the flags of VALUE_RELATIVE, and gain
// VALUE_RELOCATABLE.
//
// evaluate_even and evaluate_even2, for $EVEN and $EVEN2, give 1 for a
// label whose address is a multiple of 2, or of 4, and 0 for any other.
// evaluate_odd and evaluate_odd2, for $ODD and $ODD2, give the opposite.
// The label must be a plain one, in a section that LOCATE placed or that is
// aligned to that boundary. Without final, an undefined label gives 0 and
// stays VALUE_UNDEFINED.
//
// evaluate_high, evaluate_low, evaluate_hword and evaluate_lword are HIGH,
// LOW, HWORD and LWORD. A number gives bits 8 to 15, 0 to 7, 16 to 31 or 0
// to 15 of its low word. Any other value stays as it is, and without final
// gains VALUE_UNDEFINED. With final, the operand keeps only the flags of
// VALUE_RELATIVE, gains VALUE_RELOCATABLE and is left to the linker, with
// *operation the operator's LINK_ code. They always return 0.
typedef int SHC_CDECL asmsh_evaluator(asmsh_term *item, int final,
                                      int *operation);
asmsh_evaluator evaluate_sizeof;
asmsh_evaluator evaluate_startof;
asmsh_evaluator evaluate_even;
asmsh_evaluator evaluate_odd;
asmsh_evaluator evaluate_even2;
asmsh_evaluator evaluate_odd2;
asmsh_evaluator evaluate_high;
asmsh_evaluator evaluate_low;
asmsh_evaluator evaluate_hword;
asmsh_evaluator evaluate_lword;

// Put the terms of each EQU that was kept as terms in place of its name in
// *expression, and return the new count of terms. With no such EQU it
// returns 0 and leaves the terms. An EQU's terms are not expanded in turn.
// g_expression_mode takes the first term's subtype, if there is one, and
// the terms put in take it too. A failed allocation reports
// ASMSH_MEMORY_OVERFLOW_958, which ends the run.
short SHC_CDECL expand_equates(asmsh_expression **expression);

// Append the location to out as a term, VALUE_LOCATION unless the section
// is placed by LOCATE or is DUMMY. It becomes out's first term if out has
// none. Return 0, or STATUS_NO_MEMORY, which out's status takes too.
short SHC_CDECL append_location(asmsh_expression *out);

// Append an operator's term to out: OP_SUBTRACT, OP_SHIFT_RIGHT_2 or
// OP_SHIFT_LEFT_2. Only append_subtract makes its term out's first when out
// has none. Each returns 0, or STATUS_NO_MEMORY, which out's status takes
// too.
short SHC_CDECL append_subtract(asmsh_expression *out);
short SHC_CDECL append_shift_right_2(asmsh_expression *out);
short SHC_CDECL append_shift_left_2(asmsh_expression *out);

// Append value to out as a 4-byte number. out must hold a term already.
// Return 0, or STATUS_NO_MEMORY, which out's status takes too.
short SHC_CDECL append_constant(asmsh_expression *out,
                                unsigned int value);

// Append OP_ADD's term to out, which must hold the two terms it adds.
// Return 0, or STATUS_NO_MEMORY, which out's status takes too.
short SHC_CDECL append_add(asmsh_expression *out);

// The letter a floating literal's exponent must have in the field being
// read, S or D.
extern char g_required_suffix;

// Make the precision of the floating literal in the field at
// g_field_text agree with g_required_suffix. In an F' literal the
// exponent's letter is overwritten. In an H' literal the letter after its
// '.' is, or with no '.' one is added with the letter, which lengthens the
// field by two bytes that must be writable. A letter that differed reports
// ASMSH_ILLEGAL_PRECISION. A field with a blank in it is left alone.
void SHC_CDECL normalize_float_precision(void);

#endif // ASMSH_EXPRESSION_H
