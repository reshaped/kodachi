// Operands: an instruction's operands and the rules that take them
// (operand/parse.c), the handlers that fill the instruction's fields
// (operand/fields.c), the records the first pass leaves for the second
// (pass/operands.c), and the second pass's encoder (operand/encode.c,
// operand/relative.c). The terms it appends are the expression's
// (expression/append.c). The rules and the templates are the standalone
// program's (tables/operands.c), and so are the forms (tables/forms.c).
//
// The first pass matches each operand to a form, and the forms to a rule of
// the instruction. The rule gives the instruction's template and its
// fields. A handler fills each field's record from the operands. The second
// pass evaluates the records and merges them into the template.
#ifndef ASMSH_OPERAND_H
#define ASMSH_OPERAND_H

#include "asmsh_expression.h"
#include "asmsh_statement.h"

// A form: a shape an operand can have. signature lists the classes of such
// an operand, with CLASS_INDIRECT for an '@', and ends at -1. mask is the
// form's bit, which the rules name it by. The forms end at mask -1. An
// operand takes the first form whose signature equals its own. Nothing
// reads field_24 and field_28.
typedef struct asmsh_operand_form {
    int mask;
    signed char signature[SIGNATURE_CLASSES];
    const short *field_24, *field_28;
} asmsh_operand_form;
ASMSH_RECORD_SIZE(asmsh_operand_form, 44);
extern const asmsh_operand_form g_operand_forms[];

// A field's type, which names its handler. The types from FILL_REGISTER to
// FILL_POSITIVE_IMMEDIATE, and from FILL_QUALIFIER_LOW on, make a record.
// FILL_SIZE, FILL_WORD_SIZE and FILL_LITERAL_SIZE make one too, and the
// other types between make none.
#define FILL_REGISTER 0x00
#define FILL_SECOND_REGISTER 0x01
#define FILL_CONTROL_REGISTER 0x02
#define FILL_SYSTEM_REGISTER 0x03
#define FILL_FPUL 0x04
#define FILL_FLOAT_REGISTER 0x05
#define FILL_DOUBLE_REGISTER 0x06
#define FILL_PAIR_REGISTER 0x07
#define FILL_VECTOR_REGISTER 0x08
#define FILL_MATRIX 0x09
#define FILL_DISPLACEMENT 0x10
#define FILL_PC_DISPLACEMENT 0x11
#define FILL_REPEAT_DISPLACEMENT 0x12
#define FILL_BRANCH 0x20
#define FILL_PC_LABEL 0x21
#define FILL_REPEAT_LABEL 0x22
#define FILL_IMMEDIATE 0x30
#define FILL_UNSIGNED_IMMEDIATE 0x31
#define FILL_POSITIVE_IMMEDIATE 0x32
#define FILL_DELAYED_BRANCH 0x40
#define FILL_NO_DELAY_SLOT 0x41
#define FILL_SIZE 0x50
#define FILL_SELECT_SIZE 0x51
#define FILL_WORD_SIZE 0x52
#define FILL_LITERAL_SIZE 0x53
#define FILL_LONG_SIZE 0x54
#define FILL_SELECT_PRECISION 0x55
#define FILL_REQUIRE_PRECISION 0x56
#define FILL_QUALIFIER_LOW 0x60
#define FILL_QUALIFIER 0x61
#define FILL_LITERAL 0x70
#define FILL_LONG_LITERAL 0x71

// A field of an instruction that a rule fills. type is a FILL_ type.
// operand is the operand it reads, counted from 1. A size field with
// operand 0 reads the instruction's own size list, and one with operand n
// the list that operand's rule gives. position is the field's first bit,
// counted from the template's high bit, and width its bits. insert starts
// the record's INSERT_ bits, and is INSERT_REPLACE in every field. sizes
// ORs the sizes a size field accepts, SIZE_ bits or PRECISION_SINGLE and
// PRECISION_DOUBLE. A list ends at type -1.
typedef struct asmsh_operand_field {
    signed char type, operand;
    short position, width;
    signed char insert, sizes;
} asmsh_operand_field;
ASMSH_RECORD_SIZE(asmsh_operand_field, 8);
extern const asmsh_operand_field g_operand_fields[];

// An instruction before its fields are filled: a count of 2, then its two
// bytes, the high byte first.
extern const unsigned char g_operand_templates[][3];

