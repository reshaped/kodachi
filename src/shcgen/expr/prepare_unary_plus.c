// The handler for unary +.
#include "shcgen_addr.h"
#include "shcgen_expr.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"

void SHC_CDECL prepare_unary_plus_node(shcgen_node *node)
{
    shcgen_node *child;
    int skip_copy;
    shcgen_node_desc *desc;
    shcgen_ea *dest_ea;
    short reg;

    skip_copy = 0;
    child = node->child;
    desc = node->desc;
    if ((desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
        child->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        node->desc->opnd_class = SHCGEN_OPND_OTHER;
        skip_copy = 1;
    } else if ((desc->emit_flags & SHCGEN_INDIRECT_RESULT) != 0) {
        child->desc->emit_flags |= SHCGEN_INDIRECT_RESULT;
        copy_ea_into(&child->desc->dest, &node->desc->dest);
        node->desc->emit_flags &= (unsigned char)~SHCGEN_INDIRECT_RESULT;
        node->desc->dest.type = SHCGEN_EA_WITH_MODE(node->desc->dest.type, 0);
        skip_copy = 1;
    } else {
        dest_ea = &desc->dest;
        // A dest addressed through a scratch register doesn't pass: the
        // child's evaluation may overwrite that register.
        if (SHCGEN_EA_MODE(dest_ea) != 0 &&
            !((SHCGEN_EA_MODE(dest_ea) == SHC_EA_INDIRECT ||
               SHCGEN_EA_MODE(dest_ea) == SHC_EA_DISP) &&
              SHCGEN_IS_TEMP_REG(desc->dest.base))) {
            copy_ea_into(&child->desc->dest, dest_ea);
            skip_copy = 1;
        } else if (desc->target_regs != 0) {
            reg = mask_to_register((int)(short)desc->target_regs);
            fill_ea(&child->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
            fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
            skip_copy = 1;
        } else if (desc->ftarget_regs != 0) {
            reg = float_mask_to_register((int)(short)desc->ftarget_regs);
            fill_ea(&child->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
            fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
            skip_copy = 1;
        } else if (SHCGEN_EA_MODE(dest_ea) != 0) {
            // A dest addressed through a scratch register is dropped here.
            // A double this CPU keeps in memory is pushed instead.
            dest_ea->type = SHCGEN_EA_WITH_MODE(dest_ea->type, 0);
            if (SHCGEN_INDIRECT_DOUBLE(node)) {
                child->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                node->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                node->desc->opnd_class = SHCGEN_OPND_OTHER;
                skip_copy = 1;
            }
        } else if (desc->usage == SHCGEN_USE_DISCARD) {
            skip_copy = 1;
        }
    }
    SHCGEN_BEGIN_SIBLING(child->desc, node->desc);
    prepare_node(child);
    if (!skip_copy) {
        SHCGEN_TAKE_RESULT(node->desc, child->desc);
    }
    SHCGEN_EMIT_OPERANDS_ONLY(node->desc);
}
