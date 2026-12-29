// The registers and the result that a template gives its node, and what it asks
// of the node's operands.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_crt.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"

// A fixed FRn result's bit in written_regs. R10 puts it in the low half, where
// it is Rn's.
#if SHC_RELEASE == 5010
#define FIXED_FR_BIT(n) (1U << (n))
#else
#define FIXED_FR_BIT(n) ((1U << 16) << (n))
#endif

#define RESULT_KIND SHCGEN_KEPT(kind, tmpl->result)

// Operand n's descriptor, node's while its target is looked for, and the width
// of node's field. VC4.1 builds R10's original only where desc holds the first
// and the last, and the target in an FPR is read from node.
#if SHC_VC4 && SHC_RELEASE == 5010
#define HOLD_DESC(n) desc = (n)->desc
#define HELD_DESC(n) desc
#define FPR_TARGET_DESC node->desc
#define HOLD_WIDTH() desc = node->desc
#define HELD_WIDTH desc->bit_width
#else
#define HOLD_DESC(n)
#define HELD_DESC(n) (n)->desc
#define FPR_TARGET_DESC desc
#define HOLD_WIDTH() width = (signed char)node->desc->bit_width
#define HELD_WIDTH width
#endif

// Make register number, SHC_REG_FR0 or SHC_REG_FR3, node's value.
#define FIXED_FPR_RESULT(number)                                               \
    written_regs |= FIXED_FR_BIT((number) - SHC_REG_FR0);                      \
    node->desc->fbusy_regs |= SHCGEN_REG_BIT((number) - SHC_REG_FR0);          \
    g_used_fpr_mask |= node->desc->fbusy_regs;                                 \
    node->desc->ftemp_regs |= SHCGEN_REG_BIT((number) - SHC_REG_FR0);          \
    base = (number);                                                           \
    fill_ea(&node->desc->value, SHC_EA_REG, base, -1, 0, 0, 0);                \
    node->desc->opnd_class = SHCGEN_OPND_TEMP;