// What a refused statement assembles as: a count of 2, then NOP.
extern const char g_invalid_instruction[3];

// A rule: what an instruction does with an operand of one of the forms in
// mask. The first such rule in a list wins, and a list ends at mask -1.
// SIZED_RULE, a bit of no form, limits a rule to a statement whose size has
// the code SIZED_RULE_CODE. A rule with mask 0 applies at the operands'
// end.
//
// A rule with fields ends the instruction, and result is its template. One
// without passes to the next operand, and result is that operand's rule
// list. sizes is the size list such a rule gives the operand, or NULL.
// Nothing reads field_0c.
#define SIZED_RULE 1
#define SIZED_RULE_CODE 2
typedef struct asmsh_operand_rule {
    int mask;
    const asmsh_operand_field *fields;
    const void *result;
    int field_0c;
    const asmsh_suffix *sizes;
} asmsh_operand_rule;
ASMSH_RECORD_SIZE(asmsh_operand_rule, 20);

// The rules of a first operand, which the operand tables cite, of a second,
// and of a third, which only FMAC takes.
extern const asmsh_operand_rule g_operand_rules[];
extern const asmsh_operand_rule g_second_operand_rules[];
extern const asmsh_operand_rule g_third_operand_rules[];

// One operand as parse_operands reads it. A ',' inside parentheses divides
// an operand into expressions, as @(disp,Rn) has two: expression is the
// first of count. signature gathers their classes. form is the form with
// that signature, mask the form's bit, and rule the rule that took the
// operand. status is 0, OPERAND_EXTRA or OPERAND_REFUSED. detail is where
// the operand's text starts. Nothing reads field_40.
#define OPERAND_CONTEXTS 10
typedef struct asmsh_operand_context {
    struct asmsh_operand_context *next;
    asmsh_expression *expression;
    int mask;
    signed char signature[SIGNATURE_CLASSES];
    const asmsh_operand_form *form;
    const asmsh_operand_rule *rule;
    int count;
    short status;
    const char *detail;
    int field_40;
} asmsh_operand_context;
ASMSH_RECORD_SIZE(asmsh_operand_context, 68);

// The operand contexts, and where parse_operands starts in them. Nothing
// bounds them, but each operand must match a rule before the next is read,
// and no instruction takes more than three. g_initial_operand_count and
// g_initial_operand_last, the pool's size and its last context, are never
// read.
extern asmsh_operand_context g_operand_pool[OPERAND_CONTEXTS];
extern asmsh_operand_context *g_operand_base;
extern int g_initial_operand_count;
extern asmsh_operand_context *g_initial_operand_last;

// The statement's first operand, the operand being parsed, and its number,
// from 1.
extern asmsh_operand_context *g_first_operand, *g_operand_context;
extern int g_operand_number;

// What is wrong with an operand. OPERAND_EXTRA is one the instruction has
// no place for, and OPERAND_REFUSED one it can't take. OPERAND_REPORTED is
// one that a field's handler refused with a report of its own.
#define OPERAND_EXTRA 1
#define OPERAND_REFUSED 2
#define OPERAND_REPORTED 3

// OPERAND_REFUSED once the statement has been refused, OPERAND_EXTRA once
// match_operand_rule has dropped an operand too many, and else 0.
extern int g_operand_error;

// The reader's status for the operand's last word, and the bytes that
// ended the last two words read: g_operand_delimiter the latest, and
// g_operand_marker the one before.
extern int g_operand_end;
extern char g_operand_marker, g_operand_delimiter;

// Set to 4 by begin_operand_parse, and never read.
extern int g_parse_width;

// The size the statement's operands work in: 0 until a field sets it, its
// SIZE_ bytes, or a floating precision.
#define PRECISION_SINGLE 8
#define PRECISION_DOUBLE 16
extern int g_precision;

// How the second pass puts a record into the instruction. INSERT_REPLACE
// puts it in place of the template's bits, and without it the record's
// bits are added before them. INSERT_EARLY orders a record before the one
// parsed before it. INSERT_STRICT makes a value out of range an error,
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, where it is otherwise the warning
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_835. The immediates set INSERT_IMMEDIATE,
// which nothing reads. Every field of the tables has INSERT_REPLACE and
// none INSERT_EARLY.
#define INSERT_STRICT 1
#define INSERT_IMMEDIATE 2
#define INSERT_EARLY 0x40
#define INSERT_REPLACE 0x80

