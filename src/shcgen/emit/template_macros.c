// The template macros that a short run of instructions expands, the operands
// that macros share, and the register operands of a node's slot groups.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"
#include "shcgen_tree.h"

unsigned char SHC_CDECL psd_size_code_of_node(shcgen_node *node)
{
    switch (node_value_size(node)) {
    case 1:
        return SHC_SIZE_BYTE;
    case 2:
        return SHC_SIZE_WORD;
    default:
        return SHC_SIZE_LONG;
    }
}

int SHC_CDECL collect_macro_operand_list(shcgen_node *node,
                                         shcgen_tmpl_entry *entries,
                                         shcgen_ea **out, shcgen_ea **operands)
{
    unsigned int output_count;
    int entry_count;

    output_count = 0;
    entry_count = 0;
    while (output_count < 1U && entries->op == SHCGEN_MACRO_CONTINUATION) {
        if (entries->opnd[0] != SHCGEN_EMPTY_OPERAND) {
            out[output_count++] =
                make_template_operand(node, entries->opnd[0], operands);
        }
        if (entries->opnd[1] != SHCGEN_EMPTY_OPERAND) {
            out[output_count++] =
                make_template_operand(node, entries->opnd[1], operands);
        }
        entries++;
        entry_count++;
    }
    return entry_count;
}

int SHC_CDECL emit_single_bit_field_store(shcgen_node *node,
                                          shcgen_tmpl_entry *entry,
                                          shcgen_ea *value,
                                          shcgen_ea **operands)
{
    shcgen_ea *scratch[2];
    int entries_used;
    shcgen_ea *target;
    shcgen_ea *mask;

    entries_used = 0;
    if (entry->op == SHCGEN_MACRO_STORE_BIT_BYTE) {
        target = make_template_operand(node, entry->opnd[1], operands);
        if ((value->disp & 1) != 0) {
            mask = make_template_operand(node, SHCGEN_OPERAND_BIT_SET_BYTE,
                                         operands);
            emit_psd_for_node(SHC_OP_OR, -1, 0, SHC_SIZE_LONG, mask, target,
                              node);
        } else {
            mask = make_template_operand(node, SHCGEN_OPERAND_BIT_CLEAR_BYTE,
                                         operands);
            emit_psd_for_node(SHC_OP_AND, -1, 0, SHC_SIZE_LONG, mask, target,
                              node);
        }
    } else if (entry->op == SHCGEN_MACRO_STORE_BIT_WORD) {
        entries_used =
            collect_macro_operand_list(node, entry + 1, scratch, operands);
        if ((value->disp & 1) != 0) {
            mask = make_template_operand(node, SHCGEN_OPERAND_BIT_SET_WORD,
                                         operands);
            emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, mask,
                              copy_ea(scratch[0]), node);
            target = make_template_operand(node, entry->opnd[1], operands);
            emit_psd_for_node(SHC_OP_OR, -1, 0, SHC_SIZE_LONG,
                              copy_ea(scratch[0]), target, node);
        } else {
            mask = make_template_operand(node, SHCGEN_OPERAND_BIT_CLEAR_WORD,
                                         operands);
            emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, mask,
                              copy_ea(scratch[0]), node);
            target = make_template_operand(node, entry->opnd[1], operands);
            emit_psd_for_node(SHC_OP_AND, -1, 0, SHC_SIZE_LONG,
                              copy_ea(scratch[0]), target, node);
        }
        free_macro_operand_list(scratch);
    } else {
        entries_used =
            collect_macro_operand_list(node, entry + 1, scratch, operands);
        if ((value->disp & 1) != 0) {
            mask = make_template_operand(node, SHCGEN_OPERAND_BIT_SET_LONG,
                                         operands);
            emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, mask,
                              copy_ea(scratch[0]), node);
            target = make_template_operand(node, entry->opnd[1], operands);
            emit_psd_for_node(SHC_OP_OR, -1, 0, SHC_SIZE_LONG,
                              copy_ea(scratch[0]), target, node);
        } else {
            mask = make_template_operand(node, SHCGEN_OPERAND_BIT_CLEAR_LONG,
                                         operands);
            emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, mask,
                              copy_ea(scratch[0]), node);
            target = make_template_operand(node, entry->opnd[1], operands);
            emit_psd_for_node(SHC_OP_AND, -1, 0, SHC_SIZE_LONG,
                              copy_ea(scratch[0]), target, node);
        }
        free_macro_operand_list(scratch);
    }
    return entries_used;
}

