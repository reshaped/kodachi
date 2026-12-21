// Emission of a float addition and multiplication as one FMAC.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_psd.h"
#include "shcgen_select.h"

void SHC_CDECL emit_fmac_node_code(shcgen_node *node)
{
    shcgen_node *mul_node;
    shcgen_ea *transfer[SHCGEN_OPERAND_SLOTS];
    // VC4.1 builds R26's original only with mul_right declared first, and every
    // other VC4 original only with mul_left first: in the other order, 8 bytes
    // differ.
#if SHC_VC4 && SHC_RELEASE == 5026
    shcgen_node *mul_right;
    shcgen_node *mul_left;
#else
    shcgen_node *mul_left;
    shcgen_node *mul_right;
#endif
    int addend_first;
    shcgen_node *eval_order[3];
    int i;
    int writeback_addend;
    shcgen_node *addend;
    shcgen_tmpl_header *tmpl;
    shcgen_ea *explicit_factor;

    SHCGEN_HOST_INIT(explicit_factor, 0);
    if (node->child->op == SHCGEN_IL_MUL) {
        mul_node = node->child;
        addend = SHCGEN_SECOND_CHILD(node);
        addend_first = 0;
    } else {
        addend = node->child;
        mul_node = SHCGEN_SECOND_CHILD(node);
        addend_first = 1;
    }
    mul_left = mul_node->child;
    mul_right = SHCGEN_SECOND_CHILD(mul_node);
    if ((node->desc->eval_flags & SHCGEN_HAS_SIDE_EFFECTS) != 0 &&
        addend_first != 0) {
        eval_order[0] = addend;
        eval_order[1] = mul_left;
        eval_order[2] = mul_right;
    } else {
        eval_order[0] = mul_left;
        eval_order[1] = mul_right;
        eval_order[2] = addend;
    }
    for (i = 0; (unsigned int)i < sizeof(eval_order) / sizeof(eval_order[0]);
         i++) {
#if SHC_RELEASE >= 5103
        if (i == 0) {
            SHCGEN_TAKE_BUSY_REGS(eval_order[0], node);
        } else {
            SHCGEN_TAKE_BUSY_REGS(eval_order[i], eval_order[i - 1]);
        }
#endif
        emit_node_code(eval_order[i]);
    }
    if (addend->desc->usage == SHCGEN_USE_LOCATION) {
        writeback_addend = 1;
#if SHC_RELEASE < 5031
        if ((addend->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
            load_node_address_register(addend);
        }
#endif
    } else {
        writeback_addend = 0;
    }
    SHCGEN_CLEAR_OPERANDS_FROM_3(transfer)
    for (i = 2; i >= 0; i--) {
#if SHC_RELEASE >= 5031
        // protect_fmac_operand_registers can push a location's address. From
        // R31 this loop pops each, the last evaluated first. Before R31 only
        // the addend's is popped, ahead of the loop.
        if (eval_order[i]->desc->usage == SHCGEN_USE_LOCATION &&
            (eval_order[i]->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
            load_node_address_register(eval_order[i]);
        }
#endif
        transfer[0] = SHCGEN_RESULT_EA(eval_order[i]->desc);
        transfer[1] = new_ea_operand(SHC_EA_REG, node->desc->template_regs[i],
                                     -1, 0, 0, 0);
        if (node->desc->template_move_regs[i] == -1) {
            transfer[2] = 0;
        } else {
            transfer[2] = new_ea_operand(
                SHC_EA_REG, node->desc->template_move_regs[i], -1, 0, 0, 0);
        }
        tmpl = select_transfer_template(
            0, SHCGEN_TRANSFER_LOAD, transfer[0], transfer[1], transfer[2],
            eval_order[i]->type & SHCGEN_TY_BASE_MASK,
            eval_order[i]->desc->usage, eval_order[i]);
        if (tmpl != 0) {
            emit_template_record_sequence_for_node(
                eval_order[i], tmpl->entries, transfer,
                eval_order[i]->type & SHCGEN_TY_BASE_MASK);
        }
        // FMAC names one factor's register. The other factor is in FR0, which
        // it reads without naming.
        if (eval_order[i] != addend &&
            (eval_order[i]->desc->fpref_regs & SHCGEN_FR0_MASK) == 0) {
            explicit_factor = copy_ea(transfer[1]);
        }
        free_ea(transfer[1]);
        free_ea(transfer[2]);
    }
#if SHC_RELEASE != 5010
    if ((node->desc->mode_flags & SHCGEN_SET_FPSCR_PR) != 0) {
        transfer[2] = new_ea_operand(
            SHC_EA_REG, node->desc->template_regs[SHCGEN_FMAC_FPRSET_SLOT], -1,
            0, 0, 0);
        transfer[3] = new_ea_operand(
            SHC_EA_REG, node->desc->template_regs[SHCGEN_FMAC_FPRSET_SLOT + 1],
            -1, 0, 0, 0);
        emit_psd_for_node(SHC_OP_FPRSET, -1, 0, SHCGEN_FPRSET_SINGLE,
                          transfer[2], transfer[3], node);
    }
#endif
    emit_psd_for_node(SHC_OP_FMAC, -1, 0, SHC_SIZE_LONG, explicit_factor,
                      copy_ea(&node->desc->value), node);
    if (writeback_addend != 0) {
        transfer[0] = &node->desc->value;
        transfer[1] = SHCGEN_RESULT_EA(addend->desc);
        if (node->desc->template_move_regs[SHCGEN_FMAC_STORE_SLOT] == -1) {
            transfer[2] = 0;
        } else {
            transfer[2] = new_ea_operand(
                SHC_EA_REG,
                node->desc->template_move_regs[SHCGEN_FMAC_STORE_SLOT], -1, 0,
                0, 0);
        }
        tmpl = select_transfer_template(
            0, SHCGEN_TRANSFER_STORE, transfer[0], transfer[1], transfer[2],
            addend->type & SHCGEN_TY_BASE_MASK, addend->desc->usage, addend);
        if (tmpl != 0) {
            emit_template_record_sequence_for_node(
                addend, tmpl->entries, transfer,
                addend->type & SHCGEN_TY_BASE_MASK);
        }
        free_ea(transfer[2]);
    }
}
