// The choice of the scratch registers that one operand's transfer needs.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"

void SHC_CDECL plan_operand_transfer(
    shcgen_ea *src, shcgen_ea *dst, signed char slot, shcgen_node *node,
    unsigned short macro, signed char value_type, unsigned int excluded,
    unsigned int excluded_retry, shcgen_node *account_node)
{
    unsigned char src_mode;
    signed char index;
    shcgen_tmpl_header *chosen_tmpl;
    short i;
    unsigned short last_transfer_bit;
    unsigned short last_move_bit;

    SHCGEN_HOST_INIT(chosen_tmpl, 0);
    // A MOVE from a register is planned as a store, even into a register or
    // onto the stack. Otherwise one into a register is planned as a load,
    // and one onto the stack as a push. At emission
    // select_transfer_template's AUTO tries a push first, then a register
    // destination and then a register source.
    if (macro == SHCGEN_MACRO_MOVE) {
        src_mode = (unsigned char)SHCGEN_EA_MODE(src);
        if (SHCGEN_KEPT(src_mode, SHCGEN_EA_MODE(src)) == SHC_EA_REG ||
            (dst != 0 && SHCGEN_EA_MODE(dst) == SHC_EA_REG)) {
            if (SHCGEN_KEPT(src_mode, SHCGEN_EA_MODE(src)) == SHC_EA_REG) {
                macro = SHCGEN_MACRO_STORE_REGISTER;
            } else if (SHCGEN_EA_MODE(dst) == SHC_EA_REG) {
                macro = SHCGEN_MACRO_LOAD_REGISTER;
            }
        } else if (operands_equal(dst, &g_ea_push) != 0) {
            macro = SHCGEN_MACRO_PUSH;
        }
    }
    // An address moves as a pointer. A source with SHCGEN_EA_ADDRESS stands
    // for the address itself. Such a source turns LOAD_REGISTER and MOVE into
    // LOAD_ADDRESS, and PUSH into PUSH_ADDRESS.
    if (macro == SHCGEN_MACRO_LOAD_ADDRESS ||
        macro == SHCGEN_MACRO_PUSH_ADDRESS ||
        ((macro == SHCGEN_MACRO_LOAD_REGISTER || macro == SHCGEN_MACRO_PUSH ||
          macro == SHCGEN_MACRO_MOVE) &&
         (src->type & SHCGEN_EA_ADDRESS) != 0)) {
        value_type = SHCGEN_TY_POINTER;
        if (macro == SHCGEN_MACRO_LOAD_REGISTER || macro == SHCGEN_MACRO_MOVE) {
            macro = SHCGEN_MACRO_LOAD_ADDRESS;
        } else if (macro == SHCGEN_MACRO_PUSH) {
            macro = SHCGEN_MACRO_PUSH_ADDRESS;
        }
    }
    if (macro == SHCGEN_MACRO_LOAD_REGISTER ||
        macro == SHCGEN_MACRO_STORE_REGISTER ||
        macro == SHCGEN_MACRO_STORE_POINTER ||
        macro == SHCGEN_MACRO_PUSH_ADDRESS || macro == SHCGEN_MACRO_LOAD_LONG ||
        macro == SHCGEN_MACRO_LOAD_ALIGNED ||
        macro == SHCGEN_MACRO_STORE_ALIGNED ||
        (macro == SHCGEN_MACRO_LOAD_ADDRESS &&
         SHCGEN_EA_MODE(dst) == SHC_EA_REG)) {
        if (SHCGEN_EA_MODE(dst) == SHC_EA_REG) {
            invalidate_register_contents(SHCGEN_REG_MASK32(dst->base));
        }
        // The retry runs on the status alone. A success may write -1, for a
        // move that needs no scratch register. A second failure leaves the
        // slot as it was.
        if (choose_move_entry_register(src, dst, slot, node, macro, value_type,
                                       excluded, account_node) == 0) {
            choose_move_entry_register(src, dst, slot, node, macro, value_type,
                                       excluded_retry, account_node);
        }
    } else {
        switch (macro) {
        case SHCGEN_MACRO_MOVE:
            chosen_tmpl = select_move_template(value_type, src, dst, node);
            break;
        case SHCGEN_MACRO_LOAD_ADDRESS:
            chosen_tmpl = select_load_address_template(src, dst);
            break;
        case SHCGEN_MACRO_PUSH:
            chosen_tmpl =
                select_push_template(value_type, src, node->desc->usage, node);
            break;
        default:
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_REGISTER_SPEC);
            break;
        }
        apply_template_to_node(node, chosen_tmpl, slot, src, dst, excluded,
                               account_node);
    }
    // Every slot of desc->transfer_regs and desc->transfer_move_regs counts,
    // whatever slot this transfer took. An empty slot can come before a used
    // one. Each loop clears i before its masks, as the originals do. VC4.1
    // stores them in the order written. With for (i = 0; ...) in the first, 3
    // bytes differ. VC6 builds from either.
    i = 0;
    g_avoid_reg_mask = 0;
    last_transfer_bit = 0;
    for (; i < SHCGEN_TRANSFER_REG_COUNT; i++) {
        if (node->desc->transfer_regs[i] != -1) {
            // VC4.1 builds the originals of R32 to R03 only from its arm. From
            // the other, R32's and R03's have 958 bytes for 971, and R01's 962
            // for 975.
#if SHC_VC4 && SHC_RELEASE >= 5032
            signed char base = node->desc->transfer_regs[i];

            if (base <= SHC_REG_FR15 && base >= 0) {
                g_avoid_reg_mask |= (unsigned short)SHCGEN_REG_BIT(base);
            } else {
                g_avoid_reg_mask |=
                    (unsigned short)((unsigned int)SHCGEN_DR_PAIR_BITS(base)
                                     << 16);
            }
#else
            g_avoid_reg_mask |=
                SHCGEN_TRANSFER_GPR_BIT(node->desc->transfer_regs[i]);
#endif
            last_transfer_bit =
                SHCGEN_TRANSFER_GPR_BIT(node->desc->transfer_regs[i]);
        }
    }
    i = 0;
    last_move_bit = 0;
    for (; i < SHCGEN_TRANSFER_MOVE_COUNT; i++) {
        index = node->desc->transfer_move_regs[i];
        if (index != -1) {
            g_avoid_reg_mask |= (unsigned short)SHCGEN_UNSIGNED_REG_BIT(index);
            // The slot is read again, as in the originals. With index, the
            // function is 14 bytes shorter in VC4.1's releases. In VC6's, it is
            // 1 byte shorter.
            last_move_bit = (unsigned short)SHCGEN_UNSIGNED_REG_BIT(
                node->desc->transfer_move_regs[i]);
        }
    }
    g_avoid_reg_mask |= (unsigned short)ea_register_mask(src);
    g_avoid_reg_mask |= (unsigned short)ea_register_mask(dst);
    g_avoid_reg_mask &= SHCGEN_SCRATCH_GPR_MASK;
    // Avoiding all of R0..R3 would rank them all alike. The mask then holds
    // src's and dst's GPR bits, R0..R3 or not, and at most one more. That bit
    // is the last used transfer_move_regs slot's, or if that is 0, the last
    // used transfer_regs slot's. An FR's bit is 0 in the unsigned short.
    if (g_avoid_reg_mask == SHCGEN_SCRATCH_GPR_MASK) {
        g_avoid_reg_mask = (unsigned short)ea_register_mask(src);
        g_avoid_reg_mask |= (unsigned short)ea_register_mask(dst);
        g_avoid_reg_mask |= (last_move_bit != 0) ? (short)last_move_bit
                                                 : (short)last_transfer_bit;
    }
}
