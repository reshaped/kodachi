// The evaluator: the end of a parse, the work of an expression's terms on
// the value stack, and the classes of an operand.
#include "asmsh_diagnostic.h"
#include "asmsh_expression.h"
#include "asmsh_number.h"
#include "asmsh_operand.h"

// The value stack, one past its last value and its values. The originals
// reach both as members of their block.
#if defined(_MSC_VER)
#define STACK_TOP g_evaluation_stack.top
#define STACK_TERMS g_evaluation_stack.entries
#else
#define STACK_TOP g_term_top
#define STACK_TERMS g_term_stack
#endif

// The kinds of a value that the evaluator pushes: the literals and the
// kinds up to ATOM_STRING, ATOM_SYMBOL to OP_ODD2's 32, and 127. Nothing
// makes a term of the kinds past ATOM_LOCATION.
#define LAST_LITERAL_KIND 8
#define LAST_SYMBOL_KIND 32
#define FILLER_KIND 127

short SHC_CDECL finish_expression(asmsh_expression *expression)
{
    short status, previous;

    // Nothing reads this 0. R10's original stores it, and VC4.0 at /Od
    // builds the store only while it is written.
    status = 0;
    status = push_operator(expression, OP_END);
    // Both originals test status before each mask of it. Without the tests,
    // R10's code is 24 bytes shorter and R26's 10.
    if (status && (status & (short)(STATUS_FAILED | STATUS_NO_MEMORY |
                                    STATUS_FLOAT_OPERAND))) {
        return status;
    }
    if (g_operator_depth) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                     g_expression_text);
        expression->status |= (short)STATUS_FAILED;
        return STATUS_FAILED;
    }
    previous = expression->status;
    status = evaluate_expression(expression, EVALUATE_LOUD);
    if (status && (status & (short)(STATUS_FAILED | STATUS_NO_MEMORY))) {
        return status;
    }
    expression->status |= previous;
    status = classify_operand(expression);
    if (status) {
        return status;
    }
    if (g_operand_context->count > 0) {
        if (g_at_depth > g_prior_at_depth) {
            report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                         g_expression_text);
            expression->status |= (short)STATUS_FAILED;
            return STATUS_FAILED;
        }
    }
    g_prior_at_depth = g_at_depth;
    if (g_at_depth > 2 || g_outer_depth > 2 || g_inner_depth > 2) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                     g_expression_text);
        expression->status |= (short)STATUS_FAILED;
        return STATUS_FAILED;
    }
    return status;
}

// Mark the expression failed, and return its status.
#define RETURN_FAILED() return expression->status |= (short)STATUS_FAILED

// Push copy, and note the symbol behind an address. A full stack fails the
// expression, and returns.
#define PUSH_OR_RETURN()                                                       \
    if (copy.mode & MODE_ADDRESS) {                                            \
        if ((signed char)copy.kind == ATOM_LOCATION) {                         \
            g_address_symbol = NULL;                                           \
        } else {                                                               \
            g_address_symbol = TERM_SYMBOL(&copy);                             \
        }                                                                      \
    }                                                                          \
    if (push_term(&copy)) {                                                    \
        RETURN_FAILED();                                                       \
    }

// The status bits after which a run pops no value: all but
// STATUS_UNDEFINED, STATUS_OUT_OF_RANGE and STATUS_REGISTER. The bits that
// no status sets are in or out as the originals have them.
#define STATUS_NO_POP 0xf7ae
// The status bits that leave a run without a value: STATUS_BAD_SIZE,
// STATUS_REGISTER, STATUS_DIVIDE_BY_ZERO, STATUS_OPERAND_REFUSED,
// STATUS_NO_MEMORY, STATUS_FLOAT_OPERAND and STATUS_FLOAT_RANGE. With
// STATUS_FAILED they quiet the operators after them.
#define STATUS_NO_VALUE 0x1fce
#define STATUS_QUIET (STATUS_FAILED | STATUS_NO_VALUE)

// A symbol that is defined or imported. No symbol sets the third bit.
#define DEFINED_OR_IMPORTED (SYMBOL_DEFINED | SYMBOL_IMPORT | 0x1000)

