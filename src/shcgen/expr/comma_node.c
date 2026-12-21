// The handler for the comma.
#include "shcgen_addr.h"
#include "shcgen_expr.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"

#define DEST_MODE(n) ((n)->desc->dest.type & SHC_EA_MODE_MASK)

void SHC_CDECL prepare_comma_node(shcgen_node *node)
{
    shcgen_node *left;
    shcgen_node *right;
    int right_finishes_result;
    shcgen_node_desc *rhs;

    // right_finishes_result is set where right takes over node's result whole:
    // its branch, its push, its store or its dest. A register asked for may
    // give way to memory, so node takes right's result in any other case.
    right_finishes_result = 0;
    left = node->child;
    right = SHCGEN_SECOND_CHILD(node);
    if (node->desc->usage == SHCGEN_USE_CONDITION) {
        right->desc->false_label = node->desc->false_label;
        right->desc->true_label = node->desc->true_label;
        right_finishes_result = 1;
    } else if ((node->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
        right->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        node->desc->opnd_class = SHCGEN_OPND_OTHER;
        right_finishes_result = 1;
    } else if ((node->desc->emit_flags & SHCGEN_INDIRECT_RESULT) != 0) {
        right->desc->emit_flags |= SHCGEN_INDIRECT_RESULT;
        copy_ea_into(&right->desc->dest, &node->desc->dest);
        node->desc->emit_flags &= (unsigned char)~SHCGEN_INDIRECT_RESULT;
        node->desc->dest.type = SHCGEN_EA_WITH_MODE(node->desc->dest.type, 0);
        right_finishes_result = 1;
    } else if (node->desc->target_regs != 0) {
        short reg;

        reg = mask_to_register((int)(short)node->desc->target_regs);
        fill_ea(&right->desc->dest, SHC_EA_REG, (int)reg, -1, 0, 0, 0);
        fill_ea(&node->desc->value, SHC_EA_REG, (int)reg, -1, 0, 0, 0);
        node->desc->opnd_class = SHCGEN_OPND_FIXED;
    } else if (node->desc->ftarget_regs != 0) {
        short reg;

        reg = float_mask_to_register((int)(short)node->desc->ftarget_regs);
        fill_ea(&right->desc->dest, SHC_EA_REG, (int)reg, -1, 0, 0, 0);
        fill_ea(&node->desc->value, SHC_EA_REG, (int)reg, -1, 0, 0, 0);
        node->desc->opnd_class = SHCGEN_OPND_FIXED;
    } else {
        // DEST_MODE(node) is tested against 0 first, as SHCGEN_MODE_IS says
        // the originals do. Without that test, VC4.1's function is 4 to 21
        // bytes shorter, and VC6's 2 bytes longer.
        if (DEST_MODE(node) != 0 &&
            (node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT &&
            DEST_MODE(node) == SHC_EA_REG) {
            // A struct bound for a register keeps that dest on node, and
            // right gets none. node's own transfer loads the struct's
            // address into that register.
        } else if (DEST_MODE(node) != 0 &&
                   !((DEST_MODE(node) == SHC_EA_INDIRECT ||
                      DEST_MODE(node) == SHC_EA_DISP) &&
                     SHCGEN_IS_TEMP_REG(node->desc->dest.base))) {
            copy_ea_into(&right->desc->dest, &node->desc->dest);
            right_finishes_result = 1;
        } else if (DEST_MODE(node) != 0) {
            // A dest addressed through a scratch register is dropped, as
            // left may overwrite that register first. A double without
            // double registers is pushed instead.
            node->desc->dest.type =
                SHCGEN_EA_WITH_MODE(node->desc->dest.type, 0);
            if (SHCGEN_INDIRECT_DOUBLE(node)) {
                right->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                node->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                node->desc->opnd_class = SHCGEN_OPND_OTHER;
                right_finishes_result = 1;
            }
        }
    }
    // left's value is dead at the comma, so right begins from node too, and may
    // reuse the frame space of left's spills.
    SHCGEN_BEGIN_SIBLING(left->desc, node->desc);
    prepare_node(left);
    SHCGEN_BEGIN_SIBLING(right->desc, node->desc);
    prepare_node(right);
    if (node->desc->usage != SHCGEN_USE_DISCARD && !right_finishes_result) {
        SHCGEN_INHERIT_OPERAND(node->desc, right->desc);
        rhs = right->desc;
        copy_ea_into(&node->desc->value, SHCGEN_RESULT_EA(rhs));
        node->desc->opnd_class = right->desc->opnd_class;
    }
}
