// The handler for a plain assignment, and the place of its result.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_expr.h"
#include "shcgen_instructions.h"
#include "shcgen_r0.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// Register r's bits in a mask of GPRs: none for an FR, nor for a DR from R31
// on. Before R31 a DRn has Rn's bit.
#if SHC_RELEASE >= 5031
#define GPR_BITS(r) SHCGEN_BANK_BITS(r)
#else
#define GPR_BITS(r) SHCGEN_REG_BIT(r)
#endif

void SHC_CDECL prepare_assign_node(shcgen_node *node)
{
    shcgen_node *left;
    shcgen_node *right;
    shcgen_node_desc *desc;
    shcgen_node_desc *right_desc;
    const shcgen_tmpl_header *tmpl;
    const shcgen_ea *operand;
    unsigned short saved_var_gpr_mask;
    int lent_left_register;
#if SHC_VC4
    unsigned char excluded;
#endif
    signed char value_reg;
    const shcgen_ea *destination;

    left = node->child;
    right = (left != 0) ? left->next : 0;
    if (left->op == SHCGEN_IL_B_QUALIFY) {
        node->desc->tmpl = select_bit_field_assign_template(node, 1);
    } else if ((left->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
               (left->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
        node->desc->tmpl = select_aggregate_assign_template(node, 0);
    } else if (g_request->little_endian == 0) {
        select_node_template(node, &g_assign_big_endian_select,
                             SHCGEN_SELECT_TYPE, 1, &node->desc->tmpl);
    } else {
        select_node_template(node, &g_assign_little_endian_select,
                             SHCGEN_SELECT_TYPE, 1, &node->desc->tmpl);
    }
    apply_template_operand_constraints(node);
    SHCGEN_BEGIN_SIBLING(left->desc, node->desc);
    tmpl = node->desc->tmpl;
    if (tmpl != 0) {
        left->desc->busy_regs &=
            (unsigned short)~(unsigned short)tmpl->clobbers;
    }
    prepare_node(left);
    // The right operand writes straight into a left operand in a register, a
    // struct or array, and an SHCGEN_INDIRECT_DOUBLE: its dest is the left's
    // location. A bit field never gets that, since other fields share its unit.
    // Nor does an indexed address, which depends on R0.
    if (left->op != SHCGEN_IL_B_QUALIFY) {
        desc = left->desc;
        if (SHCGEN_EA_MODE(&desc->value) != SHC_EA_INDEXED &&
            (SHCGEN_INDIRECT_DOUBLE(node) ||
             (node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
             (node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY ||
             (left->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
             SHCGEN_EA_MODE(&desc->value) == SHC_EA_REG)) {
            copy_ea_into(&right->desc->dest, &desc->value);
        }
    }
    SHCGEN_BEGIN_OPERAND(right->desc, left->desc);
    // A store to the left that needs R0 takes its value from R0. The right
    // then prefers R0, and so does node where it prefers nothing.
    if (operand_access_needs_r0(&left->desc->value,
                                (int)(signed char)node->type) != 0) {
        right->desc->pref_regs = SHCGEN_R0_MASK;
        if (node->desc->pref_regs == 0) {
            node->desc->pref_regs = SHCGEN_R0_MASK;
        }
    }
    if (right->desc->pref_regs == 0 && right->desc->fpref_regs == 0) {
        right->desc->pref_regs = node->desc->pref_regs;
        right->desc->fpref_regs = node->desc->fpref_regs;
    }
    // A left operand in a GPR lends it to the right, which prefers it. The
    // register's bit is flipped in the right's busy_regs and in g_var_gpr_mask,
    // and g_var_gpr_mask alone is restored after the right is planned. No loan
    // is made where the right needs the register, nor of R8..R14 in a regsave
    // or noregalloc function. A register without GPR_BITS sets the right's
    // pref_regs to 0 and flips nothing.
    lent_left_register = 0;
    saved_var_gpr_mask = g_var_gpr_mask;
    if ((left->desc->value.type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
        if ((GPR_BITS(left->desc->value.base) &
             (unsigned int)(int)(short)right->desc->need_regs) == 0 &&
            (((g_symbol_table[SHCGEN_ABS_INDEX((int)g_current_function)].attr &
               SHCGEN_ATTR_REGSAVE) == 0 &&
              (g_symbol_table[SHCGEN_ABS_INDEX((int)g_current_function)].attr &
               SHCGEN_ATTR_NOREGALLOC) == 0) ||
             (GPR_BITS(left->desc->value.base) &
              (unsigned int)SHCGEN_CALLEE_GPR_MASK) == 0)
#if defined(SHC_SF3)
            && !shcgen_assign_no_cond_handover(right)
#endif
        ) {
            right->desc->pref_regs =
                (unsigned short)GPR_BITS(left->desc->value.base);
            right->desc->busy_regs ^= GPR_BITS(left->desc->value.base);
            g_var_gpr_mask ^= GPR_BITS(left->desc->value.base);
            lent_left_register = 1;
        }
    }
    prepare_node(right);
    g_var_gpr_mask = saved_var_gpr_mask;
    if (left->op == SHCGEN_IL_B_QUALIFY) {
        node->desc->tmpl = select_bit_field_assign_template(node, 0);
    }
    // Where the conflicts moved an operand, the right's dest no longer holds.
    // An SHCGEN_INDIRECT_DOUBLE or struct on the right gives back the registers
    // it chose for that dest. With a template, or as a call, such a right then
    // chooses again.
    if (resolve_operand_register_conflicts(node, left, right) != 0) {
        if ((SHCGEN_INDIRECT_DOUBLE(right) ||
             (right->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT) &&
            (right->desc->dest.type & SHC_EA_MODE_MASK) != 0) {
            release_node_registers(right);
        }
        right->desc->dest.type &= SHCGEN_EA_KEEP_HIGH_NIBBLE;
        if ((SHCGEN_INDIRECT_DOUBLE(right) ||
             (right->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT) &&
            (right->desc->tmpl != 0 || right->op == SHCGEN_IL_CALL)) {
            SHCGEN_BEGIN_OPERAND(right->desc, left->desc);
            right->desc->pref_regs = node->desc->tmpl->pref_right;
            right->desc->fpref_regs = node->desc->tmpl->fpref_right;
            if (right->desc->pref_regs == 0) {
                right->desc->pref_regs = node->desc->pref_regs;
                right->desc->fpref_regs = node->desc->fpref_regs;
            }
            // Where the left's address is in a register, its dest, the right
            // writes through it, and g_chooser_extra_excluded keeps the
            // register out of choose_general_register meanwhile. That works as
            // meant for R0..R6 alone. The signed char drops the bit of R8..R14,
            // and R7's 0x80 widens to 0xff80, which keeps R7..R15 out. Where
            // the address is in a frame slot, the right stores through that.
            g_chooser_extra_excluded = 0;
            desc = left->desc;
            destination = &desc->dest;
            if (SHCGEN_EA_MODE(destination) != 0 &&
                ((right_desc = right->desc)->value.type & SHC_EA_MODE_MASK) ==
                    0) {
                if (SHCGEN_EA_MODE(destination) == SHC_EA_REG) {
                    copy_ea_into(&right_desc->dest, desc->mem_ea);
                    g_chooser_extra_excluded =
                        (signed char)SHCGEN_REG_BIT(left->desc->dest.base);
                } else if ((SHCGEN_EA_MODE(destination) == SHC_EA_INDIRECT &&
                            left->desc->dest.base == SHCGEN_FRAME_BASE) ||
                           (SHCGEN_EA_MODE(destination) == SHC_EA_DISP &&
                            left->desc->dest.base == SHCGEN_FRAME_BASE)) {
                    copy_ea_into(&right_desc->dest, destination);
                    right->desc->emit_flags |= SHCGEN_INDIRECT_RESULT;
                }
            }
            reselect_value_template(right);
            g_chooser_extra_excluded = 0;
        }
    }
    // With its dest still set, the right does the store itself. Operands that
    // name one location need no store at all.
    if ((right->desc->dest.type & SHC_EA_MODE_MASK) != 0 ||
        (left->op != SHCGEN_IL_B_QUALIFY &&
         (left->desc->dest.type & SHC_EA_MODE_MASK) == 0 &&
         operands_equal(&left->desc->value, &right->desc->value) != 0)) {
        set_assignment_result_value(node);
        node->desc->tmpl = 0;
        SHCGEN_EMIT_OPERANDS_ONLY(node->desc);
    } else {
        if (left->op == SHCGEN_IL_B_QUALIFY) {
            node->desc->tmpl = select_bit_field_assign_template(node, 0);
        } else if ((left->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
                   (left->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
            node->desc->tmpl = select_aggregate_assign_template(node, 1);
        } else {
            if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||
                (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT ||
                (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER) {
                if (operand_access_needs_r0(&right->desc->value,
                                            (int)(signed char)right->type) !=
                    0) {
                    desc = left->desc;
                    if ((desc->eval_flags & SHCGEN_PUSH_RESULT) == 0 &&
                        (desc->dest.type & SHC_EA_MODE_MASK) == 0 &&
                        (ea_register_mask(&desc->value) & SHCGEN_R0_MASK) !=
                            0) {
                        // The right needs R0, which the left's address still
                        // uses. The address moves to a new register only where
                        // a GPR but R0 and R15 is free of the right's temp_regs
                        // and reused_regs, of the template's excluded and of
                        // g_var_gpr_mask.
                        //
                        // The two tests are one. VC4.1 builds R10 to R03 only
                        // from the first, which extends the sign of each mask:
                        // from the second, R03's function has 1862 bytes for
                        // 1873. VC6 builds R04 to R13 only from the second.
#if SHC_VC4
                        excluded = node->desc->tmpl->left_excluded;
                        if ((~((((unsigned int)(int)(short)(right->desc
                                                                ->temp_regs |
                                                            right->desc
                                                                ->reused_regs) |
                                 (unsigned int)excluded |
                                 (unsigned int)SHCGEN_R0_SP_MASK) &
                                (unsigned int)(short)~g_var_gpr_mask) ^
                               (unsigned int)*(const short *)&g_var_gpr_mask) &
                             0xffffU) != 0) {
                            load_operand_address_into_new_register(
                                node, left, right,
                                (int)(unsigned char)(excluded |
                                                     SHCGEN_R0_MASK));
                        }
#else
                        if (((unsigned short)~(
                                 right->desc->temp_regs |
                                 right->desc->reused_regs |
                                 node->desc->tmpl->left_excluded |
                                 g_var_gpr_mask |
                                 (unsigned int)SHCGEN_R0_SP_MASK) &
                             SHCGEN_AVAILABLE_REGS(g_var_gpr_mask)) != 0) {
                            load_operand_address_into_new_register(
                                node, left, right,
                                (int)(unsigned char)(node->desc->tmpl
                                                         ->left_excluded |
                                                     SHCGEN_R0_MASK));
                        }
#endif
                    }
                    node->desc->pref_regs = SHCGEN_R0_MASK;
                }
            }
            if (g_request->little_endian == 0) {
                select_node_template(node, &g_assign_big_endian_select,
                                     SHCGEN_SELECT_TYPE, 0, &node->desc->tmpl);
            } else {
                select_node_template(node, &g_assign_little_endian_select,
                                     SHCGEN_SELECT_TYPE, 0, &node->desc->tmpl);
            }
        }
        apply_template_to_node(node, node->desc->tmpl, SHCGEN_SLOT_TEMPLATE, 0,
                               0, result_reg_exclusion_mask(node), node);
    }
    // Where the lent register also holds node's result, it keeps the reuse
    // rules of the variable it holds.
    if (lent_left_register) {
        if (operands_equal(&left->desc->value, &node->desc->value) != 0) {
            node->desc->opnd_class = left->desc->opnd_class;
        }
    }
    if (left->op == SHCGEN_IL_ID) {
        forget_cached_variable(left);
        // operand can't be null, but VC4.1 and VC6 build the originals only
        // with the null test. Without it, R32's function has 1872 bytes, not
        // 1873. In R04, 53 of its 1965 bytes differ.
        operand = &right->desc->value;
        if (operand != 0 && (operand->type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
            value_reg = operand->base;
            if ((value_reg <= SHCGEN_CACHE_SLOTS - 1 && value_reg >= 0) ||
                (value_reg <= SHC_REG_FR3 && value_reg >= SHC_REG_FR0)) {
                record_variable_in_register(left, (int)value_reg);
            }
        }
    }
}

// The GPR in which amv008, amv012 and amv014 leave an address of the copied
// bytes.
#define COPY_RESULT_REG SHC_REG_R2

void SHC_CDECL set_assignment_result_value(shcgen_node *node)
{
    shcgen_node *left;
    shcgen_node *right;
    shcgen_tmpl_header *tmpl;
    unsigned char kind;

    left = node->child;
    right = SHCGEN_SECOND_CHILD(node);
    kind = (unsigned char)(node->type & SHCGEN_TY_KIND_MASK);
    if (kind != SHCGEN_TY_STRUCT && kind != SHCGEN_TY_ARRAY) {
        // A register on the right always lasts. So does a constant, but in a
        // chain of assignments only for an indirect double.
        if ((right->desc->value.type & SHC_EA_MODE_MASK) == SHC_EA_REG ||
            (right->desc->opnd_class == SHCGEN_OPND_CONSTANT &&
             (SHCGEN_INDIRECT_DOUBLE(node) || node->parent == 0 ||
              node->parent->op != SHCGEN_IL_ASSIGN))) {
            copy_ea_into(&node->desc->value, &right->desc->value);
            node->desc->frame_top = right->desc->frame_top;
            node->desc->busy_regs = right->desc->busy_regs;
            node->desc->fbusy_regs = right->desc->fbusy_regs;
            node->desc->opnd_class = right->desc->opnd_class;
            return;
        }
        SHCGEN_TAKE_RESULT_SIGNED_FLAGS(node->desc, left->desc);
        return;
    }
    if ((right->desc->value.type & SHC_EA_MODE_MASK) != 0 &&
        operands_equal(&left->desc->value, &right->desc->value) == 0) {
        tmpl =
            select_move_template((signed char)node->type, &right->desc->value,
                                 &left->desc->value, right);
        if (tmpl == &g_tmpl_amv008 || tmpl == &g_tmpl_amv012 ||
            tmpl == &g_tmpl_amv014) {
            SHCGEN_TAKE_TEMP_GPR(node->desc, COPY_RESULT_REG);
            fill_ea(&node->desc->value, SHC_EA_DISP, COPY_RESULT_REG, -1, 0, 0,
                    0);
            node->desc->opnd_class = SHCGEN_OPND_OTHER;
            return;
        }
        if (tmpl == &g_tmpl_amv024) {
            SHCGEN_TAKE_RESULT_SIGNED_FLAGS(node->desc, left->desc);
            return;
        }
        if (tmpl == &g_tmpl_amv016 || tmpl == &g_tmpl_amv018 ||
            tmpl == &g_tmpl_amv019 || tmpl == &g_tmpl_amv021 ||
            tmpl == &g_tmpl_amv023) {
            // These leave the address in right's transfer_regs[0].
            SHCGEN_TAKE_TEMP_GPR(node->desc, right->desc->transfer_regs[0]);
            fill_ea(&node->desc->value, SHC_EA_DISP,
                    right->desc->transfer_regs[0], -1, 0, 0, 0);
            node->desc->opnd_class = SHCGEN_OPND_OTHER;
            return;
        }
        copy_ea_into(&node->desc->value, &right->desc->value);
        node->desc->frame_top = right->desc->frame_top;
        node->desc->busy_regs = right->desc->busy_regs;
        node->desc->fbusy_regs = right->desc->fbusy_regs;
        node->desc->opnd_class = right->desc->opnd_class;
        return;
    }
    SHCGEN_TAKE_RESULT_SIGNED_FLAGS(node->desc, left->desc);
}