short SHC_CDECL evaluate_expression(asmsh_expression *expression, int mode)
{
    short op_status, current_status;
    int unused_y, unused_i;
    const asmsh_symbol *refptr;
    short err;
    int quiet;
    asmsh_term *entry, *before;
    int i;
    int named_kind;
    const asmsh_symbol *sym;
    char byte_width;
    int expanded;
    int unused_o;
    char numeric;
    asmsh_term copy;
    signed char atom_code;
    asmsh_term item;
    int code;
    signed char value_type;
    int current, operation, run_subtype;

#if !defined(_MSC_VER)
    // The originals leave item and code unset, and a run that pops nothing
    // takes whatever item holds.
    memset(&item, 0, sizeof(item));
    code = 0;
    if (mode < EVALUATE_LOUD || mode > EVALUATE_QUIET_FINAL) {
        return STATUS_FAILED;
    }
#endif
    numeric = expression->numeric_override;
    expression->numeric_override = 0;
    switch (mode) {
    case EVALUATE_LOUD:
        quiet = 0;
        expanded = 0;
        break;
    case EVALUATE_FINAL:
        quiet = 0;
        expanded = 1;
        break;
    case EVALUATE_QUIET:
        quiet = 1;
        expanded = 0;
        break;
    case EVALUATE_QUIET_FINAL:
        quiet = 1;
        expanded = 1;
        break;
    }
    current = mode;
    current_status = 0;
    expression->status = 0;
    expression->place = 0;
    if (expanded == 1) {
        expand_equates(&expression);
    }
    byte_width = expression->width;
    STACK_TOP = NULL;
    if (!expression->count) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                     g_expression_text);
        RETURN_FAILED();
    }
    entry = expression->first;
    i = 0;
    err = 0;
    named_kind = 0;
    unused_o = 0;
    before = NULL;
    while (i < expression->count) {
        run_subtype = entry->subtype;
        // Nothing reads these three. R10's original stores them at the
        // start of each run, and VC4.0 at /Od builds the stores only while
        // they are written.
        unused_o = named_kind;
        named_kind = 0;
        unused_y = -1;
        unused_i = -1;
        (void)unused_o;
        (void)unused_i;
        (void)unused_y;
        // A run holds the terms of one subtype. named_kind is 1 for a run
        // that names a general or a floating register, and 2 for one that
        // ends at another register. code takes the register's number.
        while (i < expression->count && run_subtype == entry->subtype) {
            // Both originals store the subtype that the test has just
            // compared. Without the store, R10's code is 10 bytes shorter
            // and R26's 8 longer.
            run_subtype = entry->subtype;
            atom_code = (signed char)entry->kind;
            value_type = entry->type;
            if (value_type == TERM_VALUE && run_subtype == EXPRESSION_PLAIN &&
                atom_code >= ATOM_REGISTER &&
                atom_code <= ATOM_FLOAT_REGISTER) {
                named_kind = 1;
                code = entry->value.low;
            } else if (value_type == TERM_VALUE &&
                       run_subtype == EXPRESSION_PLAIN &&
                       atom_code >= ATOM_CONTROL_REGISTER &&
                       atom_code <= LAST_REGISTER_KIND) {
                named_kind = 2;
                code = entry->value.low;
                entry = entry->next;
                i++;
                break;
            } else if (value_type != TERM_OPERATOR) {
                if (atom_code <= LAST_LITERAL_KIND ||
                    (atom_code >= ATOM_SYMBOL &&
                     atom_code <= LAST_SYMBOL_KIND) ||
                    atom_code == FILLER_KIND) {
                    if (entry->flags & VALUE_UNDEFINED) {
                        if (expanded == 1) {
                            sym = TERM_SYMBOL(entry);
                            copy = *entry;
                            if ((sym->flags &
                                 (SYMBOL_DEFINED | SYMBOL_IMPORT)) ==
                                SYMBOL_IMPORT) {
                                copy.flags |= VALUE_EXTERNAL;
                                copy.flags &= ~VALUE_UNDEFINED;
                            } else if ((sym->flags & SYMBOL_LABEL_MASK &
                                        ~(SYMBOL_LITERAL | SYMBOL_LOCAL)) ==
                                           SYMBOL_DEFINED ||
                                       (sym->flags &
                                        (SYMBOL_ASSIGN | SYMBOL_SECTION |
                                         SYMBOL_EQU))) {
                                if (!sym->section) {
                                    copy.flags =
                                        copy.flags & ~VALUE_UNRESOLVED & 0xff;
                                    copy.flags |= VALUE_ABSOLUTE;
                                    copy.mode &= ~MODE_ADDRESS;
                                } else if (!(sym->section->flags &
                                             SECTION_LOCATED) &&
                                           (sym->section->flags &
                                            SECTION_TYPE) != SECTION_DUMMY) {
                                    copy.flags |= VALUE_RELOCATABLE;
                                    copy.flags &= ~VALUE_UNDEFINED;
                                    copy.mode |= MODE_ADDRESS;
                                } else {
                                    copy.flags =
                                        copy.flags & ~VALUE_UNRESOLVED & 0xff;
                                    copy.flags |= VALUE_ABSOLUTE;
                                    copy.mode |= MODE_ADDRESS;
                                }
                            } else {
                                if (!(sym->flags & DEFINED_OR_IMPORTED)) {
                                    if (!quiet) {
                                        report_error(
                                            ASMSH_UNDEFINED_SYMBOL_REFERENCE,
                                            g_expression_text);
                                    }
                                    expression->status |= STATUS_UNDEFINED;
                                } else {
                                    if (!quiet) {
                                        report_error(
                                            ASMSH_REGISTER_IN_EXPRESSION,
                                            g_expression_text);
                                    }
                                    expression->status |= (short)STATUS_FAILED;
                                }
                                expression->flags = 0;
                                expression->value.high = 0;
                                expression->value.low = 0;
                                return expression->status;
                            }
                            copy.next = entry;
                            entry->flags = copy.flags;
                            PUSH_OR_RETURN();
                        } else {
                            copy = *entry;
                            copy.next = entry;
                            PUSH_OR_RETURN();
                        }
                    } else {
                        copy = *entry;
                        copy.next = entry;
                        PUSH_OR_RETURN();
                    }
                } else {
                    if (!quiet) {
                        report_error(ASMSH_REGISTER_IN_EXPRESSION,
                                     g_expression_text);
                    }
                    expression->status |= (short)STATUS_FAILED;
                    err = expression->status;
                    return err;
                }
            } else if (i) {
                // A '+' right after the register that starts the
                // expression is the post-increment, which stays a term.
                // R10's original jumps over a jump to advance here. VC4.0
                // at /Od builds that pair from this goto, or from an empty
                // arm before an else. With the test negated, R10's code is
                // 5 bytes shorter.
                if (named_kind && entry->value.low == OP_ADD && i == 1) {
                    goto advance;
                }
                op_status = evaluate_operator(entry->value.low, current,
                                              &operation, byte_width, numeric);
                if (op_status & (short)STATUS_FAILED) {
                    RETURN_FAILED();
                }
                current_status |= op_status;
                if (mode == EVALUATE_FINAL) {
                    switch (operation) {
                    case LINK_SUBTRACT:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_SUBTRACT;
                        break;
                    case LINK_ADD:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_ADD;
                        break;
                    case LINK_NEGATE:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_NEGATE;
                        break;
                    case LINK_SIZEOF:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_SIZEOF;
                        break;
                    case LINK_MULTIPLY:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_MULTIPLY;
                        break;
                    case LINK_DIVIDE:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_DIVIDE;
                        break;
                    case LINK_STARTOF:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_STARTOF;
                        break;
                    case LINK_SHIFT_RIGHT:
                        before->type = TERM_DROPPED;
                        entry->type = TERM_OPERATOR;
                        entry->value.high = before->value.low;
                        entry->value.low = OP_SHIFT_RIGHT;
                        break;
                    case LINK_SHIFT_LEFT:
                        before->type = TERM_DROPPED;
                        entry->type = TERM_OPERATOR;
                        entry->value.high = before->value.low;
                        entry->value.low = OP_SHIFT_LEFT;
                        break;
                    case LINK_SHIFT_RIGHT_2:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_SHIFT_RIGHT_2;
                        break;
                    case LINK_SHIFT_LEFT_2:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_SHIFT_LEFT_2;
                        break;
                    case LINK_HIGH:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_HIGH;
                        break;
                    case LINK_LOW:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_LOW;
                        break;
                    case LINK_HWORD:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_HWORD;
                        break;
                    case LINK_LWORD:
                        entry->type = TERM_OPERATOR;
                        entry->value.low = OP_LWORD;
                        break;
                    default:
                        entry->type = TERM_DROPPED;
                        break;
                    }
                }
                if (current_status & (short)STATUS_QUIET) {
                    current = EVALUATE_QUIET;
                }
            }
        advance:
            before = entry;
            entry = entry->next;
            i++;
        }
        if (!named_kind && run_subtype < EXPRESSION_UNUSED &&
            !(current_status & (short)STATUS_NO_POP)) {
            if (pop_term(&item)) {
                RETURN_FAILED();
            }
            if (STACK_TOP != STACK_TERMS) {
                report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                             g_expression_text);
                RETURN_FAILED();
            }
            if (item.mode & MODE_SYMBOL) {
                item.width = 8;
                item.mode &= ~MODE_SYMBOL;
                refptr = TERM_SYMBOL(&item);
                item.value.high = refptr->value.high;
                item.value.low = refptr->value.low;
                value_sign_extend(&item.value, 4);
            }
            if (mode == EVALUATE_FINAL && !(item.flags & VALUE_RELATIVE) &&
                item.next) {
                item.next->type = TERM_DROPPED;
            }
        } else if (current_status & STATUS_NO_VALUE) {
            item.flags = 0;
            item.value.high = 0;
            item.value.low = 0;
            code = 0;
        } else if (current_status & (short)STATUS_FAILED) {
            expression->status |= current_status;
            return expression->status;
        }
        if (!named_kind) {
            expression->value.high = item.value.high;
            expression->value.low = item.value.low;
        } else {
            expression->value.high = 0;
            expression->value.low = code;
        }
        if (run_subtype == EXPRESSION_IMMEDIATE) {
            expression->kind = EXPR_IMMEDIATE;
        } else {
            expression->kind = EXPR_VALUE;
        }
        if (!named_kind && (run_subtype == EXPRESSION_IMMEDIATE ||
                            run_subtype == EXPRESSION_PLAIN)) {
            expression->flags = item.flags;
            expression->place = 0;
            if (item.mode & MODE_ADDRESS) {
                expression->place |= PLACE_SECTION;
            }
            if (item.mode & MODE_COMBINED) {
                expression->place |= PLACE_COMBINED;
            }
        }
    }
    expression->status |= current_status;
    return expression->status;
}

