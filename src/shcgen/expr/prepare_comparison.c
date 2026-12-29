// The handler for a comparison.
#include "shcgen_addr.h"
#include "shcgen_expr.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"
#include "shcgen_select.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// Whether operands of type t compare in software: a double on a CPU that keeps
// doubles out of DRs, as every CPU does in R10, or a float without an FPU. Such
// a comparison leaves its 1 or 0 in R0, even where the parent only branches.
#define COMPARED_IN_SOFTWARE(t)                                                \
    ((((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&                       \
      !SHCGEN_DOUBLE_IN_REGS(g_request)) ||                                    \
     (((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&                        \
      SHCGEN_FPU_LEVEL() == 0))

void SHC_CDECL prepare_comparison_node(shcgen_node *node)
{
    shcgen_node *child;
    shcgen_node_desc *desc;
    unsigned char op;
    unsigned char ea_kind;
    short reg;
    short mask;

    child = node->child;
    op = node->op;
    // Both arms make the same calls. The originals test the type first. With
    // one arm alone, VC4.1's function is 28 bytes shorter. In VC6's, 569 or
    // 570 of its 590 bytes differ.
#if defined(_MSC_VER)
    if ((child->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_FLOATING) {
        if (op == SHCGEN_IL_EQ || op == SHCGEN_IL_NE) {
            prepare_operator_by_template(node, &g_compare_eq_select,
                                         SHCGEN_SELECT_TYPE);
        } else {
            prepare_operator_by_template(node, &g_compare_rel_select,
                                         SHCGEN_SELECT_TYPE);
        }
    } else
#endif
    {
        if (op == SHCGEN_IL_EQ || op == SHCGEN_IL_NE) {
            prepare_operator_by_template(node, &g_compare_eq_select,
                                         SHCGEN_SELECT_TYPE);
        } else {
            prepare_operator_by_template(node, &g_compare_rel_select,
                                         SHCGEN_SELECT_TYPE);
        }
    }
    desc = node->desc;
    if (desc->usage == SHCGEN_USE_CONDITION) {
        if (COMPARED_IN_SOFTWARE(child->type)) {
            reg = SHC_REG_R0;
        } else {
#if defined(SHC_SF3)
            signed char or_left_last = g_last_chosen_reg;
#endif
            reg = choose_general_register(result_reg_exclusion_mask(node),
                                          (short)desc->pref_regs, 0);
            if (reg == -1) {
                reg =
                    choose_general_register(0, (short)node->desc->pref_regs, 0);
            }
#if defined(SHC_SF3)
            if (shcgen_or_left_keep(node)) {
                g_last_chosen_reg = or_left_last;
            }
#endif
        }
        node->desc->temp_regs |=
            (unsigned short)SHCGEN_REG_BIT((signed char)reg);
        node->desc->cond_regs[SHCGEN_COND_BRANCH] = (signed char)reg;
        return;
    }
    if ((desc->value.type & SHC_EA_MODE_MASK) != 0) {
        return;
    }
    if (COMPARED_IN_SOFTWARE(child->type)) {
        reg = SHC_REG_R0;
    } else {
        ea_kind = (unsigned char)(desc->dest.type & SHC_EA_MODE_MASK);
        if (SHCGEN_MODE_IS(ea_kind, SHC_EA_REG)) {
            reg = desc->dest.base;
            if (SHCGEN_IS_TEMP_REG(desc->dest.base)) {
                desc->opnd_class = SHCGEN_OPND_TEMP;
            } else {
                desc->opnd_class = SHCGEN_OPND_FIXED;
            }
        } else if (desc->target_regs != 0) {
            reg = mask_to_register((int)(short)desc->target_regs);
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
        } else {
            mask = (short)desc->pref_regs;
            if (mask == 0) {
                mask = SHCGEN_R0_MASK;
            }
            reg = choose_general_register(result_reg_exclusion_mask(node), mask,
                                          1);
            if (reg == -1) {
                reg = choose_general_register(0, mask, 1);
            }
            node->desc->opnd_class = SHCGEN_OPND_TEMP;
        }
    }
    fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
    SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
}
