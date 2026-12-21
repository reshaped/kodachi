// Emission of a comparison, and of the 0 or 1 that a T bit becomes.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_psd.h"

#define RELATIONAL_OP(op)                                                      \
    ((op) == SHCGEN_IL_LT || (op) == SHCGEN_IL_GT || (op) == SHCGEN_IL_LE ||   \
     (op) == SHCGEN_IL_GE)
// Whether an integer comparison sets T where op holds. The CMP instructions
// have no less-than and no not-equal, so T means the opposite for the
// others.
#define INTEGER_TRUE_ON_T(op)                                                  \
    ((op) == SHCGEN_IL_EQ || (op) == SHCGEN_IL_GT || (op) == SHCGEN_IL_GE)

void SHC_CDECL emit_movt_result(shcgen_node *node, signed char t_is_value,
                                shcgen_ea *reg)
{
    shcgen_ea *first;
    shcgen_ea *second;

    (void)node;
    first = copy_ea(reg);
    emit_psd_for_node(SHC_OP_MOVT, -1, 0, SHC_SIZE_LONG, first, 0, 0);
    if (t_is_value == 0) {
        // Only R0 takes XOR with an immediate. Any other register gets -(T -
        // 1).
        if (reg->base == SHC_REG_R0) {
            first = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, 1, 0, 0);
            second = copy_ea(reg);
            emit_psd_for_node(SHC_OP_XOR, -1, 0, SHC_SIZE_LONG, first, second,
                              0);
        } else {
            first = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, -1, 0, 0);
            second = copy_ea(reg);
            emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG, first, second,
                              0);
            first = copy_ea(reg);
            second = copy_ea(reg);
            emit_psd_for_node(SHC_OP_NEG, -1, 0, SHC_SIZE_LONG, second, first,
                              0);
        }
    }
}

