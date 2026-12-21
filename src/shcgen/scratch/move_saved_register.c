#include "shcgen_addr.h"
#include "shcgen_frame.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_template_plan.h"

short SHC_CDECL move_saved_value_to_new_register(shcgen_node *node,
                                                 shcgen_node *left,
                                                 shcgen_node *right,
                                                 unsigned short excluded)
{
    unsigned short value_regs;
    unsigned short left_result_regs;
    short new_reg;
    unsigned short result_excl;
    shcgen_ea *destination;
    unsigned short macro;
    unsigned short new_mask;
    unsigned short right_reused;

    new_mask = 0;
    value_regs = (unsigned short)ea_register_mask(&left->desc->value);
    left_result_regs =
        (unsigned short)ea_register_mask(SHCGEN_RESULT_EA(left->desc));
    result_excl = (unsigned short)result_reg_exclusion_mask(node);
    right_reused = right->desc->reused_regs;
    new_reg = choose_general_register(
        (int)(short)(result_excl | left_result_regs | value_regs | excluded |
                     right_reused),
        (int)(short)left->desc->pref_regs, 0);
    if (new_reg == -1) {
        new_reg = choose_general_register(
            (int)(short)((result_excl & SHCGEN_RESULT_RETRY_MASK) |
                         left_result_regs | value_regs | excluded |
                         right_reused),
            (int)(short)left->desc->pref_regs, 0);
    }
    if (new_reg != -1) {
        left->desc->saved_reg_ea = alloc_zeroed(sizeof(shcgen_ea));
        fill_ea(left->desc->saved_reg_ea, SHC_EA_REG, new_reg, -1, 0, 0, 0);
        left->desc->busy_regs |= (unsigned short)(1U << new_reg);
        g_used_gpr_mask |= left->desc->busy_regs;
        left->desc->temp_regs |= (unsigned short)(1U << new_reg);
        macro = SHCGEN_MACRO_STORE_REGISTER;
        destination = left->desc->saved_reg_ea;
        new_mask = (unsigned short)(1U << new_reg);
    } else if (right != 0 &&
               (right->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
        left->desc->saved_reg_ea = alloc_zeroed(sizeof(shcgen_ea));
        // right has pushed its value, so the copy takes a frame slot rather
        // than the stack. The slot starts no higher than right's frame_low.
        // node's frame_low then falls to left's. right isn't null here, but VC4
        // builds the originals before R04 only with this test in a ?:.
        // Omitting the null test shortens the function by 30 bytes. Using &&
        // instead of ?: shortens it by 26 bytes. VC6 builds the later ones
        // from any of the three.
        if (right != 0
                ? ((left->desc->frame_top > right->desc->frame_low) ? 1 : 0)
                : 0) {
            left->desc->frame_top = right->desc->frame_low;
        }
        allocate_temp_frame_slot(left, SHCGEN_GPR_SLOT_BYTES,
                                 left->desc->saved_reg_ea);
        if (left->desc->frame_low < node->desc->frame_low) {
            node->desc->frame_low = left->desc->frame_low;
        }
        macro = SHCGEN_MACRO_STORE_REGISTER;
        destination = left->desc->saved_reg_ea;
    } else {
        g_stmt_pushed_operand = 1;
        left->desc->emit_flags |= SHCGEN_PUSH_SAVED;
        destination = &g_ea_push;
        macro = SHCGEN_MACRO_PUSH;
    }
    // The copy runs before left's ordinary move. The register the transfer
    // works in need not avoid those of left's result, as the new register did.
    // It still avoids left's value and what right reuses.
    plan_operand_transfer(
        left->desc->saved_ea, destination, SHCGEN_SLOT_SAVED_MOVE, left, macro,
        (signed char)left->type,
        SHCGEN_GPRS_IN_BOTH(result_excl | value_regs | right_reused),
        SHCGEN_GPRS_IN_BOTH(value_regs | right_reused), left);
    invalidate_slot_registers(left, SHCGEN_SLOT_SAVED_MOVE,
                              (int)(short)right->desc->temp_regs);
    left->desc->busy_regs ^=
        (unsigned short)ea_register_mask(left->desc->saved_ea);
    return (short)new_mask;
}