// The result cases that the two compilers need in different places.
#define NO_RESULT_CASE                                                         \
    case SHCGEN_RESULT_NONE:                                                   \
        if ((node->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {              \
            node->desc->opnd_class = SHCGEN_OPND_OTHER;                        \
        }                                                                      \
        break;

// VC6 lays these out after R0's, as the originals of R04 and later do, only
// where FR0's case leaves by goto. With a break, 151 of
// apply_template_to_node's 3216 bytes differ.
#define FIXED_FPR_CASES                                                        \
    case SHCGEN_RESULT_FR0:                                                    \
        FIXED_FPR_RESULT(SHC_REG_FR0)                                          \
        goto result_done;                                                      \
    case SHCGEN_RESULT_FR3:                                                    \
        FIXED_FPR_RESULT(SHC_REG_FR3)                                          \
        break;

#define MEMORY_R2_CASE                                                         \
    case SHCGEN_RESULT_MEMORY_R2:                                              \
        written_regs |= SHCGEN_REG_BIT(SHC_REG_R2);                            \
        node->desc->busy_regs |= SHCGEN_REG_BIT(SHC_REG_R2);                   \
        g_used_gpr_mask |= node->desc->busy_regs;                              \
        node->desc->temp_regs |= SHCGEN_REG_BIT(SHC_REG_R2);                   \
        fill_ea(&node->desc->value, SHC_EA_DISP, SHC_REG_R2, -1, 0, 0, 0);     \
        node->desc->opnd_class = SHCGEN_OPND_OTHER;                            \
        break;

void SHC_CDECL apply_template_to_node(shcgen_node *node,
                                      shcgen_tmpl_header *tmpl,
                                      signed char slot_kind, shcgen_ea *extra0,
                                      shcgen_ea *extra1,
                                      unsigned int operand_regs,
                                      shcgen_node *account_node)
{
    unsigned int written_regs;
    shcgen_node *left_opnd;
    shcgen_node *right_opnd;
    const shcgen_node *src_opnd;
    unsigned char kind;
    shcgen_node_desc *desc;
    short slot_count;
    const signed char *slot_regs;
    short i;
    shcgen_ea **extra_slot;
    shcgen_ea *opnd_ea;
    unsigned int result_spec;
    short reg;
    int target_reg;
    unsigned short gpr_bit;
    // VC4.1 builds R31 and R32 only with the next two in this order.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    unsigned short last_move_mask;
    unsigned short last_template_mask;
#else
    unsigned short last_template_mask;
    unsigned short last_move_mask;
#endif
    short base;
#if !SHC_VC4 || SHC_RELEASE != 5010
    signed char width;
#endif
    int field_value;
    unsigned char op;

    written_regs = 0;
    left_opnd = node->child;
    right_opnd = node->child != 0 ? node->child->next : 0;
#if SHC_RELEASE != 5010
    // Where g_fpscr_pr doesn't hold for certain the precision that node's
    // template needs, the template's FPRSET must set it.
    kind = (unsigned char)(slot_kind & SHCGEN_SLOT_GROUP_MASK);
    if (kind == SHCGEN_SLOT_TEMPLATE && SHCGEN_TRACK_PR(g_request)) {
        desc = node->desc;
        if ((desc->tmpl->flags2 & SHCGEN_TMPL_PR_SINGLE) != 0 &&
            (g_fpscr_pr == SHCGEN_FPSCR_PR_DOUBLE ||
             g_fpscr_pr == SHCGEN_FPSCR_PR_UNKNOWN)) {
            desc->mode_flags |= SHCGEN_SET_FPSCR_PR;
            g_fpscr_pr = SHCGEN_FPSCR_PR_SINGLE;
        } else if ((desc->tmpl->flags2 & SHCGEN_TMPL_PR_DOUBLE) != 0 &&
                   (g_fpscr_pr == SHCGEN_FPSCR_PR_SINGLE ||
                    g_fpscr_pr == SHCGEN_FPSCR_PR_UNKNOWN)) {
            desc->mode_flags |= SHCGEN_SET_FPSCR_PR;
            g_fpscr_pr = SHCGEN_FPSCR_PR_DOUBLE;
        }
    }
#endif
    assign_template_slot_registers(node, tmpl, slot_kind, extra0, extra1,
                                   operand_regs, account_node);
#if SHC_RELEASE == 5010
    kind = (unsigned char)(slot_kind & SHCGEN_SLOT_GROUP_MASK);
#endif
    if (kind == SHCGEN_SLOT_TEMPLATE || kind == SHCGEN_SLOT_TRANSFER) {
        switch (SHCGEN_KEPT(kind, slot_kind & SHCGEN_SLOT_GROUP_MASK)) {
        case SHCGEN_SLOT_TEMPLATE:
            slot_regs = node->desc->template_regs;
            slot_count = SHCGEN_TEMPLATE_REG_COUNT;
            break;
        case SHCGEN_SLOT_TRANSFER:
            slot_regs = node->desc->transfer_regs;
            slot_count = SHCGEN_TRANSFER_REG_COUNT;
            break;
        default:
            slot_regs = 0;
            slot_count = 0;
        }
        SHCGEN_CLEAR_EXTRA_OPERANDS();
        g_template_extra_operands[0] = extra0;
        g_template_extra_operands[1] = extra1;
        // assign_move_entry_registers reads a register operand for each filled
        // slot. An empty slot takes no entry here, though at emission
        // load_slot_register_operands leaves it a null one.
        extra_slot = &g_template_extra_operands[2];
        for (i = 0; i < slot_count; i++) {
            if (slot_regs != 0 && slot_regs[i] != -1) {
                *extra_slot =
                    (shcgen_ea *)alloc_zeroed((unsigned int)sizeof(shcgen_ea));
                fill_ea(*extra_slot, SHC_EA_REG, slot_regs[i], -1, 0, 0, 0);
                extra_slot++;
            }
        }
        assign_move_entry_registers(node, tmpl,
                                    slot_kind + SHCGEN_MOVE_SLOT_OFFSET, extra0,
                                    extra1, operand_regs, account_node);
        extra_slot = &g_template_extra_operands[2];
        for (i = 0; i < slot_count; i++) {
            if (*extra_slot != 0) {
                free_ea(*extra_slot);
                *extra_slot = 0;
                extra_slot++;
            }
        }
    } else {
        // A group without moves has the register cache forget tmpl's clobbers.
        // assign_move_entry_registers has it forget the others' writes.
        written_regs = ((unsigned int)tmpl->fclobbers << 16) |
                       (unsigned int)tmpl->clobbers;
    }
    account_node->desc->temp_regs |= (unsigned short)tmpl->clobbers;
    g_used_gpr_mask |= (unsigned short)tmpl->clobbers;
    account_node->desc->ftemp_regs |= (unsigned short)tmpl->fclobbers;
    g_used_fpr_mask |= (unsigned short)tmpl->fclobbers;
    if (extra0 == 0) {
        kind = tmpl->result;
        switch (RESULT_KIND) {
            SHCGEN_OTHER_CASES(NO_RESULT_CASE)
        case SHCGEN_RESULT_LEFT:
        case SHCGEN_RESULT_RIGHT:
            if (RESULT_KIND == SHCGEN_RESULT_LEFT) {
                HOLD_DESC(left_opnd);
                opnd_ea = SHCGEN_RESULT_EA(HELD_DESC(left_opnd));
                src_opnd = left_opnd;
            } else {
                // VC6 shares this arm's end with the other's, as the originals
                // of R04 and later don't, unless the two store in opposite
                // orders. The function then has 3248 bytes for 3216. VC4 needs
                // the same order in both.
#if SHC_VC6
                src_opnd = right_opnd;
                opnd_ea = SHCGEN_RESULT_EA(right_opnd->desc);
#else
                opnd_ea = SHCGEN_RESULT_EA(right_opnd->desc);
                src_opnd = right_opnd;
#endif
            }
            written_regs |= ea_register_mask(opnd_ea);
            // Only a frame slot's result inherits the child's frame_top.
            if (SHCGEN_EA_IS_FRAME(opnd_ea)) {
                SHCGEN_INHERIT_OPERAND(node->desc, src_opnd->desc);
                HOLD_DESC(src_opnd);
                copy_ea_into(&node->desc->value,
                             SHCGEN_RESULT_EA(HELD_DESC(src_opnd)));
                node->desc->opnd_class = src_opnd->desc->opnd_class;
            } else {
                SHCGEN_INHERIT_REGS(node->desc, src_opnd->desc,
                                    src_opnd->desc->opnd_class,
                                    node->desc->emit_flags);
                copy_ea_into(&node->desc->value,
                             SHCGEN_RESULT_EA(src_opnd->desc));
                node->desc->opnd_class = src_opnd->desc->opnd_class;
            }
            break;
        case SHCGEN_RESULT_SLOT0:
        case SHCGEN_RESULT_SLOT1:
        case SHCGEN_RESULT_SLOT2:
#if SHC_RELEASE != 5010
        case SHCGEN_RESULT_SLOT3:
        case SHCGEN_RESULT_SLOT4:
#endif
            if (RESULT_KIND == SHCGEN_RESULT_SLOT0) {
                reg = node->desc->template_regs[0];
                result_spec = tmpl->reg_spec[0];
            } else if (RESULT_KIND == SHCGEN_RESULT_SLOT1) {
                reg = node->desc->template_regs[1];
                result_spec = tmpl->reg_spec[1];
#if SHC_RELEASE == 5010
            } else {
                reg = node->desc->template_regs[2];
                result_spec = tmpl->reg_spec[2];
            }
#else
            } else if (RESULT_KIND == SHCGEN_RESULT_SLOT2) {
                reg = node->desc->template_regs[2];
                result_spec = tmpl->reg_spec[2];
            } else if (RESULT_KIND == SHCGEN_RESULT_SLOT3) {
                reg = node->desc->template_regs[3];
                result_spec = tmpl->reg_spec[3];
            } else {
                reg = node->desc->template_regs[4];
                result_spec = tmpl->reg_spec[4];
            }
#endif
            written_regs |= SHCGEN_REG_MASK32(reg);
            if (SHCGEN_DECODE_FR_PAIRS && reg >= SHC_REG_DR0 &&
                reg <= SHC_REG_DR14) {
                node->desc->fbusy_regs |= SHCGEN_DR_PAIR_BITS(reg);
                g_used_fpr_mask |= node->desc->fbusy_regs;
                node->desc->ftemp_regs |= SHCGEN_DR_PAIR_BITS(reg);
            } else if (reg >= SHC_REG_FR0 && reg <= SHC_REG_FR15) {
                node->desc->fbusy_regs |= SHCGEN_REG_BIT(reg - SHC_REG_FR0);
                g_used_fpr_mask |= node->desc->fbusy_regs;
                node->desc->ftemp_regs |= SHCGEN_REG_BIT(reg - SHC_REG_FR0);
            } else {
                node->desc->busy_regs |= SHCGEN_REG_BIT(reg);
                g_used_gpr_mask |= node->desc->busy_regs;
                node->desc->temp_regs |= SHCGEN_REG_BIT(reg);
            }
            fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
            if ((result_spec & SHCGEN_SPEC_REUSE_OPERAND) != 0 &&
                (result_spec & SHCGEN_SPEC_REUSE_FIXED) ==
                    SHCGEN_SPEC_REUSE_FIXED) {
                desc = node->desc;
                if (SHCGEN_EA_MODE(&desc->dest) != 0) {
                    target_reg = desc->dest.base;
                } else if (desc->target_regs != 0) {
                    target_reg =
                        mask_to_register((int)(short)desc->target_regs);
                } else if (FPR_TARGET_DESC->ftarget_regs != 0) {
                    target_reg = float_mask_to_register(
                        (int)(short)FPR_TARGET_DESC->ftarget_regs);
                } else {
                    target_reg = -1;
                }
                if (reg == reusable_operand_register(
                               node, 0, 0, result_spec, target_reg,
                               SHCGEN_SLOT_STATE_RESULT)) {
                    node->desc->opnd_class = SHCGEN_OPND_FIXED;
                    break;
                }
            }
            desc = node->desc;
            if (SHCGEN_EA_MODE(&desc->dest) != 0 && reg == desc->dest.base) {
                desc->opnd_class = SHCGEN_OPND_FIXED;
            } else {
                desc->opnd_class = SHCGEN_OPND_TEMP;
            }
            break;
        case SHCGEN_RESULT_R0:
            written_regs |= SHCGEN_REG_BIT(SHC_REG_R0);
            node->desc->busy_regs |= SHCGEN_REG_BIT(SHC_REG_R0);
            g_used_gpr_mask |= node->desc->busy_regs;
            node->desc->temp_regs |= SHCGEN_REG_BIT(SHC_REG_R0);
            base = SHC_REG_R0;
            fill_ea(&node->desc->value, SHC_EA_REG, base, -1, 0, 0, 0);
            node->desc->opnd_class = SHCGEN_OPND_TEMP;
            break;
            SHCGEN_VC6_CASES(FIXED_FPR_CASES MEMORY_R2_CASE)
        case SHCGEN_RESULT_FIELD_CONSTANT:
            HOLD_WIDTH();
            // The result is the constant as the field stores it: its low width
            // bits, sign-extended for a signed field. A 32-bit field skips the
            // mask, since x86 shifts 1 << 32 as 1 << 0.
            if ((unsigned int)HELD_WIDTH < 32) {
                field_value = right_opnd->desc->value.disp &
                              (SHCGEN_REG_BIT(HELD_WIDTH) - 1);
            } else {
                field_value = right_opnd->desc->value.disp;
            }
            if (SHCGEN_SIGNED_OPERAND(node->type)) {
#if !defined(_MSC_VER)
                // C leaves a shift by 32, and a negative value's shift left,
                // undefined. This gives what x86 does.
                field_value = (int)((unsigned int)field_value
                                    << ((32 - HELD_WIDTH) & 31)) >>
                              ((32 - HELD_WIDTH) & 31);
#else
                field_value =
                    (field_value << (32 - HELD_WIDTH)) >> (32 - HELD_WIDTH);
#endif
            }
            fill_ea(&node->desc->value, SHC_EA_IMMEDIATE, -1, -1, 0,
                    field_value, 0);
            node->desc->opnd_class = SHCGEN_OPND_CONSTANT;
            break;
            SHCGEN_OTHER_CASES(MEMORY_R2_CASE)
        case SHCGEN_RESULT_ADDRESS_SLOT0:
            base = node->desc->template_regs[0];
            written_regs |= SHCGEN_REG_MASK32(base);
            gpr_bit = (unsigned short)SHCGEN_REG_BIT(base);
            node->desc->busy_regs |= gpr_bit;
            g_used_gpr_mask |= node->desc->busy_regs;
            node->desc->temp_regs |= gpr_bit;
            fill_ea(&node->desc->value, SHC_EA_DISP, base, -1, 0, 0, 0);
            node->desc->value.type |= SHCGEN_EA_ADDRESS;
            node->desc->opnd_class = SHCGEN_OPND_OTHER;
            break;
        case SHCGEN_RESULT_MEMORY_SLOT0:
            base = node->desc->template_regs[0];
            written_regs |= SHCGEN_REG_MASK32(base);
            gpr_bit = (unsigned short)SHCGEN_REG_BIT(base);
            node->desc->busy_regs |= gpr_bit;
            g_used_gpr_mask |= node->desc->busy_regs;
            node->desc->temp_regs |= gpr_bit;
            fill_ea(&node->desc->value, SHC_EA_DISP, base, -1, 0, 0, 0);
            node->desc->opnd_class = SHCGEN_OPND_OTHER;
            break;
            SHCGEN_VC6_CASES(NO_RESULT_CASE)
            SHCGEN_OTHER_CASES(FIXED_FPR_CASES)
        }
    result_done:
        // With SHCGEN_TMPL_FORWARD_CONSTANT_RHS, any parent but a plain =
        // reads the constant right operand as node's value. The registers
        // chosen above are still written, and forgotten below.
        if ((tmpl->flags2 & SHCGEN_TMPL_FORWARD_CONSTANT_RHS) != 0 &&
            node->parent != 0 && node->parent->op != SHCGEN_IL_ASSIGN &&
            right_opnd->desc->opnd_class == SHCGEN_OPND_CONSTANT) {
            copy_ea_into(&node->desc->value, &right_opnd->desc->value);
            node->desc->frame_top = right_opnd->desc->frame_top;
            node->desc->busy_regs = right_opnd->desc->busy_regs;
            node->desc->fbusy_regs = right_opnd->desc->fbusy_regs;
            node->desc->opnd_class = right_opnd->desc->opnd_class;
        }
        invalidate_register_contents(written_regs);
        if ((written_regs & SHCGEN_REG_BIT(SHC_REG_R0)) != 0 ||
            (tmpl->clobbers & SHCGEN_REG_BIT(SHC_REG_R0)) != 0) {
            g_r0_used = 1;
        }
        op = node->op;
        if (SHCGEN_IS_UPDATE(op) && left_opnd->op == SHCGEN_IL_ID) {
            forget_cached_variable(left_opnd);
        }
        if (tmpl->copy_left != 0 && left_opnd->op == SHCGEN_IL_ID &&
            tmpl->copy_right != 0 && right_opnd->op == SHCGEN_IL_ID &&
            left_opnd->symx == right_opnd->symx) {
            record_last_operand_copy_in_register(
                node, tmpl,
                template_copy_register(node, (signed char)tmpl->copy_left),
                template_copy_register(node, (signed char)tmpl->copy_right),
                left_opnd);
        } else if (tmpl->copy_left != 0 &&
                   SHCGEN_EA_MODE(&left_opnd->desc->value) ==
                       SHC_EA_IMMEDIATE &&
                   tmpl->copy_right != 0 &&
                   SHCGEN_EA_MODE(&right_opnd->desc->value) ==
                       SHC_EA_IMMEDIATE &&
                   operands_equal(&left_opnd->desc->value,
                                  &right_opnd->desc->value) != 0) {
            record_last_operand_copy_in_register(
                node, tmpl,
                template_copy_register(node, (signed char)tmpl->copy_left),
                template_copy_register(node, (signed char)tmpl->copy_right),
                left_opnd);
        } else {
            if (tmpl->copy_right != 0 &&
                (right_opnd->op == SHCGEN_IL_ID ||
                 SHCGEN_EA_MODE(&right_opnd->desc->value) ==
                     SHC_EA_IMMEDIATE)) {
                record_operand_copy_in_register(
                    node, tmpl,
                    template_copy_register(node, (signed char)tmpl->copy_right),
                    SHCGEN_OPERAND_RIGHT_VALUE, right_opnd);
            }
            if (tmpl->copy_left != 0 &&
                (left_opnd->op == SHCGEN_IL_ID ||
                 SHCGEN_EA_MODE(&left_opnd->desc->value) == SHC_EA_IMMEDIATE)) {
                record_operand_copy_in_register(
                    node, tmpl,
                    template_copy_register(node, (signed char)tmpl->copy_left),
                    SHCGEN_OPERAND_LEFT_VALUE, left_opnd);
            }
        }
        if ((tmpl->flags & SHCGEN_TMPL_NEEDS_LABELS) != 0) {
            make_template_labels(node, tmpl);
        }
        if ((tmpl->flags & SHCGEN_TMPL_SETS_CONDITION) != 0) {
            node->desc->eval_flags |= SHCGEN_CONDITION_READY;
        }
        if ((tmpl->flags2 & SHCGEN_TMPL_NO_DEFER_POST) != 0) {
            node->desc->emit_flags |= SHCGEN_NO_DEFER_POST;
        }
        // g_avoid_reg_mask takes the R0..R3 in node's template slots, up to the
        // first empty one, in any of its move slots and in its value.
        g_avoid_reg_mask = 0;
        // Each loop clears reg before its mask, as the originals do. VC4 and
        // VC6 store the two in the order written. With for (reg = 0; ...), 5
        // bytes differ in VC4's releases. In VC6's, 17 bytes differ.
        reg = 0;
        last_template_mask = 0;
        for (; reg < SHCGEN_TEMPLATE_REG_COUNT; reg++) {
            if (node->desc->template_regs[reg] == -1) {
                break;
            }
            gpr_bit = SHCGEN_TEMPLATE_GPR_BIT(node->desc->template_regs[reg]);
            g_avoid_reg_mask |= gpr_bit;
            // The bit is taken afresh, as in the originals. With gpr_bit, the
            // function is 12 to 56 bytes shorter in VC4's releases. It is 64 or
            // 72 bytes shorter in VC6's.
            last_template_mask =
                SHCGEN_TEMPLATE_GPR_BIT(node->desc->template_regs[reg]);
        }
        reg = 0;
        last_move_mask = 0;
        for (; reg < SHCGEN_TEMPLATE_MOVE_COUNT; reg++) {
            if (node->desc->template_move_regs[reg] != -1) {
                g_avoid_reg_mask |= (unsigned short)SHCGEN_REG_BIT(
                    node->desc->template_move_regs[reg]);
                last_move_mask = (unsigned short)SHCGEN_REG_BIT(
                    node->desc->template_move_regs[reg]);
            }
        }
        if (SHCGEN_EA_MODE(&node->desc->value) != 0) {
            g_avoid_reg_mask |=
                (unsigned short)ea_register_mask(&node->desc->value);
        }
#if defined(SHC_SF3)
        {
            unsigned short shcgen_store_addr_avoid(const shcgen_node *n);
            g_avoid_reg_mask |= shcgen_store_addr_avoid(node);
        }
#endif
        g_avoid_reg_mask &= SHCGEN_SCRATCH_GPR_MASK;
        // All of R0..R3 would set none of them apart. The mask then takes the
        // value's registers and one slot's GPR bit: the last filled move
        // slot's, or with none filled, the last template slot's. A bit above R3
        // lowers no rank.
        if (g_avoid_reg_mask == SHCGEN_SCRATCH_GPR_MASK) {
            g_avoid_reg_mask =
                (unsigned short)ea_register_mask(&node->desc->value);
            g_avoid_reg_mask |= (last_move_mask != 0)
                                    ? (short)last_move_mask
                                    : (short)last_template_mask;
        }
    } else {
        invalidate_register_contents(written_regs);
#if SHC_RELEASE >= 5111
        // A transfer's written_regs is 0 here, whatever its template
        // clobbers.
        if ((written_regs & SHCGEN_REG_BIT(SHC_REG_R0)) != 0 ||
            (tmpl->clobbers & SHCGEN_REG_BIT(SHC_REG_R0)) != 0) {
#else
        if ((written_regs & SHCGEN_REG_BIT(SHC_REG_R0)) != 0) {
#endif
            g_r0_used = 1;
        }
    }
}

void SHC_CDECL apply_template_operand_constraints(shcgen_node *node)
{
    shcgen_node *left;
    shcgen_node *right;

    left = node->child;
    right = (left != 0) ? left->next : 0;
    switch (node->desc->tmpl->push_mode) {
    case SHCGEN_TMPL_PUSH_BOTH:
        left->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        right->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        break;
    case SHCGEN_TMPL_PUSH_LEFT_VALUE_AND_RIGHT:
        left->desc->eval_flags |= SHCGEN_FORCE_VALUE_PUSH;
        right->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        break;
    case SHCGEN_TMPL_PUSH_LEFT:
        left->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        break;
    case SHCGEN_TMPL_PUSH_LEFT_VALUE:
        left->desc->eval_flags |= SHCGEN_FORCE_VALUE_PUSH;
        break;
    case SHCGEN_TMPL_PUSH_RIGHT:
        right->desc->eval_flags |= SHCGEN_PUSH_RESULT;
        break;
    }
    if (left != 0) {
        left->desc->pref_regs = node->desc->tmpl->pref_left;
        left->desc->fpref_regs = node->desc->tmpl->fpref_left;
        if (right != 0) {
            right->desc->pref_regs = node->desc->tmpl->pref_right;
            right->desc->fpref_regs = node->desc->tmpl->fpref_right;
        }
    }
}
