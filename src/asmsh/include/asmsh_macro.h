// The macro processor: macro definitions (macro/define.c), calls and
// their arguments (macro/call.c, macro/names.c, macro/parameter.c), the
// operands as a stream (macro/stream.c), the expansion of a body's lines
// (macro/expand.c), the preprocessor variables of .ASSIGNA and .ASSIGNC
// (macro/variables.c), the string functions (macro/strings.c), the
// iterations of .AREPEAT and .AWHILE (macro/iteration.c, macro/while.c),
// and the conditionals of .AIF (macro/conditional.c,
// macro/conditional_step.c, macro/conditional_close.c).
//
// A body is stored as its lines, each ended by a 0. A byte that repeats
// the one before is stored as a count from 1 to 8. A block of a body ends
// at 0xff, and the body at the end byte of the source's character code.
#ifndef ASMSH_MACRO_H
#define ASMSH_MACRO_H

#include "asmsh_source.h"
#include "asmsh_statement.h"

// A block of text: a parameter's value or default, a variable's value, a
// string function's result, or a reader's scratch. previous stacks a
// parameter's values, one for each open call that gave it one.
#define MACRO_TEXT_BYTES 256
typedef struct asmsh_macro_value {
    char text[MACRO_TEXT_BYTES];
    struct asmsh_macro_value *previous;
} asmsh_macro_value;
ASMSH_RECORD_SIZE(asmsh_macro_value, 260);

// A name of the macro processor: MACRO_NAME_BYTES, padded with spaces.
#define MACRO_NAME_BYTES 32

// A parameter of a macro: its name as written, its default or NULL, and
// the value that the innermost call to give it one gave.
typedef struct asmsh_macro_parameter {
    char name[MACRO_NAME_BYTES];
    asmsh_macro_value *fallback;
    asmsh_macro_value *value;
    struct asmsh_macro_parameter *next;
} asmsh_macro_parameter;
ASMSH_RECORD_SIZE(asmsh_macro_parameter, 44);

// A block of a body. Its unwritten bytes hold the body's end byte, and a
// full block's last byte is BODY_LINK. The end byte is BODY_END_EUC under
// CODE_EUC and CODE_SJIS_AS_EUC, and BODY_END_SJIS under the others.
#define BODY_BLOCK_BYTES 512
#define BODY_LINK (-1)
#define BODY_END_EUC 127
#define BODY_END_SJIS (-2)
typedef struct asmsh_macro_block {
    char data[BODY_BLOCK_BYTES];
    struct asmsh_macro_block *next;
} asmsh_macro_block;
ASMSH_RECORD_SIZE(asmsh_macro_block, 516);

// A macro: its name in upper case, the blocks of its body, and its count
// parameters. cursor is where the body's next byte goes, and free_bytes the
// room left in the last block. Nothing reads the two once the body is
// captured.
typedef struct asmsh_macro_definition {
    char name[MACRO_NAME_BYTES];
    asmsh_macro_block *first, *last;
    struct asmsh_macro_definition *next;
    char *cursor;
    asmsh_macro_parameter *parameters;
    short free_bytes, count;
} asmsh_macro_definition;
ASMSH_RECORD_SIZE(asmsh_macro_definition, 56);

// A macro call being expanded: its macro, the call it was made from, and
// the place in the body read so far. label is the five digits that \@
// stands for in this call, empty until the first \@. bound has a byte for
// each parameter, 1 for one the call gave a value. depth is the count of
// open conditionals when the call began.
typedef struct asmsh_macro_call {
    asmsh_macro_definition *definition;
    struct asmsh_macro_call *parent;
    char *cursor;
    asmsh_macro_block *block;
    char label[8];
    char *bound;
    short depth;
} asmsh_macro_call;
ASMSH_RECORD_SIZE(asmsh_macro_call, 32);

// A preprocessor variable, which .ASSIGNA and .ASSIGNC set and \&name
// expands. fixed marks one that the ASSIGNA or ASSIGNC option set, whose
// value the directives then keep.
typedef struct asmsh_variable {
    char name[MACRO_NAME_BYTES];
    asmsh_macro_value *value;
    struct asmsh_variable *next;
    char fixed;
} asmsh_variable;
ASMSH_RECORD_SIZE(asmsh_variable, 44);

// An operand of a conditional: its text and the text's length, which each
// caller counts its own way. Nothing reads field_00. A string of up to
// STRING_NUMBER_BYTES characters is a number, as a character constant.
#define CONDITION_TEXT_BYTES 260
#define STRING_NUMBER_BYTES 4
typedef struct asmsh_condition_value {
    short field_00, length;
    char text[CONDITION_TEXT_BYTES];
} asmsh_condition_value;
ASMSH_RECORD_SIZE(asmsh_condition_value, 264);

// An .AWHILE's condition: its text, the times it has been tested, and the
// .ALIMIT it began under.
typedef struct asmsh_while_condition {
    asmsh_condition_value *expression;
    unsigned char field_04[8];
    int count, limit;
} asmsh_while_condition;
ASMSH_RECORD_SIZE(asmsh_while_condition, 20);

// An iteration: the body of an .AREPEAT or an .AWHILE, captured once and
// read once for each pass. remaining is an .AREPEAT's passes left, and
// condition an .AWHILE's test. last is the block being written while the
// body is captured, and the block being read while it is expanded. depth
// is the count of open conditionals when the iteration began.
#define ITERATION_WHILE 0
#define ITERATION_REPEAT 1
typedef struct asmsh_iteration {
    short kind;
    int remaining;
    asmsh_while_condition *condition;
    asmsh_macro_block *first, *last;
    char *cursor;
    short free_bytes, depth;
} asmsh_iteration;
ASMSH_RECORD_SIZE(asmsh_iteration, 28);

// An open conditional: its state, a row of the conditional tables, and its
// branch, BRANCH_ASSEMBLED or BRANCH_SKIPPED.
typedef struct asmsh_conditional {
    signed char state, active;
    struct asmsh_conditional *parent;
} asmsh_conditional;
ASMSH_RECORD_SIZE(asmsh_conditional, 8);

// The classes of blocks that acquire_block hands out.
#define BLOCK_CONDITION_VALUE 6
#define BLOCK_MACRO_CALL 8
#define BLOCK_MACRO_VALUE 9
#define BLOCK_MACRO_DEFINITION 10
#define BLOCK_VARIABLE 11
#define BLOCK_MACRO_PARAMETER 12
#define BLOCK_MACRO_BODY 13
#define BLOCK_SOURCE 16
#define BLOCK_CONDITIONAL 17
#define BLOCK_ITERATION 18
#define BLOCK_WHILE_CONDITION 19

// The most copies of a byte that one count in a body stands for.
#define RUN_LIMIT 8

