// The dispatcher, which plans a node by its operator's handler and then the
// transfer of its result.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_expr.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"

int SHC_CDECL prepare_handler_index(short op)
{
    int handler_index;

    if (op == SHCGEN_IL_NULL) {
        handler_index = -1;
    } else {
        handler_index = (int)op - SHCGEN_IL_CAST;
        if (handler_index < 0) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_PREPARE_HANDLER);
        } else {
            handler_index = (int)g_prepare_handler_index_by_op[handler_index];
            if (handler_index < 0 ||
                handler_index > SHCGEN_PREPARE_HANDLER_COUNT - 1) {
                SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_PREPARE_HANDLER);
            }
        }
    }
    return handler_index;
}

// The registers a transfer to dest leaves out when its first try fails: those
// of the value and of dest. A push, or a load into a target register, retries
// with the value's left out alone.
#define TRANSFER_RETRY(desc)                                                   \
    (ea_register_mask(&(desc)->dest) | ea_register_mask(&(desc)->value))

#define R4_TO_R15 0xfff0
#define ALL_BUT_R0_TO_R3 0xfffffff0U

// The registers a transfer's first try leaves out: all but the R0..R3 that
// desc's busy_regs leaves free. TRANSFER_EXCLUSIONS sets every FPR's bit by
// sign-extending R15's. TRANSFER_BANKS gives the same mask, as ALL_BUT_R0_TO_R3
// covers the fbusy_regs it shifts in. VC4.1 and VC6 build the originals only
// with that shift.
#define TRANSFER_EXCLUSIONS(desc)                                              \
    ((unsigned int)(short)((desc)->busy_regs | R4_TO_R15))
#define TRANSFER_BANKS(desc)                                                   \
    ((((unsigned int)(short)(desc)->fbusy_regs) << 16) |                       \
     (unsigned int)(short)(desc)->busy_regs | ALL_BUT_R0_TO_R3)

// Record a tracked FPSCR.PR in d. R10 tracks none, and its descriptors have no
// fpscr_pr.
#if SHC_RELEASE == 5010
#define RECORD_PR(d) ((void)0)
#else
#define RECORD_PR(d)                                                           \
    {                                                                          \
        if (SHCGEN_TRACK_PR(g_request)) {                                      \
            (d)->fpscr_pr = g_fpscr_pr;                                        \
        }                                                                      \
    }
#endif

// KEEP_KIND and RESULT_KIND give the kind of the result's type, and
// CHARGE_LOAD_REGISTER marks the register of a discarded load as busy. VC4.1
// builds R10 to R03 only with type_kind and addr_desc holding what they read.
// VC6 builds R04 to R13 only with each read afresh: from VC4.1's, R04 has 1742
// bytes for 1740.
#if SHC_VC4
#define KEEP_KIND(type)                                                        \
    (type_kind = (unsigned char)((type) & SHCGEN_TY_KIND_MASK))
#define RESULT_KIND type_kind
#define CHARGE_LOAD_REGISTER(reg)                                              \
    {                                                                          \
        addr_desc = node->desc;                                                \
        reg_bit = (unsigned short)SHCGEN_REG_BIT(reg);                         \
        addr_desc->busy_regs |= reg_bit;                                       \
    }
#else
#define KEEP_KIND(type) ((void)0)
#define RESULT_KIND (node->type & SHCGEN_TY_KIND_MASK)
#define CHARGE_LOAD_REGISTER(reg)                                              \
    {                                                                          \
        reg_bit = (unsigned short)SHCGEN_REG_BIT(reg);                         \
        node->desc->busy_regs |= reg_bit;                                      \
    }
#endif