// A record's flags. OPERAND_KNOWN marks a value the first pass knew, which
// the record holds. Without it the record points at the operand's
// expression, or with OPERAND_BLOCK at 12 bytes of data, a kind no handler
// makes. OPERAND_LAST ends the instruction's records. The bits under
// OPERAND_CHECK_MASK are a CHECK_ kind, which OPERAND_CHECKED places.
#define OPERAND_KNOWN 1
#define OPERAND_BLOCK 2
#define OPERAND_CHECK_SHIFT 2
#define OPERAND_CHECKED(check) ((check) << OPERAND_CHECK_SHIFT)
#define OPERAND_CHECK_MASK OPERAND_CHECKED(0x1f)
#define OPERAND_LAST 0x80

// How the second pass checks and scales a value it evaluates. An immediate
// is signed, unsigned, of either sign, or positive. A displacement counts
// bytes, words or longs, and must not be negative. CHECK_BRANCH is a signed
// displacement in words. CHECK_PC_LOAD is the label of a MOV or a MOVA, and
// CHECK_REPEAT_LABEL that of an LDRS or an LDRE, each made relative to the
// PC. CHECK_REPEAT_DISPLACEMENT is an LDRS's or an LDRE's @(disp,PC).
#define CHECK_SIGNED 0
#define CHECK_UNSIGNED 1
#define CHECK_EITHER 2
#define CHECK_BYTE_DISPLACEMENT 3
#define CHECK_WORD_DISPLACEMENT 4
#define CHECK_LONG_DISPLACEMENT 5
#define CHECK_BRANCH 6
#define CHECK_PC_LOAD 7
#define CHECK_REPEAT_DISPLACEMENT 8
#define CHECK_REPEAT_LABEL 9
#define CHECK_POSITIVE 10

// A field's record: what goes into the instruction at position, in width
// bits. type holds the INSERT_ bits and flags the OPERAND_ flags. A known
// value is in high and data.low. Any other record has its expression in
// data, which the second pass evaluates.
typedef struct asmsh_operand_record {
    signed char type;
    short position, width;
    signed char flags;
    int high;
    union {
        int low;
        asmsh_expression *expression;
        void *block;
    } data;
} asmsh_operand_record;
ASMSH_RECORD_SIZE(asmsh_operand_record, 16);

// A record in the pool of them. next keeps the order the fields were built
// in, and ordered the order of their bits, which order_operand_records
// sets.
typedef struct asmsh_operand_node {
    asmsh_operand_record record;
    struct asmsh_operand_node *next, *ordered;
} asmsh_operand_node;
ASMSH_RECORD_SIZE(asmsh_operand_node, 24);

// The pool of nodes: how many the statement has taken, how many it holds,
// its first, the last allocated and the one taken last. Each statement
// takes them from the first again. VC4.0 orders a comparison of two
// globals by their declarations: allocate_operand_node compares the
// capacity in memory, as the originals do, only with the count declared
// first.
extern int g_node_count, g_node_capacity;
extern asmsh_operand_node *g_node_pool, *g_node_tail, *g_last_node;

// The instruction's records, or NULL for an instruction without any, and
// its template: a count, then that many bytes. g_template_length is the
// instruction's length in bytes.
extern asmsh_operand_node *g_operand_nodes;
extern char *g_operand_text, g_operand_buffer[];
extern int g_template_length;

// Byte i of the template, after its count. R10's originals load the
// template's address before i. VC4.0 at /Od does so only for a sum of
// integers: for a pointer and an index it loads the index first, whatever
// the names above the function.
#if SHC_VC4 && SHC_RELEASE == 5010
#define TEMPLATE_BYTE(i)                                                       \
    (*(char *)((unsigned int)g_operand_text + (unsigned int)(i) + 1))
#else
#define TEMPLATE_BYTE(i) g_operand_text[(i) + 1]
#endif

