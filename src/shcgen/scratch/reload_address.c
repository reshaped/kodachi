#include "shcgen_addr.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_template_plan.h"

void SHC_CDECL reload_operand_address_into_register(shcgen_node *node,
                                                    shcgen_node *left,
                                                    shcgen_node *right,
                                                    short excluded)
{
    short pref_regs;
    short new_reg;
    short right_regs;
    short saved_value_regs;
    short result_excl;
    shcgen_ea *operand;

    if (SHCGEN_EA_MODE_OR_NONE(left->desc->saved_ea) != 0) {
        saved_value_regs = (short)ea_register_mask(SHCGEN_SAVED_EA(left->desc));
    } else {
        saved_value_regs = 0;
    }
    result_excl = (short)result_reg_exclusion_mask(node);
    if (left->op == SHCGEN_IL_B_QUALIFY) {
        pref_regs = left->child->desc->pref_regs;
    } else {
        pref_regs = left->desc->pref_regs;
    }
    // The reload must keep off right's registers while node still reads
    // them. An assignment reads right->desc->value, the value it stores.
    // Any other operator reads right where SHCGEN_RESULT_EA finds it.
    if (node->op == SHCGEN_IL_ASSIGN) {
        right_regs =
            right != 0 ? (short)ea_register_mask(&right->desc->value) : 0;
    } else {
        right_regs =
            right != 0 ? (short)ea_register_mask(SHCGEN_RESULT_EA(right->desc))
                       : 0;
    }
    new_reg = choose_general_register(
        (int)(short)(excluded | result_excl | saved_value_regs | right_regs),
        (int)(short)pref_regs, 0);
    // The second try gives up all of result_excl. The moves' second tries
    // give up only its R0 to R3.
    if (new_reg == -1) {
        new_reg = choose_general_register(
            (int)(short)(excluded | saved_value_regs | right_regs),
            (int)(short)pref_regs, 0);
        if (new_reg == -1) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_REGISTER_SPEC);
        }
    }

    left->desc->busy_regs |= (unsigned short)(1U << new_reg);
    g_used_gpr_mask |= left->desc->busy_regs;
    left->desc->temp_regs |= (unsigned short)(1U << new_reg);
    left->desc->addr_reg_ea = alloc_zeroed(sizeof(shcgen_ea));
    fill_ea(left->desc->addr_reg_ea, SHC_EA_REG, new_reg, -1, 0, 0, 0);
    // The pointer comes back off the stack if the load pushed it. If not, it
    // comes from its frame slot in dest. Neither is cleared: SHCGEN_RESULT_EA
    // reads mem_ea, set below, ahead of both.
    operand = (left->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0
                  ? &g_ea_pop
                  : &left->desc->dest;
    plan_operand_transfer(
        operand, left->desc->addr_reg_ea, SHCGEN_SLOT_ADDRESS, left,
        SHCGEN_MACRO_LOAD_REGISTER, SHCGEN_TY_POINTER,
        SHCGEN_GPRS_IN_BOTH(result_excl | saved_value_regs | right_regs),
        SHCGEN_GPRS_IN_BOTH(saved_value_regs | right_regs), left);
    left->desc->mem_ea = copy_ea(left->desc->addr_reg_ea);
    left->desc->mem_ea->type = SHCGEN_DEREF_REGISTER(left->desc->mem_ea->type);
}