int SHC_CDECL emit_push_double_one(shcgen_node *node, shcgen_tmpl_entry *entry,
                                   shcgen_ea **operands)
{
    shcgen_ea *scratch[2];
    int entries_used;
    shcgen_ea *word;

    entries_used =
        collect_macro_operand_list(node, entry + 1, scratch, operands);
    // The first push lands at the higher address, where a big-endian double
    // keeps its low word.
    if (g_request->little_endian == 0) {
        word = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, g_double_one_lo, 0, 0);
        emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, word,
                          copy_ea(scratch[0]), node);
        emit_psd_for_node(SHC_OP_MOV, -1, 0, SHC_SIZE_LONG, copy_ea(scratch[0]),
                          copy_ea(&g_ea_push), node);
        word = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, g_double_one_hi, 0, 0);
        emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, word,
                          copy_ea(scratch[0]), node);
        emit_psd_for_node(SHC_OP_MOV, -1, 0, SHC_SIZE_LONG, copy_ea(scratch[0]),
                          copy_ea(&g_ea_push), node);
    } else {
        word = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, g_double_one_hi, 0, 0);
        emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, word,
                          copy_ea(scratch[0]), node);
        emit_psd_for_node(SHC_OP_MOV, -1, 0, SHC_SIZE_LONG, copy_ea(scratch[0]),
                          copy_ea(&g_ea_push), node);
        word = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, g_double_one_lo, 0, 0);
        emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, word,
                          copy_ea(scratch[0]), node);
        emit_psd_for_node(SHC_OP_MOV, -1, 0, SHC_SIZE_LONG, copy_ea(scratch[0]),
                          copy_ea(&g_ea_push), node);
    }
    free_macro_operand_list(scratch);
    return entries_used;
}

void SHC_CDECL load_slot_register_operands(short group, shcgen_node *node,
                                           shcgen_ea **operands)
{
    signed char reg;

    operands[2] = 0;
    SHCGEN_CLEAR_OPERANDS_FROM_3(operands)
#define LOAD_SLOT(position, source)                                            \
    reg = source;                                                              \
    if (reg != -1) {                                                           \
        operands[position] = new_ea_operand(SHC_EA_REG, reg, -1, 0, 0, 0);     \
    }
    switch (group) {
    case SHCGEN_REGS_TRANSFER:
        LOAD_SLOT(2, node->desc->transfer_regs[0])
        LOAD_SLOT(3, node->desc->transfer_regs[1])
        LOAD_SLOT(4, node->desc->transfer_regs[2])
#if SHCGEN_TRANSFER_REG_COUNT == 4
        LOAD_SLOT(5, node->desc->transfer_regs[3])
#endif
        LOAD_SLOT(2 + SHCGEN_TRANSFER_REG_COUNT,
                  node->desc->transfer_move_regs[0])
        LOAD_SLOT(3 + SHCGEN_TRANSFER_REG_COUNT,
                  node->desc->transfer_move_regs[1])
        break;
    case SHCGEN_REGS_FORCED_PUSH:
        LOAD_SLOT(2, node->desc->forced_push_regs[0])
        LOAD_SLOT(3, node->desc->forced_push_regs[1])
        break;
    case SHCGEN_REGS_SAVED_MOVE:
        LOAD_SLOT(2, node->desc->saved_move_reg)
        break;
    case SHCGEN_REGS_ADDRESS:
        LOAD_SLOT(2, node->desc->addr_reg)
        break;
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_LOAD_UNKNOWN_GROUP);
        break;
    }
#undef LOAD_SLOT
}

void SHC_CDECL free_slot_register_operands(short group, shcgen_ea **operands)
{
#define FREE_SLOT(position)                                                    \
    if (operands[position] != 0) {                                             \
        free_ea(operands[position]);                                           \
    }
    switch (group) {
    case SHCGEN_REGS_TRANSFER:
        FREE_SLOT(2)
        FREE_SLOT(3)
        FREE_SLOT(4)
        FREE_SLOT(5)
        FREE_SLOT(6)
#if SHCGEN_TRANSFER_REG_COUNT == 4
        FREE_SLOT(7)
#endif
        break;
    case SHCGEN_REGS_FORCED_PUSH:
        FREE_SLOT(2)
        FREE_SLOT(3)
        break;
    case SHCGEN_REGS_SAVED_MOVE:
    case SHCGEN_REGS_ADDRESS:
        FREE_SLOT(2)
        break;
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_FREE_UNKNOWN_GROUP);
        break;
    }
#undef FREE_SLOT
}

void SHC_CDECL emit_add_constant_minus_one(shcgen_node *node, shcgen_ea *imm,
                                           shcgen_ea *dst, shcgen_ea **temps)
{
    shcgen_ea *imm_copy;

    (void)node;
    imm_copy = copy_ea(imm);
    imm_copy->disp--;
    if (imm_copy->disp <= SHCGEN_MAX_ADD_IMMEDIATE && imm_copy->disp >= 0) {
        emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG, imm_copy,
                          copy_ea(dst), 0);
    } else {
        emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, imm_copy,
                          copy_ea(temps[0]), 0);
        emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG, copy_ea(temps[0]),
                          copy_ea(dst), 0);
    }
}

