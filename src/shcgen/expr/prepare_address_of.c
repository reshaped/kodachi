// The handler for &.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_expr.h"
#include "shcgen_instructions.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"
#include "shcgen_template_plan.h"

void SHC_CDECL prepare_address_of_node(shcgen_node *node)
{
    shcgen_node *child;
    shcgen_node_desc *desc;
    shcgen_ea *operand;
    unsigned char ea_kind;

    child = node->child;
    SHCGEN_BEGIN_SIBLING(child->desc, node->desc);
    prepare_node(child);
    operand = SHCGEN_RESULT_EA(child->desc);
    if ((child->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
        // An array operand already is its address.
        SHCGEN_INHERIT_OPERAND(node->desc, child->desc);
        desc = child->desc;
        copy_ea_into(&node->desc->value, SHCGEN_RESULT_EA(desc));
        node->desc->opnd_class = child->desc->opnd_class;
        SHCGEN_EMIT_OPERANDS_ONLY(node->desc);
    } else {
        ea_kind = (unsigned char)(operand->type & SHC_EA_MODE_MASK);
        if (ea_kind == SHCGEN_EA_DIRECT_MEMORY) {
            // aamper002 adds GBR, which only a symbol in $G0 needs. Any other,
            // one in $G1 too, gives its address as an immediate with its
            // label.
            if ((g_symbol_table[SHCGEN_ABS_INDEX(
                                    (operand->labels != 0)
                                        ? (int)operand->labels->lab0
                                        : 0)]
                     .attr &
                 SHCGEN_ATTR_GBR_BASE) != 0) {
                node->desc->tmpl = &g_tmpl_aamper002;
                apply_template_to_node(node, node->desc->tmpl,
                                       SHCGEN_SLOT_TEMPLATE, 0, 0,
                                       result_reg_exclusion_mask(node), node);
            } else {
                SHCGEN_INHERIT_REGS(node->desc, child->desc,
                                    child->desc->opnd_class,
                                    node->desc->emit_flags);
                node->desc->frame_top = child->desc->frame_top;
                desc = child->desc;
                copy_ea_into(&node->desc->value, SHCGEN_RESULT_EA(desc));
                node->desc->opnd_class = child->desc->opnd_class;
                node->desc->value.type &= (unsigned char)~SHCGEN_EA_ADDRESS;
                node->desc->value.type = SHCGEN_EA_WITH_MODE(
                    node->desc->value.type, SHC_EA_IMMEDIATE);
                if ((node->desc->value.type & SHC_EA_MODE_MASK) ==
                        SHC_EA_IMMEDIATE &&
                    node->desc->value.labels != 0) {
                    node->desc->opnd_class = SHCGEN_OPND_OTHER;
                } else {
                    node->desc->opnd_class = SHCGEN_OPND_CONSTANT;
                }
                SHCGEN_EMIT_OPERANDS_ONLY(node->desc);
            }
        } else {
            // The address of @Rn or @(0,Rn) is Rn. SHCGEN_FRAME_BASE names
            // no register, so a frame slot's address takes aamper001.
            if ((ea_kind == SHC_EA_INDIRECT ||
                 (ea_kind == SHC_EA_DISP && operand->disp == 0 &&
                  operand->labels == 0)) &&
                operand->base != SHCGEN_FRAME_BASE) {
                SHCGEN_INHERIT_OPERAND(node->desc, child->desc);
                desc = child->desc;
                copy_ea_into(&node->desc->value, SHCGEN_RESULT_EA(desc));
                node->desc->opnd_class = child->desc->opnd_class;
                node->desc->value.type =
                    SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_REG);
                if (SHCGEN_IS_TEMP_REG(operand->base)) {
                    node->desc->opnd_class = SHCGEN_OPND_TEMP;
                } else {
                    node->desc->opnd_class = SHCGEN_OPND_FIXED;
                }
                SHCGEN_EMIT_OPERANDS_ONLY(node->desc);
            } else {
                node->desc->tmpl = &g_tmpl_aamper001;
                apply_template_to_node(node, node->desc->tmpl,
                                       SHCGEN_SLOT_TEMPLATE, 0, 0,
                                       result_reg_exclusion_mask(node), node);
            }
        }
    }
    // A store through the pointer can change the ID. The register cache
    // drops its copies of the ID.
    if (child->op == SHCGEN_IL_ID) {
        forget_cached_variable(child);
    }
}
