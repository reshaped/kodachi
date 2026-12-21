// The integer expressions in #if and #elif (expr/if_expr.c).
#ifndef SHCPREP_EXPR_H
#define SHCPREP_EXPR_H

#include "shcprep_types.h"

// Evaluate the expression at g_line_ptr through its newline. Return 1
// for a nonzero result and 0 for zero. On success leave g_line_ptr at
// the newline. Expand macros as they occur.
// Integer and character constants keep their signedness. In an operand's
// place, an identifier left after expansion, a keyword or an alternative
// operator word counts as signed zero.
//
// defined tests its name without expanding it. A macro marked undefined
// counts as absent. With cpp_info->browser set, a successful test
// records a use. If the closing parenthesis of defined(name) is missing,
// report SHCPREP_MSG_EXPECTED_RPAREN and read the next token again as
// part of the expression.
//
// Both operands of && and || and both arms of ?: are evaluated. A
// division by zero can therefore report SHCPREP_MSG_ZERO_DIVISOR even
// in an unchosen arm. A syntax error reports SHCPREP_MSG_SYNTAX and an
// expression over the limit reports SHCPREP_MSG_IF_EXPR_TOO_LONG.
// Either ends evaluation, drains any macro expansion in progress and
// returns 0. The rest of the line need not have been read.
short SHC_CDECL eval_if_expr_line(void);

// The limit applies separately to stack entries and tokens counted
// after expansion. Each operator, operand and opening parenthesis
// counts once. defined and its name count once each, with or without
// parentheses. Closing parentheses and white space do not count.
#define SHCPREP_IF_LIMIT 512

// An operand holds the low 32 bits of its value in val. Its type_flag
// determines how an operator interprets those bits.
#define SHCPREP_IF_UNSIGNED 1
#define SHCPREP_IF_SIGNED 2

typedef struct shcprep_if_value {
    int val;
    short type_flag;
} shcprep_if_value;

// A stacked operand has op equal to SHCPREP_IF_VALUE. An operator has
// type_flag zero. The parser gives unary + and - their own codes.
// Parentheses and ':' delimit reductions. Only '?' reaches eval_if_op
// for the three operands of a conditional.
typedef struct shcprep_if_entry {
    int val;
    int op;
    short type_flag;
} shcprep_if_entry;

#define SHCPREP_IF_VALUE 0
#define SHCPREP_IF_LPAREN 1
#define SHCPREP_IF_RPAREN 2
#define SHCPREP_IF_POS 3
#define SHCPREP_IF_NEG 4
#define SHCPREP_IF_NOT 5
#define SHCPREP_IF_COMPLEMENT 6
#define SHCPREP_IF_MUL 7
#define SHCPREP_IF_DIV 8
#define SHCPREP_IF_MOD 9
#define SHCPREP_IF_ADD 10
#define SHCPREP_IF_SUB 11
#define SHCPREP_IF_SHL 12
#define SHCPREP_IF_SHR 13
#define SHCPREP_IF_LT 14
#define SHCPREP_IF_GT 15
#define SHCPREP_IF_LE 16
#define SHCPREP_IF_GE 17
#define SHCPREP_IF_EQ 18
#define SHCPREP_IF_NE 19
#define SHCPREP_IF_BIT_AND 20
#define SHCPREP_IF_BIT_XOR 21
#define SHCPREP_IF_BIT_OR 22
#define SHCPREP_IF_LOGICAL_AND 23
#define SHCPREP_IF_LOGICAL_OR 24
#define SHCPREP_IF_QUESTION 25
#define SHCPREP_IF_COLON 26

// Each operator's precedence, by its SHCPREP_IF_ code. A larger
// precedence binds more tightly. '?' and ':' have equal precedence. A
// second '?' opens an inner conditional.
extern int g_if_op_prec[32];

// g_if_expr_sp points at the first free slot. At the next input token,
// g_if_expr_top_op names the pending operator nearest the top, or zero
// if there is none.
extern shcprep_if_entry g_if_expr_stack[SHCPREP_IF_LIMIT];
extern shcprep_if_entry *g_if_expr_sp;
extern int g_if_expr_top_op;

// Both flags start clear for each expression. A stack overflow sets
// both, so passing the token limit too need not report
// SHCPREP_MSG_IF_EXPR_TOO_LONG twice.
extern unsigned char g_if_expr_err;
extern unsigned char g_if_expr_ovf;

// Push an operand or operator. An operator becomes g_if_expr_top_op.
// An operand clears that code only on an empty stack. A full stack
// stays intact and sets both error flags after reporting
// SHCPREP_MSG_IF_EXPR_TOO_LONG.
void SHC_CDECL push_if_expr_entry(int op, int val, short type_flag);

// Pop an operand into *out and return its value, or clear *out and
// return the operator code. Exposing an operator sets g_if_expr_top_op
// to its code. Exposing an operand leaves it alone. Emptying the stack
// clears it. A pop from an empty stack reports SHCPREP_MSG_SYNTAX, sets
// g_if_expr_err, clears *out and returns 0.
int SHC_CDECL pop_if_expr_entry(shcprep_if_value *out);

// Pop the operands and operator of one reduction. Return the value
// and store it with its type in *out. A lone operand or one above '('
// comes back unchanged. The '(' stays on the stack. An unmatched '?'
// or ':' reports SHCPREP_MSG_SYNTAX and sets g_if_expr_err. Discard the
// result on error. Push the result before consulting g_if_expr_top_op
// again. Reducing the stack to empty can leave the last popped code
// there.
int SHC_CDECL reduce_if_expr_top(shcprep_if_value *out);

// Evaluate op, return the low 32 bits and store the typed result in
// *out. Supply all three operands, even for a unary op, and keep out
// separate. Unary +, - and ~ take rhs's type. Shifts take lhs's type.
// For '?', cond selects lhs if nonzero and rhs otherwise. The selected
// arm supplies the type too. Other binary operations use unsigned
// arithmetic if either operand is unsigned. Logical operators and
// comparisons always produce a signed result.
//
// A shift count is signed even when rhs is unsigned. A negative count
// reverses the direction and uses the low five bits of its magnitude.
// A count of 32 or more gives zero, except that shifting a negative
// signed value right gives -1.
//
// A zero divisor for / or % reports SHCPREP_MSG_ZERO_DIVISOR and gives
// 1. The native build treats signed INT_MIN with divisor -1 the same
// way. The original divides, and the x86 idiv faults on that quotient.
// An unknown op reports SHCPREP_MSG_BAD_IF_OPERATOR and ends the run
// with SHC_STAGE_STATUS_INTERNAL.
int SHC_CDECL eval_if_op(int op, shcprep_if_value *rhs,
                         shcprep_if_value *lhs,
                         shcprep_if_value *cond,
                         shcprep_if_value *out);

SHC_STATIC_ASSERT(sizeof(shcprep_if_value) == 8 &&
                      SHC_OFFSETOF(shcprep_if_value, type_flag) == 4,
                  shcprep_if_value_layout);
SHC_STATIC_ASSERT(sizeof(shcprep_if_entry) == 12 &&
                      SHC_OFFSETOF(shcprep_if_entry, op) == 4 &&
                      SHC_OFFSETOF(shcprep_if_entry, type_flag) == 8,
                  shcprep_if_entry_layout);

#endif // SHCPREP_EXPR_H