// Run the statement euc or sjis, by the end byte that the source's code
// gives a body. A code that is none of the four runs neither.
#define BY_BODY_CODE(euc, sjis)                                                \
    if (g_effective_code == CODE_EUC ||                                        \
        g_effective_code == CODE_SJIS_AS_EUC) {                                \
        euc;                                                                   \
    } else if (g_effective_code == CODE_SJIS ||                                \
               g_effective_code == CODE_EUC_AS_SJIS) {                         \
        sjis;                                                                  \
    }

// Fill a new block's bytes, from p on, with the body's end byte. index
// counts them.
#define FILL_BODY_BYTES(p, index, end)                                         \
    for ((index) = 0; (index) < BODY_BLOCK_BYTES; (index)++) {                 \
        *(p)++ = (end);                                                        \
    }
#define FILL_BODY_BLOCK(p, index)                                              \
    BY_BODY_CODE(FILL_BODY_BYTES(p, index, BODY_END_EUC),                      \
                 FILL_BODY_BYTES(p, index, BODY_END_SJIS))

// Append the line at g_macro_cursor, through its terminator, to a body: each
// byte, and then counts for the copies that follow it. put is the body's
// writer, put_definition_byte or put_iteration_byte. c must not be 0, prior
// must be -1 and times 0.
#define STORE_BODY_LINE(put, c, prior, times)                                  \
    while (c) {                                                                \
        (c) = *g_macro_cursor++;                                               \
        if ((prior) == (c)) {                                                  \
            if ((times) >= RUN_LIMIT) {                                        \
                put(times);                                                    \
                (times) = 0;                                                   \
            }                                                                  \
            (times)++;                                                         \
        } else {                                                               \
            if (times) {                                                       \
                put(times);                                                    \
                (times) = 0;                                                   \
            }                                                                  \
            (prior) = (c);                                                     \
            put(c);                                                            \
        }                                                                      \
    }

// The classes of bytes. g_name_class gives a byte's class in a name: -1
// for a control byte, 0 a letter, '$' or '_', 1 a digit, 2 a blank or the
// end, 3 ',', 4 '=', and 5 other punctuation. The four small tables are
// read at CLASS_COLUMN, that class plus 1. g_name_initial has 0 for a byte
// that can start a name, and else -1. g_name_following, in a name, has 0 for
// a byte of it, 1 for a ',', 2 for a blank or the end, 3 for an '=', and -1
// for any other. g_argument_end, in a plain argument, has 0 for a byte of
// it, 1 for a blank or the end, 2 for a ',', and -1 for a control byte.
// g_quote_following, after a string, has 1 for a ',', 2 for a blank or the
// end, and -1 for any other.
//
// g_macro_classes gives the byte's meaning after a '\', an ESCAPE_ class:
// ESCAPE_COMMENT for ';', ESCAPE_DIGIT for a digit or '!', ESCAPE_NAME for a
// letter, '$' or '_', 4 for '\', ESCAPE_VARIABLE for '&', ESCAPE_LABEL for
// '@' and ESCAPE_TEXT for '('. ESCAPE_FUNCTION is for '.', which may start a
// string function, but only where no '\' is before it. g_quote_end says what
// may follow a string's closing quote: 1 a blank, the end or one of
// &)*+-/|~, 2 a quote, -1 a ',', and 0 for a byte that may not.
//
// The originals index the three large tables with a signed char. A byte
// from 0x80 up reads the table before at its low seven bits:
// g_macro_classes reads g_name_class, and g_quote_end reads
// g_macro_classes. g_name_class itself reads whatever lies before it.
extern char g_name_class[128], g_macro_classes[128], g_quote_end[128];
extern char g_name_initial[], g_name_following[], g_argument_end[];
extern char g_quote_following[];
#define ESCAPE_COMMENT 1
#define ESCAPE_DIGIT 2
#define ESCAPE_NAME 3
#define ESCAPE_VARIABLE 5
#define ESCAPE_LABEL 6
#define ESCAPE_TEXT 7
#define ESCAPE_FUNCTION 9
#if defined(_MSC_VER)
#define CLASS_COLUMN(c) (g_name_class[(int)(c)] + 1)
#define MACRO_CLASS(c) g_macro_classes[(int)(c)]
#define QUOTE_END(c) g_quote_end[(int)(c)]
#else
// The native build's readers of the three tables. Each takes the byte c as
// a char or as an unsigned char. class_column returns c's class in
// g_name_class plus 1, and a control byte's column, 0, for a c from 0x80 up.
// macro_class returns c's entry of g_macro_classes, and quote_end that of
// g_quote_end. For a c from 0x80 up, they read the table the originals
// read: g_name_class and g_macro_classes, at c's low seven bits.
int SHC_CDECL class_column(int c);
int SHC_CDECL macro_class(int c);
int SHC_CDECL quote_end(int c);
#define CLASS_COLUMN(c) class_column(c)
#define MACRO_CLASS(c) macro_class(c)
#define QUOTE_END(c) quote_end(c)
#endif

// Whether the char c is text: a byte above ' ' and below 0x80. The
// originals also test that it is at most 127, which a char always is. The
// native build leaves that test out, where it would warn.
#if SHC_VC4
#define IS_TEXT_BYTE(c) ((c) > ' ' && (int)(c) <= 127)
#else
#define IS_TEXT_BYTE(c) ((c) > ' ')
#endif

// The byte that stops an expansion, at its output's last place.
#define EXPANSION_END (-1)

// The delimiters that end an expansion, by its mode: none, a ',', a ')',
// either of the two, and a ')' that closes no '(' of the text's own.
#define EXPAND_LINE 0
#define EXPAND_TO_COMMA 1
#define EXPAND_TO_PAREN 2
#define EXPAND_TO_EITHER 3
#define EXPAND_TO_CLOSING_PAREN 4
extern unsigned char g_macro_delimiters[5][4];

// What is being captured: nothing, a .MACRO's body or an iteration's.
// g_capture_mode is set with it for a .MACRO, and nothing reads it.
#define CAPTURE_NONE 0
#define CAPTURE_MACRO 1
#define CAPTURE_ITERATION 6
extern short g_capturing, g_capture_mode;

// The macros, and the one being defined, or NULL.
extern asmsh_macro_definition *g_macro_definitions, *g_macro_definition;

// The call being expanded, or NULL in a file and in an iteration, and the
// count of open calls.
extern asmsh_macro_call *g_macro_call;
extern short g_macro_depth;

// A body's line as it is read, with 0xff at its last byte, and the place
// of a name being scanned. g_macro_comment is 1 for a line whose expansion
// began with \; and so holds nothing.
extern char g_macro_line[256];
extern char *g_macro_cursor;
extern short g_macro_comment;

// g_macro_serial is the number that the next call to use \@ gets.
// g_argument_index is the index of the call's last positional argument, -1
// before any. g_reading_arguments is 1 while a call's arguments are read.
// A '+' line then comes from the calling body.
#define MACRO_SERIAL_LIMIT 100000
extern int g_macro_serial, g_argument_index, g_reading_arguments;

