#include "shcgen_addr.h"
#include "shcgen_call.h"
#include "shcgen_frame.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_template_plan.h"

short SHC_CDECL load_operand_address_into_new_register(shcgen_node *node,
                                                       shcgen_node *left,
                                                       shcgen_node *right,
                                                       unsigned short excluded)
{
    unsigned short right_temp;
    unsigned short macro;
    short new_reg;
    unsigned short new_mask;
    shcgen_ea *transfer_dst;
    unsigned short saved_value_regs;
    unsigned short result_excl;
    unsigned short value_regs;
    unsigned short right_reused;
    shcgen_ea *saved;

    new_mask = 0;
    right_temp = right != 0 ? right->desc->temp_regs : 0;
    value_regs = (unsigned short)ea_register_mask(&left->desc->value);
    saved = left->desc->saved_ea;
    if (SHCGEN_EA_MODE_OR_NONE(saved) != 0) {
        saved_value_regs =
            (unsigned short)ea_register_mask(SHCGEN_SAVED_EA(left->desc));
    } else {
        saved_value_regs = 0;
    }
    result_excl = (unsigned short)result_reg_exclusion_mask(node);
    right_reused = right != 0 ? right->desc->reused_regs : 0;
    new_reg = choose_general_register(
        (int)(short)(right_temp | excluded | right_reused | result_excl |
                     saved_value_regs),
        (int)(short)(left->desc->pref_regs | value_regs), 0);
    // The second try allows R0 to R3 of node's exclusions.
    if (new_reg == -1) {
        new_reg = choose_general_register(
            (int)(short)((result_excl & SHCGEN_RESULT_RETRY_MASK) |
                         right_reused | saved_value_regs | right_temp |
                         excluded),
            (int)(short)(left->desc->pref_regs | value_regs), 0);
    }
    // The XOR assumes busy_regs holds the old base and any index, the
    // registers of left's value. resolve_operand_register_conflicts puts them
    // there. The XOR drops them before the new base is claimed. The new base
    // can be the old one.
    left->desc->value.type |= SHCGEN_EA_ADDRESS;
    left->desc->busy_regs ^= value_regs;
    if (new_reg != -1) {
        fill_ea(&left->desc->dest, SHC_EA_REG, new_reg, -1, 0, 0, 0);
        left->desc->busy_regs |= (unsigned short)(1U << new_reg);
        g_used_gpr_mask |= left->desc->busy_regs;
        left->desc->temp_regs |= (unsigned short)(1U << new_reg);
        left->desc->mem_ea = copy_ea(&left->desc->dest);
        left->desc->mem_ea->type =
            SHCGEN_DEREF_REGISTER(left->desc->mem_ea->type);
        new_mask = (unsigned short)(1U << new_reg);
        // Each compiler builds its releases only with these two in its own
        // order.
#if SHC_VC6
        transfer_dst = &left->desc->dest;
        macro = SHCGEN_MACRO_LOAD_ADDRESS;
#else
        macro = SHCGEN_MACRO_LOAD_ADDRESS;
        transfer_dst = &left->desc->dest;
#endif
    } else if (!SHCGEN_INDIRECT_DOUBLE(left) &&
               (left->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_STRUCT &&
               (right == 0 ||
                ((right->desc->eval_flags & SHCGEN_PUSH_RESULT) == 0 &&
                 (right->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_STRUCT &&
                 call_arguments_use_stack(right) == 0))) {
        // The pointer can be pushed only if it can be popped before right is
        // consumed. Otherwise it takes a frame slot.
        g_stmt_pushed_operand = 1;
        left->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        transfer_dst = &g_ea_push;
        macro = SHCGEN_MACRO_PUSH_ADDRESS;
    } else {
        // The slot starts no higher than right's frame_low, and node's
        // frame_low then falls to left's.
        if (right != 0 && left->desc->frame_top > right->desc->frame_low) {
            left->desc->frame_top = right->desc->frame_low;
        }
        allocate_temp_frame_slot(left, SHCGEN_GPR_SLOT_BYTES,
                                 &left->desc->dest);
        if (left->desc->frame_low < node->desc->frame_low) {
            node->desc->frame_low = left->desc->frame_low;
        }
        macro = SHCGEN_MACRO_LOAD_ADDRESS;
        transfer_dst = &left->desc->dest;
    }
    plan_operand_transfer(
        &left->desc->value, transfer_dst, SHCGEN_SLOT_TRANSFER, left, macro,
        SHCGEN_TY_POINTER,
        SHCGEN_GPRS_IN_BOTH(right_reused | result_excl | saved_value_regs),
        SHCGEN_GPRS_IN_BOTH(right_reused | saved_value_regs), left);
    invalidate_slot_registers(left, SHCGEN_SLOT_TRANSFER,
                              (int)(short)right_temp);
    return (short)new_mask;
}