// Parse the instruction's operands, match them against its rules, and build
// its records. Return 0, OPERAND_EXTRA after a ',' that follows the last
// operand the instruction takes, or OPERAND_REFUSED when a field can't be
// built. The ',' reports ASMSH_TOO_MANY_OPERANDS, and so does each
// continuation line of the statement after it.
//
// An operand's words are joined across blanks, and each is parsed in
// PARSE_OPERAND with its delimiter. The statement is refused for a name
// that is no instruction, for a parse that fails, and where
// match_operand_rule or check_operand_end refuses. It is refused too for a
// field that can't be built, which alone shows in the return. A refused
// statement has g_operand_error OPERAND_REFUSED and assembles as
// g_invalid_instruction. A handler that returns OPERAND_REFUSED has
// reported nothing, and ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 is
// reported here for it. g_parse_flags ends with PARSE_FINISHED set.
int SHC_CDECL parse_operands(void);

// Reset the operand parser for a statement: clear the depths, the counts,
// the grammar and the tokens held, set g_parse_flags to PARSE_START and
// g_expression_mode to EXPRESSION_PLAIN, and recycle the expressions.
// Return 0.
int SHC_CDECL begin_operand_parse(void);

// Match the operand in g_operand_context, once its expressions are parsed.
// At the operands' end, g_expression_text is cleared first. Build its
// signature from their classes, with CLASS_INDIRECT for each level of '@'
// an expression adds. Find its form, and the first rule that takes that
// form: among the instruction's rules for a first operand, and else among
// those the operand before passed to. Return 0 with the context's form,
// mask and rule set. A rule that ends the instruction sets PARSE_DONE and
// PARSE_RECYCLE.
//
// Return OPERAND_REFUSED, as the context's status too, for an unbalanced
// '(', which reports ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, for a
// signature that no form has, ASMSH_SYNTAX_ERROR_IN_OPERAND_308, and for a
// form that no rule takes, ASMSH_ILLEGAL_ADDRESSING_MODE_307. Return
// OPERAND_EXTRA, and drop the expressions, where the only rule takes no
// operand. That reports ASMSH_TOO_MANY_OPERANDS, and the instruction
// assembles without the operand.
//
// The signature must come filled with -1. The originals don't bound it at
// SIGNATURE_CLASSES, so an operand of too many expressions writes past it.
// The native build reports ASMSH_SYNTAX_ERROR_IN_OPERAND_308 instead.
int SHC_CDECL match_operand_rule(void);

// Check that the operands end where the instruction lets them. Return 0, or
// OPERAND_REFUSED after a report:
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 if the grammar refuses the
// end, or if a '(' is still open once a rule has ended the instruction, and
// ASMSH_LACKING_OPERANDS if the rules reached hold none that takes no
// further operand. Such a rule sets PARSE_DONE and PARSE_RECYCLE.
int SHC_CDECL check_operand_end(void);

// Build the instruction's template and records from the rule its operands
// reached. Return 0 with g_operand_text, g_template_length and
// g_operand_nodes set, and the last record flagged OPERAND_LAST. Return
// OPERAND_REFUSED if no rule ends the instruction where the operands
// stopped, and a field handler's status as soon as one fails, with no
// records linked. With g_operand_error OPERAND_REFUSED the template is
// g_invalid_instruction and there are no records.
int SHC_CDECL build_operand_records(void);

// Run field's handler on the operand it names. Every type that makes a
// record first takes a node and sets its type, position and width from the
// field. Return 0 with g_line_flags the instruction's flags. Return
// allocate_operand_node's status, a handler's, or OPERAND_REFUSED for a
// type without a handler, which has taken its node all the same. The status
// of fill_branch, and of the handlers of the immediates, the sizes and the
// qualifiers, is dropped: each of those returns 0. An operand number past
// the statement's operands takes what the next context last held.
int SHC_CDECL build_operand_field(const asmsh_operand_field *field);

// Take the pool's next node into *out, as it was left, and return 0. The
// pool grows by 100 nodes at first and by 10 after. A failed allocation
// reports ASMSH_MEMORY_OVERFLOW_407 and returns OPERAND_REPORTED, with *out
// and the pool as they were.
int SHC_CDECL allocate_operand_node(asmsh_operand_node **out);

// A field's handler. expression is the first of the operand's count
// expressions, and out the field's node. Each returns 0, OPERAND_REFUSED
// for an operand it refuses, which parse_operands reports, or
// OPERAND_REPORTED after a report of its own. The originals call every
// handler with these arguments.
typedef int SHC_CDECL
asmsh_field_handler(const asmsh_operand_field *field,
                    asmsh_expression *expression,
                    asmsh_operand_node *out, int count);