void SHC_CDECL prepare_node(shcgen_node *node)
{
    void *type_selector;
    void *pair_selector;
    int handler_index;
    shcgen_node *parent;
    shcgen_node_desc *desc;
    shcgen_ea *operand;
    shcgen_prepare_handler handler;
    signed char handler_kind;
    unsigned char transfer_type;
    short addr_reg;
    unsigned short reg_bit;
    signed char node_op;
#if SHC_VC4
    unsigned char type_kind;
    shcgen_node_desc *addr_desc;
#endif

    node_op = (signed char)node->op;
    handler_index = prepare_handler_index(node_op);
    parent = node->parent;
    RECORD_PR(node->desc);
    if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&
        node->desc->usage == SHCGEN_USE_CONDITION &&
        !SHCGEN_DOUBLE_IN_REGS(g_request)) {
        node->desc->eval_flags |= SHCGEN_PUSH_RESULT;
    }
    desc = node->desc;
    // emit_node_code skips the same nodes: discarded ones without side effects,
    // but for a comma's operands.
    if (desc->usage != SHCGEN_USE_DISCARD ||
        (desc->eval_flags & SHCGEN_HAS_SIDE_EFFECTS) != 0 ||
        parent->op == SHCGEN_IL_COMMA) {
        if (handler_index != -1) {
            if ((desc->selection_flags & SHCGEN_FMAC_PAIR) != 0) {
                prepare_float_multiply_add(node);
            } else {
                handler_kind = g_prepare_handler_kind[handler_index];
                if (handler_kind == SHCGEN_HANDLER_FUNCTION) {
                    union {
                        void *data;
                        shcgen_prepare_handler function;
                    } entry;
                    entry.data = g_prepare_handler_table[handler_index];
                    handler = entry.function;
                    (*handler)(node);
                } else if (handler_kind == SHCGEN_SELECT_TYPE) {
                    prepare_operator_by_template(
                        node, g_prepare_handler_table[handler_index],
                        SHCGEN_SELECT_TYPE);
                } else if (handler_kind == SHCGEN_SELECT_PAIR) {
                    prepare_operator_by_template(
                        node, g_prepare_handler_table[handler_index],
                        SHCGEN_SELECT_PAIR);
                } else {
                    // select_cpu_variant fills only the selector of its row's
                    // layout, which its result names.
                    if (select_cpu_variant(
                            g_prepare_handler_table[handler_index],
                            &type_selector, &pair_selector) != 0) {
                        prepare_operator_by_template(node, type_selector,
                                                     SHCGEN_SELECT_TYPE);
                    } else {
                        prepare_operator_by_template(node, pair_selector,
                                                     SHCGEN_SELECT_PAIR);
                    }
                }
            }
        }
        if ((node->type & SHCGEN_TY_VOLATILE) != 0 &&
            (node->desc->value.type & SHC_EA_MODE_MASK) != 0) {
            node->desc->value.type |= SHC_EA_VOLATILE;
        }
        // An indirect result is stored through addr_reg, which emission loads
        // from dest as a pointer. addr_reg_ea names the register, and the
        // transfer moves the value to mem_ea, @addr_reg.
        if ((node->desc->emit_flags & SHCGEN_INDIRECT_RESULT) != 0) {
            if ((node->desc->value.type & SHC_EA_MODE_MASK) != 0) {
                addr_reg = choose_general_register(
                    (int)ea_register_mask(&node->desc->value),
                    ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT)
                        ? SHCGEN_R1_MASK
                        : (short)node->desc->pref_regs,
                    0);
                SHCGEN_TAKE_TEMP_GPR(node->desc, addr_reg);
                node->desc->addr_reg_ea = alloc_zeroed((int)sizeof(shcgen_ea));
                fill_ea(node->desc->addr_reg_ea, SHC_EA_REG, addr_reg, -1, 0, 0,
                        0);
                node->desc->addr_reg = (signed char)addr_reg;
                node->desc->mem_ea = copy_ea(node->desc->addr_reg_ea);
                node->desc->mem_ea->type =
                    SHCGEN_DEREF_REGISTER(node->desc->mem_ea->type);
                plan_operand_transfer(
                    &node->desc->value, node->desc->mem_ea,
                    SHCGEN_SLOT_TRANSFER, node, SHCGEN_MACRO_MOVE,
                    (signed char)node->type, TRANSFER_EXCLUSIONS(node->desc),
                    ea_register_mask(&node->desc->value), node);
            }
        } else if ((node->desc->value.type & SHC_EA_MODE_MASK) != 0) {
            if ((node->desc->dest.type & SHC_EA_MODE_MASK) != 0) {
                if (operands_equal(&node->desc->value, &node->desc->dest) ==
                    0) {
                    transfer_type = node->type;
                    KEEP_KIND(transfer_type);
                    // An array moves as a pointer to it, except into
                    // an array assignment. A struct moves as a pointer
                    // where dest is a register.
                    if ((RESULT_KIND == SHCGEN_TY_ARRAY &&
                         (parent->op != SHCGEN_IL_ASSIGN ||
                          (parent->type & SHCGEN_TY_KIND_MASK) !=
                              SHCGEN_TY_ARRAY)) ||
                        (RESULT_KIND == SHCGEN_TY_STRUCT &&
                         (node->desc->dest.type & SHC_EA_MODE_MASK) ==
                             SHC_EA_REG)) {
                        transfer_type = SHCGEN_TY_POINTER;
                    }
                    // Under an assignment, the transfer's scratch
                    // registers are charged to parent, though node's
                    // transfer slots hold them.
                    if (parent->op == SHCGEN_IL_ASSIGN) {
                        plan_operand_transfer(
                            &node->desc->value, &node->desc->dest,
                            SHCGEN_SLOT_TRANSFER, node, SHCGEN_MACRO_MOVE,
                            (signed char)transfer_type,
                            TRANSFER_BANKS(node->desc),
                            TRANSFER_RETRY(node->desc), parent);
                    } else if (RESULT_KIND == SHCGEN_TY_STRUCT &&
                               (node->desc->dest.type & SHC_EA_MODE_MASK) ==
                                   SHC_EA_REG) {
                        plan_operand_transfer(&node->desc->value,
                                              &node->desc->dest,
                                              SHCGEN_SLOT_TRANSFER, node,
                                              SHCGEN_MACRO_LOAD_ADDRESS,
                                              (signed char)transfer_type,
                                              TRANSFER_EXCLUSIONS(node->desc),
                                              TRANSFER_RETRY(node->desc), node);
                    } else {
                        plan_operand_transfer(
                            &node->desc->value, &node->desc->dest,
                            SHCGEN_SLOT_TRANSFER, node, SHCGEN_MACRO_MOVE,
                            (signed char)transfer_type,
                            TRANSFER_EXCLUSIONS(node->desc),
                            TRANSFER_RETRY(node->desc), node);
                    }
                }
            } else if ((node->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
                plan_operand_transfer(
                    &node->desc->value, &g_ea_push, SHCGEN_SLOT_TRANSFER, node,
                    SHCGEN_MACRO_PUSH, (signed char)node->type,
                    TRANSFER_EXCLUSIONS(node->desc),
                    ea_register_mask(&node->desc->value), node);
            } else if ((node->desc->eval_flags & SHCGEN_FORCE_VALUE_PUSH) !=
                       0) {
                plan_operand_transfer(
                    &node->desc->value, &g_ea_push, SHCGEN_SLOT_FORCED_PUSH,
                    node, SHCGEN_MACRO_PUSH, (signed char)node->type,
                    TRANSFER_EXCLUSIONS(node->desc),
                    ea_register_mask(&node->desc->value), node);
            } else if (node->desc->target_regs != 0) {
                operand = alloc_zeroed((int)sizeof(*operand));
                fill_ea(operand, SHC_EA_REG,
                        mask_to_register((short)node->desc->target_regs), -1, 0,
                        0, 0);
                plan_operand_transfer(
                    &node->desc->value, operand, SHCGEN_SLOT_TRANSFER, node,
                    SHCGEN_MACRO_LOAD_REGISTER, (signed char)node->type,
                    TRANSFER_EXCLUSIONS(node->desc),
                    ea_register_mask(&node->desc->value), node);
                free_ea(operand);
            } else if (node->desc->ftarget_regs != 0) {
                operand = alloc_zeroed((int)sizeof(*operand));
                fill_ea(operand, SHC_EA_REG,
                        float_mask_to_register((short)node->desc->ftarget_regs),
                        -1, 0, 0, 0);
                plan_operand_transfer(
                    &node->desc->value, operand, SHCGEN_SLOT_TRANSFER, node,
                    SHCGEN_MACRO_LOAD_REGISTER, (signed char)node->type,
                    TRANSFER_BANKS(node->desc),
                    ea_register_mask(&node->desc->value), node);
                free_ea(operand);
            }
        }
    }
    // A constant's branch is known without a test, so a double condition gives
    // back the SHCGEN_PUSH_RESULT it got on entry.
    if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&
        node->desc->usage == SHCGEN_USE_CONDITION &&
        node->desc->opnd_class == SHCGEN_OPND_CONSTANT &&
        !SHCGEN_DOUBLE_IN_REGS(g_request)) {
        node->desc->eval_flags &= (unsigned char)~SHCGEN_PUSH_RESULT;
    }
    // A branch on node needs registers to test its value, unless node branches
    // by itself. The comparisons, &&, ||, the comma, ! and ?: do, but for one
    // whose template is skipped.
    if (node->desc->usage == SHCGEN_USE_CONDITION &&
        (((node_op < SHCGEN_IL_EQ || node_op > SHCGEN_IL_COMMA) &&
          node_op != SHCGEN_IL_NOT && node_op != SHCGEN_IL_COND) ||
         (node->desc->emit_flags & SHCGEN_SKIP_TEMPLATE) != 0)) {
        assign_condition_value_registers(node);
    }
    // emit_node_code still loads a discarded variable, dereference or member
    // with side effects, into template_regs[0].
    if (node->desc->usage == SHCGEN_USE_DISCARD &&
        (node->desc->eval_flags & SHCGEN_HAS_SIDE_EFFECTS) != 0 &&
        ((node_op == SHCGEN_IL_ID &&
          (node->desc->emit_flags & SHCGEN_SKIP_TEMPLATE) != 0) ||
         node_op == SHCGEN_IL_ASTER || node_op == SHCGEN_IL_QUALIFY)) {
        addr_reg = choose_general_register((short)node->desc->busy_regs, 0, 0);
        if (addr_reg == -1) {
            addr_reg = choose_general_register(0, SHCGEN_REMAP_REG_MASK, 0);
        }
        node->desc->template_regs[0] = (signed char)addr_reg;
        CHARGE_LOAD_REGISTER(addr_reg);
        g_used_gpr_mask |= node->desc->busy_regs;
        node->desc->temp_regs |= reg_bit;
        invalidate_register_contents((unsigned int)(short)reg_bit);
    }
    if (node->child != 0 &&
        (node->child->desc->eval_flags & SHCGEN_HAS_DEREF) != 0 &&
        node->child->desc->usage == SHCGEN_USE_LOCATION) {
        forget_variables_in_registers(SHCGEN_BRANCH_CLOBBERS);
    }
    if ((node->desc->eval_flags & SHCGEN_HAS_DEREF) != 0 && parent != 0 &&
        parent->desc != 0) {
        parent->desc->eval_flags |= SHCGEN_HAS_DEREF;
    }
    if (node->op == SHCGEN_IL_COND || node->op == SHCGEN_IL_AND ||
        node->op == SHCGEN_IL_OR) {
        node->desc->emit_flags |= SHCGEN_NO_DEFER_POST;
    }
    // node takes the temporaries of its first two operands here, though each
    // operand that came through this function has passed up its own below.
    if (node->child != 0) {
        node->desc->temp_regs |= node->child->desc->temp_regs;
        node->desc->ftemp_regs |= node->child->desc->ftemp_regs;
        if (SHCGEN_SECOND_CHILD(node) != 0) {
            node->desc->temp_regs |= SHCGEN_SECOND_CHILD(node)->desc->temp_regs;
            node->desc->ftemp_regs |=
                SHCGEN_SECOND_CHILD(node)->desc->ftemp_regs;
        }
    }
    if (parent != 0 && parent->desc != 0) {
        parent->desc->temp_regs |= node->desc->temp_regs;
        parent->desc->ftemp_regs |= node->desc->ftemp_regs;
        parent->desc->cached_regs |= node->desc->cached_regs;
        parent->desc->reused_regs |= node->desc->reused_regs;
        parent->desc->fcached_regs |= node->desc->fcached_regs;
        parent->desc->freused_regs |= node->desc->freused_regs;
        // VC4.1 builds R26 and R32 only with node's frame_low read into a local
        // first, and R10, R28, R01 and R03 only without.
#if SHC_VC4 && (SHC_RELEASE == 5026 || SHC_RELEASE == 5031 ||                  \
                SHC_RELEASE == 5032)
        {
            int child_low = node->desc->frame_low;

            if (parent->desc->frame_low > child_low) {
                parent->desc->frame_low = child_low;
            }
        }
#else
        if (node->desc->frame_low < parent->desc->frame_low) {
            parent->desc->frame_low = node->desc->frame_low;
        }
#endif
        if ((node->desc->emit_flags & SHCGEN_NO_DEFER_POST) != 0) {
            parent->desc->emit_flags |= SHCGEN_NO_DEFER_POST;
        }
    }
    RECORD_PR(node->desc);
}
