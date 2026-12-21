// The PSD instruction that a template macro stands for, by the node.
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_io.h"
#include "shcgen_select.h"
#include "shcgen_tree.h"

// The cases that set macro_op to a comparison's instruction. < and >= take
// lt_ge, and <= and > take le_gt. A branch on T or on its absence tells the
// two of a pair apart. VC6 builds the originals of R04 and later only with the
// <= and > cases first.
#define COMPARE_OPS(lt_ge, le_gt)                                              \
    case SHCGEN_IL_LE:                                                         \
    case SHCGEN_IL_GT:                                                         \
        macro_op = (le_gt);                                                    \
        break;                                                                 \
    case SHCGEN_IL_LT:                                                         \
    case SHCGEN_IL_GE:                                                         \
        macro_op = (lt_ge);                                                    \
        break

#define UNARY_CASES                                                            \
    case SHCGEN_IL_MINUS:                                                      \
        macro_op = SHC_OP_NEG;                                                 \
        break;                                                                 \
    case SHCGEN_IL_CMPL:                                                       \
        macro_op = SHC_OP_NOT;                                                 \
        break;

#define XOR_CASES                                                              \
    case SHCGEN_IL_B_XOR:                                                      \
    case SHCGEN_IL_A_XOR:                                                      \
        macro_op = SHC_OP_XOR;                                                 \
        break;

unsigned short SHC_CDECL resolve_macro_psd_op(shcgen_node *node,
                                              unsigned short macro_op,
                                              unsigned char *size_out)
{
    shcgen_node *left;
    shcgen_node *right;
    int right_unsigned;
    int left_unsigned;
    int is_unsigned;

    left = node->child;
    right = (left != 0) ? left->next : 0;
    *size_out = SHC_SIZE_LONG;
    switch (macro_op) {
    case SHCGEN_MACRO_BITWISE:
    case SHCGEN_MACRO_NEGATE_OR_COMPLEMENT:
        switch ((signed char)node->op) {
            SHCGEN_OTHER_CASES(UNARY_CASES)
        case SHCGEN_IL_B_AND:
            if ((node->desc->selection_flags & SHCGEN_USE_TST) != 0) {
                macro_op = SHC_OP_TST;
            } else {
                macro_op = SHC_OP_AND;
            }
            break;
        case SHCGEN_IL_A_AND:
            macro_op = SHC_OP_AND;
            break;
            SHCGEN_OTHER_CASES(XOR_CASES)
        case SHCGEN_IL_B_OR:
        case SHCGEN_IL_A_OR:
            macro_op = SHC_OP_OR;
            break;
            SHCGEN_VC6_CASES(XOR_CASES UNARY_CASES)
        case SHCGEN_IL_ARG:
            switch (node->desc->builtin) {
            case SHCGEN_BUILTIN_GBR_AND_BYTE:
                macro_op = SHC_OP_AND;
                break;
            case SHCGEN_BUILTIN_GBR_OR_BYTE:
                macro_op = SHC_OP_OR;
                break;
            case SHCGEN_BUILTIN_GBR_XOR_BYTE:
                macro_op = SHC_OP_XOR;
                break;
            default:
                SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
                break;
            }
            break;
        default:
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
            break;
        }
        break;
    case SHCGEN_MACRO_EXTEND_CAST:
    case SHCGEN_MACRO_EXTEND_LEFT:
    case SHCGEN_MACRO_EXTEND_RESULT:
#if SHC_RELEASE != 5010
    case SHCGEN_MACRO_EXTEND_NARROW_RESULT:
#endif
        // A widening cast, and SHCGEN_MACRO_EXTEND_LEFT, extend left's value
        // by left's size and signedness. A narrowing or same-size cast and the
        // result macros extend by node's type.
        if ((macro_op == SHCGEN_MACRO_EXTEND_CAST &&
             node_value_size(left) < node_value_size(node)) ||
            macro_op == SHCGEN_MACRO_EXTEND_LEFT) {
            is_unsigned = SHCGEN_UNSIGNED_OPERAND(left->type);
            *size_out = psd_size_code_of_node(left);
        } else {
            is_unsigned = SHCGEN_UNSIGNED_OPERAND(node->type);
            *size_out = psd_size_code_of_node(node);
        }
        macro_op = (unsigned short)(is_unsigned ? SHC_OP_EXTU : SHC_OP_EXTS);
        break;
    case SHCGEN_MACRO_MULTIPLY:
        if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR ||
            (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT) {
            if (SHCGEN_SIGNED_OPERAND(right->type)) {
                macro_op = SHC_OP_MULS;
            } else {
                macro_op = SHC_OP_MULU;
            }
        } else if (((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_INT ||
                    (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_LONG ||
                    (node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER) &&
                   mul_fits_16bit_multiply(node) != 0) {
            // mul_fits_16bit_multiply takes two casts of mixed signedness only
            // where the unsigned one is from a char. Its values fit MULS's
            // signed halfword.
            if (left->op == SHCGEN_IL_CAST && right->op == SHCGEN_IL_CAST) {
                left_unsigned = SHCGEN_UNSIGNED_OPERAND(left->child->type);
                right_unsigned = SHCGEN_UNSIGNED_OPERAND(right->child->type);
                if (left_unsigned != right_unsigned) {
                    macro_op = SHC_OP_MULS;
                    break;
                }
            }
            if ((right->op == SHCGEN_IL_CAST &&
                 SHCGEN_UNSIGNED_OPERAND(right->child->type)) ||
                (left->op == SHCGEN_IL_CAST &&
                 SHCGEN_UNSIGNED_OPERAND(left->child->type))) {
                macro_op = SHC_OP_MULU;
            } else {
                macro_op = SHC_OP_MULS;
            }
        } else {
            macro_op = SHC_OP_MUL;
            if (g_request->cpu == SHCGEN_CPU_SH1) {
                SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
            }
        }
        break;
    case SHCGEN_MACRO_COMPARE:
        if (SHCGEN_SIGNED_OPERAND(right->type)) {
            switch ((signed char)node->op) {
                COMPARE_OPS(SHC_OP_CMP_GE, SHC_OP_CMP_GT);
            default:
                SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
                break;
            }
        } else {
            switch ((signed char)node->op) {
                COMPARE_OPS(SHC_OP_CMP_HS, SHC_OP_CMP_HI);
            default:
                SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
                break;
            }
        }
        break;
    case SHCGEN_MACRO_COMPARE_ZERO:
        switch ((signed char)node->op) {
            COMPARE_OPS(SHC_OP_CMP_PZ, SHC_OP_CMP_PL);
        default:
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
            break;
        }
        break;
    case SHCGEN_MACRO_COMPARE_ZERO_REVERSED:
        switch ((signed char)node->op) {
            COMPARE_OPS(SHC_OP_CMP_PL, SHC_OP_CMP_PZ);
        default:
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
            break;
        }
        break;
    case SHCGEN_MACRO_VARIABLE_SHIFT:
        // A signed shift of a cast from an unsigned char or short takes SHLD.
        // The value's sign bit is clear, so either shift gives the same
        // result.
        if (SHCGEN_SIGNED_OPERAND(node->type) &&
            (left->op != SHCGEN_IL_CAST || left->child == 0 ||
             (SHCGEN_SIGNED_OPERAND(left->child->type) ||
              ((left->child->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_CHAR &&
               (left->child->type & SHCGEN_TY_BASE_MASK) !=
                   SHCGEN_TY_SHORT)))) {
            macro_op = SHC_OP_SHAD;
        } else {
            macro_op = SHC_OP_SHLD;
        }
        break;
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
        break;
    }
    return macro_op;
}
