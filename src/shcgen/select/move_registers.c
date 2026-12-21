// The scratch registers of a template's moves.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_emit.h"
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"
#include "shcgen_tree.h"

// The child whose type a CHILD move's register choice reads. R10 reads the one
// that the operand names. From R26 on the choice reads child 2 whatever the
// operand names, though emission moves the operand's own. In
// _builtin_macw(p[1], b, 3u) with b a short array, b is child 2, so p[1]'s
// load gets a short's alignment.
#if SHC_RELEASE == 5010
#define MOVE_CHILD(code) SHCGEN_CHILD_NUMBER(code)
#else
#define MOVE_CHILD(code) 2
#endif

void SHC_CDECL assign_move_entry_registers(shcgen_node *node,
                                           shcgen_tmpl_header *tmpl,
                                           unsigned char slot_kind,
                                           shcgen_ea *extra0, shcgen_ea *extra1,
                                           unsigned int operand_regs,
                                           shcgen_node *account_node)
{
    // VC4 builds the originals before R04 only with these locals in an order
    // for each, but for R28 and R03, which share one.
#if SHC_VC4 && SHC_RELEASE == 5010
    shcgen_node *left;
    shcgen_node *right;
    shcgen_node *child;
    const signed char *move_regs;
    const signed char *primary_regs;
    short next_entry;
    unsigned int prior_primary_mask;
    short slot;
    const shcgen_tmpl_entry *entries;
    int index;
    const signed char *move_index;
    const shcgen_tmpl_entry *entry;
    unsigned int move_spec;
    unsigned int excluded;
    shcgen_ea *third;
    shcgen_node_desc *desc;
    shcgen_ea *first;
    shcgen_ea *second;
    unsigned short op;
    signed char reg;
    unsigned short type_code;
    signed char value_type;
    int first_exclusions;
#elif SHC_VC4 && SHC_RELEASE == 5026
    shcgen_ea *first;
    const shcgen_tmpl_entry *entries;
    shcgen_node *left;
    shcgen_node *right;
    shcgen_node *child;
    const signed char *move_regs;
    const signed char *primary_regs;
    short next_entry;
    unsigned int prior_primary_mask;
    short slot;
    int index;
    const signed char *move_index;
    const shcgen_tmpl_entry *entry;
    unsigned int move_spec;
    shcgen_node_desc *child_desc;
    unsigned int excluded;
    shcgen_ea *third;
    shcgen_ea *second;
    shcgen_node_desc *desc;
    unsigned short op;
    unsigned short type_code;
    signed char value_type;
    int first_exclusions;
    signed char reg;
#elif SHC_VC4 && SHC_RELEASE == 5101
    const signed char *move_regs;
    const signed char *primary_regs;
    shcgen_node *left;
    shcgen_ea *third;
    shcgen_node *right;
    shcgen_node *child;
    short next_entry;
    unsigned int prior_primary_mask;
    short slot;
    const shcgen_tmpl_entry *entries;
    int index;
    const signed char *move_index;
    const shcgen_tmpl_entry *entry;
    signed char value_type;
    unsigned int excluded;
    shcgen_ea *first;
    shcgen_ea *second;
    unsigned int move_spec;
    shcgen_node_desc *desc;
    unsigned short op;
    shcgen_node_desc *child_desc;
    unsigned short type_code;
    int first_exclusions;
    signed char reg;
#else
    const signed char *move_regs;
    const signed char *primary_regs;
    shcgen_node *left;
    shcgen_node *right;
    shcgen_node *child;
    short next_entry;
    unsigned int prior_primary_mask;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    short slot;
    const shcgen_tmpl_entry *entries;
    int index;
    const signed char *move_index;
    const shcgen_tmpl_entry *entry;
    unsigned int excluded;
    unsigned int move_spec;
    shcgen_ea *first;
    shcgen_ea *second;
    shcgen_ea *third;
    shcgen_node_desc *desc;
    unsigned short op;
    shcgen_node_desc *child_desc;
    unsigned short type_code;
    signed char value_type;
#else
    const shcgen_tmpl_entry *entries;
    int index;
    const signed char *move_index;
    const shcgen_tmpl_entry *entry;
    unsigned int excluded;
    short slot;
    shcgen_ea *first;
    shcgen_ea *third;
    shcgen_ea *second;
    unsigned int move_spec;
    shcgen_node_desc *desc;
    unsigned short op;
    shcgen_node_desc *child_desc;
    unsigned short type_code;
    signed char value_type;
#endif
    int first_exclusions;
    signed char reg;
#endif

    SHCGEN_HOST_INIT(move_regs, 0);
    SHCGEN_HOST_INIT(primary_regs, 0);
    left = node->child;
    right = node->child ? node->child->next : 0;
    switch ((short)(slot_kind & SHCGEN_SLOT_GROUP_MASK)) {
    case SHCGEN_SLOT_TEMPLATE_MOVE:
        move_regs = node->desc->template_move_regs;
        primary_regs = node->desc->template_regs;
        break;
    case SHCGEN_SLOT_TRANSFER_MOVE:
        move_regs = node->desc->transfer_move_regs;
        primary_regs = node->desc->transfer_regs;
        break;
    default:
        report_stage_message(SHCGEN_MSG_BAD_REGISTER_SPEC, g_msg_filn,
                             g_msg_line, g_msg_listno, 0);
        break;
    }
    // slot is cleared among the other stores, as in the originals. VC4.1 and
    // VC6 store them in the order written. With for (slot = 0; ...), 6 to 19
    // bytes differ in VC4.1's releases. In VC6's, 2 bytes differ.
    next_entry = 0;
    slot = 0;
    prior_primary_mask = 0;
    entries = tmpl->entries;
    // A zero move_reg_spec ends the moves. A transfer's template must have no
    // more than transfer_move_regs holds, though the loop allows more. VC4.1
    // builds R10's original only where move_spec is loaded after the test, and
    // the operand's descriptor below held in desc.
    for (; slot < SHCGEN_TEMPLATE_MOVE_COUNT; slot++) {
        // VC4 builds the originals before R04 only with the copy to index.
        // Using slot directly makes VC4's function 2 to 42 bytes shorter. In
        // R01, 29 of 2311 bytes differ. VC6 builds the later ones from
        // either.
        index = slot;
#if SHC_VC4 && SHC_RELEASE == 5010
        if (tmpl->move_reg_spec[index] == 0) {
            break;
        }
        excluded = 0;
        move_spec = tmpl->move_reg_spec[index];
#else
        move_spec = tmpl->move_reg_spec[index];
        if (move_spec == 0) {
            break;
        }
        excluded = 0;
#endif
        if ((move_spec & SHCGEN_SPEC_KIND_MASK) == SHCGEN_SPEC_OPERAND ||
            (move_spec & SHCGEN_SPEC_KIND_MASK) == SHCGEN_SPEC_FIXED ||
            (move_spec & SHCGEN_SPEC_REUSE_OPERAND) != 0) {
            report_stage_message(SHCGEN_MSG_BAD_REGISTER_SPEC, g_msg_filn,
                                 g_msg_line, g_msg_listno, 0);
        }
        // The move's choice must see the register cache as the move will find
        // it, after every entry before it.
        move_index = &tmpl->move_entry_index[index];
        while (next_entry < *move_index) {
            entry = &entries[next_entry];
            op = entry->op;
            if ((op >= SHC_OP_JUMP && op <= SHC_OP_JUMPF) ||
                op == SHC_OP_LABEL) {
                first = 0;
            } else if (op == SHC_OP_CALL) {
                first = make_call_routine_operand(entry->opnd[0], node);
            } else {
                first = make_template_operand(node, entry->opnd[0],
                                              g_template_extra_operands);
            }
            second = make_template_operand(node, entry->opnd[1],
                                           g_template_extra_operands);
            third = make_template_operand(node, entry->opnd[2],
                                          g_template_extra_operands);
            invalidate_regs_written_by_entry(entry->op, first, second, third);
            free_ea(first);
            free_ea(second);
            free_ea(third);
            next_entry++;
        }
        // A zero SLOTS field excludes the primary_regs at the indices of
        // earlier moves. Otherwise it names slots to exclude.
        if ((move_spec & SHCGEN_SPEC_EXCLUDE_SLOTS) != 0) {
            if ((move_spec & SHCGEN_SPEC_SLOTS) == 0) {
                excluded = prior_primary_mask;
#if SHC_RELEASE != 5010
            } else {
                if ((move_spec & SHCGEN_SPEC_SLOT_BIT(0)) != 0 &&
                    primary_regs[0] != -1) {
                    excluded |= SHCGEN_REG_MASK32(primary_regs[0]);
                }
                if ((move_spec & SHCGEN_SPEC_SLOT_BIT(1)) != 0 &&
                    primary_regs[1] != -1) {
                    excluded |= SHCGEN_REG_MASK32(primary_regs[1]);
                }
                // Slots 2 and 3 count as filled when slot 1 is. An empty one
                // then adds FR0's bit, which no choice reads.
                if ((move_spec & SHCGEN_SPEC_SLOT_BIT(2)) != 0 &&
                    primary_regs[1] != -1) {
                    excluded |= SHCGEN_REG_MASK32(primary_regs[2]);
                }
                if ((move_spec & SHCGEN_SPEC_SLOT_BIT(3)) != 0 &&
                    primary_regs[1] != -1) {
                    excluded |= SHCGEN_REG_MASK32(primary_regs[3]);
                }
#else
            } else if ((move_spec & SHCGEN_SPEC_SLOTS) ==
                       SHCGEN_SPEC_PREFIX(1)) {
                excluded |= SHCGEN_REG_BIT(primary_regs[0]);
            } else if ((move_spec & SHCGEN_SPEC_SLOTS) ==
                       SHCGEN_SPEC_PREFIX(2)) {
                excluded |= SHCGEN_REG_BIT(primary_regs[0]);
                excluded |= SHCGEN_REG_BIT(primary_regs[1]);
            } else if ((move_spec & SHCGEN_SPEC_SLOTS) ==
                       SHCGEN_SPEC_PREFIX(3)) {
                excluded |= SHCGEN_REG_BIT(primary_regs[0]);
                excluded |= SHCGEN_REG_BIT(primary_regs[1]);
                excluded |= SHCGEN_REG_BIT(primary_regs[2]);
            } else if ((move_spec & SHCGEN_SPEC_SLOTS) ==
                       SHCGEN_SPEC_PREFIX(4)) {
                excluded |= SHCGEN_REG_BIT(primary_regs[0]);
                excluded |= SHCGEN_REG_BIT(primary_regs[1]);
                excluded |= SHCGEN_REG_BIT(primary_regs[2]);
                excluded |= SHCGEN_REG_BIT(primary_regs[3]);
#endif
            }
        }
        if ((move_spec & SHCGEN_SPEC_EXCLUDE_LEFT) != 0 && left != 0) {
            desc = left->desc;
            excluded |= ea_register_mask(SHCGEN_RESULT_EA(desc));
        }
        if ((move_spec & SHCGEN_SPEC_EXCLUDE_EXTRA0) != 0 && extra0 != 0) {
            excluded |= ea_register_mask(extra0);
        }
        if ((move_spec & SHCGEN_SPEC_EXCLUDE_RIGHT) != 0 && right != 0) {
            desc = right->desc;
            excluded |= ea_register_mask(SHCGEN_RESULT_EA(desc));
        }
        if ((move_spec & SHCGEN_SPEC_EXCLUDE_EXTRA1) != 0 && extra1 != 0) {
            excluded |= ea_register_mask(extra1);
        }
        if ((move_spec & SHCGEN_SPEC_EXCLUDE_THIRD) != 0) {
            if ((child = nth_operand(node, 3)) != 0) {
#if SHC_VC4 && SHC_RELEASE == 5010
                desc = child->desc;
                excluded |= ea_register_mask(SHCGEN_RESULT_EA(desc));
#else
                child_desc = child->desc;
                excluded |= ea_register_mask(SHCGEN_RESULT_EA(child_desc));
#endif
            }
        }
        if ((move_spec & SHCGEN_SPEC_EXCLUDE_FOURTH) != 0) {
            child = nth_operand(node, 4);
            if (child != 0) {
                desc = child->desc;
                excluded |= ea_register_mask(SHCGEN_RESULT_EA(desc));
            }
        }
        first = make_template_operand(
            node, entries[tmpl->move_entry_index[index]].opnd[0],
            g_template_extra_operands);
        second = make_template_operand(
            node, entries[tmpl->move_entry_index[index]].opnd[1],
            g_template_extra_operands);
        // A move between equal operands is left to the scans of later entries,
        // which read all three operands.
        if (operands_equal(first, second) == 0) {
            invalidate_regs_written_by_entry(entries[next_entry++].op, first,
                                             second, 0);
        }
        free_ea(0); // The originals free this third operand, always null.
        excluded |= move_spec & SHCGEN_SPEC_LOW_MASK;
        // choose_move_entry_register excludes the destination's registers where
        // a store or a symbol's load needs them kept. Any other load may form
        // its address in its destination register, so that is left open.
        excluded |= ea_register_mask(first);
        // The retry below doesn't avoid operand_regs.
        first_exclusions = (short)((short)excluded | operand_regs);
        entry = &entries[tmpl->move_entry_index[index]];
        op = entry->op;
        if (op == SHCGEN_MACRO_STORE_POINTER) {
            value_type = SHCGEN_TY_POINTER;
        } else if (op == SHCGEN_MACRO_LOAD_LONG) {
            value_type = SHCGEN_TY_LONG;
        } else if (op == SHCGEN_MACRO_LOAD_ALIGNED ||
                   op == SHCGEN_MACRO_STORE_ALIGNED) {
            value_type = node->type;
            if (SHCGEN_ALIGN_IS_4(value_type)) {
                value_type = SHCGEN_TY_LONG;
            } else if (SHCGEN_ALIGN_IS_2(value_type)) {
                value_type = SHCGEN_TY_SHORT;
            } else {
                value_type = SHCGEN_TY_CHAR;
            }
        } else {
            type_code = (op != SHCGEN_MACRO_STORE_REGISTER) ? entry->opnd[0]
                                                            : entry->opnd[1];
            switch (SHCGEN_OPERAND_DESC(type_code) & SHCGEN_ROLE_MASK) {
            case SHCGEN_ROLE_LEFT:
                value_type = (signed char)node->child->type;
                break;
            case SHCGEN_ROLE_RIGHT:
                value_type =
                    (signed char)(node->child ? node->child->next : 0)->type;
                break;
            case SHCGEN_ROLE_CHILD:
                value_type =
                    (signed char)nth_operand(node, MOVE_CHILD(type_code))->type;
                break;
            default:
                // From R26 on, this tests the operand code itself, an index
                // into g_operand_desc_table, where the role above reads the
                // code's descriptor. R10's code is its own descriptor.
                if ((type_code & SHCGEN_SELECTOR_MASK) ==
                    SHCGEN_OPERAND_PENULTIMATE) {
                    value_type =
                        (signed char)nth_operand(node, count_operands(node) - 1)
                            ->type;
                } else if ((type_code & SHCGEN_SELECTOR_MASK) ==
                           SHCGEN_OPERAND_THIRD_FROM_LAST) {
                    value_type =
                        (signed char)nth_operand(node, count_operands(node) - 2)
                            ->type;
                } else {
                    value_type = (signed char)node->type;
                }
                break;
            }
        }
        if (choose_move_entry_register(
                first, second,
                (short)(slot_kind & SHCGEN_SLOT_GROUP_MASK) | slot, node,
                entries[tmpl->move_entry_index[index]].op, value_type,
                (unsigned int)first_exclusions, account_node) == 0) {
            choose_move_entry_register(
                first, second,
                (short)(slot_kind & SHCGEN_SLOT_GROUP_MASK) | slot, node,
                entries[tmpl->move_entry_index[index]].op, value_type, excluded,
                account_node);
        }
        free_ea(first);
        free_ea(second);
        // This index's primary register counts whether or not the move took a
        // scratch register.
        reg = primary_regs[slot];
#if SHC_RELEASE != 5010
        if (reg != -1) {
            prior_primary_mask |= SHCGEN_REG_MASK32(reg);
        }
        reg = move_regs[slot];
        if (reg >= 0 && reg <= SHC_REG_SP) {
            account_node->desc->temp_regs |= (unsigned short)(1 << reg);
        } else if (reg >= SHC_REG_FR0 && reg <= SHC_REG_FR15) {
            account_node->desc->ftemp_regs |=
                (unsigned short)(1 << (reg - SHC_REG_FR0));
        } else if (reg >= SHC_REG_DR0 && reg <= SHC_REG_DR14) {
            // choose_move_entry_register never chooses a DR, so a DR here is
            // one that the slot held before.
            account_node->desc->ftemp_regs |=
                (unsigned short)SHCGEN_DR_PAIR_BITS(reg);
        }
#else
        // R10 charges every slot, empty or not. x86 takes a shift count modulo
        // 32, so an empty primary slot adds FR15's bit, 31, which no choice
        // reads, and an empty move slot charges FR15. The 16-bit casts keep
        // each bit to its own bank's mask.
        prior_primary_mask |= SHCGEN_REG_BIT(reg);
        account_node->desc->temp_regs |=
            (unsigned short)SHCGEN_REG_BIT(move_regs[slot]);
        account_node->desc->ftemp_regs |=
            (unsigned short)SHCGEN_REG_BIT(move_regs[slot] - SHC_REG_FR0);
#endif
    }
    // VC6 builds the originals of R04 and later only with op taken in the
    // loop's test: otherwise 205 of 2294 bytes differ. VC4.1 builds the earlier
    // ones only with it taken in the body.
#if SHC_VC6
    while ((op = entries[next_entry].op) != SHCGEN_TEMPLATE_END) {
        entry = &entries[next_entry];
#else
    while (entries[next_entry].op != SHCGEN_TEMPLATE_END) {
        entry = &entries[next_entry];
        op = entry->op;
#endif
        if ((op >= SHC_OP_JUMP && op <= SHC_OP_JUMPF) || op == SHC_OP_LABEL) {
            first = 0;
        } else if (op == SHC_OP_CALL) {
            first = make_call_routine_operand(entry->opnd[0], node);
        } else {
            first = make_template_operand(node, entry->opnd[0],
                                          g_template_extra_operands);
        }
        second = make_template_operand(node, entry->opnd[1],
                                       g_template_extra_operands);
        third = make_template_operand(node, entry->opnd[2],
                                      g_template_extra_operands);
        invalidate_regs_written_by_entry(entry->op, first, second, third);
        free_ea(first);
        free_ea(second);
        free_ea(third);
        next_entry++;
    }
}