int SHC_CDECL push_term(const asmsh_term *entry)
{
    int status;

    status = 0;
#if !defined(_MSC_VER)
    // The originals compare even a NULL top with the last entry.
    if (STACK_TOP && STACK_TOP > &STACK_TERMS[TERM_STACK_SIZE - 1]) {
#else
    if (STACK_TOP > &STACK_TERMS[TERM_STACK_SIZE - 1]) {
#endif
        report_error(ASMSH_MEMORY_OVERFLOW_407, g_expression_text);
        status = 1;
    } else {
        if (STACK_TOP == NULL) {
            STACK_TOP = STACK_TERMS;
        }
        *STACK_TOP = *entry;
        STACK_TOP++;
        status = 0;
    }
    return status;
}

int SHC_CDECL pop_term(asmsh_term *entry)
{
    int status;

    // The originals find the stack empty only once its top is below the
    // first entry. A native build tests for the first entry before it
    // steps.
    if (STACK_TOP == NULL
#if !defined(_MSC_VER)
        || STACK_TOP == STACK_TERMS
#endif
    ) {
        STACK_TOP = NULL;
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                     g_expression_text);
        status = 1;
        return status;
    }
    STACK_TOP--;
    if (&STACK_TERMS[0] > STACK_TOP) {
        STACK_TOP = NULL;
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                     g_expression_text);
        status = 1;
    } else {
        *entry = *STACK_TOP;
        status = 0;
    }
    return status;
}

// The classes of an operand for g_evaluation_rules: an address in a
// relocatable section, a known address, and anything else. The left
// operand's split the first in two, by whether its section is the right
// operand's.
#define RIGHT_RELOCATABLE 0
#define RIGHT_ADDRESS 1
#define RIGHT_OTHER 2
#define LEFT_SAME_SECTION 0
#define LEFT_ELSEWHERE 1
#define LEFT_ADDRESS 2
#define LEFT_OTHER 3

// What a final evaluation adds to an import's number for its section, where
// any other gives VALUE_IN_SEVERAL.
#define IMPORT_SECTIONS 100000

// g_evaluation_classes' classes of the operators that work on one operand:
// the ones that take a section's name, and the ones that drop an address.
#define CLASS_SECTION_OPERATOR 3
#define CLASS_DROPS_ADDRESS 4
#define CLASS_DROPS_SECTION 5