// The handler of a type that makes no record.
typedef int SHC_CDECL
asmsh_control_handler(const asmsh_operand_field *field,
                      asmsh_expression *expression, int count);

// The flags a known value can have, those below VALUE_LOCATION. The
// originals test an expression's flags against ~KNOWN_FLAGS, as a word.
// VC4.0 tests VALUE_UNRESOLVED, the same bits of the signed byte, as a
// byte.
#define KNOWN_FLAGS (VALUE_LOCATION - 1)

// The registers that a handler or an operand's class singles out, each by
// its number in its own class: SR and GBR among the control registers, SGR
// among SGR, DBR, ESR, EPC and EBR, and FPUL among the system registers.
#define REGISTER_SR 0
#define REGISTER_GBR 1
#define REGISTER_SGR 3
#define REGISTER_FPUL 5

// The register handlers. Each sets out to the number of the register it
// finds, as a known value, or returns OPERAND_REFUSED.
//
// fill_register takes the first general register among the operand's
// expressions, as the Rn of @(disp,Rn). fill_second_register takes the
// second expression if it is one, as the Rn of @(R0,Rn). The others take a
// first expression of their kind: a system register, FPUL, FRn, DRn, XDn,
// FVn or XMTRX.
//
// fill_control_register takes a control register, SGR, DBR, ESR, EPC or
// EBR. It refuses SR in a delay slot for an INSTRUCTION_LDC, with
// ASMSH_INVALID_DELAY_SLOT_INSTRUCTION, and SGR as a second operand, with
// ASMSH_ILLEGAL_ADDRESSING_MODE_307. Both return OPERAND_REPORTED.
asmsh_field_handler fill_register;
asmsh_field_handler fill_second_register;
asmsh_field_handler fill_control_register;
asmsh_field_handler fill_system_register;
asmsh_field_handler fill_fpul;
asmsh_field_handler fill_float_register;
asmsh_field_handler fill_double_register;
asmsh_field_handler fill_pair_register;
asmsh_field_handler fill_vector_register;
asmsh_field_handler fill_matrix;

// The displacement handlers. Each sets INSERT_STRICT, and returns 0 but
// where it says. A displacement that is known is checked, divided by the
// bytes it counts and stored: the division is made in the expression's
// value itself. Any other is left to the second pass.
//
// fill_displacement is the disp of @(disp,Rn) and @(disp,GBR), which
// counts g_precision bytes. A negative one reports
// ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450, one past the field
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, and one that the size doesn't divide
// ASMSH_ILLEGAL_DISPLACEMENT_VALUE_870. The value goes out after any of
// them.
//
// fill_pc_displacement is the disp of a MOV's or a MOVA's @(disp,PC), in
// words or longs. In a delay slot it reports
// ASMSH_PC_RELATIVE_IN_DELAY_SLOT, but on SH4
// ASMSH_INVALID_DELAY_SLOT_INSTRUCTION, which returns OPERAND_REPORTED.
//
// fill_repeat_displacement is the disp of an LDRS's or an LDRE's
// @(disp,PC), and fill_branch the label of BF, BT, BRA and BSR. Both are
// signed and count words. One outside the field reports
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, and an odd one
// ASMSH_ILLEGAL_DISPLACEMENT_VALUE_870. fill_repeat_displacement reports
// ASMSH_PC_RELATIVE_IN_DELAY_SLOT in a delay slot.
asmsh_field_handler fill_displacement;
asmsh_field_handler fill_pc_displacement;
asmsh_field_handler fill_repeat_displacement;
asmsh_field_handler fill_branch;

// The label of a MOV or a MOVA, and of an LDRS or an LDRE, which the second
// pass makes relative to the PC. In the delay slot of a branch through a
// register or of a return, both report ASMSH_INVALID_DELAY_SLOT_INSTRUCTION
// and return OPERAND_REPORTED. In any other delay slot they report
// ASMSH_PC_RELATIVE_IN_DELAY_SLOT, but on SH4 fill_pc_label refuses that
// one too. Where fill_pc_label refuses for the branch's kind, it sets a
// POOL_BRANCHED pool back to POOL_WAITING.
asmsh_field_handler fill_pc_label;
asmsh_field_handler fill_repeat_label;

