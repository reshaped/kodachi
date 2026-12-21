// Emission of the operators that branch: &&, ||, ?:, comma and !.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_psd.h"
#include "shcgen_tree.h"

// VC4.1 builds R03's original only with node copied from the parameter.
// Without the copy the function is a byte short. Every other release builds
// from either.
#if SHC_VC4 && SHC_RELEASE == 5103
void SHC_CDECL emit_logical_and_or_node(shcgen_node *expr)
#else
void SHC_CDECL emit_logical_and_or_node(shcgen_node *node)
#endif
{
    shcgen_node *left_node;
    shcgen_node *right_node;
    const shcgen_ea *fallthrough_value;
    const shcgen_ea *branch_value;
    const shcgen_ea *swap;
    shcgen_ea *src;
    shcgen_ea *dst;
    short branch_label;
    short opposite_label;
    int join_label;
#if SHC_VC4 && SHC_RELEASE == 5103
    shcgen_node *node = expr;
#endif

    left_node = node->child;
    right_node = (left_node != 0) ? left_node->next : 0;
    SHCGEN_EMIT_CHILD(node, left_node);
    SHCGEN_EMIT_CHILD(node, right_node);
    if ((node->desc->emit_flags & SHCGEN_SKIP_TEMPLATE) != 0) {
        return;
    }
    if (node->op == SHCGEN_IL_OR) {
        branch_label = left_node->desc->true_label;
        opposite_label = right_node->desc->false_label;
        fallthrough_value = &g_ea_imm0;
        branch_value = &g_ea_imm1;
    } else {
        branch_label = left_node->desc->false_label;
        opposite_label = right_node->desc->true_label;
        fallthrough_value = &g_ea_imm1;
        branch_value = &g_ea_imm0;
    }
    // Only a ! above gives a value a false_label, since
    // prepare_logical_not_node passes its own true_label down. Swapping the two
    // values makes the result the !'s.
    if (node->desc->false_label != 0) {
        swap = fallthrough_value;
        fallthrough_value = branch_value;
        branch_value = swap;
    }
    if (node->desc->usage == SHCGEN_USE_CONDITION) {
        // A right child that branches the other way leaves the left child's
        // branch to skip it to here. Otherwise both children branch to a label
        // that node's parent places.
        if (opposite_label != 0) {
            fill_label_record(&g_psd_scratch, SHC_OP_LABEL, branch_label,
                              (short)g_sptravel);
            emit_psd_record(&g_psd_scratch, 0);
        }
    } else if (node->desc->usage == SHCGEN_USE_VALUE) {
        // The jump comes between the two writes, so its scratch register,
        // template_regs[0], is never desc->value's.
        src = copy_ea(fallthrough_value);
        dst = copy_ea(&node->desc->value);
        emit_psd_for_node(SHC_OP_MOVI, -1, 0, (int)psd_size_code_of_node(node),
                          src, dst, 0);
        join_label = make_new_label_number();
        src = new_label_operand(join_label);
        emit_psd_for_node(SHC_OP_JUMP, (int)node->desc->template_regs[0], 0,
                          SHC_SIZE_LONG, src, 0, 0);
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, branch_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
        src = copy_ea(branch_value);
        dst = copy_ea(&node->desc->value);
        emit_psd_for_node(SHC_OP_MOVI, -1, 0, (int)psd_size_code_of_node(node),
                          src, dst, 0);
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, join_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
    } else if (node->op != node->parent->op) {
        // In a discarded chain of one operator, each right child shares its
        // parent's label, and the outermost node places it.
        fill_label_record(&g_psd_scratch, SHC_OP_LABEL, branch_label,
                          (short)g_sptravel);
        emit_psd_record(&g_psd_scratch, 0);
    }
}

void SHC_CDECL emit_conditional_node(shcgen_node *node)
{
    shcgen_node *condition;
    shcgen_node *then_arm;
    shcgen_ea *join_operand;
    int branch_depth;
    unsigned int branch_peak;
    unsigned int then_peak;
    short join_label;

    condition = node->child;
    then_arm = SHCGEN_SECOND_CHILD(node);
    SHCGEN_EMIT_CHILD(node, condition);
    branch_depth = g_sptravel;
    branch_peak = g_max_sptravel;

    SHCGEN_EMIT_CHILD(node, then_arm);
    join_label = make_new_label_number();
    join_operand = new_label_operand((int)join_label);
    emit_psd_for_node(SHC_OP_JUMP, (int)node->desc->template_regs[0], 0,
                      SHC_SIZE_LONG, join_operand, 0, 0);
    then_peak = g_max_sptravel;

    g_sptravel = branch_depth;
    g_max_sptravel = branch_peak;
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL,
                      (int)condition->desc->false_label,
                      (int)(short)branch_depth);
    emit_psd_record(&g_psd_scratch, 0);
    SHCGEN_EMIT_CHILD(node, nth_operand(node, 3));

    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, (int)join_label,
                      (int)(short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    if (then_peak > g_max_sptravel) {
        g_max_sptravel = then_peak;
    }
}

void SHC_CDECL emit_comma_node(shcgen_node *node)
{
    SHCGEN_EMIT_CHILD(node, node->child);
    SHCGEN_EMIT_CHILD(node, SHCGEN_SECOND_CHILD(node));
}

void SHC_CDECL emit_logical_not_node(shcgen_node *node)
{
    shcgen_node *child;
    shcgen_ea *src;
    shcgen_ea *dst;

    child = node->child;
    if ((node->desc->emit_flags & SHCGEN_SKIP_TEMPLATE) != 0 &&
        (node->desc->emit_flags & SHCGEN_FORCE_OPERANDS) != 0) {
        SHCGEN_EMIT_CHILD(node, child);
        return;
    }
    emit_node_operands_and_template(node);
    if (node->desc->false_label != 0 &&
        (child->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&
        !SHCGEN_DOUBLE_IN_REGS(g_request)) {
        // The template of a double without double registers calls a routine,
        // which leaves the value in R0. It has no MOVT to read
        // desc->false_label as the other templates do, so XOR #1 inverts R0.
        src = copy_ea(&g_ea_imm1);
        dst = copy_ea(&g_ea_r0);
        emit_psd_for_node(SHC_OP_XOR, -1, 0, SHC_SIZE_LONG, src, dst, 0);
    }
}