#if SHC_VC4
// The originals read an operand's kind and width as signed too, which
// asmsh_term declares unsigned. VC4.0 builds those loads only from signed
// members.
typedef struct asmsh_signed_term {
    asmsh_term *next;
    signed char type, subtype, flags, kind, mode, width;
    unsigned char pad_0a[2];
    asmsh_value value;
    union {
        unsigned short status;
        int section;
    } tail;
} asmsh_signed_term;
#define RIGHT (*(asmsh_signed_term *)&g_eval_right)
#define LEFT (*(asmsh_signed_term *)&g_eval_left)
#else
#define RIGHT g_eval_right
#define LEFT g_eval_left
#endif
#define RULE g_evaluation_rules[right_class][left_class]

// The kinds of a floating literal, and the kinds of a register that an
// operator refuses. Nothing makes a term of kind 7, 11 or 12.
#define LAST_FLOAT_KIND 7
#define FIRST_REGISTER_KIND 11

// Pop the top value into slot, which POPPED reads, RIGHT or LEFT. Return
// from evaluate_operator for a missing operand, and for a floating literal
// or a register.
#define POP_OR_RETURN(slot, POPPED)                                            \
    do {                                                                       \
        if (pop_term(&(slot))) {                                               \
            return STATUS_FAILED;                                              \
        }                                                                      \
        if (POPPED.type != TERM_VALUE) {                                       \
            report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,           \
                         g_expression_text);                                   \
            return STATUS_FAILED;                                              \
        }                                                                      \
        if (POPPED.kind >= ATOM_SINGLE && POPPED.kind <= LAST_FLOAT_KIND) {    \
            if (quiet != EVALUATE_QUIET) {                                     \
                report_error(ASMSH_ILLEGAL_OPERAND_406, g_expression_text);    \
            }                                                                  \
            return STATUS_FLOAT_OPERAND;                                       \
        }                                                                      \
        if (POPPED.kind >= FIRST_REGISTER_KIND &&                              \
            POPPED.kind <= LAST_REGISTER_KIND) {                               \
            if (quiet != EVALUATE_QUIET) {                                     \
                report_error(ASMSH_REGISTER_IN_EXPRESSION, g_expression_text); \
            }                                                                  \
            return STATUS_REGISTER;                                            \
        }                                                                      \
    } while (0)

// Give an operand of MODE_SYMBOL its symbol's value, as 8 bytes.
#define FETCH_SYMBOL(v)                                                        \
    do {                                                                       \
        (v).width = 8;                                                         \
        (v).mode &= ~MODE_SYMBOL;                                              \
        symbol_entry = TERM_SYMBOL(&(v));                                      \
        (v).value.high = symbol_entry->value.high;                             \
        (v).value.low = symbol_entry->value.low;                               \
        value_sign_extend(&(v).value, 4);                                      \
    } while (0)

// Report code, unless the mode is quiet, and have the operator refused.
#define REFUSE(code)                                                           \
    do {                                                                       \
        if (quiet != EVALUATE_QUIET) {                                         \
            report_error((code), g_expression_text);                           \
        }                                                                      \
        error_value = STATUS_OPERAND_REFUSED;                                  \
    } while (0)

// fn of the two values into the right one. A logical operator refuses an
// operand left to the linker, and so do '*' and '/' unless width is odd. A
// shift refuses a count left to the linker, and a value as '*' does. A
// refusal breaks out of the operators' switch. Each works only on two known
// operands, and else keeps the right value.
#define BINARY_OP(fn) ((fn)(&LEFT.value, &RIGHT.value, &RIGHT.value))
#define LOGIC_OP(fn)                                                           \
    {                                                                          \
        if ((LEFT.flags & VALUE_RELATIVE) || (RIGHT.flags & VALUE_RELATIVE)) { \
            REFUSE(ASMSH_ILLEGAL_OPERATION_FOR_RELATIVE_VALUE);                \
            break;                                                             \
        }                                                                      \
        if (!(LEFT.flags & VALUE_UNRESOLVED) &&                                \
            !(RIGHT.flags & VALUE_UNRESOLVED)) {                               \
            flags = BINARY_OP(fn);                                             \
        }                                                                      \
    }
#define PRODUCT_OP(fn)                                                         \
    {                                                                          \
        if (!(width & 1) && ((LEFT.flags & VALUE_RELATIVE) ||                  \
                             (RIGHT.flags & VALUE_RELATIVE))) {                \
            REFUSE(ASMSH_ILLEGAL_OPERATION_FOR_RELATIVE_VALUE);                \
            break;                                                             \
        }                                                                      \
        if (!(LEFT.flags & VALUE_UNRESOLVED) &&                                \
            !(RIGHT.flags & VALUE_UNRESOLVED)) {                               \
            flags = BINARY_OP(fn);                                             \
        }                                                                      \
    }
#define SHIFT_OP(fn)                                                           \
    {                                                                          \
        if (RIGHT.flags & VALUE_RELATIVE) {                                    \
            REFUSE(ASMSH_ILLEGAL_SYMBOL_IN_EXPRESSION);                        \
            break;                                                             \
        }                                                                      \
        if (!(width & 1) && (LEFT.flags & VALUE_RELATIVE)) {                   \
            REFUSE(ASMSH_ILLEGAL_OPERATION_FOR_RELATIVE_VALUE);                \
            break;                                                             \
        }                                                                      \
        if (!(LEFT.flags & VALUE_UNRESOLVED) &&                                \
            !(RIGHT.flags & VALUE_UNRESOLVED)) {                               \
            flags = BINARY_OP(fn);                                             \
        }                                                                      \
    }