// The immediate handlers: a value from -128 to 255, from 0 to 255, or from
// 1 to 255. A known value outside it reports
// ASMSH_ILLEGAL_VALUE_IN_OPERAND_835 and goes out all the same. Each sets
// INSERT_IMMEDIATE and returns 0.
asmsh_field_handler fill_immediate;
asmsh_field_handler fill_unsigned_immediate;
asmsh_field_handler fill_positive_immediate;

// Note the delayed branch being assembled in its section, as the last field
// of every one: its address, and unless it goes through a register or is a
// return, a copy of its target's terms, which a type of TERM_DROPPED ends.
// The copy the section had is freed. The copies keep the links of the
// pool's terms. Return 0. A failed allocation reports
// ASMSH_MEMORY_OVERFLOW_407 and returns OPERAND_REPORTED, with the address
// noted and no target. expression is the first operand's, which must hold
// g_operand_count terms.
asmsh_control_handler record_delayed_branch;

// Refuse a branch in a delay slot, as the first field of every one: report
// ASMSH_INVALID_DELAY_SLOT_INSTRUCTION, set a POOL_BRANCHED pool back to
// POOL_WAITING, and return OPERAND_REPORTED. Return 0 anywhere else.
asmsh_control_handler reject_delay_slot;

// The size handlers. The statement's size is the letter after its
// mnemonic. A size the field doesn't accept reports
// ASMSH_ILLEGAL_OPERATION_SIZE_807. In its place, and for a statement
// without a size, they take the widest size the field accepts: L, then W,
// then B. fill_word_size takes W where that is L. fill_literal_size takes
// the narrowest instead, and under AUTO_LITERAL none. Each sets out to the
// code the size has in the operand's size list, or 0, as a known value
// whose high word stays as it was, and g_precision to the size's bytes. A
// size the list lacks leaves g_precision 4, but fill_literal_size leaves
// it the statement's size, or 0 for none, for fill_literal to settle. All
// return 0.
//
// select_size only sets g_precision, to the statement's size if the field
// accepts it, and else to the widest the field accepts and the instruction
// has, or to 4. A size the field doesn't accept reports
// ASMSH_ILLEGAL_OPERATION_SIZE_807. select_long_size sets it to 4 whatever
// is written.
asmsh_field_handler fill_size;
asmsh_field_handler fill_word_size;
asmsh_field_handler fill_literal_size;
asmsh_control_handler select_size;
asmsh_control_handler select_long_size;

// Set g_precision to PRECISION_SINGLE or PRECISION_DOUBLE by the
// statement's S or D. A statement without one, or with one the field
// doesn't accept, takes the precision the field accepts, single before
// double, if the instruction's size list has it, and else keeps its own, or
// 0 for none. select_precision reports a precision the field doesn't accept
// as ASMSH_ILLEGAL_OPERATION_SIZE_807. require_precision reports it as
// ASMSH_FLOATING_POINT_REGISTER_MISMATCH and returns OPERAND_REPORTED, with
// g_precision as it was. Both return 0 otherwise.
asmsh_control_handler select_precision;
asmsh_control_handler require_precision;

// Set out to the number of the statement's qualifier, as a known value,
// and return 0. fill_qualifier_low leaves the value's high word as it
// was, which no field is wide enough to read.
asmsh_field_handler fill_qualifier_low;
asmsh_field_handler fill_qualifier;

// Order the instruction's records by their bits: link g_operand_nodes
// through ordered. Every record is placed by its position against the
// first record's, and one with INSERT_EARLY before the one parsed before
// it. A record before the first one's position, and a second
// INSERT_REPLACE record at it, report ASMSH_INTERNAL_ERROR_923. With the
// tables' fields the order is always the order they were built in.
void SHC_CDECL order_operand_records(void);

// The instruction being merged: its bits so far, how many of them are not
// yet written, how far into the template they reach, and how many bits the
// records have added. GENERATED_RELOCATION in the flags marks a field left
// to the linker, and g_relocation_offset is the bit it started at.
#define GENERATED_RELOCATION 1
extern unsigned char g_generated_flags, g_generated_text[256];
extern short g_generated_position, g_generated_length, g_generated_index;
extern short g_relocation_offset;

