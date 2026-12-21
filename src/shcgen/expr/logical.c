// The handlers for && and ||, which branch past the right operand. The comments
// of && serve both, and || says only where it differs.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_expr.h"
#include "shcgen_fold.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"

// Leave a tracked FPSCR.PR unknown where the operands leave it different. R10
// tracks none, and its descriptors have no fpscr_pr.
#if SHC_RELEASE == 5010
#define JOIN_OPERANDS_PR(left, right) ((void)0)
#else
#define JOIN_OPERANDS_PR(left, right)                                          \
    {                                                                          \
        if (SHCGEN_TRACK_PR(g_request)) {                                      \
            if (SHCGEN_PR_DIFFERS((left)->desc, (right)->desc)) {              \
                g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;                          \
            }                                                                  \
        }                                                                      \
    }
#endif

void SHC_CDECL prepare_logical_and_node(shcgen_node *node)
{
    short reg;
    shcgen_node *right;
    shcgen_node *left;
    short false_exit;

    left = node->child;
    right = (left != 0) ? left->next : 0;
    // Where node has a false label, either operand can branch straight to
    // it.
    if (node->desc->false_label != 0) {
        left->desc->false_label = node->desc->false_label;
        left->desc->true_label = node->desc->true_label;
        right->desc->false_label = node->desc->false_label;
        right->desc->true_label = node->desc->true_label;
    } else {
        // Otherwise the left operand branches on false to false_exit, a new
        // label that emit_logical_and_or_node places after the right one. So
        // does the right, unless node is a condition with a true label. The
        // right then branches to that label on true, and falls through to
        // false_exit on false.
        false_exit = make_new_label_number();
        left->desc->false_label = false_exit;
        if (node->desc->usage == SHCGEN_USE_CONDITION &&
            node->desc->true_label != 0) {
            right->desc->true_label = node->desc->true_label;
        } else {
            right->desc->false_label = false_exit;
        }
    }
    SHCGEN_BEGIN_SIBLING(left->desc, node->desc);
    prepare_node(left);
    // The right operand begins from node too. The left's value is spent on its
    // branch before the right runs, so the right may take the left's registers
    // and frame space.
    SHCGEN_BEGIN_SIBLING(right->desc, node->desc);
    prepare_node(right);
    JOIN_OPERANDS_PR(left, right);
    // The paths out of an && may leave the registers holding different values.
    // An && whose parent is an && leaves them to its parent.
    if (node->parent == 0 || node->parent->op != SHCGEN_IL_AND) {
        invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    }
    if (left->desc->opnd_class == SHCGEN_OPND_CONSTANT &&
        right->desc->opnd_class == SHCGEN_OPND_CONSTANT) {
        fold_constant_node(node);
        return;
    }
    if (node->desc->usage == SHCGEN_USE_VALUE) {
        // VC4.1 and VC4.2 build the originals of R26 to R03 only with
        // node->desc held in result. Through node->desc, R32's function has 871
        // bytes, not 852. VC4.1 builds R10's original from either. VC6 builds
        // the later ones from either.
        shcgen_node_desc *result = node->desc;
        if (SHCGEN_EA_MODE_IS(&result->dest, SHC_EA_REG)) {
            reg = result->dest.base;
            if (SHCGEN_IS_TEMP_REG(result->dest.base)) {
                result->opnd_class = SHCGEN_OPND_TEMP;
            } else {
                result->opnd_class = SHCGEN_OPND_FIXED;
            }
        } else if (node->desc->target_regs != 0) {
            reg = mask_to_register((int)(short)node->desc->target_regs);
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
        } else {
            reg = choose_general_register(result_reg_exclusion_mask(node),
                                          (short)node->desc->pref_regs, 0);
            if (reg == -1) {
                // Both operands are done with their temporaries at the join,
                // where the result is written, so the retry prefers those.
                reg = choose_general_register(
                    0, (short)(right->desc->temp_regs | left->desc->temp_regs),
                    0);
            }
            node->desc->opnd_class = SHCGEN_OPND_TEMP;
        }
        fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
        SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
        // The jump past the second write of 1 or 0 can't go through the
        // register that holds the first.
        reg = choose_general_register((short)node->desc->busy_regs, 0, 0);
        if (reg == -1) {
            reg = choose_general_register(ea_register_mask(&node->desc->value),
                                          0, 0);
        }
        node->desc->template_regs[0] = (signed char)reg;
        node->desc->temp_regs |= (unsigned short)SHCGEN_REG_BIT(reg);
    }
}

void SHC_CDECL prepare_logical_or_node(shcgen_node *node)
{
    shcgen_node *right;
    shcgen_node *left;
    short reg;

    left = node->child;
    right = (left != 0) ? left->next : 0;
    if (node->desc->true_label != 0) {
        left->desc->false_label = node->desc->false_label;
        left->desc->true_label = node->desc->true_label;
        right->desc->false_label = node->desc->false_label;
        right->desc->true_label = node->desc->true_label;
    } else {
        // VC4.1 and VC6 build the originals only with the new label in reg,
        // which later holds the result's register.
        reg = make_new_label_number();
        left->desc->true_label = reg;
        if (node->desc->usage == SHCGEN_USE_CONDITION &&
            node->desc->false_label != 0) {
            right->desc->false_label = node->desc->false_label;
        } else {
            right->desc->true_label = reg;
        }
    }
    SHCGEN_BEGIN_SIBLING(left->desc, node->desc);
    prepare_node(left);
    SHCGEN_BEGIN_SIBLING(right->desc, node->desc);
    prepare_node(right);
    JOIN_OPERANDS_PR(left, right);
    if (node->parent == 0 || node->parent->op != SHCGEN_IL_OR) {
        invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    }
    if (left->desc->opnd_class == SHCGEN_OPND_CONSTANT &&
        right->desc->opnd_class == SHCGEN_OPND_CONSTANT) {
        fold_constant_node(node);
        return;
    }
    if (node->desc->usage == SHCGEN_USE_VALUE) {
        if (SHCGEN_EA_MODE_IS(&node->desc->dest, SHC_EA_REG)) {
            reg = node->desc->dest.base;
            if (SHCGEN_IS_TEMP_REG(node->desc->dest.base)) {
                node->desc->opnd_class = SHCGEN_OPND_TEMP;
            } else {
                node->desc->opnd_class = SHCGEN_OPND_FIXED;
            }
        } else if (node->desc->target_regs != 0) {
            reg = mask_to_register((int)(short)node->desc->target_regs);
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
        } else {
            reg = choose_general_register(result_reg_exclusion_mask(node),
                                          (short)node->desc->pref_regs, 0);
            if (reg == -1) {
                reg = choose_general_register(
                    0, (short)(right->desc->temp_regs | left->desc->temp_regs),
                    0);
            }
            node->desc->opnd_class = SHCGEN_OPND_TEMP;
        }
        fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
        SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
        reg = choose_general_register((short)node->desc->busy_regs, 0, 0);
        if (reg == -1) {
            reg = choose_general_register(ea_register_mask(&node->desc->value),
                                          0, 0);
        }
        node->desc->template_regs[0] = (signed char)reg;
        node->desc->temp_regs |= (unsigned short)SHCGEN_REG_BIT(reg);
    }
}