// Fold a known result into the right operand's term, as a number. It keeps
// the term's VALUE_LOW_BITS.
#define SAVE_RESULT()                                                          \
    do {                                                                       \
        RIGHT.next->value.high = RIGHT.value.high;                             \
        RIGHT.next->value.low = RIGHT.value.low;                               \
        RIGHT.next->flags = RIGHT.next->flags & VALUE_LOW_BITS;                \
        RIGHT.next->mode = RIGHT.mode;                                         \
        RIGHT.next->kind = ATOM_HEX;                                           \
        *operation = LINK_NONE;                                                \
    } while (0)

int SHC_CDECL evaluate_operator(int token, int mode, int *operation, char width,
                                char numeric)
{
    int left_class;
    asmsh_term *source_entry;
    const asmsh_evaluation_rule *selected;
    const asmsh_symbol *symbol_entry;
    // Nothing reads subtract_match. R10's original stores it twice, and
    // VC4.0 at /Od builds the stores only while they are written.
    int subtract_match;
    int final;
    int right_class;
    asmsh_value step;
    int quiet;
    short error_value;
    unsigned int flags;

#if !defined(_MSC_VER)
    if (mode < EVALUATE_LOUD || mode > EVALUATE_QUIET_FINAL || token < 0 ||
        token > OP_LWORD || g_evaluation_classes[token] < 0) {
        return STATUS_FAILED;
    }
    left_class = 0;
#endif
    if (numeric == OVERRIDE_FIXED && token != OP_NEGATE) {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_expression_text);
        return STATUS_FAILED;
    }
    if (numeric == OVERRIDE_FLOAT) {
        report_error(ASMSH_ILLEGAL_OPERAND_406, NULL);
        return STATUS_FAILED;
    }
    switch (mode) {
    case EVALUATE_LOUD:
        quiet = 0;
        final = 0;
        break;
    case EVALUATE_FINAL:
        quiet = 0;
        final = 1;
        break;
    case EVALUATE_QUIET:
        quiet = EVALUATE_QUIET;
        final = 0;
        break;
    case EVALUATE_QUIET_FINAL:
        quiet = EVALUATE_QUIET;
        final = 1;
        break;
    }
    subtract_match = 0;
    *operation = LINK_NONE;
    error_value = 0;
    POP_OR_RETURN(g_eval_right, RIGHT);
    if (!(RIGHT.mode & MODE_SYMBOL)) {
        if (RIGHT.kind == ATOM_LOCATION) {
            if (RIGHT.flags & VALUE_LOCATION) {
                RIGHT.tail.section = g_section_id;
                right_class = RIGHT_RELOCATABLE;
            } else {
                RIGHT.tail.section = VALUE_IN_NO_SECTION;
                right_class = RIGHT_ADDRESS;
            }
        } else if (!(RIGHT.flags & VALUE_RELATIVE)) {
            RIGHT.tail.section = VALUE_IN_NO_SECTION;
            right_class =
                (RIGHT.mode & MODE_ADDRESS) ? RIGHT_ADDRESS : RIGHT_OTHER;
        } else if ((RIGHT.flags & VALUE_EXTERNAL) &&
                   !(RIGHT.flags &
                     (signed char)(VALUE_RELOCATABLE | VALUE_LOCATION))) {
            RIGHT.tail.section = VALUE_IN_SEVERAL;
            right_class = RIGHT_OTHER;
        } else {
            right_class = RIGHT_RELOCATABLE;
        }
        value_sign_extend(&RIGHT.value, RIGHT.width);
        RIGHT.width = 8;
    } else {
        if (RIGHT.flags & (signed char)VALUE_RELOCATABLE) {
            RIGHT.tail.section = (short)TERM_SYMBOL(&RIGHT)->section_id;
            right_class = RIGHT_RELOCATABLE;
        } else if (RIGHT.flags & VALUE_EXTERNAL) {
            if (final == 1) {
                RIGHT.tail.section =
                    (short)TERM_SYMBOL(&RIGHT)->section_id + IMPORT_SECTIONS;
            } else {
                RIGHT.tail.section = VALUE_IN_SEVERAL;
            }
            right_class = RIGHT_OTHER;
        } else {
            RIGHT.tail.section = VALUE_IN_NO_SECTION;
            right_class =
                (RIGHT.mode & MODE_ADDRESS) ? RIGHT_ADDRESS : RIGHT_OTHER;
        }
        FETCH_SYMBOL(RIGHT);
    }
    if (token <= OP_OR || token == OP_SHIFT_RIGHT || token == OP_SHIFT_LEFT) {
        POP_OR_RETURN(g_eval_left, LEFT);
        if (!(LEFT.mode & MODE_SYMBOL)) {
            if (LEFT.kind == ATOM_LOCATION) {
                if (LEFT.flags & VALUE_LOCATION) {
                    LEFT.tail.section = g_section_id;
                    if (RIGHT.tail.section >= 0 &&
                        RIGHT.tail.section != LEFT.tail.section) {
                        left_class = LEFT_ELSEWHERE;
                    } else {
                        left_class = LEFT_SAME_SECTION;
                    }
                } else {
                    LEFT.tail.section = VALUE_IN_NO_SECTION;
                    left_class = LEFT_ADDRESS;
                }
            } else if (!(LEFT.flags & VALUE_RELATIVE)) {
                LEFT.tail.section = VALUE_IN_NO_SECTION;
                left_class =
                    (LEFT.mode & MODE_ADDRESS) ? LEFT_ADDRESS : LEFT_OTHER;
            } else if ((LEFT.flags & VALUE_EXTERNAL) &&
                       !(LEFT.flags &
                         (signed char)(VALUE_RELOCATABLE | VALUE_LOCATION))) {
                LEFT.tail.section = VALUE_IN_SEVERAL;
                left_class = LEFT_OTHER;
            } else if (LEFT.tail.section < 0 ||
                       (RIGHT.tail.section >= 0 &&
                        RIGHT.tail.section != LEFT.tail.section)) {
                left_class = LEFT_ELSEWHERE;
            } else {
                left_class = LEFT_SAME_SECTION;
            }
            value_sign_extend(&LEFT.value, LEFT.width);
            LEFT.width = 8;
        } else {
            if (LEFT.flags & (signed char)VALUE_RELOCATABLE) {
                LEFT.tail.section = (short)TERM_SYMBOL(&LEFT)->section_id;
                if (RIGHT.tail.section >= 0 &&
                    RIGHT.tail.section != LEFT.tail.section) {
                    left_class = LEFT_ELSEWHERE;
                } else {
                    left_class = LEFT_SAME_SECTION;
                }
            } else if (LEFT.flags & VALUE_EXTERNAL) {
                if (final == 1) {
                    LEFT.tail.section =
                        (short)TERM_SYMBOL(&LEFT)->section_id + IMPORT_SECTIONS;
                } else {
                    LEFT.tail.section = VALUE_IN_SEVERAL;
                }
                left_class = LEFT_OTHER;
            } else {
                LEFT.tail.section = VALUE_IN_NO_SECTION;
                left_class =
                    (LEFT.mode & MODE_ADDRESS) ? LEFT_ADDRESS : LEFT_OTHER;
            }
            FETCH_SYMBOL(LEFT);
        }
    }
    flags = 0;
    switch (token) {
    case OP_AND:
        LOGIC_OP(value_and);
        break;
    case OP_MULTIPLY:
        *operation = LINK_MULTIPLY;
        PRODUCT_OP(value_multiply);
        break;
    case OP_ADD:
        *operation = LINK_ADD;
        flags = BINARY_OP(value_add);
        break;
    case OP_SUBTRACT:
        *operation = LINK_SUBTRACT;
        if ((LEFT.flags & VALUE_RELATIVE) && (RIGHT.flags & VALUE_RELATIVE) &&
            RIGHT.tail.section == LEFT.tail.section &&
            RIGHT.tail.section >= 0 && LEFT.tail.section >= 0 &&
            !(LEFT.flags & VALUE_UNDEFINED) &&
            !(RIGHT.flags & VALUE_UNDEFINED)) {
            subtract_match = 1;
            (void)subtract_match;
            RIGHT.flags &= ~VALUE_RELATIVE;
            LEFT.flags &= ~VALUE_RELATIVE;
        }
        flags = BINARY_OP(value_subtract);
        break;
    case OP_DIVIDE:
        *operation = LINK_DIVIDE;
        PRODUCT_OP(value_divide);
        break;
    case OP_XOR:
        LOGIC_OP(value_xor);
        break;
    case OP_OR:
        LOGIC_OP(value_or);
        break;
    case OP_NEGATE:
        *operation = LINK_NEGATE;
        flags = value_negate(&RIGHT.value, &RIGHT.value);
        break;
    case OP_NOT:
        if (RIGHT.flags & VALUE_RELATIVE) {
            REFUSE(ASMSH_ILLEGAL_OPERATION_FOR_RELATIVE_VALUE);
            break;
        }
        if (!(RIGHT.flags & VALUE_UNRESOLVED)) {
            flags = value_not(&RIGHT.value, &RIGHT.value);
        }
        break;
    case OP_SIZEOF:
        flags = evaluate_sizeof(&g_eval_right, final, operation);
        if (flags) {
            REFUSE(ASMSH_INVALID_STARTOF_SIZEOF_OPERAND);
        }
        break;
    case OP_PLUS:
        // Both originals store this 0 again. Without the store, R10's code
        // is 7 bytes shorter and R26's 6.
        flags = 0;
        break;
    case OP_HIGH:
        flags = evaluate_high(&g_eval_right, final, operation);
        break;
    case OP_LOW:
        flags = evaluate_low(&g_eval_right, final, operation);
        break;
    case OP_STARTOF:
        flags = evaluate_startof(&g_eval_right, final, operation);
        if (flags) {
            REFUSE(ASMSH_INVALID_STARTOF_SIZEOF_OPERAND);
        }
        break;
    case OP_SHIFT_RIGHT_2:
        *operation = LINK_SHIFT_RIGHT_2;
        step.high = 0;
        step.low = 2;
        flags = value_shift_right(&RIGHT.value, &step, &RIGHT.value);
        break;
    case OP_SHIFT_LEFT_2:
        *operation = LINK_SHIFT_LEFT_2;
        step.high = 0;
        step.low = 2;
        flags = value_shift_left(&RIGHT.value, &step, &RIGHT.value);
        break;
    case OP_EVEN:
        flags = evaluate_even(&g_eval_right, final, operation);
        if (flags) {
            REFUSE(ASMSH_ILLEGAL_SYMBOL_IN_EXPRESSION);
        }
        break;
    case OP_ODD:
        flags = evaluate_odd(&g_eval_right, final, operation);
        if (flags) {
            REFUSE(ASMSH_ILLEGAL_SYMBOL_IN_EXPRESSION);
        }
        break;
    case OP_EVEN2:
        flags = evaluate_even2(&g_eval_right, final, operation);
        if (flags) {
            REFUSE(ASMSH_ILLEGAL_SYMBOL_IN_EXPRESSION);
        }
        break;
    case OP_ODD2:
        flags = evaluate_odd2(&g_eval_right, final, operation);
        if (flags) {
            REFUSE(ASMSH_ILLEGAL_SYMBOL_IN_EXPRESSION);
        }
        break;
    case OP_SHIFT_RIGHT:
        *operation = LINK_SHIFT_RIGHT;
        SHIFT_OP(value_asr);
        break;
    case OP_SHIFT_LEFT:
        *operation = LINK_SHIFT_LEFT;
        SHIFT_OP(value_asl);
        break;
    case OP_HWORD:
        flags = evaluate_hword(&g_eval_right, final, operation);
        break;
    case OP_LWORD:
        flags = evaluate_lword(&g_eval_right, final, operation);
        break;
    }
    if (token <= OP_OR || token == OP_SHIFT_RIGHT || token == OP_SHIFT_LEFT) {
        RIGHT.mode |= LEFT.mode & MODE_COMBINED;
        RIGHT.mode &= ~MODE_ADDRESS;
        RIGHT.mode |= (signed char)RULE.flags[g_evaluation_classes[token]];
        selected = &RULE;
        if (selected->source) {
            source_entry = selected->source->next;
            if (source_entry) {
                if ((signed char)source_entry->kind == ATOM_SYMBOL) {
                    g_address_symbol = TERM_SYMBOL(source_entry);
                } else if ((signed char)source_entry->kind == ATOM_LOCATION) {
                    g_address_symbol = NULL;
                }
            }
        }
        if (!error_value) {
            if (RIGHT.flags & VALUE_UNRESOLVED) {
                if (LEFT.flags & VALUE_UNRESOLVED) {
                    if (RIGHT.tail.section >= 0 && LEFT.tail.section >= 0 &&
                        RIGHT.tail.section != LEFT.tail.section) {
                        RIGHT.flags |= VALUE_CROSS_SECTION;
                    }
                    RIGHT.tail.section = VALUE_IN_SEVERAL;
                } else if (RIGHT.tail.section >= 0 && token != OP_ADD) {
                    RIGHT.tail.section = VALUE_IN_SEVERAL;
                }
            } else if (LEFT.flags & VALUE_UNRESOLVED) {
                RIGHT.tail.section = LEFT.tail.section;
            }
        } else {
            RIGHT.tail.section = VALUE_IN_SEVERAL;
        }
        RIGHT.flags |= LEFT.flags;
        if (mode == EVALUATE_FINAL) {
            if (!(RIGHT.flags & VALUE_UNRESOLVED) && LEFT.next && RIGHT.next) {
                LEFT.next->type = TERM_DROPPED;
                SAVE_RESULT();
            } else {
                RIGHT.next = NULL;
            }
        } else {
            RIGHT.next = NULL;
        }
    } else {
        if (g_evaluation_classes[token] == CLASS_SECTION_OPERATOR) {
            if (RIGHT.next) {
                if ((signed char)RIGHT.next->kind == ATOM_SYMBOL) {
                    g_address_symbol = TERM_SYMBOL(RIGHT.next);
                } else if ((signed char)RIGHT.next->kind == ATOM_LOCATION) {
                    g_address_symbol = NULL;
                }
            }
        } else if (g_evaluation_classes[token] == CLASS_DROPS_ADDRESS) {
            RIGHT.mode &= ~MODE_ADDRESS;
        } else if (g_evaluation_classes[token] == CLASS_DROPS_SECTION) {
            RIGHT.mode &= ~MODE_ADDRESS;
            if (RIGHT.flags & (VALUE_RELOCATABLE | VALUE_LOCATION)) {
                RIGHT.mode |= MODE_COMBINED;
            }
        }
        if (!error_value) {
            if ((RIGHT.flags & VALUE_RELATIVE) && token != OP_PLUS &&
                token != OP_SHIFT_RIGHT_2 && token != OP_SHIFT_LEFT_2 &&
                RIGHT.tail.section >= 0) {
                RIGHT.tail.section = VALUE_IN_SEVERAL;
            }
        } else {
            RIGHT.tail.section = VALUE_IN_SEVERAL;
        }
        if (mode == EVALUATE_FINAL) {
            if (!(RIGHT.flags & VALUE_UNRESOLVED) && RIGHT.next) {
                SAVE_RESULT();
            } else {
                RIGHT.next = NULL;
            }
        } else {
            RIGHT.next = NULL;
        }
    }
    RIGHT.mode &= ~MODE_SYMBOL;
    RIGHT.width = 8;
    if (RIGHT.kind < ATOM_SINGLE || RIGHT.kind > LAST_FLOAT_KIND) {
        value_sign_extend(&RIGHT.value, 4);
        RIGHT.kind = 0;
    }
    if (flags & ARITHMETIC_OVERFLOW) {
        if (quiet != EVALUATE_QUIET) {
            report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, g_expression_text);
        }
        error_value |= STATUS_OUT_OF_RANGE;
    } else if (flags & ARITHMETIC_DIVIDE_BY_ZERO) {
        RIGHT.value.low = 0;
        if (quiet != EVALUATE_QUIET) {
            report_error(ASMSH_DIVISION_BY_ZERO, g_expression_text);
        }
        error_value |= STATUS_DIVIDE_BY_ZERO;
    }
    push_term(&g_eval_right);
    return error_value;
}