// 1 to keep the blanks after an argument. Nothing in the assembler sets
// it.
extern short g_keep_argument_spaces;

// The preprocessor variables, in the order they were made.
extern asmsh_variable *g_variables;

// Run the macro processor's directive that the statement names: .MACRO,
// .ENDM, .EXITM, the conditionals, .INCLUDE, .ASSIGNA, .ASSIGNC and the
// iterations. It is the first-pass handler of them all, and lies in
// source/include.c.
void SHC_CDECL dispatch_macro_directive(void);

// .MACRO name[,parameter...]. Define a macro and capture its body, up to
// .ENDM. It is allowed only in a file's lines, outside any capture:
// elsewhere it reports ASMSH_ILLEGAL_MACRO_POSITION. A missing name
// reports ASMSH_MACRO_NAME_NOT_FOUND. A name over MACRO_NAME_BYTES, '$', an
// instruction's or a directive's name, a local label and text that is no
// name report ASMSH_ILLEGAL_MACRO_NAME, and a macro's name
// ASMSH_MULTIPLE_MACRO_NAMES. The macro joins g_macro_definitions before its
// parameters are read. Every byte from 'a' up in its name loses 32, letter
// or not.
void SHC_CDECL define_macro(void);

// Read .MACRO's parameters, each a name with an optional =default. A '$'
// or a name given twice reports ASMSH_MULTIPLE_MACRO_PARAMETERS, and what
// follows its '=' is then read as the next name. A byte that can't be in a
// name reports ASMSH_INVALID_CHARACTER and ends the list, and a list that
// ends at a ',' reports ASMSH_INVALID_DELIMITER.
void SHC_CDECL read_macro_parameters(void);

// What ends a name or a default in the operands: a ',', the operands' end,
// an '=', or any other byte. ARGUMENT_NONE is for no name.
#define ARGUMENT_COMMA 0
#define ARGUMENT_END 1
#define ARGUMENT_EQUALS 2
#define ARGUMENT_NONE (-1)
#define ARGUMENT_OTHER (-2)

// Read a parameter's default after its '=': a string, a <...> or plain
// text. Pass over the byte that ends it, and return ARGUMENT_COMMA,
// ARGUMENT_END, or ARGUMENT_OTHER after reporting
// ASMSH_INVALID_DELIMITER.
short SHC_CDECL read_macro_default(asmsh_macro_parameter *parameter);

// Capture the lines of the macro being defined, from the file, until
// .ENDM. Each line has its .DEFINE names replaced first. A .MACRO inside
// reports ASMSH_ILLEGAL_MACRO_POSITION and is dropped. An .END ends the body
// and reports ASMSH_ILLEGAL_END_POSITION_615, and the input's end does the
// same with ASMSH_ENDM_NOT_FOUND. An .ENDM in the first column is a label,
// and is stored as text. A line that the reader holds back is taken from its
// source, with its messages.
void SHC_CDECL capture_macro_body(void);

// Return what the statement in g_source_text is to a macro's definition:
// .ENDM, .END, .MACRO, or END_NONE. A size after the directive reports
// ASMSH_ILLEGAL_OPERATION_SIZE_807, text after .ENDM
// ASMSH_UNNECESSARY_CHARACTER, a label on .END
// ASMSH_ILLEGAL_SYMBOL_DEFINITION_811 and one on the others
// ASMSH_ILLEGAL_SYMBOL_DEFINITION_850. A byte also matches the directive's
// byte 32 below it. That takes lower case, and NENDM for .ENDM.
#define END_NONE 0
#define END_ENDM 1
#define END_END 2
#define END_MACRO 3
int SHC_CDECL match_macro_end(void);

// With executing 1, run .ENDM or .EXITM. In a macro call's lines either ends
// the call. Outside one, .EXITM ends the iteration being expanded. .EXITM
// first closes the conditionals opened inside what it ends, and text after
// it reports ASMSH_UNNECESSARY_CHARACTER. An .ENDM outside a macro call, and
// an .EXITM outside both, report ASMSH_MACRO_DIRECTIVES_MISMATCH.
//
// With executing 0, close the definition being captured by storing " .ENDM"
// as its last line. With none being captured it reports
// ASMSH_ENDM_NOT_FOUND.
void SHC_CDECL end_macro(int executing);

// Append c to the body of the macro being defined, or to the iteration
// being captured, taking a new block when the last is full. A failed
// allocation reports ASMSH_MEMORY_OVERFLOW_906.
void SHC_CDECL put_definition_byte(char c);
void SHC_CDECL put_iteration_byte(char c);

// Find the macro named name, MACRO_NAME_BYTES padded with spaces and in
// upper case, and return 0, or 1 if there is none. With invoke set in a
// branch that is assembled, a macro found is called: the statement's label
// is defined, its kind becomes STATEMENT_MACRO_CALL and open_macro_call
// runs. A size after the name then reports
// ASMSH_ILLEGAL_OPERATION_SIZE_807.
int SHC_CDECL lookup_macro_call(const char *name, int invoke);

// Define the statement's label, if it has one, at the location, before a
// macro call. It opens the initial section if there is none, and steps the
// pool as flush_pool_at_label does. A register's name reports
// ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, and a label defined before
// ASMSH_MULTIPLE_SYMBOLS. Any other starts a block of local labels, unless
// it is local itself, and is checked against the section's REPEAT loop.
void SHC_CDECL define_macro_label(void);

// Begin a call of definition: make its asmsh_macro_call the current call,
// and read its arguments. A failed allocation reports
// ASMSH_MEMORY_OVERFLOW_906. Nothing frees the call's bound.
void SHC_CDECL open_macro_call(asmsh_macro_definition *definition);

// Read the call's arguments, and start the call: open the statement's
// line entry and push the call as a source. An argument binds by name if an
// '=' comes before its end, and else by its place. An argument refused ends
// the list, and the call still runs. One too many drops the call.
void SHC_CDECL read_macro_arguments(void);

// Return 1 if an '=' comes before the argument's end, which is here a
// quote, a ',' or a ';', and else 0. The place in the operands is left as it
// was.
int SHC_CDECL argument_is_named(void);

// Bind the call's next positional argument. A named argument doesn't count
// as a position. Return 0, or BIND_LIST_ENDED for an argument refused, after
// its report. One argument more than the macro has parameters reports
// ASMSH_MACRO_PARAMETERS_MISMATCH, passes over the operands left, and returns
// BIND_TOO_MANY.
#define BIND_LIST_ENDED 1
#define BIND_TOO_MANY 2
int SHC_CDECL bind_positional_argument(void);