void SHC_CDECL emit_comparison_node(shcgen_node *node)
{
    shcgen_ea *dst;
    shcgen_ea *src;
    shcgen_node *left_node;
    unsigned char op;
    shcgen_node *right_node;
    shcgen_node_desc *desc;
    signed char t_is_value;
    short label;
    unsigned short branch_op;
    signed char reverse_zero_test;
#if SHC_VC4 && SHC_RELEASE == 5010
    unsigned char right_base;
#endif

    SHCGEN_HOST_INIT(reverse_zero_test, 0);
    left_node = node->child;
    right_node = SHCGEN_SECOND_CHILD(node);
    op = node->op;
    emit_node_operands_and_template(node);
    desc = node->desc;
    if ((desc->emit_flags & SHCGEN_SKIP_TEMPLATE) != 0) {
        return;
    }
    // For a signed integer relation such as 0 < x, the template tests x
    // against zero. reverse_zero_test marks that T's sense is then
    // reversed.
    if ((left_node->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_FLOATING) {
        reverse_zero_test =
            (signed char)(RELATIONAL_OP(op) &&
                          SHCGEN_SIGNED_OPERAND(left_node->type) &&
                          left_node->desc->opnd_class == SHCGEN_OPND_CONSTANT &&
                          left_node->desc->value.disp == 0);
    }
    if (desc->usage == SHCGEN_USE_CONDITION) {
#if SHC_VC4 && SHC_RELEASE == 5010
        // VC4.1 builds R10's original only with this type in a local. Without
        // it, VC4.1 reads left_node->type above into DL, where the original has
        // AL, and the function has 1064 bytes for 1065.
        right_base = (unsigned char)(right_node->type & SHCGEN_TY_BASE_MASK);
        if (right_base == SHCGEN_TY_FLOAT && SHCGEN_FPU_LEVEL() != 0) {
#else
        if (((right_node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&
             SHCGEN_FPU_LEVEL() != 0) ||
            ((right_node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&
             SHCGEN_DOUBLE_IN_REGS(g_request))) {
#endif
            // The FPU compares only by FCMP/EQ and FCMP/GT. T then holds
            // LT, GT and EQ as they are, and LE, GE and NE inverted.
            if (((op == SHCGEN_IL_LT || op == SHCGEN_IL_GT) &&
                 desc->true_label != 0) ||
                ((op == SHCGEN_IL_LE || op == SHCGEN_IL_GE) &&
                 desc->false_label != 0) ||
                (op == SHCGEN_IL_EQ && desc->true_label != 0) ||
                (op == SHCGEN_IL_NE && desc->false_label != 0)) {
                branch_op = SHC_OP_JUMPT;
            } else {
                branch_op = SHC_OP_JUMPF;
            }
            label =
                (desc->true_label != 0) ? desc->true_label : desc->false_label;
            src = new_label_operand(label);
            emit_psd_for_node((int)branch_op, (int)node->desc->cond_regs[0], 0,
                              SHC_SIZE_LONG, src, 0, 0);
            return;
        }
        // A software routine leaves R0 nonzero where its relation holds, and
        // CMP/EQ #0,R0 sets T where it doesn't. With a false_label,
        // select_arithmetic_routine gives EQ the NE routine and NE the EQ
        // routine. So EQ and NE branch to false_label on R0 nonzero, and the
        // other relations on R0 zero.
        if ((right_node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_FLOATING) {
            dst = copy_ea(&g_ea_r0);
            src = copy_ea(&g_ea_imm0);
            emit_psd_for_node(SHC_OP_CMP_EQ, -1, 0, SHC_SIZE_LONG, src, dst, 0);
            // desc holds node->desc already, but the originals load it again.
            // Without the load, VC4.1's function is 1 to 4 bytes shorter, and
            // 690 of VC6's 1096 bytes differ.
            desc = node->desc;
            if (desc->false_label != 0) {
                branch_op =
                    (unsigned short)((op == SHCGEN_IL_EQ || op == SHCGEN_IL_NE)
                                         ? SHC_OP_JUMPF
                                         : SHC_OP_JUMPT);
                src = new_label_operand(desc->false_label);
            } else {
                branch_op = SHC_OP_JUMPF;
                src = new_label_operand(desc->true_label);
            }
            emit_psd_for_node((int)branch_op, (int)node->desc->cond_regs[0], 0,
                              SHC_SIZE_LONG, src, 0, 0);
            return;
        }
        if ((reverse_zero_test == 0 && desc->true_label != 0) ||
            (reverse_zero_test == 1 && desc->false_label != 0)) {
            if (INTEGER_TRUE_ON_T(op)) {
                branch_op = SHC_OP_JUMPT;
            } else {
                branch_op = SHC_OP_JUMPF;
            }
        } else {
            if (INTEGER_TRUE_ON_T(op)) {
                branch_op = SHC_OP_JUMPF;
            } else {
                branch_op = SHC_OP_JUMPT;
            }
        }
        label = (desc->true_label != 0) ? desc->true_label : desc->false_label;
        src = new_label_operand(label);
        emit_psd_for_node((int)branch_op, (int)node->desc->cond_regs[0], 0,
                          SHC_SIZE_LONG, src, 0, 0);
        return;
    } else if (desc->usage == SHCGEN_USE_VALUE) {
        if (((left_node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&
             SHCGEN_FPU_LEVEL() != 0) ||
            ((left_node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&
             SHCGEN_DOUBLE_IN_REGS(g_request))) {
            if (((op == SHCGEN_IL_LT || op == SHCGEN_IL_GT) &&
                 (desc->true_label != 0 || desc->false_label == 0)) ||
                ((op == SHCGEN_IL_LE || op == SHCGEN_IL_GE) &&
                 desc->false_label != 0) ||
                (op == SHCGEN_IL_EQ &&
                 (desc->true_label != 0 || desc->false_label == 0)) ||
                (op == SHCGEN_IL_NE && desc->false_label != 0)) {
                t_is_value = 1;
            } else {
                t_is_value = 0;
            }
            emit_movt_result(node, (int)t_is_value, &desc->value);
            return;
        }
        if ((left_node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_FLOATING) {
            // The inverse of a software relation. It is made from T, not from
            // the R0 that holds the relation.
            if (desc->false_label != 0 && RELATIONAL_OP(op)) {
                src = copy_ea(&g_ea_r0);
                emit_psd_for_node(SHC_OP_MOVT, -1, 0, SHC_SIZE_LONG, src, 0, 0);
                src = copy_ea(&g_ea_imm1);
                dst = copy_ea(&g_ea_r0);
                emit_psd_for_node(SHC_OP_XOR, -1, 0, SHC_SIZE_LONG, src, dst,
                                  0);
            }
            return;
        }
        if (RELATIONAL_OP(op)) {
            if ((reverse_zero_test == 1 && desc->false_label != 0) ||
                (reverse_zero_test == 0 &&
                 (desc->true_label != 0 ||
                  (desc->true_label == 0 && desc->false_label == 0)))) {
                t_is_value = 1;
            } else {
                t_is_value = 0;
            }
            if (op == SHCGEN_IL_LT || op == SHCGEN_IL_LE) {
                t_is_value = (signed char)(t_is_value ^ 1);
            }
        } else {
            t_is_value = (signed char)(desc->false_label == 0);
            if (op == SHCGEN_IL_NE) {
                t_is_value = (signed char)(t_is_value ^ 1);
            }
        }
        emit_movt_result(node, (int)t_is_value, &desc->value);
    }
}
