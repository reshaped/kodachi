// The handler for an ID.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_expr.h"
#include "shcgen_instructions.h"
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"
#include "shcgen_template_plan.h"
#include "shcgen_tree.h"

void SHC_CDECL prepare_identifier_node(shcgen_node *node)
{
    shcgen_ea *value_ea;
    short reg;
    short abs_lreg;
    shcgen_lreg_entry *lreg_rec;
    shcgen_node *parent;

    value_ea = &node->desc->value;
    // The register cache holds single registers, so a double in a DR pair
    // isn't looked up. Neither is an ID whose location is wanted: only its
    // storage names that.
    if (SHCGEN_LOAD_STORE_DOUBLE(node->type) ||
        node->desc->usage == SHCGEN_USE_LOCATION) {
        reg = -1;
    } else {
        reg = reuse_register_holding_variable(node);
    }
    if (reg != -1) {
        // As prepare_constant_node does, the first operand to take a cached
        // register owns it, and any later one finds it FIXED. A hit in a GPR
        // for the variable that g_r0_candidate names is FIXED too.
        fill_ea(value_ea, SHC_EA_REG, reg, -1, 0, 0, 0);
        if (reg >= SHC_REG_FR0 && reg <= SHC_REG_FR3 &&
            (g_fpr_contents[reg - SHC_REG_FR0].flags & SHCGEN_CACHE_IN_USE) !=
                0) {
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
            SHCGEN_USE_FR(node->desc, reg);
        } else if (reg >= 0 && reg <= SHCGEN_CACHE_SLOTS - 1 &&
                   ((g_gpr_contents[reg].flags & SHCGEN_CACHE_IN_USE) != 0 ||
                    (g_r0_candidate != 0 &&
                     node->symx == g_r0_candidate->symx &&
                     SHCGEN_ABS_INDEX((int)node->lreg) ==
                         (int)g_r0_candidate->lreg))) {
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
            SHCGEN_USE_GPR(node->desc, reg);
        } else {
            node->desc->opnd_class = SHCGEN_OPND_TEMP;
            if (reg >= SHC_REG_FR0 && reg <= SHC_REG_FR3) {
                SHCGEN_TAKE_TEMP_FR(node->desc, reg);
                g_fpr_contents[reg - SHC_REG_FR0].flags |= SHCGEN_CACHE_IN_USE;
            } else {
                SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
                g_gpr_contents[reg].flags |= SHCGEN_CACHE_IN_USE;
            }
        }
        node->desc->reused_regs |= (unsigned short)SHCGEN_REG_BIT(reg);
        node->desc->freused_regs |=
            (unsigned short)SHCGEN_REG_BIT(reg - SHC_REG_FR0);
        return;
    }
    if ((unsigned short)node->lreg == SHCGEN_LREG_LAST_REGISTER) {
        if (SHCGEN_LOAD_STORE_DOUBLE(node->type)) {
            fill_ea(&node->desc->value, SHC_EA_REG, SHC_REG_DR14, -1, 0, 0, 0);
        } else if (SHCGEN_LOAD_STORE_FLOAT(node->type)) {
            fill_ea(&node->desc->value, SHC_EA_REG, SHC_REG_FR15, -1, 0, 0, 0);
        } else {
            fill_ea(&node->desc->value, SHC_EA_REG, SHC_REG_SP, -1, 0, 0, 0);
        }
        node->desc->opnd_class = SHCGEN_OPND_FIXED;
        return;
    }
    // Any other logical register's storage comes from g_lreg_table. A register
    // is FIXED for a positive lreg. For a negative one it is a TEMP, which a
    // request may reuse.
    if (node->lreg != 0) {
        abs_lreg = (short)SHCGEN_ABS_INDEX((int)node->lreg);
        lreg_rec = g_lreg_table;
        while (lreg_rec->lreg != 0 && lreg_rec->lreg != abs_lreg) {
            lreg_rec++;
        }
        copy_ea_into(value_ea, &lreg_rec->storage);
        if (SHCGEN_EA_IS_FRAME(value_ea)) {
            node->desc->opnd_class = SHCGEN_OPND_OTHER;
            return;
        }
        if (node->lreg > 0) {
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
            return;
        }
        node->desc->opnd_class = SHCGEN_OPND_TEMP;
        return;
    }

    if (g_symbol_table[SHCGEN_ABS_INDEX((int)node->symx + SHCGEN_SYMBOL_BIAS)]
            .sclass == SHCGEN_SCLASS_EXTERN) {
        g_symbol_table[SHCGEN_ABS_INDEX((int)node->symx + SHCGEN_SYMBOL_BIAS)]
            .flags |= SHCGEN_SYM_REFERENCED;
    }
    copy_ea_into(
        value_ea,
        &g_symbol_table[SHCGEN_ABS_INDEX((int)node->symx + SHCGEN_SYMBOL_BIAS)]
             .storage);
    if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FUNCTION) {
        if (node->desc->usage == SHCGEN_USE_LOCATION) {
            value_ea->type |= SHCGEN_EA_ADDRESS;
        } else {
            value_ea->type =
                SHCGEN_EA_WITH_MODE(value_ea->type, SHC_EA_IMMEDIATE);
        }
        // Under -pic on any CPU but the SH-1, aid001's MOVA_FC forms the
        // address of a function that isn't a call's callee. aid001 reads the
        // symbol from pic_function_ea, since value's labels are freed here.
        if (g_request->cpu != SHCGEN_CPU_SH1 && g_request->pic != 0 &&
            (node->parent == 0 || node->parent->op != SHCGEN_IL_CALL ||
             operand_index(node) != 1)) {
            node->desc->emit_flags &= (unsigned char)~SHCGEN_SKIP_TEMPLATE;
            node->desc->pic_function_ea = copy_ea(value_ea);
            free_label_ref_list(value_ea->labels);
            node->desc->tmpl = &g_tmpl_aid001;
            apply_template_to_node(node, node->desc->tmpl, SHCGEN_SLOT_TEMPLATE,
                                   0, 0, result_reg_exclusion_mask(node), node);
        }
        if (node->parent != 0 && node->parent->op != SHCGEN_IL_CALL &&
            (g_symbol_table[SHCGEN_ABS_INDEX((int)node->symx +
                                             SHCGEN_SYMBOL_BIAS)]
                 .flags &
             SHCGEN_SYM_BUILTIN) != 0) {
            report_stage_message(
                SHCGEN_MSG_RESERVED_NAME, node->filn, (unsigned int)node->line,
                node->listno,
                g_symbol_table[SHCGEN_ABS_INDEX((int)node->symx +
                                                SHCGEN_SYMBOL_BIAS)]
                    .name);
        }
    } else if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
        // An array's value is its address, an immediate for an array in direct
        // memory. Two arrays stay as they are: an array assignment's source,
        // and one whose location is wanted, but for &'s operand and any other
        // assignment's source.
        parent = node->parent;
        if (parent != 0 && parent->op == SHCGEN_IL_ASSIGN &&
            operand_index(node) == 2) {
            if ((parent->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_ARRAY) {
                value_ea->type |= SHCGEN_EA_ADDRESS;
            }
        } else if ((parent != 0 && parent->op == SHCGEN_IL_AMPER) ||
                   node->desc->usage != SHCGEN_USE_LOCATION) {
            value_ea->type |= SHCGEN_EA_ADDRESS;
        }
        if ((value_ea->type & SHCGEN_EA_ADDRESS) != 0 &&
            (value_ea->type & SHC_EA_MODE_MASK) == SHCGEN_EA_DIRECT_MEMORY) {
            value_ea->type =
                SHCGEN_EA_WITH_MODE(value_ea->type, SHC_EA_IMMEDIATE);
            value_ea->type &= (unsigned char)~SHCGEN_EA_ADDRESS;
        }
    } else if (node->desc->usage != SHCGEN_USE_LOCATION &&
               (value_ea->type & SHC_EA_MODE_MASK) == SHCGEN_EA_DIRECT_MEMORY) {
        // The register cache may hold the symbol's address as a constant.
        // On a hit, value reads through that register, as @(0,Rn).
        value_ea->type = SHCGEN_EA_WITH_MODE(value_ea->type, SHC_EA_IMMEDIATE);
        reg = reuse_register_holding_constant(value_ea, SHCGEN_TY_POINTER);
        if (reg != -1) {
            free_label_ref_list(value_ea->labels);
            fill_ea(value_ea, SHC_EA_DISP, reg, -1, 0, 0, 0);
            if ((g_gpr_contents[reg].flags & SHCGEN_CACHE_IN_USE) != 0) {
                SHCGEN_USE_GPR(node->desc, reg);
            } else {
                SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
                g_gpr_contents[reg].flags |= SHCGEN_CACHE_IN_USE;
            }
            node->desc->reused_regs |= (unsigned short)SHCGEN_REG_BIT(reg);
        } else {
            value_ea->type =
                SHCGEN_EA_WITH_MODE(value_ea->type, SHCGEN_EA_DIRECT_MEMORY);
        }
    }
    if ((value_ea->type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
        node->desc->opnd_class = SHCGEN_OPND_FIXED;
        return;
    }
    node->desc->opnd_class = SHCGEN_OPND_OTHER;
}