// Bind an argument given as name=value. Return 0, or BIND_LIST_ENDED after a
// report. A name without its '=' reports
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603 and passes over the text up to
// the next ','. One that is no parameter reports
// ASMSH_ILLEGAL_MACRO_PARAMETER.
int SHC_CDECL bind_named_argument(void);

// Read an argument's value, a string, a <...> or plain text, and give it
// to parameter, the index'th. An empty value leaves the default, or
// empties a value bound earlier in the call. Return 0, or BIND_LIST_ENDED if
// anything but a ',' or the end follows, which reports
// ASMSH_INVALID_DELIMITER. Nothing releases an empty value's block. Where a
// call binds a parameter twice, its end releases the second value alone, and
// the first stays the parameter's.
int SHC_CDECL bind_macro_argument(asmsh_macro_parameter *parameter,
                                  int index);

// Read a <...> argument into a new value, without its outer brackets. A '<'
// or a '>' counts inside quotes too. A bracket left open gets a '>' for each
// level inside it, and reports ASMSH_INVALID_DELIMITER. mode is unused.
// Nothing bounds the copy at MACRO_TEXT_BYTES.
char *SHC_CDECL read_bracket_argument(int mode);

// Read a "..." argument into a new value, quotes and all. One of &)*+-/|~
// right after the closing quote joins the plain argument that follows onto
// the value. A string left open is closed in the value. One that runs into
// any other text drops that text, up to the next blank, ',' or end. Both
// report ASMSH_INVALID_CHARACTER_STRING_FORMAT. Nothing bounds the copy at
// MACRO_TEXT_BYTES.
char *SHC_CDECL read_macro_string(void);

// Read a plain argument into a new value: up to a blank, a ',', a control
// byte, the end or a '<', none of which is passed over. A quote inside it
// reads the string as read_macro_string does, and ends it. Nothing bounds
// the copy at MACRO_TEXT_BYTES.
char *SHC_CDECL read_plain_argument(void);

// Read a string as read_macro_string does, and return a new value with
// what lies between its first quote and its last. A "" in it stays two
// quotes.
char *SHC_CDECL read_quoted_value(void);

// Read a name from the operands into name, which must hold MACRO_NAME_BYTES
// of spaces. The blanks around the name and the byte that ends it are passed
// over. Return that byte's ARGUMENT_ number, or ARGUMENT_NONE for a first
// byte that can't start a name, which is left unread. The bytes past
// MACRO_NAME_BYTES are dropped. At the operands' end, name's first byte is
// set to 0 and the result is ARGUMENT_END.
short SHC_CDECL read_argument_name(char *name);

// Pass over the rest of a name in the operands, or at g_macro_cursor, and
// return g_name_following's entry for the byte that ends it.
short SHC_CDECL finish_argument_name(void);
short SHC_CDECL finish_macro_name(void);

// Copy the name at g_macro_cursor into out, MACRO_NAME_BYTES at most, and
// move the cursor past the byte that ends it. Return that byte's ARGUMENT_
// number, or ARGUMENT_OTHER for no name. A first byte that can't start a
// name is copied all the same.
short SHC_CDECL scan_macro_name(char *out);

// Find the parameter named name in chain. Return 0 with *out the
// parameter and *index its place, from 0, or -1 with *out NULL and *index
// -1. Names compare as written.
short SHC_CDECL find_macro_parameter(asmsh_macro_parameter *chain,
                                     const char *name,
                                     asmsh_macro_parameter **out,
                                     short *index);

// Return the index'th parameter's value in the current call, or its
// default if the call gave none, which may be NULL.
asmsh_macro_value *SHC_CDECL
select_macro_value(short index, asmsh_macro_parameter *parameter);

// Release the current call, if there is one: the values it bound and its
// record. The call it was made from becomes current.
void SHC_CDECL release_macro_call(void);

// Read the next line of the call's body into g_source_text, expanded.
// Return 0, or -1 at the body's end, which pops the call. A line that
// holds only a \; comment is passed over.
int SHC_CDECL read_macro_line(void);

// Read one line of the body and expand it. Return 0, or -1 at the body's
// end. A line over 255 bytes reports ASMSH_MACRO_EXPANSION_TOO_LONG and
// loses its rest. While a call's arguments are read, the line comes from the
// body of the call that made it.
int SHC_CDECL read_macro_body_line(void);

// What a byte read from a body is: text, a count, the end of a line or the
// body's end. BODY_LINE_FULL is a line that its buffer can't hold, and
// BODY_LINKED the link to the next block, which the readers pass over.
#define BODY_TEXT 0
#define BODY_COUNT 1
#define BODY_LINKED 2
#define BODY_LINE_END (-1)
#define BODY_ENDED (-2)
#define BODY_LINE_FULL (-3)

// Set status to what the byte c of a body is, by the source's code. A code
// that is none of the four leaves status as it was.
#define CLASSIFY_BODY_BYTE(c, status)                                          \
    if (g_effective_code == CODE_EUC ||                                        \
        g_effective_code == CODE_SJIS_AS_EUC) {                                \
        if ((c) == BODY_END_EUC) {                                             \
            (status) = BODY_ENDED;                                             \
        } else if ((c) >= ' ' || (c) == '\t') {                                \
            (status) = BODY_TEXT;                                              \
        } else if ((c) > 0) {                                                  \
            (status) = BODY_COUNT;                                             \
        } else if (!(c)) {                                                     \
            (status) = BODY_LINE_END;                                          \
        } else {                                                               \
            (status) = BODY_TEXT;                                              \
        }                                                                      \
    } else if (g_effective_code == CODE_SJIS ||                                \
               g_effective_code == CODE_EUC_AS_SJIS) {                         \
        if ((c) >= ' ' || (c) == '\t') {                                       \
            (status) = BODY_TEXT;                                              \
        } else if ((c) > 0) {                                                  \
            (status) = BODY_COUNT;                                             \
        } else if (!(c)) {                                                     \
            (status) = BODY_LINE_END;                                          \
        } else if ((unsigned char)(c) >= 0xfd) {                               \
            (status) = BODY_ENDED;                                             \
        } else {                                                               \
            (status) = BODY_TEXT;                                              \
        }                                                                      \
    }

// Read the next byte of the call's body, or of the iteration's, into
// *byte, and return what it is: BODY_TEXT, BODY_COUNT, BODY_LINE_END or
// BODY_ENDED. Every control byte but a tab is a count. Under CODE_SJIS and
// CODE_EUC_AS_SJIS, every byte from 0xfd up ends the body.
short SHC_CDECL next_macro_byte(char *byte);
short SHC_CDECL next_iteration_byte(char *byte);

// Write count copies of the byte before *out, for a count from 1 to 8. A
// greater count writes nothing. Return 0, or BODY_LINE_FULL if the buffer's
// 0xff stops it.
short SHC_CDECL expand_byte_run(char count, char **out);