void SHC_CDECL load_node_address_register(shcgen_node *node)
{
    shcgen_ea *operands[SHCGEN_OPERAND_SLOTS];
    shcgen_node_desc *desc;
    unsigned char saved_type;
    shcgen_tmpl_header *tmpl;

    desc = node->desc;
    if (SHCGEN_EA_MODE_OR_NONE(desc->addr_reg_ea) != 0) {
        if ((desc->eval_flags & SHCGEN_PUSH_RESULT) == 0) {
            operands[0] = &desc->dest;
            operands[1] = desc->addr_reg_ea;
            load_slot_register_operands(SHCGEN_REGS_ADDRESS, node, operands);
            // A location or an indirect result is an address, so it moves
            // as a pointer, whatever node's type.
            saved_type = node->type;
            if (node->desc->usage == SHCGEN_USE_LOCATION ||
                (node->desc->emit_flags & SHCGEN_INDIRECT_RESULT) != 0) {
                node->type = SHCGEN_TY_POINTER;
            }
            tmpl = select_transfer_template(
                0, SHCGEN_TRANSFER_AUTO, operands[0], operands[1], operands[2],
                (signed char)node->type, node->desc->usage, node);
            if (tmpl != 0) {
                emit_template_record_sequence_for_node(
                    node, tmpl->entries, operands, (signed char)node->type);
            }
            node->type = saved_type;
            free_slot_register_operands(SHCGEN_REGS_ADDRESS, operands);
        } else {
            operands[0] =
                new_ea_operand(SHC_EA_POSTINC, SHC_REG_SP, -1, 0, 0, 0);
            operands[1] = copy_ea(node->desc->addr_reg_ea);
            emit_psd_for_node(SHC_OP_MOV, -1, 0, SHC_SIZE_LONG, operands[0],
                              operands[1], 0);
        }
    }
}

void SHC_CDECL emit_mac_builtin_records(int builtin, int count, shcgen_ea *left,
                                        shcgen_ea *right,
                                        shcgen_ea *address_mask)
{
    unsigned char mac_size;
    shcgen_ea *right_reg;

    SHCGEN_HOST_INIT(right_reg, 0);
    if (SHCGEN_MAC_USES_WORDS(builtin)) {
        mac_size = SHC_SIZE_WORD;
    } else {
        mac_size = SHC_SIZE_LONG;
    }

    // right becomes @Rn+, and right_reg keeps its register for the AND that
    // masks the address after each MAC advances it.
    if (SHCGEN_MAC_USES_MASK(builtin)) {
        right_reg = copy_ea(right);
    }
    left->type = SHCGEN_EA_WITH_MODE(left->type, SHC_EA_POSTINC);
    right->type = SHCGEN_EA_WITH_MODE(right->type, SHC_EA_POSTINC);
    if (SHCGEN_MAC_IS_UNMASKED(builtin)) {
        for (; count > 0; count--) {
            emit_psd_for_node(SHC_OP_MAC, -1, 0, mac_size, copy_ea(left),
                              copy_ea(right), 0);
        }
    } else {
        for (; count > 0; count--) {
            emit_psd_for_node(SHC_OP_MAC, -1, 0, mac_size, copy_ea(left),
                              copy_ea(right), 0);
            emit_psd_for_node(SHC_OP_AND, -1, 0, SHC_SIZE_LONG,
                              copy_ea(address_mask), copy_ea(right_reg), 0);
        }
    }
    if (SHCGEN_MAC_USES_MASK(builtin)) {
        free_ea(address_mask);
        free_ea(right_reg);
    }
    free_ea(left);
    free_ea(right);
}

void SHC_CDECL emit_operand_moves_to_target_registers(shcgen_node *node,
                                                      int skip_tail)
{
    shcgen_ea *operands[SHCGEN_OPERAND_SLOTS];
    int position;
    shcgen_node *operand;
    shcgen_node_desc *desc;
    short reg;
    shcgen_tmpl_header *tmpl;

    // The walk runs from the list's end to its first child, so arguments pushed
    // in list order pop in reverse. _builtin_trapa_svc passes skip_tail 1 to
    // leave its trap number in place.
    for (position = count_operands(node) - skip_tail - 1; position > 0;
         position--) {
        operand = nth_operand(node, position);
        desc = operand->desc;
        if (desc->target_regs != 0 &&
            ((desc->dest.type & SHC_EA_MODE_MASK) != 0 ||
             (desc->eval_flags & SHCGEN_PUSH_RESULT) != 0)) {
            reg = mask_to_register((int)(short)desc->target_regs);
            operands[0] =
                ((operand->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0)
                    ? &g_ea_pop
                    : &operand->desc->dest;
            operands[1] =
                new_ea_operand(SHC_EA_REG, (signed char)reg, -1, 0, 0, 0);
            load_slot_register_operands(SHCGEN_REGS_ADDRESS, operand, operands);
            // node here is the list, and the emission below takes the
            // argument.
            tmpl = select_transfer_template(
                0, SHCGEN_TRANSFER_AUTO, operands[0], operands[1], operands[2],
                (signed char)operand->type, operand->desc->usage, node);
            if (tmpl != 0) {
                emit_template_record_sequence_for_node(
                    operand, tmpl->entries, operands,
                    (signed char)operand->type);
            }
            free_slot_register_operands(SHCGEN_REGS_ADDRESS, operands);
            free_ea(operands[1]);
        }
    }
}