// While g_collecting_fragments is set, the bytes of the instruction
// gathered so far, which go out together once it is whole, then how many
// are written, and how many it has. flush_field_bits compares the three
// as the originals do only in this order of declaration.
extern short g_fragment_length, g_instruction_count, g_instruction_size;
extern unsigned char g_collecting_fragments, g_instruction_buffer[256];

// The record and the expression of the field left to the linker.
extern asmsh_operand_record *g_active_operand;
extern asmsh_expression *g_active_expression;

// Encode the instruction that read_operand_records read: evaluate each
// record that the first pass didn't know, check its value, merge the
// fields into the template in the order of their bits, and write the
// instruction to the listing's bytes and the object. A known record goes
// in as it is.
//
// A value known now is checked by its CHECK_ kind, then scaled. One out of
// range reports ASMSH_ILLEGAL_VALUE_IN_OPERAND_402 with INSERT_STRICT, and
// else ASMSH_ILLEGAL_VALUE_IN_OPERAND_835. A negative displacement reports
// ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450, and one that the scale doesn't
// divide ASMSH_ILLEGAL_DISPLACEMENT_VALUE_870. The scale is applied after a
// range error too. A value left to the linker gives its expression the
// EXPR_ kind of its check, and a zero field. CHECK_PC_LOAD and
// CHECK_REPEAT_LABEL go to the PC encoders. An undefined symbol, which the
// evaluation has reported, leaves the value 0 with no flags: it counts as
// known, and the 0 is checked and packed.
//
// A second field left to the linker reports ASMSH_INTERNAL_ERROR_925.
// Fields that pass the template's end report ASMSH_INTERNAL_ERROR_920, and
// bits left unwritten ASMSH_INTERNAL_ERROR_921.
void SHC_CDECL encode_operands(void);

// Put a field into the instruction at bit position: append the template's
// bits up to it, then the low width bits of the 8 bytes at bytes, or of 12
// if wide is set, and write out the whole bytes gathered. insert_field
// passes over width bits of the template, which the field replaces.
// insert_field_overlay leaves them to follow, so the field adds its bits.
// A position behind the one reached reports ASMSH_INTERNAL_ERROR_922.
void SHC_CDECL insert_field(short position, short width,
                            const unsigned char *bytes, int wide);
void SHC_CDECL insert_field_overlay(short position, short width,
                                    const unsigned char *bytes,
                                    int wide);

// Append width bits of bytes, from bit first, to g_generated_text at bit
// g_generated_length. Bits count from each byte's high bit. Return the new
// length, which the caller stores. The bits after the current length must
// be 0, and the byte after the last one written is cleared.
//
// Where the source and the destination start at different bits of their
// bytes, the originals count the bits of a field over two bytes wrongly,
// and a long field would lose its last bits. No field of the tables is
// that long.
short SHC_CDECL append_field_bits(short first, short width,
                                  const unsigned char *bytes);

// Write the whole bytes among the length bits gathered to the listing's
// bytes, and return the bits that stay. Once the instruction's bytes are
// all gathered they go to the object, with the field left to the linker
// as their relocation, and the listing's address moves past them. A field
// left to the linker holds the bits back until the byte it ends in is
// whole. More bytes than the instruction has, or a relocation left with
// the instruction unfinished, report ASMSH_INTERNAL_ERROR_949.
short SHC_CDECL flush_field_bits(short length);