// Pass over the rest of the body's line. Return BODY_LINE_END, or BODY_ENDED
// at the body's end.
short SHC_CDECL discard_macro_line(void);

// What an expansion returns beside 0: the output filled, a string function
// failed, a name is no parameter or no variable, or the text ended, outside
// quotes or inside. expand_variables shares the first two alone.
#define EXPANSION_FULL 1
#define EXPANSION_FUNCTION_FAILED 2
#define EXPANSION_NAME_UNKNOWN (-2)
#define EXPANSION_TEXT_ENDED (-3)
#define EXPANSION_QUOTE_OPEN (-4)

// Expand g_macro_line from offset into g_source_text, and return
// expand_macro_text's status. An offset other than 0 starts the output at
// g_source_text's second byte. A line whose string function fails is copied
// whole, unexpanded.
short SHC_CDECL expand_macro_line(short offset);

// Copy g_macro_line to g_source_text, through its terminator.
void SHC_CDECL restore_macro_line(void);

// Expand the text at *input into *output, which 0xff ends, up to mode's
// delimiter. \name becomes the parameter's value, \&name a variable's, \@
// the call's label, and \(text) the text unexpanded. \$name is the parameter
// whose name starts with that '$'. A ' after a name is dropped, which joins
// the value to what follows. A \ before any other byte is copied with it.
// \; ends the line. A .LEN, .INSTR or .SUBSTR is replaced by its result, in
// quotes too. A line that opens an iteration, and every line read while one
// is captured, keeps its variables and string functions for the iteration
// to expand.
//
// Return 0 at the delimiter or a \;, or an EXPANSION_ value.
// EXPANSION_FULL reports ASMSH_MACRO_EXPANSION_TOO_LONG.
// EXPANSION_NAME_UNKNOWN reports ASMSH_ILLEGAL_MACRO_PARAMETER or
// ASMSH_UNDEFINED_PREPROCESSOR_VARIABLE. EXPANSION_QUOTE_OPEN reports
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603, unless mode is EXPAND_LINE. A
// text that ends right after a '\' returns EXPANSION_NAME_UNKNOWN, or
// EXPANSION_TEXT_ENDED inside quotes, without a report. A \( without its ')'
// reports ASMSH_PAREN_NOT_FOUND and returns 0, with *input past the
// terminator. \name and \@ need a current call, which nothing checks.
short SHC_CDECL expand_macro_text(unsigned char **input,
                                  unsigned char **output,
                                  short mode);

// Expand the variables and, inside a macro call, the string functions of
// input into output, 257 bytes with 0xff at the 256th, up to mode's
// delimiter. Return 0 at the delimiter, EXPANSION_FULL after reporting
// ASMSH_EXPANSION_TOO_LONG_645, EXPANSION_FUNCTION_FAILED, -2 at the text's
// end, and -3 at its end inside quotes. An undefined variable reports
// ASMSH_UNDEFINED_PREPROCESSOR_VARIABLE and ends the expansion with -2.
short SHC_CDECL expand_variables(char *input, char *output,
                                 short mode);

// Classify the byte at text for an expansion in mode. Return
// SEPARATOR_FOUND at the mode's delimiter outside quotes, SEPARATOR_END at
// the text's end, SEPARATOR_QUOTE_OPEN at its end inside quotes, and else 0.
// *quoted follows the quotes, and is cleared at the text's end. *depth
// follows the parentheses under EXPAND_TO_CLOSING_PAREN, where a ')' that
// closes a '(' is no delimiter.
#define SEPARATOR_FOUND 1
#define SEPARATOR_END (-1)
#define SEPARATOR_QUOTE_OPEN (-2)
int SHC_CDECL macro_separator(const unsigned char *text,
                              short mode, short *quoted,
                              short *depth);

// Write byte at out and return 0. At the buffer's 0xff, write 0 and
// return OUTPUT_FULL.
#define OUTPUT_FULL 2
short SHC_CDECL write_macro_byte(unsigned char byte,
                                 unsigned char *out);

// Append text at *cursor through write_macro_byte. Return 0, or OUTPUT_FULL
// if the buffer fills.
short SHC_CDECL append_macro_text(unsigned char **cursor,
                                  const unsigned char *text);

// Append the call's \@ label, five digits, giving the call its number at
// the first use. Return 0, or OUTPUT_FULL if fewer than five bytes are left
// before the buffer's 0xff. It then writes no digit, and clears the byte
// after the 0xff, which the buffer must hold. The number that reaches
// MACRO_SERIAL_LIMIT reports ASMSH_MACRO_SERIAL_NUMBER_OVERFLOW and starts
// again at 0.
short SHC_CDECL append_macro_label(unsigned char **cursor);

// Copy the text of a \(...) to *output up to its ')', and move *input past
// it. Return 0, 1 at the text's end, which reports ASMSH_PAREN_NOT_FOUND and
// leaves *input past the terminator, or OUTPUT_FULL.
short SHC_CDECL copy_unexpanded_text(const unsigned char **input,
                                     unsigned char **output);

// Write *number at out as width digits with leading zeros, or as width
// '*' if it has more. size is unused.
void SHC_CDECL format_macro_number(const int *number, short size,
                                   unsigned char *out,
                                   short width);

// Write value at output in decimal, with a '-' if it is negative. output
// holds MACRO_TEXT_BYTES, which are cleared first.
void SHC_CDECL macro_decimal(int value, char *output);

// Return 1 outside a macro call's lines, and 0 in them. Nothing calls
// it.
int SHC_CDECL outside_macro(void);

// Does nothing. The originals pass it the names of their own functions:
// Zd_maccnv, Mm_setc and Ms_getstr.
void SHC_CDECL trace_macro(const char *message);
extern const char g_expansion_trace[];

// Compare two names of MACRO_NAME_BYTES, each padded with spaces. Return 0
// if they are equal, and else 1.
short SHC_CDECL compare_macro_names(const char *left,
                                    const char *right);

// Return the variable named key, or NULL.
asmsh_variable *SHC_CDECL find_variable(const char *key);

// Return the variable that the statement's label names. A new one is made
// empty, and not fixed. Return NULL without a label, for a local label,
// which reports ASMSH_ILLEGAL_LOCAL_LABEL, and for '$'. A label over
// MACRO_NAME_BYTES is cut to them in place, and reports
// ASMSH_SYMBOL_NAME_TOO_LONG unless read_statement_start has cut it already.
// The label is padded with spaces in place.
asmsh_variable *SHC_CDECL bind_label_variable(void);

// label .ASSIGNA value. Set the label's variable to the value's decimal
// text, unless the variable is fixed. Nothing bounds the copy of the value's
// tokens, which are gathered with the blanks between them and then expanded.
//
// A missing label reports ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603. So
// does a missing value or a ',' in it, which sets the variable to 0, a fixed
// one too. A value that is no plain number reports
// ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_604 and counts as 0. Text left after the
// value reports ASMSH_UNNECESSARY_CHARACTER.
void SHC_CDECL assign_number_variable(void);

