// Move an operand to a new GPR, the stack or a frame slot.
#include "shcgen_addr.h"
#include "shcgen_frame.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_template_plan.h"

void SHC_CDECL move_operand_to_new_general_register(shcgen_node *node,
                                                    shcgen_node *left,
                                                    shcgen_node *right,
                                                    int which,
                                                    unsigned short excluded)
{
    short new_reg;
    shcgen_node *other;
    shcgen_node_desc *desc;
#if SHC_VC6
    unsigned short operand_regs;
#endif
    unsigned short result_excl;
    unsigned short live_regs;
    unsigned short transfer_excl;
    shcgen_ea *destination;
    shcgen_node *moved;
    unsigned short macro;
#if SHC_VC4
    int low;
#endif

    // The tests read which as a short, as the originals do. With which itself,
    // VC4's function is 2 bytes shorter. In VC6's, 17 of its 655 bytes
    // differ.
    result_excl = (unsigned short)result_reg_exclusion_mask(node);
    // left's new register must avoid every register right uses, temporary or
    // reused. The register the transfer works in may be one of right's
    // temporaries, but not one whose value right reuses.
    if ((short)which == 0) {
        moved = left;
        other = right;
        desc = other->desc;
        excluded =
            (unsigned short)(excluded | (desc->temp_regs | desc->reused_regs));
        transfer_excl = (unsigned short)(result_excl | desc->reused_regs);
        live_regs = desc->reused_regs;
        // desc is other->desc, but this test reads other->desc again. VC4.0
        // builds R01's original only so. VC4.1 builds R10's only so. With desc,
        // 24 of R01's 670 bytes differ. In R10's, 32 bytes differ. No count of
        // names above the function makes either match.
        if (left->desc->frame_top > other->desc->frame_low) {
            left->desc->frame_top = other->desc->frame_low;
        }
    } else {
        // right's new register avoids left's result and saved value.
        moved = right;
        other = left;
        // VC6 builds R04 and later only with the registers gathered in a local
        // of their own, and VC4 the earlier releases only in live_regs.
#if SHC_VC6
        desc = other->desc;
        operand_regs = (unsigned short)ea_register_mask(SHCGEN_RESULT_EA(desc));
        operand_regs |= (SHCGEN_EA_MODE_OR_NONE(other->desc->saved_ea) != 0
                             ? ea_register_mask(SHCGEN_SAVED_EA(other->desc))
                             : 0);
        excluded = (unsigned short)(excluded | operand_regs);
        transfer_excl = (unsigned short)(operand_regs | result_excl);
        live_regs = operand_regs;
#else
        live_regs =
            (unsigned short)ea_register_mask(SHCGEN_RESULT_EA(other->desc));
        desc = other->desc;
        if (SHCGEN_EA_MODE_OR_NONE(desc->saved_ea) != 0) {
            live_regs |=
                (unsigned short)ea_register_mask(SHCGEN_SAVED_EA(desc));
        }
        transfer_excl = (unsigned short)(live_regs | result_excl);
        excluded = (unsigned short)(excluded | live_regs);
#endif
    }
    new_reg = choose_general_register((int)(short)(excluded | result_excl),
                                      (int)(short)moved->desc->pref_regs, 0);
    if (new_reg == -1) {
        new_reg = choose_general_register(
            (int)(short)((result_excl & SHCGEN_RESULT_RETRY_MASK) | excluded),
            (int)(short)moved->desc->pref_regs, 0);
    }
    if (new_reg != -1) {
        fill_ea(&moved->desc->dest, SHC_EA_REG, new_reg, -1, 0, 0, 0);
        moved->desc->busy_regs |= (unsigned short)(1U << new_reg);
        g_used_gpr_mask |= moved->desc->busy_regs;
        moved->desc->temp_regs |= (unsigned short)(1U << new_reg);
        macro = SHCGEN_MACRO_LOAD_REGISTER;
        destination = &moved->desc->dest;
    } else if ((other->desc->eval_flags & SHCGEN_PUSH_RESULT) == 0 &&
               (other->desc->emit_flags & SHCGEN_PUSH_SAVED) == 0) {
        g_stmt_pushed_operand = 1;
        moved->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        macro = SHCGEN_MACRO_PUSH;
        destination = &g_ea_push;
    } else {
        allocate_temp_frame_slot(moved, SHCGEN_GPR_SLOT_BYTES,
                                 &moved->desc->dest);
#if SHC_VC4
        // VC4.1 builds R10's and R26's originals only with this in a local.
        // Otherwise the descriptors trade registers. VC6 builds those of R04
        // and later only without it.
        low = moved->desc->frame_low;
        if (low < node->desc->frame_low) {
            node->desc->frame_low = low;
        }
#else
        if (moved->desc->frame_low < node->desc->frame_low) {
            node->desc->frame_low = moved->desc->frame_low;
        }
#endif
        macro = SHCGEN_MACRO_MOVE;
        destination = &moved->desc->dest;
    }
    plan_operand_transfer(
        &moved->desc->value, destination, SHCGEN_SLOT_TRANSFER, moved, macro,
        (signed char)moved->type, SHCGEN_GPRS_IN_BOTH(transfer_excl),
        SHCGEN_GPRS_IN_BOTH(live_regs), moved);
    if ((short)which == 0) {
        invalidate_slot_registers(moved, SHCGEN_SLOT_TRANSFER,
                                  (int)(short)other->desc->temp_regs);
    }
    moved->desc->busy_regs ^=
        (unsigned short)ea_register_mask(&moved->desc->value);
    if (new_reg == -1) {
        moved->desc->opnd_class = SHCGEN_OPND_OTHER;
    } else if (((1U << new_reg) & (unsigned int)(int)SHCGEN_AVAILABLE_REGS(
                                      g_var_gpr_mask)) != 0) {
        moved->desc->opnd_class = SHCGEN_OPND_TEMP;
    } else {
        moved->desc->opnd_class = SHCGEN_OPND_FIXED;
    }
}
