// The handler for ?:.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_expr.h"
#include "shcgen_frame.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"
#include "shcgen_tree.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

void SHC_CDECL prepare_conditional_node(shcgen_node *node)
{
    shcgen_node *cond;
    shcgen_node *then_node;
    shcgen_node *else_node;
    shcgen_node_desc *desc;
    shcgen_ea *dest;
    short reg;

    cond = node->child;
    then_node = (cond != 0) ? cond->next : 0;
    else_node = nth_operand(node, 3);
    desc = node->desc;
    if (desc->usage != SHCGEN_USE_DISCARD) {
        if (desc->usage == SHCGEN_USE_CONDITION) {
            then_node->desc->false_label = desc->false_label;
            then_node->desc->true_label = node->desc->true_label;
            else_node->desc->false_label = node->desc->false_label;
            else_node->desc->true_label = node->desc->true_label;
        } else if ((desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
            then_node->desc->eval_flags |= SHCGEN_PUSH_RESULT;
            else_node->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        } else if ((desc->emit_flags & SHCGEN_INDIRECT_RESULT) != 0) {
            // Each arm stores through its own copy of node's dest, and node's
            // own store comes off. Unlike an ordinary dest below, this one
            // passes on even where a scratch register holds the address.
            then_node->desc->emit_flags |= SHCGEN_INDIRECT_RESULT;
            else_node->desc->emit_flags |= SHCGEN_INDIRECT_RESULT;
            copy_ea_into(&then_node->desc->dest, &node->desc->dest);
            copy_ea_into(&else_node->desc->dest, &node->desc->dest);
            node->desc->emit_flags &= (unsigned char)~SHCGEN_INDIRECT_RESULT;
            node->desc->dest.type &= SHCGEN_EA_KEEP_HIGH_NIBBLE;
        } else if (desc->target_regs != 0) {
            reg = mask_to_register((int)(short)desc->target_regs);
            fill_ea(&then_node->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
            fill_ea(&else_node->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
            // desc holds node->desc already. VC4.1 and VC6 build the originals
            // only with it stored again. Without the store, R32's function has
            // 2165 bytes, not 2138. R04's function has 2023, not 2022.
            desc = node->desc;
            fill_ea(&desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
        } else if (desc->ftarget_regs != 0) {
            reg = float_mask_to_register((short)desc->ftarget_regs);
            fill_ea(&then_node->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
            fill_ea(&else_node->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
            fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
        } else {
            // Both arms take node's dest, unless a scratch register holds its
            // address. An arm may overwrite that register, so node then drops
            // the dest, and the arms get a register chosen here or a push.
            dest = &desc->dest;
            if ((dest->type & SHC_EA_MODE_MASK) == 0 ||
                (((dest->type & SHC_EA_MODE_MASK) == SHC_EA_INDIRECT ||
                  (dest->type & SHC_EA_MODE_MASK) == SHC_EA_DISP) &&
                 SHCGEN_IS_TEMP_REG(desc->dest.base))) {
                if ((dest->type & SHC_EA_MODE_MASK) != 0) {
                    dest->type &= SHCGEN_EA_KEEP_HIGH_NIBBLE;
                }
                if (SHCGEN_INDIRECT_DOUBLE(node)) {
                    then_node->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                    else_node->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                    node->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                    node->desc->opnd_class = SHCGEN_OPND_OTHER;
                } else {
                    if (SHCGEN_LOAD_STORE_DOUBLE(node->type)) {
                        reg = choose_float_register_pair(
                            (int)result_reg_exclusion_mask(node) >> 16,
                            (short)node->desc->fpref_regs);
                        if (reg == -1) {
                            reg = choose_float_register_pair(
                                0, (short)node->desc->fpref_regs);
                        }
                    } else if (SHCGEN_LOAD_STORE_FLOAT(node->type)) {
                        reg = choose_float_register(
                            (int)result_reg_exclusion_mask(node) >> 16,
                            (short)node->desc->fpref_regs);
                        if (reg == -1) {
                            reg = choose_float_register(
                                0, (short)node->desc->fpref_regs);
                        }
                    } else {
                        reg = choose_general_register(
                            result_reg_exclusion_mask(node),
                            (short)node->desc->pref_regs, 0);
                        if (reg == -1) {
                            reg = choose_general_register(
                                0, (short)node->desc->pref_regs, 0);
                        }
                    }
                    fill_ea(&then_node->desc->dest, SHC_EA_REG, reg, -1, 0, 0,
                            0);
                    fill_ea(&else_node->desc->dest, SHC_EA_REG, reg, -1, 0, 0,
                            0);
                    fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
                    node->desc->opnd_class = SHCGEN_OPND_TEMP;
                }
            } else {
                // dest is &node->desc->dest, but the originals take the
                // address again for the else arm. With dest in both arms, the
                // function is 2 to 14 bytes shorter in VC4.1's releases. In
                // VC6's, it is 6 bytes shorter.
                copy_ea_into(&then_node->desc->dest, dest);
                copy_ea_into(&else_node->desc->dest, &node->desc->dest);
                desc = node->desc;
                if ((desc->dest.type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
                    desc->opnd_class = SHCGEN_OPND_FIXED;
                } else {
                    desc->opnd_class = SHCGEN_OPND_OTHER;
                }
            }
        }
    }
    // cond branches to a new false label, which emit_conditional_node puts
    // before the else arm.
    cond->desc->false_label = make_new_label_number();
#if defined(SHC_SF3)
    SHCGEN_BEGIN_OPERAND(cond->desc, node->desc);
    desc = cond->desc;
    if (desc->pref_regs == 0 && desc->fpref_regs == 0 &&
        (shcgen_cond_pref_mode() & 2) == 0) {
        desc->pref_regs = node->desc->pref_regs;
        cond->desc->fpref_regs = node->desc->fpref_regs;
    }
#else
    SHCGEN_BEGIN_SIBLING_VIA(desc, cond, node);
#endif
    prepare_node(cond);
    if (SHCGEN_TRACK_PR(g_request)) {
        push_fpscr_pr_state();
    }
    // Each arm starts from the register cache and the tracked FPSCR.PR that
    // cond leaves. Each begins from node, so the else arm may reuse the then
    // arm's frame space.
    save_register_contents();
    SHCGEN_BEGIN_SIBLING_VIA(desc, then_node, node);
    prepare_node(then_node);
    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    SHCGEN_BEGIN_SIBLING_VIA(desc, else_node, node);
    if (SHCGEN_TRACK_PR(g_request)) {
        restore_fpscr_pr_state();
    }
    restore_register_contents();
    prepare_node(else_node);
    if (SHCGEN_TRACK_PR(g_request)) {
        pop_fpscr_pr_state();
        g_fpscr_pr = SHCGEN_FPSCR_PR_UNKNOWN;
    }
    drop_saved_register_contents();

    invalidate_register_contents(SHCGEN_BRANCH_CLOBBERS);
    // A struct's arms leave its address where node's result is a register,
    // dest's or the one chosen above. A chosen register then becomes the base
    // of node's value, the struct at @(0,reg), unless the result was pushed.
    if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT &&
        SHCGEN_EA_MODE_IS(&node->desc->dest, SHC_EA_REG)) {
        then_node->desc->value.type |= SHCGEN_EA_ADDRESS;
        else_node->desc->value.type |= SHCGEN_EA_ADDRESS;
    }
    if ((node->desc->value.type & SHC_EA_MODE_MASK) != 0) {
        if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT &&
            (node->desc->dest.type & SHC_EA_MODE_MASK) == 0 &&
            (node->desc->eval_flags & SHCGEN_PUSH_RESULT) == 0) {
            node->desc->value.type =
                SHCGEN_DEREF_REGISTER(node->desc->value.type);
            node->desc->opnd_class = SHCGEN_OPND_OTHER;
            then_node->desc->value.type |= SHCGEN_EA_ADDRESS;
            else_node->desc->value.type |= SHCGEN_EA_ADDRESS;
            reg = mask_to_register(ea_register_mask(&node->desc->value));
            SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
        } else if (SHCGEN_LOAD_STORE_DOUBLE(node->type)) {
            reg = float_mask_to_register(
                (int)ea_register_mask(&node->desc->value) >> 16);
            SHCGEN_TAKE_TEMP_DR(node->desc, reg);
        } else if (SHCGEN_LOAD_STORE_FLOAT(node->type)) {
            reg = float_mask_to_register(
                (int)ea_register_mask(&node->desc->value) >> 16);
            SHCGEN_TAKE_TEMP_FR(node->desc, reg);
        } else {
            reg = mask_to_register(ea_register_mask(&node->desc->value));
            SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
        }
    }
    // The jump past the else arm goes through a GPR that can't hold the true
    // arm's result.
    reg = choose_general_register((short)node->desc->busy_regs, 0, 0);
    if (reg == -1) {
        reg =
            choose_general_register(ea_register_mask(&node->desc->value), 0, 0);
    }
    node->desc->template_regs[0] = (signed char)reg;
    node->desc->temp_regs |= (unsigned short)SHCGEN_REG_BIT((signed char)reg);
}