// label .ASSIGNC "string". Set the label's variable to the string,
// expanded, unless the variable is fixed. A missing label or string
// reports ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603, and text after it
// ASMSH_UNNECESSARY_CHARACTER. Nothing releases the value replaced.
void SHC_CDECL assign_string_variable(void);

// Evaluate the length bytes at text as an expression, whose numbers are
// decimal unless a prefix says otherwise, and set *value. Return 0 for a
// plain number. Return MACRO_NUMBER_UNKNOWN for a value that names a symbol
// or the location, without a report. Return MACRO_NUMBER_FAILED for a parse
// that failed, and for an expression of another kind, which reports
// ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_604. Both set *value to 0. Return
// MACRO_NUMBER_EMPTY for a length of 0, which reports
// ASMSH_SYNTAX_ERROR_IN_DIRECTIVE and leaves *value as it was.
//
// The expression parser's state is saved around the parse, and put back only
// if the parser had expressions allocated before it. A value that
// narrow_signed refused would report ASMSH_INTERNAL_ERROR_605, but at 4
// bytes it refuses none.
#define MACRO_NUMBER_UNKNOWN 1
#define MACRO_NUMBER_FAILED 2
#define MACRO_NUMBER_EMPTY 3
int SHC_CDECL evaluate_macro_number(unsigned char *text,
                                    int length, int *value);

// The string functions, by find_string_function's result: LEN, INSTR and
// SUBSTR, and their names.
typedef short SHC_CDECL asmsh_string_function(unsigned char **input,
                                              unsigned char **result);
extern asmsh_string_function *g_string_function_handlers[];
extern const char g_string_functions[][8];

// See whether the word at *cursor is LEN, INSTR or SUBSTR, in either case,
// with a '(' after it. Return 0, 1 or 2 with *cursor at the '(', or -1.
// Nothing bounds the word's copy into 256 bytes.
short SHC_CDECL find_string_function(const char **cursor);

// The string functions. *input is at the function's '(', and is left
// where the reading stopped, which for macro_len is one byte further on.
// *result is a new value with the result: a count, a place or a string in
// quotes. Each returns 0, or -1 with an empty result. The caller releases
// *result either way.
//
// A missing '(', an argument that is no string or no number, and a text that
// ends before the delimiter report ASMSH_SYNTAX_ERROR_IN_STRING_FUNCTION. A
// number that isn't known reports ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_604. An
// argument whose expansion fails otherwise has that expansion's report
// alone.
//
// macro_len is LEN("string"), the string's length. macro_substr is
// SUBSTR("string",start,length), the part of the string with each quote
// doubled, or "" if it has none there. macro_instr is
// INSTR("string","sought"[,start]), the place where the second is first
// found in the first, or -1. A place counts from 0. An empty string sought is
// never found.
asmsh_string_function macro_len;
asmsh_string_function macro_instr;
asmsh_string_function macro_substr;

// Copy the string at *input to *output without its quotes, with "" as one
// quote and no terminator. Return 0 if only blanks follow the closing quote,
// and else -1. Those blanks are cleared in the input.
short SHC_CDECL unquote_macro_text(unsigned char **input,
                                   unsigned char **output);

// Return 0 if text starts with prefix, and else -1. An empty prefix
// matches only an empty text.
short SHC_CDECL match_prefix(const char *text,
                             const char *prefix);

// Write the number that the size bytes at number make, the low byte first,
// at output in decimal, or as width '*' if it has more than width digits.
// The bytes count as unsigned, but four that make a negative int are written
// as 0.
void SHC_CDECL format_function_number(const void *number,
                                      short size,
                                      unsigned char *output,
                                      short width);

// operand_stream's modes: step back a byte, read the byte at the place,
// step past it, see whether anything but a comment is left, start again,
// step past a byte without reading further operands, and STREAM_REWIND,
// which nothing passes.
#define STREAM_BACK (-1)
#define STREAM_PEEK 0
#define STREAM_NEXT 1
#define STREAM_REST 2
#define STREAM_RESET 3
#define STREAM_STEP 4
#define STREAM_REWIND 5

// The statement's operands as a stream of bytes. g_stream_data holds the
// tokens read so far, each with the byte that ended it, up to g_stream_out.
// g_stream_cursor is the place in them, and g_stream_remaining the bytes
// from it on. g_stream_pending is 1 when the next peek has to read a token.
// The others are read_statement_token's results for the token read last.
extern char g_stream_data[516], *g_stream_out, *g_stream_cursor;
extern int g_stream_pending, g_stream_length, g_stream_status;
extern int g_stream_remaining;
extern char g_stream_delimiter, *g_stream_text;

// Work the operand stream in mode, a STREAM_ mode. STREAM_PEEK,
// STREAM_NEXT and STREAM_STEP return the byte at the place, or 0 at the
// operands' end. STREAM_PEEK and STREAM_NEXT read further tokens as they
// are needed. STREAM_BACK returns the byte stepped back to, or 0 before the
// first. A ',' empties the stream, so the place can't go back past one.
// STREAM_REST returns READ_EXTRA if text is left, and else 0. STREAM_RESET
// returns -1. Once STREAM_STEP has run off the bytes read, nothing more is
// read for the statement.
int SHC_CDECL operand_stream(int mode);

// Pass over the blanks at the place in the operands.
#define SKIP_OPERAND_BLANKS()                                                  \
    while (operand_stream(STREAM_PEEK) == ' ' ||                               \
           operand_stream(STREAM_PEEK) == '\t') {                              \
        operand_stream(STREAM_NEXT);                                           \
    }

// The state of the innermost conditional, a row of the tables, and
// whether the lines being read are assembled or skipped.
#define BRANCH_ASSEMBLED 1
#define BRANCH_SKIPPED (-1)
extern short g_condition_state;
extern signed char g_branch;

// The open conditionals, innermost first, and their count.
extern asmsh_conditional *g_conditionals;
extern short g_conditional_depth;

// What a conditional directive does in each state: the state it leads to,
// or -1 if it is out of place, whether it opens a conditional, 1, or
// closes one, -1, and the branch it leaves.
#define CONDITION_STATES 8
#define CONDITION_STEPS 6
extern const signed char g_condition_next[CONDITION_STATES][CONDITION_STEPS];
extern const signed char g_condition_action[CONDITION_STATES][CONDITION_STEPS];
extern const signed char g_condition_active[CONDITION_STATES][CONDITION_STEPS];

// What step_conditional is told: an .AIF or an .AIFDEF that holds or
// fails, an .AELSE, an .AENDI, and an .AELIF that holds or fails. Each that
// fails is its one that holds plus CONDITION_FAILS.
#define STEP_IF_HOLDS 0
#define STEP_IF_FAILS 1
#define STEP_ELSE 2
#define STEP_END 3
#define STEP_ELIF_HOLDS 4
#define STEP_ELIF_FAILS 5