// Report the operand as an expression of no class, and return.
#define RETURN_BAD_OPERAND()                                                   \
    do {                                                                       \
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, NULL);        \
        return expression->status |= STATUS_FAILED;                            \
    } while (0)

short SHC_CDECL classify_operand(asmsh_expression *expression)
{
    asmsh_term *entry, *second;
    short status;
    int i;

    i = 0;
    if (!expression->count) {
        RETURN_BAD_OPERAND();
    } else if (expression->count == 1) {
        entry = expression->first;
        second = NULL;
    } else {
        entry = expression->first;
        second = entry->next;
    }
    if (!(expression->flags & VALUE_UNRESOLVED)) {
        if ((signed char)entry->kind == ATOM_SINGLE) {
            expression->signature[0] = CLASS_DOUBLE_REGISTER;
            expression->kind = EXPR_FLOAT;
            return 0;
        }
        if ((signed char)entry->kind == ATOM_DOUBLE) {
            expression->signature[0] = CLASS_PAIR_REGISTER;
            expression->kind = EXPR_FLOAT;
            return 0;
        }
    }
    if (expression->count == 1) {
        if (entry->type == TERM_VALUE) {
            switch ((signed char)entry->kind) {
            case ATOM_REGISTER:
                if (entry->value.low == 0) {
                    expression->signature[i++] = CLASS_R0;
                } else {
                    expression->signature[i++] = CLASS_REGISTER;
                }
                expression->kind = EXPR_REGISTER;
                return 0;
            case ATOM_FLOAT_REGISTER:
                if (entry->value.low == 0) {
                    expression->signature[i++] = CLASS_FR0;
                } else {
                    expression->signature[i++] = CLASS_FLOAT_REGISTER;
                }
                expression->kind = EXPR_FLOAT_REGISTER;
                return 0;
            case ATOM_CONTROL_REGISTER:
                if (entry->value.low == REGISTER_GBR) {
                    expression->signature[i++] = CLASS_GBR;
                } else {
                    expression->signature[i++] = CLASS_CONTROL;
                }
                expression->kind = EXPR_CONTROL_REGISTER;
                return 0;
            case ATOM_SYSTEM_REGISTER:
                if (entry->value.low == REGISTER_FPUL) {
                    expression->signature[i++] = CLASS_FPUL;
                } else {
                    expression->signature[i++] = CLASS_SYSTEM;
                }
                expression->kind = EXPR_SYSTEM_REGISTER;
                return 0;
            case ATOM_PC:
                expression->signature[i++] = CLASS_PC;
                expression->kind = EXPR_PC;
                return 0;
            case ATOM_DOUBLE_REGISTER:
                expression->signature[i++] = CLASS_DOUBLE_REGISTER;
                expression->kind = EXPR_DOUBLE_REGISTER;
                return 0;
            case ATOM_PAIR_REGISTER:
                expression->signature[i++] = CLASS_PAIR_REGISTER;
                expression->kind = EXPR_PAIR_REGISTER;
                return 0;
            case ATOM_VECTOR_REGISTER:
                expression->signature[i++] = CLASS_VECTOR_REGISTER;
                expression->kind = EXPR_VECTOR_REGISTER;
                return 0;
            case ATOM_MATRIX:
                expression->signature[i++] = CLASS_MATRIX;
                expression->kind = EXPR_MATRIX;
                return 0;
            case ATOM_EXTRA_CONTROL:
                expression->signature[i++] = CLASS_EXTRA_CONTROL;
                expression->kind = EXPR_EXTRA_CONTROL;
                return 0;
            default:
                break;
            }
        } else {
            RETURN_BAD_OPERAND();
        }
    } else if (expression->count == 2) {
        if (entry->type == TERM_VALUE &&
            (signed char)entry->kind == ATOM_REGISTER &&
            second->type == TERM_OPERATOR && second->value.low == OP_ADD) {
            if (entry->value.low == 0) {
                expression->signature[i++] = CLASS_R0;
            } else {
                expression->signature[i++] = CLASS_REGISTER;
            }
            expression->signature[i++] = CLASS_POST_INCREMENT;
            expression->kind = EXPR_REGISTER;
            return 0;
        } else if (entry->type == TERM_OPERATOR &&
                   entry->value.low == OP_SUBTRACT &&
                   second->type == TERM_VALUE &&
                   (signed char)second->kind == ATOM_REGISTER) {
            expression->signature[i++] = CLASS_PRE_DECREMENT;
            // The test reads the '-' term's OP_SUBTRACT, not the register's
            // number, so -R0 is classed as another register.
            if (entry->value.low == 0) {
                expression->signature[i++] = CLASS_R0;
            } else {
                expression->signature[i++] = CLASS_REGISTER;
            }
            expression->kind = EXPR_REGISTER;
            return 0;
        }
    }
    if ((signed char)g_operand_lead == '@') {
        expression->signature[i++] = CLASS_DISPLACEMENT;
        expression->kind = EXPR_VALUE;
    } else if ((signed char)g_operand_lead == '#') {
        expression->signature[i++] = CLASS_IMMEDIATE;
        expression->kind = EXPR_IMMEDIATE;
    } else {
        expression->signature[i++] = CLASS_VALUE;
        expression->kind = EXPR_VALUE;
        g_operand_count = expression->count;
        if (g_operand_parse == 1) {
            status = append_pc_subtraction(expression);
            if (status) {
                report_error(ASMSH_MEMORY_OVERFLOW_407, NULL);
                return expression->status |= status;
            }
            evaluate_expression(expression, EVALUATE_QUIET);
        }
    }
    return 0;
}

short SHC_CDECL append_pc_subtraction(asmsh_expression *out)
{
    short result;

    if (INSTRUCTION_HAS(&g_operation->instruction, INSTRUCTION_PC_DATA)) {
        return 0;
    }
    if (IN_DELAY_SLOT && g_section->branch_target) {
        result = append_branch_target(out);
        if (result) {
            return result;
        }
        result = append_constant(out, DELAY_SLOT_BYTES);
        if (result) {
            return result;
        }
        result = append_add(out);
        if (result) {
            return result;
        }
        result = append_subtract(out);
        if (result) {
            return result;
        }
    } else {
        result = append_location(out);
        if (result) {
            return result;
        }
        result = append_constant(out, PC_AHEAD_BYTES);
        if (result) {
            return result;
        }
        result = append_add(out);
        if (result) {
            return result;
        }
        result = append_subtract(out);
        if (result) {
            return result;
        }
    }
    return 0;
}

short SHC_CDECL append_branch_target(asmsh_expression *out)
{
    int i;

    if (g_section->branch_target) {
        for (i = 0; g_section->branch_target[i].type; i++) {
            if (append_term(g_section->branch_target + i)) {
                return STATUS_NO_MEMORY;
            }
            out->count++;
        }
    }
    return 0;
}
