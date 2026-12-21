// The handlers for a structure's members and its bit fields.
#include "shcgen_addr.h"
#include "shcgen_expr.h"
#include "shcgen_instructions.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"

// The GPR in which a template with SHCGEN_TMPL_BIT_FIELD_R2 leaves the field's
// address, for an update's store.
#define BIT_FIELD_ADDRESS_REG SHC_REG_R2

void SHC_CDECL prepare_bit_field_node(shcgen_node *node)
{
    shcgen_node *child;
    shcgen_node *parent;
    shcgen_node_desc *desc;
    shcgen_tmpl_header *tmpl;

    child = node->child;
    parent = node->parent;
    node->desc->bit_offset = (signed char)node->bit_offset;
    node->desc->bit_width = (signed char)node->bit_width;
    node->desc->tmpl = select_bit_field_load_template(node);
    apply_template_operand_constraints(node);
    SHCGEN_BEGIN_OPERAND(child->desc, node->desc);
    tmpl = node->desc->tmpl;
    if (tmpl != 0) {
        child->desc->busy_regs &=
            (unsigned short)~(unsigned short)tmpl->clobbers;
    }
    child->desc->pref_regs = SHCGEN_REG_BIT(BIT_FIELD_ADDRESS_REG);
    prepare_node(child);
    node->desc->eval_flags |= SHCGEN_BIT_FIELD_CONTEXT;
    desc = node->desc;
    if (desc->usage != SHCGEN_USE_LOCATION) {
        node->desc->tmpl = select_bit_field_load_template(node);
        apply_template_to_node(node, node->desc->tmpl, SHCGEN_SLOT_TEMPLATE, 0,
                               0, result_reg_exclusion_mask(node), node);
        return;
    }
    // desc is node->desc. VC4.1 and VC6 build the originals only with the width
    // read through node. Through desc, R32's function has 756 bytes, not 759.
    // In R04, 512 of its 807 bytes differ.
    parent->desc->bit_offset = desc->bit_offset;
    parent->desc->bit_width = node->desc->bit_width;
    parent->desc->eval_flags |= SHCGEN_BIT_FIELD_CONTEXT;
    if (parent->op == SHCGEN_IL_ASSIGN) {
        // A plain assignment needs the field's address, not its value.
        node->desc->tmpl = 0;
        node->next->desc->eval_flags |= SHCGEN_BIT_FIELD_CONTEXT;
        SHCGEN_TAKE_RESULT(node->desc, child->desc);
        node->desc->value.disp += node->val2;
        {
            unsigned char type = node->desc->value.type;
            if ((type & SHC_EA_MODE_MASK) == SHC_EA_INDIRECT ||
                (type & SHC_EA_MODE_MASK) == SHC_EA_DISP) {
                node->desc->value.type = SHCGEN_DEREF_REGISTER(type);
            }
        }
        SHCGEN_EMIT_OPERANDS_ONLY(node->desc);
        return;
    }
    node->desc->tmpl = select_bit_field_load_template(node);
    apply_template_to_node(node, node->desc->tmpl, SHCGEN_SLOT_TEMPLATE, 0, 0,
                           result_reg_exclusion_mask(node), node);
    // An update needs the field's value and its address. saved_ea keeps the
    // value the template loads, and value becomes the address.
    node->desc->saved_ea = copy_ea(&node->desc->value);
    desc = node->desc;
    if ((desc->tmpl->flags & SHCGEN_TMPL_BIT_FIELD_R2) != 0) {
        fill_ea(&desc->value, SHC_EA_DISP, BIT_FIELD_ADDRESS_REG, -1, 0, 0, 0);
        SHCGEN_TAKE_TEMP_GPR(node->desc, BIT_FIELD_ADDRESS_REG);
    } else {
        copy_ea_into(&desc->value, SHCGEN_RESULT_EA(child->desc));
        node->desc->busy_regs |= child->desc->busy_regs;
        node->desc->frame_top = child->desc->frame_top;
        node->desc->opnd_class = child->desc->opnd_class;
        node->desc->value.disp += node->val2;
    }
    node->desc->opnd_class = SHCGEN_OPND_OTHER;
}