// Step the conditionals with mode, a STEP_ value: open one, turn the
// innermost, or close it, and set g_branch to the innermost's branch, or
// BRANCH_ASSEMBLED outside any. g_conditional_depth counts the opens. A
// directive out of place reports ASMSH_END_DIRECTIVE_MISMATCH and sets
// g_listing_pending, and the conditionals stay as they were. So does one
// that would turn or close a conditional opened outside the include file
// being read. A step from an assembled branch to a skipped one sets
// g_listing_event to EVENT_SKIPPING.
void SHC_CDECL step_conditional(int mode);

// Close the conditionals opened past level, at the end of an include file
// or of the program, after one report:
// ASMSH_ILLEGAL_END_POSITION_662, or _664 in a branch that is skipped. While
// a statement's first token is being read, the report's marks are queued at
// once.
void SHC_CDECL close_open_conditionals(short level);

// The conditional directives. Each reports ASMSH_UNNECESSARY_CHARACTER for
// text after its operands, and goes on.
//
// .AIF condition and .AIFDEF name. Open a conditional whose branch is
// assembled if the condition holds. In a branch that is skipped, the
// operands are not read, and every branch of the new conditional is skipped
// too. A condition that can't be evaluated opens nothing.
void SHC_CDECL conditional_if(void);
void SHC_CDECL conditional_defined(void);

// .AELIF condition. Turn the innermost conditional to a branch that is
// assembled if the condition holds and none before it was. The condition is
// evaluated even where the branch is skipped. One that can't be evaluated
// leaves the conditional as it was. step_conditional reports an .AELIF out
// of place.
void SHC_CDECL conditional_elseif(void);

// .AELSE. Turn the innermost conditional to its last branch, which is
// assembled if none before it was. step_conditional reports an .AELSE out of
// place, outside every conditional or after another .AELSE.
void SHC_CDECL conditional_else(void);

// .AENDI. Close the innermost conditional, and return to the branch that
// holds it. step_conditional reports an .AENDI outside every conditional.
void SHC_CDECL conditional_end(void);

// .AERROR. Report ASMSH_SUCCESSFUL_AERROR in a conditional's branch that is
// assembled, and ASMSH_END_DIRECTIVE_MISMATCH outside every conditional.
void SHC_CDECL conditional_error(void);

// The relations of a condition, in g_relations' order, and their names.
#define RELATION_EQ 0
#define RELATION_NE 1
#define RELATION_GE 2
#define RELATION_GT 3
#define RELATION_LE 4
#define RELATION_LT 5
#define RELATIONS 6
extern char g_relations[RELATIONS][3];

// What a condition comes to. CONDITION_REFUSED is one that can't be
// evaluated, and CONDITION_OVER_LIMIT an .AWHILE's that holds once more than
// its limit.
#define CONDITION_HOLDS 0
#define CONDITION_FAILS 1
#define CONDITION_OVER_LIMIT 2
#define CONDITION_REFUSED (-1)

// Evaluate .AIF's and .AELIF's condition, two operands and a relation
// between them. Return CONDITION_HOLDS, CONDITION_FAILS, or
// CONDITION_REFUSED after a report: ASMSH_SYNTAX_ERROR_IN_OPERAND_640 for a
// missing operand or relation, ASMSH_INVALID_RELATIONAL_OPERATOR for an
// unknown one, and compare_condition_numbers' for a number. Two strings of
// more than STRING_NUMBER_BYTES characters compare as text, and two other
// operands as numbers. One operand of each kind holds only for
// RELATION_NE.
int SHC_CDECL evaluate_conditional(void);

// Evaluate .AIFDEF's operand. Return CONDITION_HOLDS if it is a name that
// .DEFINE or -DEFINE has given, and CONDITION_FAILS if not. Return
// CONDITION_REFUSED after a report: ASMSH_SYNTAX_ERROR_IN_OPERAND_640 for no
// operand, and ASMSH_ILLEGAL_VALUE_IN_OPERAND_668 for one that is no
// name.
int SHC_CDECL evaluate_defined(void);

// Read an operand of a condition from the operand stream into a new value
// at *out, up to a blank outside quotes or the operands' end. A "" in a
// string stays two quotes. Set *out to NULL at the operands' end, at a ','
// and for a string left open or run into other text. Nothing bounds the copy
// at CONDITION_TEXT_BYTES.
void SHC_CDECL read_conditional_value(asmsh_condition_value **out);

// The two readers of a relation return its RELATION_ number,
// RELATION_MISSING if no text is left, or RELATION_UNKNOWN for text that is
// no relation. A relation is two letters, in either case, with a blank after
// them.
#define RELATION_MISSING (-2)
#define RELATION_UNKNOWN (-1)

// Read a relation from the operand stream, without a report. One with the
// operands' end right after it is RELATION_MISSING.
int SHC_CDECL read_conditional_relation(void);

// Read a relation at *cursor, as an .AWHILE's condition has it, and move
// *cursor past it. The text's end returns RELATION_MISSING without a report.
// RELATION_UNKNOWN comes after reporting ASMSH_INVALID_RELATIONAL_OPERATOR,
// or ASMSH_SYNTAX_ERROR_IN_OPERAND_640 for a relation with nothing after
// it.
int SHC_CDECL scan_while_relation(const char **cursor);

// Copy the word at *src to dest, with a quoted part whole, and move *src
// past it. Return 0 if a blank ended it, WORD_LAST if the text's end did,
// WORD_QUOTE_OPEN for a quote left open, and WORD_MISSING if only blanks
// were left. dest must come cleared.
#define WORD_LAST (-1)
#define WORD_QUOTE_OPEN 1
#define WORD_MISSING 2
int SHC_CDECL scan_quoted_word(const char **src, char *dest);

// Return the count of characters in the string that the length bytes at
// value start with, with "" as one, or 0 if they start with none or the
// string is left open.
int SHC_CDECL quoted_length(char *value, int length);

// Compare two operands by relation, as numbers, or as the text between
// their quotes. Return CONDITION_HOLDS or CONDITION_FAILS.
//
// compare_condition_numbers returns CONDITION_REFUSED after a report:
// ASMSH_INVALID_RELATIONAL_OPERATOR for a relation out of range, and
// ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_604 for a number that isn't known.
// compare_condition_text takes a relation out of range as one that fails. It
// ends each text at its length less 1, writing into the operand. .AIF passes
// a length without the terminator and .AWHILE one with it, so an .AWHILE's
// closing quotes take part in the comparison.
int SHC_CDECL compare_condition_numbers(asmsh_condition_value *left,
                                        short relation,
                                        asmsh_condition_value *right);
int SHC_CDECL compare_condition_text(asmsh_condition_value *left,
                                     short relation,
                                     asmsh_condition_value *right);

