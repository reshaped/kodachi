// Move an operand to a new FR or DR, the stack or a frame slot.
#include "shcgen_addr.h"
#include "shcgen_frame.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_template_plan.h"

void SHC_CDECL move_operand_to_new_float_register(shcgen_node *node,
                                                  shcgen_node *left,
                                                  shcgen_node *right,
                                                  short which,
                                                  unsigned short excluded)
{
    unsigned int transfer_excl;
    unsigned int transfer_retry;
    shcgen_node *other;
    shcgen_node *moved;
    unsigned int result_mask;
    shcgen_node_desc *desc;
    unsigned int live_regs;
    shcgen_ea *destination;
    short new_reg;
#if !(SHC_VC4 && SHC_RELEASE < 5031)
    int reused;
#endif
    unsigned short macro;
    unsigned short result_fprs;

    result_mask = result_reg_exclusion_mask(node);
    if (which == 0) {
        moved = left;
        other = right;
        desc = other->desc;
        excluded =
            (unsigned short)(excluded | desc->ftemp_regs | desc->freused_regs);
        // The chooser's excluded holds FPRs alone. transfer_excl and
        // transfer_retry keep both banks, since a transfer can need a GPR for
        // an address. VC4.1 builds R10 and R26 only with the two banks joined
        // in live_regs, and VC6 and the later releases' VC4.1 and VC4.2 only
        // with them in reused, an int of its own.
#if SHC_VC4 && SHC_RELEASE < 5031
        live_regs = SHCGEN_BOTH_BANKS(desc->reused_regs, desc->freused_regs);
        transfer_excl = result_mask | live_regs;
        transfer_retry = live_regs;
#else
        reused = SHCGEN_BOTH_BANKS(desc->reused_regs, desc->freused_regs);
        transfer_excl = result_mask | reused;
        transfer_retry = reused;
#endif
        if (left->desc->frame_top > desc->frame_low) {
            left->desc->frame_top = desc->frame_low;
        }
    } else {
        moved = right;
        other = left;
        live_regs = ea_register_mask(SHCGEN_RESULT_EA(other->desc));
        excluded =
            (unsigned short)(excluded | (unsigned short)((int)live_regs >> 16));
        transfer_excl = result_mask | live_regs;
        transfer_retry = live_regs;
    }
    // Each arm takes result_fprs, as the originals do. With result_fprs taken
    // once above the test, VC4's function has 682 bytes, not 685. In VC6's,
    // 430 of its 676 bytes differ.
    if (SHCGEN_LOAD_STORE_DOUBLE(moved->type)) {
        result_fprs = (unsigned short)((int)result_mask >> 16);
        new_reg =
            choose_float_register_pair((int)(short)(excluded | result_fprs),
                                       (int)(short)moved->desc->fpref_regs);
        if (new_reg == -1) {
            new_reg = choose_float_register_pair(
                (int)(short)((result_fprs & SHCGEN_RESULT_RETRY_MASK) |
                             excluded),
                (int)(short)moved->desc->fpref_regs);
        }
    } else {
        result_fprs = (unsigned short)((int)result_mask >> 16);
        new_reg = choose_float_register((int)(short)(excluded | result_fprs),
                                        (int)(short)moved->desc->fpref_regs);
        if (new_reg == -1) {
            new_reg = choose_float_register(
                (int)(short)((result_fprs & SHCGEN_RESULT_RETRY_MASK) |
                             excluded),
                (int)(short)moved->desc->fpref_regs);
        }
    }
    if (new_reg != -1) {
        fill_ea(&moved->desc->dest, SHC_EA_REG, new_reg, -1, 0, 0, 0);
        // For a pair, new_reg is a DR number, and the shift sets bit 16 or
        // higher. The casts to 16 bits drop that bit, so a pair adds nothing
        // to fbusy_regs or ftemp_regs here. choose_float_register_pair has
        // already set both FRs in g_used_fpr_mask.
        moved->desc->fbusy_regs |=
            (unsigned short)(1U << (new_reg - SHC_REG_FR0));
        g_used_fpr_mask |= moved->desc->fbusy_regs;
        moved->desc->ftemp_regs |=
            (unsigned short)(1U << (new_reg - SHC_REG_FR0));
        macro = SHCGEN_MACRO_LOAD_REGISTER;
        destination = &moved->desc->dest;
    } else if ((other->desc->eval_flags & SHCGEN_PUSH_RESULT) == 0 &&
               (other->desc->emit_flags & SHCGEN_PUSH_SAVED) == 0) {
        g_stmt_pushed_operand = 1;
        moved->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        macro = SHCGEN_MACRO_PUSH;
        destination = &g_ea_push;
    } else {
        // A double gets a four-byte slot here too, though it takes eight.
        allocate_temp_frame_slot(moved, SHCGEN_GPR_SLOT_BYTES,
                                 &moved->desc->dest);
        if (moved->desc->frame_low < node->desc->frame_low) {
            node->desc->frame_low = moved->desc->frame_low;
        }
        macro = SHCGEN_MACRO_MOVE;
        destination = &moved->desc->dest;
    }
    plan_operand_transfer(
        &moved->desc->value, destination, SHCGEN_SLOT_TRANSFER, moved, macro,
        (signed char)moved->type, transfer_excl, transfer_retry, moved);
    if (which == 0) {
        invalidate_slot_registers(moved, SHCGEN_SLOT_TRANSFER,
                                  (int)(short)other->desc->temp_regs);
    }
    moved->desc->fbusy_regs ^=
        (unsigned short)((int)ea_register_mask(&moved->desc->value) >> 16);
    // For a pair the shift sets bit 16 or higher. That bit reads the sign
    // extension of SHCGEN_AVAILABLE_REGS's 16-bit word. A pair is
    // SHCGEN_OPND_TEMP exactly when FR15 holds no variable.
    if (new_reg == -1) {
        moved->desc->opnd_class = SHCGEN_OPND_OTHER;
    } else if ((SHCGEN_AVAILABLE_REGS(g_var_fpr_mask) &
                (1U << (new_reg - SHC_REG_FR0))) != 0) {
        moved->desc->opnd_class = SHCGEN_OPND_TEMP;
    } else {
        moved->desc->opnd_class = SHCGEN_OPND_FIXED;
    }
}
