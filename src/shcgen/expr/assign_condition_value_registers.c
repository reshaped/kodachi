// The registers of a condition's test and of the branch on it.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_memory.h"
#include "shcgen_r0.h"
#include "shcgen_reg_choice.h"
#include "shcgen_template_plan.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// Make bits, a register's, temporaries of node in temps and used in used.
// reg_mask keeps them, for the next choice to leave out.
#define CHARGE(bits, temps, used)                                              \
    {                                                                          \
        reg_mask = (short)(bits);                                              \
        node->desc->temps |= (unsigned short)reg_mask;                         \
        used |= (unsigned short)reg_mask;                                      \
    }

// CHARGE for a GPR, through d, a local of the caller's. VC4.1 gives
// cond_regs[SHCGEN_COND_PR_TEMP]'s code the originals' registers only so.
#define CHARGE_GPR_VIA(d, reg)                                                 \
    {                                                                          \
        d = node->desc;                                                        \
        d->temp_regs |=                                                        \
            (unsigned short)(reg_mask = (short)SHCGEN_REG_BIT(reg));           \
        g_used_gpr_mask |= (unsigned short)reg_mask;                           \
    }

// The type of reg_mask, and the charge of a float test's branch register. VC4.1
// builds R10 only from the first pair, and R26 to R03 only from the second.
// From the other, 83 of R10's 941 bytes differ, and 139 of R26's 1635.
#if SHC_VC4 && SHC_RELEASE == 5010
#define REG_MASK_TYPE unsigned short
#define CHARGE_FLOAT_BRANCH(reg) CHARGE_GPR_VIA(desc, reg)
#else
#define REG_MASK_TYPE short
#define CHARGE_FLOAT_BRANCH(reg)                                               \
    CHARGE(SHCGEN_REG_BIT(reg), temp_regs, g_used_gpr_mask)
#endif

// Whether node is a constant double,
// which from R31 on leaves FPSCR.PR alone.
#if SHC_RELEASE >= 5031
#define CONSTANT_NEEDS_NO_PR(node)                                             \
    ((node)->desc->opnd_class == SHCGEN_OPND_CONSTANT)
#else
#define CONSTANT_NEEDS_NO_PR(node) 0
#endif

#define CONDITION_LOAD_SLOT (SHCGEN_SLOT_CONDITION | SHCGEN_COND_LOAD)