// The iteration being expanded, or NULL, and the one put_iteration_byte
// writes.
extern asmsh_iteration *g_iteration, *g_iteration_writer;

// The counts of .AWHILEs and of .AREPEATs being expanded.
extern short g_awhile_depth, g_arepeat_depth;

// The most times an .AWHILE's condition may hold, which .ALIMIT sets:
// 65535 at first.
extern int g_while_limit;

// Where the line being read began in the iteration's body, for a rewind.
// g_iteration_ending makes the next .AENDR or .AENDW end its iteration.
// g_iteration_scanning is 1 while a capture matches its lines.
extern char *g_iteration_line;
extern short g_iteration_ending, g_iteration_scanning;

// The directives a capture looks for, .END, .AWHILE, .AENDW, .AREPEAT
// and .AENDR, and what each means to an .AWHILE's capture and an
// .AREPEAT's, a MATCH_ value, with its length.
extern char g_iteration_directives[5][9];
extern char g_iteration_codes[5][3];

// .AWHILE condition. Capture the body up to .AENDW, and if the condition
// holds, push the iteration as a source. A condition that fails still has
// its body captured, and dropped. One that holds more than g_while_limit
// times reports ASMSH_AWHILE_ABORTED_BY_ALIMIT. A condition that can't be
// read or evaluated captures nothing, and the body's lines are then read as
// they stand.
void SHC_CDECL start_while(void);

// .AREPEAT count. Capture the body up to .AENDR, and if the count is
// above 0, push the iteration as a source. A count that can't be read
// captures nothing, and the body's lines are then read as they stand.
void SHC_CDECL start_repeat(void);

// .ALIMIT count. Set g_while_limit, for the .AWHILEs that begin after it. A
// count that can't be read leaves the limit as it was.
void SHC_CDECL set_while_limit(void);

// Read an .AWHILE's condition: its text, with a count of 0 and the
// current limit. Return NULL after reporting
// ASMSH_SYNTAX_ERROR_IN_OPERAND_640 for none.
asmsh_while_condition *SHC_CDECL read_while_condition(void);

// Read the operand of .AREPEAT or .ALIMIT, a number, into *count. Return
// 0, -1 after a report, or evaluate_macro_number's MACRO_NUMBER_FAILED or
// MACRO_NUMBER_EMPTY. A missing operand, a string left open and a leading ','
// report ASMSH_SYNTAX_ERROR_IN_OPERAND_640. A ',' outside quotes ends the
// operand, and reports ASMSH_UNNECESSARY_CHARACTER. A number that isn't
// known reports ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_604.
int SHC_CDECL read_count_operand(int *count);

// Copy the rest of the line from the statement's first operand to out, up
// to its comment, a ';' outside quotes. A "" in a string stays two quotes.
// Return the bytes copied, which count the terminator of a line without a
// comment. Return 0 for no operand, a string left open, and a string run
// into other text. out must come cleared.
int SHC_CDECL collect_operand_text(char *out);

// Test condition, after expanding its variables, and return its CONDITION_
// result. retest is 1 at .AENDW, where text after the condition is not
// looked at. Otherwise that text reports ASMSH_UNNECESSARY_CHARACTER. A
// missing operand reports ASMSH_SYNTAX_ERROR_IN_OPERAND_640. A condition
// that ends in blanks after its first operand returns CONDITION_REFUSED
// without a report. Every test counts toward the limit but one whose
// expansion fails.
int SHC_CDECL evaluate_while(asmsh_while_condition *condition,
                             short retest);

// Return a new iteration of kind with an empty body, count passes and
// condition.
asmsh_iteration *SHC_CDECL allocate_iteration(
    short kind, int count, asmsh_while_condition *condition);

// Release the iteration being expanded, its body, and an .AWHILE's
// condition, and set g_iteration to NULL. Nothing releases the condition's
// text.
void SHC_CDECL release_iteration(void);

// Capture an iteration's body from the source being read, up to the
// directive that closes it, with the iterations nested inside. kind is
// ITERATION_WHILE or ITERATION_REPEAT. Return 0. Return 1 for an .END or the
// input's end inside the body, which reports
// ASMSH_ILLEGAL_END_POSITION_642. Such an .END is consumed.
//
// A closing directive of the other kind that nothing in the body opened is a
// line of the body, unless an iteration of that kind is being expanded. It
// then reports ASMSH_DIRECTIVE_MISMATCH and returns 2, is read again, and
// ends that iteration.
int SHC_CDECL capture_iteration_body(int kind);

// What a line is to a capture of one kind of iteration: the opener of that
// kind, its closer, the opener of the other kind, or .END. The other kind's
// closer is -MATCH_OTHER.
#define MATCH_OPENS 1
#define MATCH_CLOSES (-1)
#define MATCH_OTHER 3
#define MATCH_END (-2)

// Return which of g_iteration_directives the line at input is, as a MATCH_
// value for kind, ITERATION_WHILE or ITERATION_REPEAT, or 0 for none. A line
// that doesn't start with a blank is none, and neither is a directive's name
// with a ':' after it, which is a label. During a capture, a size after the
// directive reports ASMSH_ILLEGAL_OPERATION_SIZE_807 and is blanked in the
// line, though input is const. Text after a closing directive then reports
// ASMSH_UNNECESSARY_CHARACTER. A byte also matches the directive's byte 32
// below it, as for match_macro_end.
int SHC_CDECL match_iteration_directive(int kind,
                                        const unsigned char *input);

// .AENDW, kind ITERATION_WHILE, and .AENDR, kind ITERATION_REPEAT. In an
// iteration being expanded, test it again: rewind its body for another
// pass, or end it and pop it. An .AWHILE that ends at its limit reports
// ASMSH_AWHILE_ABORTED_BY_ALIMIT. During a capture, store the body's end
// byte. A directive of the other kind, or one outside any iteration,
// reports ASMSH_END_DIRECTIVE_MISMATCH. A condition that can't be
// evaluated ends the iteration without a further report.
void SHC_CDECL end_iteration(int kind);

// Count a pass of an .AREPEAT. Return 1 if none is left, and else 0.
short SHC_CDECL count_iteration(asmsh_iteration *iteration);

// Read the next line of the iteration's body into g_source_text, and
// return 0. Its variables are expanded if the iteration lies in a macro
// call, unless the line opens an iteration or a capture is going on. A body
// that ends in a branch being skipped reports
// ASMSH_ILLEGAL_AENDW_OR_AENDR_POSITION, closes the conditionals of that
// branch, and gives the closing directive as the line. One that ends
// anywhere else reports ASMSH_INTERNAL_ERROR_940, which ends the run.
// Nothing stops a line at the buffer's 0xff.
int SHC_CDECL read_iteration_line(void);

#endif // ASMSH_MACRO_H
