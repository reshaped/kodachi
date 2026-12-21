#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_r0.h"
#include "shcgen_reg_choice.h"
#include "shcgen_template_plan.h"

void SHC_CDECL move_r0_candidate_into_r0(shcgen_node *node, shcgen_node *left,
                                         shcgen_node *right)
{
    int shape;
    shcgen_node *var_node;
    unsigned char grand_op;

    shape = classify_indexed_address_operands(left, right);
    if (shape == SHCGEN_INDEX_NONE) {
        return;
    }
    grand_op = node->parent->parent->op;

    // Where an assignment, compound or not, may write R0, R0 can't hold the
    // index of its left operand. The first test leaves out SHCGEN_IL_PRI to
    // SHCGEN_IL_POD, the increments and decrements. The second test of that
    // range can then never pass, but the originals make both. VC6 builds R04
    // and later only with the first test reading the grandparent's op again.
    // With grand_op, 599 of the function's 683 bytes differ.
    if (!((signed char)node->parent->parent->op >= SHCGEN_IL_PRI &&
          (signed char)node->parent->parent->op <= SHCGEN_IL_POD) &&
        (((signed char)grand_op >= SHCGEN_IL_PRI &&
          (signed char)grand_op <= SHCGEN_IL_POD) ||
         ((signed char)grand_op >= SHCGEN_IL_A_ADD &&
          (signed char)grand_op <= SHCGEN_IL_ASSIGN))) {
        if ((node->parent->parent->desc->selection_flags &
             SHCGEN_MAY_CLOBBER_R0) != 0 &&
            node->parent == node->parent->parent->child) {
            return;
        }
    }

    // right wins when both IDs are g_r0_candidate. It loads into R0 unless it
    // is there already or left claims R0 as a temporary. Either way
    // g_r0_index_handled keeps fold_address_add_sub from adding R0 to the sum's
    // busy and temporary registers.
    if (right->symx == g_r0_candidate->symx &&
        SHCGEN_ABS_INDEX((int)right->lreg) == (int)g_r0_candidate->lreg &&
        (left->desc->value.type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
        if (((right->desc->value.type & SHC_EA_MODE_MASK) != SHC_EA_REG ||
             right->desc->value.base != SHC_REG_R0) &&
            (left->desc->temp_regs & SHCGEN_R0_MASK) == 0) {
            fill_ea(&right->desc->dest, SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
            plan_operand_transfer(
                &right->desc->value, &right->desc->dest, SHCGEN_SLOT_TRANSFER,
                right, SHCGEN_MACRO_LOAD_REGISTER,
                (int)(signed char)right->type,
                ea_register_mask(&left->desc->value) |
                    SHCGEN_GPRS_IN_BOTH(node->desc->busy_regs),
                ea_register_mask(&left->desc->value), right);
            record_variable_in_register(right, SHC_REG_R0);
            right->desc->busy_regs |= SHCGEN_R0_MASK;
            g_used_gpr_mask |= right->desc->busy_regs;
            right->desc->temp_regs |= SHCGEN_R0_MASK;
        }
        g_r0_index_handled = 1;
        return;
    }

    var_node = (shape == SHCGEN_INDEX_DIRECT) ? left : left->child;
    if (var_node->symx == g_r0_candidate->symx &&
        SHCGEN_ABS_INDEX((int)var_node->lreg) == (int)g_r0_candidate->lreg &&
        (right->desc->value.type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
        // For (i = n) + p the sum uses i. The assignment takes i's location
        // before the load is weighed. A cast keeps the value it computed.
        if (left->op == SHCGEN_IL_ASSIGN &&
            operands_equal(&left->desc->value, &var_node->desc->value) == 0) {
            copy_ea_into(&left->desc->value, &var_node->desc->value);
        }
        if (((left->desc->value.type & SHC_EA_MODE_MASK) != SHC_EA_REG ||
             left->desc->value.base != SHC_REG_R0) &&
            (right->desc->temp_regs & SHCGEN_R0_MASK) == 0) {
            fill_ea(&left->desc->dest, SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
            plan_operand_transfer(
                &left->desc->value, &left->desc->dest, SHCGEN_SLOT_TRANSFER,
                left, SHCGEN_MACRO_LOAD_REGISTER, (int)(signed char)left->type,
                ea_register_mask(&right->desc->value) |
                    SHCGEN_GPRS_IN_BOTH(node->desc->busy_regs),
                ea_register_mask(&right->desc->value), left);
            // record_variable_in_register marks var_node and its parent. A
            // cast or assignment around var_node is that parent, so the sum
            // takes var_node's cached_regs here.
            record_variable_in_register(var_node, SHC_REG_R0);
            node->desc->cached_regs |= var_node->desc->cached_regs;
            left->desc->busy_regs |= SHCGEN_R0_MASK;
            g_used_gpr_mask |= left->desc->busy_regs;
            left->desc->temp_regs |= SHCGEN_R0_MASK;
        }
        g_r0_index_handled = 1;
    }
}