// The PC encoders. expression is a label's, which the second pass has
// evaluated. Each appends the terms that subtract the PC and evaluates
// again. The PC is the location plus 4, or in the delay slot of a branch
// whose target was saved, that target plus 2, and a MOV.L rounds it down
// to a multiple of 4. The displacement goes to data, 8 bytes with the high
// byte first. Each returns 1 after ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452,
// with the displacement unscaled, and else 0. Nothing reads the result. A
// term that can't be appended reports ASMSH_MEMORY_OVERFLOW_906.
//
// The load encoders are a MOV's or a MOVA's: the displacement counts words
// for MOV.W and longs otherwise. A target that the count doesn't divide
// reports ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452, a negative displacement
// ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450, and one past 511 bytes for a MOV.W
// or 1023 for a long ASMSH_ILLEGAL_VALUE_IN_OPERAND_402. The branch
// encoders are an LDRS's or an LDRE's, from -256 to 255 bytes, halved to
// words.
//
// The absolute encoders take a target whose address is known. The
// relocatable ones take one in a section, whose alignment stands for the
// target's: a section aligned to less than the count reports
// ASMSH_CANNOT_CHECK_DATA_AREA_BOUNDARY and skips the test of the target.
// For a MOV.L it also reports ASMSH_CANNOT_CHECK_DISPLACEMENT_SIZE and
// skips the range. In a delay slot the alignment is that of the section of
// the expression's first term, which the originals leave unset if that
// term is neither a symbol nor the location.
//
// A displacement the linker must make reports
// ASMSH_CANNOT_CHECK_DISPLACEMENT_SIZE. The relocatable encoders report
// ASMSH_CANNOT_CHECK_DATA_AREA_BOUNDARY before it. The absolute ones report
// ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452 in its place for a target the count
// doesn't divide. Such a displacement gives the expression
// EXPR_SIGNED_HALVED for a branch, EXPR_UNSIGNED_HALVED for a MOV.W and
// EXPR_UNSIGNED_QUARTERED for a MOV.L, clears data and sets
// GENERATED_RELOCATION. A second such field reports
// ASMSH_INTERNAL_ERROR_925.
int SHC_CDECL encode_absolute_load(asmsh_expression *expression,
                                   unsigned char *data);
int SHC_CDECL encode_absolute_branch(asmsh_expression *expression,
                                     unsigned char *data);
int SHC_CDECL encode_relocatable_load(asmsh_expression *expression,
                                      unsigned char *data);
int SHC_CDECL encode_relocatable_branch(asmsh_expression *expression,
                                        unsigned char *data);

// An instruction's record in the queue between the passes: its length in
// bytes, whether it has records, the count of its delayed branch's target
// terms that follow, g_precision, and its template.
#define OPERAND_TEMPLATE_BYTES 248
typedef struct asmsh_operand_header {
    int size;
    unsigned char has_records, branch_terms;
    char precision, length;
    char text[OPERAND_TEMPLATE_BYTES];
} asmsh_operand_header;
ASMSH_RECORD_SIZE(asmsh_operand_header, 256);

// The count of an expression's terms and its width, which go before the
// terms of a record that the second pass evaluates.
typedef struct asmsh_operand_size {
    short count;
    char width;
} asmsh_operand_size;

// Where the queue's records of an instruction are built and read.
extern asmsh_operand_header g_operand_header;
extern asmsh_operand_record g_operand_record;
extern asmsh_operand_size g_operand_size;

// Queue the instruction for the second pass: its header as TAG_OPERANDS,
// then each record as TAG_OPERAND, with the terms of its expression behind
// it as TAG_OPERAND_SIZE and a TAG_OPERAND_TERM for each, or an
// OPERAND_BLOCK record's data as TAG_OPERAND_BLOCK. The target of a delayed
// branch follows as a TAG_BRANCH_TERM for each of its terms, if
// record_delayed_branch saved it. The statement's size becomes the
// instruction's length, and its rows list its code and its address. A full
// queue reports ASMSH_MEMORY_OVERFLOW_902.
void SHC_CDECL queue_operand_records(void);

// Queue the instruction's header. The template holds
// OPERAND_TEMPLATE_BYTES at most, and a branch's target 255 terms.
void SHC_CDECL queue_operand_header(void);

// Queue the saved target's terms, if the instruction at the location is the
// section's last delayed branch.
void SHC_CDECL queue_branch_target(void);

// Read back what queue_operand_records queued, once next_packet_tag has
// returned TAG_OPERANDS: the header into g_operand_header, g_precision and
// the template, the records into the node pool, and their expressions'
// terms into the first expressions and terms of their pools. The
// statement's size is the instruction's length. A record with another tag
// than its place expects reports ASMSH_MEMORY_OVERFLOW_902.
void SHC_CDECL read_operand_records(void);

// Read count TAG_BRANCH_TERM records into a new array of terms, and make
// it the section's delayed branch at the location, in place of the array
// it had, which is freed. 0 reads none. A failed allocation reports
// ASMSH_MEMORY_OVERFLOW_906.
void SHC_CDECL read_branch_target(int count);

#endif // ASMSH_OPERAND_H