// R10's arms leave out the tests in DRs and the changes of FPSCR.PR. R10 has
// neither, and its descriptors have no mode_flags.
void SHC_CDECL assign_condition_value_registers(shcgen_node *node)
{
#if SHC_RELEASE != 5010
    unsigned char track_pr;
#endif
    unsigned char base_type;
    shcgen_node_desc *desc;
    shcgen_ea *value_ea;
    signed char reg;
    signed char value_reg;
    REG_MASK_TYPE reg_mask;
    short prefer_r0;
    shcgen_ea *reg_ea;

#if SHC_RELEASE != 5010
    track_pr = (unsigned char)SHCGEN_TRACK_PR(g_request);
#endif
    // A constant zero with a true label never branches, nor does a nonzero one
    // with a false label. Neither takes a register. A constant that always
    // branches still takes one for its jump.
    if (node->desc->true_label != 0 &&
        node->desc->opnd_class == SHCGEN_OPND_CONSTANT &&
        constant_condition_is_zero(node) != 0) {
        return;
    }
    if (node->desc->false_label != 0 &&
        node->desc->opnd_class == SHCGEN_OPND_CONSTANT &&
        constant_condition_is_zero(node) == 0) {
        return;
    }
    base_type = (unsigned char)(node->type & SHCGEN_TY_BASE_MASK);
    if (base_type == SHCGEN_TY_DOUBLE) {
#if SHC_RELEASE != 5010
        if (SHCGEN_DOUBLE_IN_REGS(g_request)) {
            desc = node->desc;
            value_ea = &desc->value;
            if ((value_ea->type & SHC_EA_MODE_MASK) != 0) {
                if (desc->opnd_class != SHCGEN_OPND_CONSTANT) {
                    if (desc->opnd_class == SHCGEN_OPND_TEMP ||
                        desc->opnd_class == SHCGEN_OPND_FIXED) {
                        reg = desc->value.base;
                    } else {
                        reg = (signed char)choose_float_register_pair(
                            (int)result_reg_exclusion_mask(node) >> 16, 0);
                        if (reg == -1) {
                            reg = (signed char)choose_float_register_pair(
                                (int)ea_register_mask(value_ea) >> 16, 0);
                        }
                    }
                    value_reg = reg;
                    node->desc->cond_regs[SHCGEN_COND_VALUE] = value_reg;
                    CHARGE(SHCGEN_DR_PAIR_BITS(reg), ftemp_regs,
                           g_used_fpr_mask);
                    reg = (signed char)choose_float_register_pair(
                        ((int)result_reg_exclusion_mask(node) >> 16) | reg_mask,
                        0);
                    if (reg == -1) {
                        reg = (signed char)choose_float_register_pair(
                            ((int)ea_register_mask(value_ea) >> 16) | reg_mask,
                            0);
                    }
                    node->desc->cond_regs[SHCGEN_COND_ZERO] = reg;
                    CHARGE(SHCGEN_DR_PAIR_BITS(reg), ftemp_regs,
                           g_used_fpr_mask);
                    reg_ea = (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
                    fill_ea(reg_ea, SHC_EA_REG, value_reg, -1, 0, 0, 0);
                    g_last_chosen_reg = -1;
                    choose_move_entry_register(
                        value_ea, reg_ea, CONDITION_LOAD_SLOT, node,
                        SHCGEN_MACRO_LOAD_REGISTER, (signed char)node->type,
                        ea_register_mask(value_ea), node);
                }
                reg = (signed char)choose_general_register(
                    result_reg_exclusion_mask(node), 0, 0);
                if (reg == -1) {
                    reg = (signed char)choose_general_register(0, 0, 0);
                }
                node->desc->cond_regs[SHCGEN_COND_BRANCH] = reg;
                CHARGE(SHCGEN_REG_BIT(reg), temp_regs, g_used_gpr_mask);
                if (!CONSTANT_NEEDS_NO_PR(node) && track_pr &&
                    (g_fpscr_pr == SHCGEN_FPSCR_PR_SINGLE ||
                     g_fpscr_pr == SHCGEN_FPSCR_PR_UNKNOWN)) {
                    node->desc->mode_flags |= SHCGEN_SET_CONDITION_PR;
                    g_fpscr_pr = SHCGEN_FPSCR_PR_DOUBLE;
                    reg = (signed char)choose_general_register(
                        result_reg_exclusion_mask(node) | reg_mask, 0, 0);
                    if (reg == -1) {
                        reg = (signed char)choose_general_register(reg_mask, 0,
                                                                   0);
                    }
                    node->desc->cond_regs[SHCGEN_COND_PR_TEMP] = reg;
                    CHARGE_GPR_VIA(desc, reg);
                }
            }
        } else {
#endif
            // Without double registers, the zero test calls a runtime routine
            // and tests its result in R0. The branch takes R0 too.
            node->desc->cond_regs[SHCGEN_COND_BRANCH] = SHC_REG_R0;
            node->desc->cond_regs[SHCGEN_COND_LOAD] = -1;
            node->desc->temp_regs |= SHCGEN_R0_MASK;
            invalidate_register_contents(SHCGEN_R0_MASK);
            g_used_gpr_mask |= SHCGEN_R0_MASK;
            g_r0_used = 1;
#if SHC_RELEASE != 5010
        }
#endif
    } else if (SHCGEN_FPU_LEVEL() != 0 && base_type == SHCGEN_TY_FLOAT &&
               ((value_ea = &(desc = node->desc)->value)->type &
                SHC_EA_MODE_MASK) != 0) {
        if (desc->opnd_class != SHCGEN_OPND_CONSTANT) {
            if (desc->opnd_class == SHCGEN_OPND_TEMP ||
                desc->opnd_class == SHCGEN_OPND_FIXED) {
                reg = desc->value.base;
            } else {
                reg = (signed char)choose_float_register(
                    (int)result_reg_exclusion_mask(node) >> 16, 0);
                if (reg == -1) {
                    reg = (signed char)choose_float_register(
                        (int)ea_register_mask(value_ea) >> 16, 0);
                }
            }
            value_reg = reg;
            node->desc->cond_regs[SHCGEN_COND_VALUE] = value_reg;
            CHARGE(SHCGEN_REG_BIT(reg - SHC_REG_FR0), ftemp_regs,
                   g_used_fpr_mask);
            reg = (signed char)choose_float_register(
                ((int)result_reg_exclusion_mask(node) >> 16) | (short)reg_mask,
                0);
            if (reg == -1) {
                reg = (signed char)choose_float_register(
                    ((int)ea_register_mask(value_ea) >> 16) | (short)reg_mask,
                    0);
            }
            node->desc->cond_regs[SHCGEN_COND_ZERO] = reg;
            CHARGE(SHCGEN_REG_BIT(reg - SHC_REG_FR0), ftemp_regs,
                   g_used_fpr_mask);
            reg_ea = (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
            fill_ea(reg_ea, SHC_EA_REG, value_reg, -1, 0, 0, 0);
            g_last_chosen_reg = -1;
            choose_move_entry_register(value_ea, reg_ea, CONDITION_LOAD_SLOT,
                                       node, SHCGEN_MACRO_LOAD_REGISTER,
                                       (signed char)node->type,
                                       ea_register_mask(value_ea), node);
        }
        reg = (signed char)choose_general_register(
            result_reg_exclusion_mask(node), 0, 0);
        if (reg == -1) {
            reg = (signed char)choose_general_register(0, 0, 0);
        }
        node->desc->cond_regs[SHCGEN_COND_BRANCH] = reg;
        CHARGE_FLOAT_BRANCH(reg);
#if SHC_RELEASE != 5010
        if (track_pr && (g_fpscr_pr == SHCGEN_FPSCR_PR_DOUBLE ||
                         g_fpscr_pr == SHCGEN_FPSCR_PR_UNKNOWN)) {
            node->desc->mode_flags |= SHCGEN_SET_CONDITION_PR;
            g_fpscr_pr = SHCGEN_FPSCR_PR_SINGLE;
            reg = (signed char)choose_general_register(
                result_reg_exclusion_mask(node) | reg_mask, 0, 0);
            if (reg == -1) {
                reg = (signed char)choose_general_register(reg_mask, 0, 0);
            }
            node->desc->cond_regs[SHCGEN_COND_PR_TEMP] = reg;
            CHARGE_GPR_VIA(desc, reg);
        }
#endif
    } else {
        value_ea = &node->desc->value;
        if ((value_ea->type & SHC_EA_MODE_MASK) != 0) {
            prefer_r0 = (short)(operand_access_needs_r0(
                                    value_ea, (signed char)node->type) != 0);
            reg = (signed char)choose_general_register(
                result_reg_exclusion_mask(node), prefer_r0,
#if defined(SHC_SATURN) || defined(SHC_SF3)
                (signed char)(shcgen_tst_r0() != 0)
#else
                0
#endif
            );
            if (reg == -1) {
                reg = (signed char)choose_general_register(
                    ea_register_mask(value_ea), prefer_r0, 0);
            }
            node->desc->cond_regs[SHCGEN_COND_BRANCH] = reg;
            // VC4.1 builds R10 to R03 only through desc here, and VC6 R04 to
            // R13 only without. The registers swap: from the other, 20 of R26's
            // 1635 bytes differ, and 13 of R04's 1541.
#if SHC_VC4
            CHARGE_GPR_VIA(desc, reg);
#else
            CHARGE(SHCGEN_REG_BIT(reg), temp_regs, g_used_gpr_mask);
#endif
            // Without an FPU, a float's zero test shifts out its sign bit
            // before TST, so that both zeros test equal. A float in a temporary
            // is shifted in place, and the register cache forgets its register.
            // Any other float, and any value not in a register, is loaded into
            // reg first.
            if (((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&
                 node->desc->opnd_class != SHCGEN_OPND_TEMP) ||
                (node->desc->opnd_class != SHCGEN_OPND_TEMP &&
                 node->desc->opnd_class != SHCGEN_OPND_FIXED)) {
                reg_ea = (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
                fill_ea(reg_ea, SHC_EA_REG, reg, -1, 0, 0, 0);
                g_last_chosen_reg = -1;
                choose_move_entry_register(
                    value_ea, reg_ea, CONDITION_LOAD_SLOT, node,
                    SHCGEN_MACRO_LOAD_REGISTER, (signed char)node->type,
                    ea_register_mask(value_ea), node);
                // Only this path frees reg_ea. The FPU paths above leak
                // theirs.
                free_ea(reg_ea);
                invalidate_register_contents(SHCGEN_REG_BIT(reg));
            } else if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&
                       node->desc->opnd_class == SHCGEN_OPND_TEMP) {
                invalidate_register_contents(
                    ea_register_mask(&node->desc->value));
            }
        } else if (node->op == SHCGEN_IL_B_AND &&
                   (node->desc->eval_flags & SHCGEN_CONDITION_READY) != 0) {
            // An & whose template has set T needs only the branch's
            // register.
            reg = (signed char)choose_general_register(
                result_reg_exclusion_mask(node), 0, 0);
            if (reg == -1) {
                reg = (signed char)choose_general_register(0, 0, 0);
            }
            node->desc->temp_regs |= (unsigned short)SHCGEN_REG_BIT(reg);
            node->desc->cond_regs[SHCGEN_COND_BRANCH] = reg;
        }
    }
}
