// The moves of a node's results, after its own code.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"

void SHC_CDECL move_node_result_to_destination(shcgen_node *node)
{
    // VC4.0 builds R28 only with the locals in the first order, and VC4.1 the
    // other releases only in the second. From the other, 14 of R28's 1063 bytes
    // differ, and R03 has 1067 for 1068.
#if SHC_VC4 && SHC_RELEASE == 5028
    shcgen_ea *value;
    shcgen_node_desc *desc;
    shcgen_ea *opnds[SHCGEN_OPERAND_SLOTS];
    shcgen_tmpl_header *tmpl;
    shcgen_ea *dest;
    short push_group;
    shcgen_node_desc *saved_desc;
    unsigned short *targets;
    unsigned char flags;
    int force_value;
    signed char usage;
    unsigned char type;
#else
    shcgen_ea *opnds[SHCGEN_OPERAND_SLOTS];
    shcgen_node_desc *saved_desc;
    shcgen_ea *value;
    int force_value;
    unsigned char type;
    signed char usage;
    shcgen_tmpl_header *tmpl;
    short push_group;
    shcgen_node_desc *desc;
    unsigned char flags;
    unsigned short *targets;
    shcgen_ea *dest;
#endif

    type = node->type;
    saved_desc = node->desc;
    usage = saved_desc->usage;
    // move_saved_value_to_new_register gave a saved operand one home: the
    // stack, with SHCGEN_PUSH_SAVED, or saved_reg_ea, a register or a frame
    // slot.
    if ((saved_desc->emit_flags & SHCGEN_PUSH_SAVED) != 0) {
        if (SHCGEN_EA_MODE_OR_NONE(saved_desc->saved_ea) != 0) {
            opnds[1] = new_ea_operand(SHC_EA_PREDEC, SHC_REG_SP, -1, 0, 0, 0);
            opnds[0] = node->desc->saved_ea;
            opnds[2] = 0;
            tmpl = select_transfer_template(0, SHCGEN_TRANSFER_AUTO, opnds[0],
                                            opnds[1], 0, (int)(signed char)type,
                                            (int)usage, node);
            if (tmpl != 0) {
                SHCGEN_CLEAR_OPERANDS_FROM_3(opnds)
                emit_template_record_sequence_for_node(
                    node, tmpl->entries, opnds, (int)(signed char)type);
            }
            free_ea(opnds[1]);
        }
    } else if (SHCGEN_EA_MODE_OR_NONE(saved_desc->saved_ea) != 0 &&
               SHCGEN_EA_MODE_OR_NONE(saved_desc->saved_reg_ea) != 0) {
        opnds[0] = saved_desc->saved_ea;
        opnds[1] = saved_desc->saved_reg_ea;
        load_slot_register_operands(SHCGEN_REGS_SAVED_MOVE, node, opnds);
        tmpl = select_transfer_template(
            0, SHCGEN_TRANSFER_AUTO, opnds[0], opnds[1], opnds[2],
            (int)(signed char)type, (int)usage, node);
        if (tmpl != 0) {
            emit_template_record_sequence_for_node(node, tmpl->entries, opnds,
                                                   (int)(signed char)type);
        }
        free_slot_register_operands(SHCGEN_REGS_SAVED_MOVE, opnds);
    }
    desc = node->desc;
    flags = desc->eval_flags;
    if ((flags & SHCGEN_PUSH_RESULT) == 0 &&
        (flags & SHCGEN_FORCE_VALUE_PUSH) == 0) {
        value = &desc->value;
        if ((value->type & SHC_EA_MODE_MASK) != 0 &&
            ((dest = &desc->dest)->type & SHC_EA_MODE_MASK) != 0) {
            opnds[0] = value;
            opnds[1] = dest;
            // prepare_dereference_node sets SHCGEN_MOVE_AS_PARENT_TYPE on the
            // address of an indexed read. The move to dest then loads the
            // dereferenced value itself, at the parent's type. An array moves
            // as its address, a pointer, except under an assignment of an
            // array.
            if ((node->desc->emit_flags & SHCGEN_MOVE_AS_PARENT_TYPE) != 0) {
                node->type = node->parent->type;
            } else if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY &&
                       (node->parent->op != SHCGEN_IL_ASSIGN ||
                        (node->parent->type & SHCGEN_TY_KIND_MASK) !=
                            SHCGEN_TY_ARRAY)) {
                node->type = SHCGEN_TY_POINTER;
            }
            load_slot_register_operands(SHCGEN_REGS_TRANSFER, node, opnds);
            tmpl = select_transfer_template(
                0, SHCGEN_TRANSFER_AUTO, opnds[0], opnds[1], opnds[2],
                (int)(signed char)node->type, (int)usage, node);
            if (tmpl != 0) {
                emit_template_record_sequence_for_node(
                    node, tmpl->entries, opnds, (int)(signed char)node->type);
            }
            node->type = type;
            free_slot_register_operands(SHCGEN_REGS_TRANSFER, opnds);
            return;
        }
        // targets only names &desc->target_regs. VC4 builds the originals
        // before R04 only with it. With desc->target_regs read directly, the
        // function is 1 or 2 bytes shorter. VC6 builds the later ones from
        // either.
        if ((value->type & SHC_EA_MODE_MASK) != 0 &&
            (*(targets = &desc->target_regs) != 0 || desc->ftarget_regs != 0)) {
            opnds[0] = value;
            // ftarget_regs wins over target_regs, which must hold one bit, or
            // single_bit_position gives -1.
            if (desc->ftarget_regs != 0) {
                opnds[1] = new_ea_operand(
                    SHC_EA_REG,
                    (int)float_mask_to_register((int)(short)desc->ftarget_regs),
                    -1, 0, 0, 0);
            } else {
                opnds[1] = new_ea_operand(
                    SHC_EA_REG,
                    (int)single_bit_position((int)(unsigned short)*targets), -1,
                    0, 0, 0);
            }
            load_slot_register_operands(SHCGEN_REGS_TRANSFER, node, opnds);
            tmpl = select_transfer_template(
                0, SHCGEN_TRANSFER_AUTO, opnds[0], opnds[1], opnds[2],
                (int)(signed char)type, (int)usage, node);
            if (tmpl != 0) {
                emit_template_record_sequence_for_node(
                    node, tmpl->entries, opnds, (int)(signed char)type);
            }
            free_ea(opnds[1]);
            free_slot_register_operands(SHCGEN_REGS_TRANSFER, opnds);
            return;
        }
    } else {
        if ((node->desc->value.type & SHC_EA_MODE_MASK) != 0) {
            opnds[1] = new_ea_operand(SHC_EA_PREDEC, SHC_REG_SP, -1, 0, 0, 0);
            opnds[0] = &node->desc->value;
            // SHCGEN_FORCE_VALUE_PUSH wins over SHCGEN_PUSH_RESULT. Where value
            // has SHCGEN_EA_ADDRESS, a forced push takes the old value there,
            // and an unforced one the address.
            if ((node->desc->eval_flags & SHCGEN_FORCE_VALUE_PUSH) != 0) {
                push_group = SHCGEN_REGS_FORCED_PUSH;
                force_value = 1;
            } else {
                push_group = SHCGEN_REGS_TRANSFER;
                force_value = 0;
            }
            load_slot_register_operands((int)push_group, node, opnds);
            tmpl = select_transfer_template(
                force_value, SHCGEN_TRANSFER_PUSH, opnds[0], opnds[1], opnds[2],
                (int)(signed char)type, (int)usage, node);
            if (tmpl != 0) {
                emit_template_record_sequence_for_node(
                    node, tmpl->entries, opnds, (int)(signed char)type);
            }
            free_ea(opnds[1]);
            free_slot_register_operands((int)push_group, opnds);
        }
        dest = &node->desc->dest;
        // The store that updates the object still needs value's address after
        // a forced push.
        if ((dest->type & SHC_EA_MODE_MASK) != 0 &&
            (node->desc->eval_flags & SHCGEN_FORCE_VALUE_PUSH) != 0) {
            opnds[0] = &node->desc->value;
            opnds[1] = dest;
            load_slot_register_operands(SHCGEN_REGS_TRANSFER, node, opnds);
            tmpl = select_transfer_template(
                1, SHCGEN_TRANSFER_LOAD_ADDRESS, opnds[0], opnds[1], opnds[2],
                (int)(signed char)type, (int)usage, node);
            if (tmpl != 0) {
                emit_template_record_sequence_for_node(
                    node, tmpl->entries, opnds, (int)(signed char)type);
            }
            free_slot_register_operands(SHCGEN_REGS_TRANSFER, opnds);
        }
    }
}