void SHC_CDECL prepare_member_node(shcgen_node *node)
{
    shcgen_node *child;
    shcgen_node *parent;
    signed char reg;
    signed char op;

    child = node->child;
    SHCGEN_BEGIN_SIBLING(child->desc, node->desc);
    prepare_node(child);
    parent = node->parent;
    // An update's load and store share one address. A label or a displacement
    // above @(disp,Rn)'s reach makes that address @(R0,Rn). So does any
    // positive displacement of a float with an FPU, as FMOV has no displacement
    // form. While g_r0_candidate names a variable kept in R0, R0 isn't free for
    // the index.
    if (g_r0_candidate == 0 && node->desc->usage == SHCGEN_USE_LOCATION &&
        ((child->desc->value.type & SHC_EA_MODE_MASK) == SHC_EA_INDIRECT ||
         (child->desc->value.type & SHC_EA_MODE_MASK) == SHC_EA_DISP) &&
        (((op = (signed char)parent->op) >= SHCGEN_IL_PRI &&
          op <= SHCGEN_IL_POD) ||
         (op >= SHCGEN_IL_A_ADD && op <= SHCGEN_IL_ASSIGN)) &&
        op != SHCGEN_IL_ASSIGN &&
        child->desc->value.base != SHCGEN_FRAME_BASE &&
        ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||
         (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT ||
         (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER) &&
        (child->desc->value.labels != 0 ||
         ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR &&
          node->val2 + child->desc->value.disp > SHCGEN_MAX_DISP_BYTE) ||
         ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT &&
          node->val2 + child->desc->value.disp > SHCGEN_MAX_DISP_WORD) ||
         ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&
          SHCGEN_FPU_LEVEL() != 0 &&
          node->val2 + child->desc->value.disp > 0) ||
         node->val2 + child->desc->value.disp > SHCGEN_MAX_DISP_LONG)) {
        // The address becomes @(R0,reg). aqual002 keeps the base as reg. For a
        // base in R0, aqual001's first template register holds the other half
        // and becomes reg.
        if (child->desc->value.base == SHC_REG_R0) {
            node->desc->tmpl = &g_tmpl_aqual001;
            reg = -1;
        } else {
            node->desc->tmpl = &g_tmpl_aqual002;
            reg = child->desc->value.base;
        }
        apply_template_to_node(node, node->desc->tmpl, SHCGEN_SLOT_TEMPLATE, 0,
                               0, result_reg_exclusion_mask(node), node);
        if (reg == -1) {
            reg = node->desc->template_regs[0];
        }
        fill_ea(&node->desc->value, SHC_EA_REG, (int)reg, -1, 0, 0, 0);
        node->desc->value.index = SHC_REG_R0;
        node->desc->value.type =
            SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_INDEXED);
        node->desc->opnd_class = SHCGEN_OPND_OTHER;
        SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
        SHCGEN_TAKE_TEMP_GPR(node->desc, SHC_REG_R0);
    } else {
        SHCGEN_TAKE_RESULT_SIGNED_FLAGS(node->desc, child->desc);
        node->desc->value.disp += node->val2;
        if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
            if (((node->parent != 0 && node->parent->op == SHCGEN_IL_AMPER) ||
                 node->desc->usage != SHCGEN_USE_LOCATION) &&
                (node->desc->value.type & SHC_EA_MODE_MASK) ==
                    SHCGEN_EA_DIRECT_MEMORY) {
                node->desc->value.type = SHCGEN_EA_WITH_MODE(
                    node->desc->value.type, SHC_EA_IMMEDIATE);
                if (node->desc->value.labels == 0) {
                    node->desc->opnd_class = SHCGEN_OPND_CONSTANT;
                } else {
                    node->desc->opnd_class = SHCGEN_OPND_OTHER;
                }
            } else {
                node->desc->value.type |= SHCGEN_EA_ADDRESS;
            }
        }
        SHCGEN_EMIT_OPERANDS_ONLY_SIGNED_FLAGS(node->desc);
    }
}
