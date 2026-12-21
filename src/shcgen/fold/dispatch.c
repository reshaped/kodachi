// The fold of a whole node, by its operator's family.
#include "shcgen_addr.h"
#include "shcgen_fold.h"
#include "shcgen_io.h"

// Drop the push that operand's value no longer needs. From the unsigned field
// itself, VC4.1 builds fold_constant_node in 618 bytes for 610.
#define CLEAR_PUSH_RESULT(operand)                                             \
    (*(signed char *)&(operand)->desc->eval_flags &= ~SHCGEN_PUSH_RESULT)

void SHC_CDECL fold_constant_node(shcgen_node *node)
{
    shcgen_node *left;
    shcgen_node *right;
    shcgen_node_desc *desc;
    unsigned char op;
    int fold_status;
    int msgno;

    SHCGEN_HOST_INIT(fold_status, 0);
    // The originals keep the op in a local, yet switch on node->op. They test
    // node->op again below. They pass the op to each fold as a signed char.
    // Each fold switches on its low byte. As written, VC4.1 builds R26's
    // function in 610 bytes. With the op passed whole, it builds 594. With op
    // tested below, it builds 614. As written, VC6 builds R04's function in 630
    // bytes. With a switch on op, it builds 638.
    left = node->child;
    right = (left != 0) ? left->next : 0;
    op = node->op;
    switch (node->op) {
    case SHCGEN_IL_NOT:
        fold_status = fold_constant_not(left, node);
        break;
    case SHCGEN_IL_PLUS:
    case SHCGEN_IL_MINUS:
    case SHCGEN_IL_CMPL:
        fold_status = fold_constant_unary((signed char)op, left, node);
        break;
    case SHCGEN_IL_CAST:
        fold_status = fold_constant_cast(node, left, node);
        break;
    case SHCGEN_IL_ADD:
    case SHCGEN_IL_SUB:
    case SHCGEN_IL_MUL:
    case SHCGEN_IL_DIV:
    case SHCGEN_IL_MOD:
        fold_status =
            fold_constant_arithmetic((signed char)op, left, right, node);
        break;
    case SHCGEN_IL_SL:
    case SHCGEN_IL_SR:
    case SHCGEN_IL_B_AND:
    case SHCGEN_IL_B_XOR:
    case SHCGEN_IL_B_OR:
        fold_status = fold_constant_bitwise((signed char)op, left, right, node);
        break;
    case SHCGEN_IL_EQ:
    case SHCGEN_IL_NE:
    case SHCGEN_IL_LT:
    case SHCGEN_IL_LE:
    case SHCGEN_IL_GT:
    case SHCGEN_IL_GE:
        fold_status =
            fold_constant_comparison((signed char)op, left, right, node);
        break;
    case SHCGEN_IL_AND:
    case SHCGEN_IL_OR:
        fold_status = fold_constant_logical((signed char)op, left, right, node);
        break;
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_FOLD_OPERATOR);
        break;
    }
    // The switch's default gives no message for a status of 0, but the
    // originals test for it first. desc is node->desc below, but the originals
    // read it again for a double. Without the test, or without the second read,
    // VC4.1's function has 606 bytes, not 610. Without the second read, 132 of
    // VC6's 630 bytes differ.
    if (fold_status != 0) {
        switch (fold_status) {
        case SHCGEN_FP_STATUS_INVALID:
            msgno = SHCGEN_MSG_FLOAT_INVALID;
            break;
        case SHCGEN_FP_STATUS_DIV_ZERO:
            msgno = SHCGEN_MSG_FLOAT_DIV_ZERO;
            break;
        case SHCGEN_FP_STATUS_INT_DIV_ZERO:
            msgno = SHCGEN_MSG_DIV_ZERO;
            break;
        default:
            msgno = 0;
            break;
        }
        if (msgno != 0) {
            SHCGEN_REPORT_HERE(msgno);
        }
    }
    node->desc->emit_flags |= SHCGEN_SKIP_TEMPLATE;
    desc = node->desc;
    if ((desc->eval_flags & SHCGEN_HAS_SIDE_EFFECTS) != 0 ||
        desc->cached_regs != 0 || desc->fcached_regs != 0) {
        desc->emit_flags |= SHCGEN_FORCE_OPERANDS;
    }
    if (node->op == SHCGEN_IL_AND || node->op == SHCGEN_IL_OR) {
        left->desc->usage = SHCGEN_USE_DISCARD;
        right->desc->usage = SHCGEN_USE_DISCARD;
    }
    node->desc->opnd_class = SHCGEN_OPND_CONSTANT;
    // A long double becomes a plain immediate, like any type but a double, and
    // loses its low word.
    if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE) {
        CLEAR_PUSH_RESULT(left);
        if (right != 0) {
            CLEAR_PUSH_RESULT(right);
        }
        desc = node->desc;
        fill_ea(&desc->value, SHCGEN_EA_DOUBLE_IMMEDIATE, -1, -1, 0,
                desc->value.disp, desc->value.labels);
    } else {
        if ((left->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE) {
            CLEAR_PUSH_RESULT(left);
            if (right != 0 &&
                (right->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE) {
                CLEAR_PUSH_RESULT(right);
            }
        }
        fill_ea(&node->desc->value, SHC_EA_IMMEDIATE, -1, -1, 0,
                node->desc->value.disp, 0);
    }
}
