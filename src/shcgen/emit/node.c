// Emission of a node: its code, its operands and template, and what its result
// needs after them.
#include "shcgen_addr.h"
#include "shcgen_call.h"
#include "shcgen_crt.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_fold.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"
#include "shcgen_select.h"
#include "shcgen_tree.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// The addressing mode of d's dest, 0 where there is none. VC4.1 builds R10's
// and R03's originals only where the first read keeps it in mode for the two
// after it. Read each time, it is in DL, with emit_flags in AL, and the
// originals have them the other way round.
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5103)
#define READ_DEST_MODE(d, mode) ((mode) = (d)->dest.type & SHC_EA_MODE_MASK)
#define DEST_MODE(d, mode) (mode)
#else
#define READ_DEST_MODE(d, mode) ((d)->dest.type & SHC_EA_MODE_MASK)
#define DEST_MODE(d, mode) READ_DEST_MODE(d, mode)
#endif

void SHC_CDECL emit_node_code(shcgen_node *node)
{
    shcgen_ea *operands[SHCGEN_OPERAND_SLOTS];
    shcgen_node_desc *desc;
    shcgen_emit_handler handler;
    shcgen_tmpl_header *tmpl;
    unsigned char op;
    signed char saved_type;
    signed char *type_slot;
    unsigned char base_type;
    shcgen_ea *load_reg;
    unsigned char dest_mode;
    unsigned char nested_release;
#if defined(SHC_SF3)
    int or_index_owner = shcgen_or_index_begin(node);
#endif

    if (node->desc->usage != SHCGEN_USE_DISCARD ||
        (node->desc->eval_flags & SHCGEN_HAS_SIDE_EFFECTS) != 0 ||
        node->parent->op == SHCGEN_IL_COMMA) {
        if (node->op < SHCGEN_IL_CAST || node->op > SHCGEN_IL_COND) {
            report_stage_message(SHCGEN_MSG_BAD_OPERATOR, g_msg_filn,
                                 g_msg_line, g_msg_listno, 0);
        }
        // SHCGEN_NO_DEFER_POST keeps emit_node_operands_and_template from
        // marking a post-increment or post-decrement for SHCPEP, the peephole
        // stage, to defer. A child whose value goes straight to its parent, or
        // to it through a scratch register, takes the flag from the parent.
        if (node->parent != 0 && (desc = node->parent->desc) != 0 &&
            (desc->emit_flags & SHCGEN_NO_DEFER_POST) != 0 &&
            (desc = node->desc)->usage == SHCGEN_USE_VALUE &&
            (desc->eval_flags & SHCGEN_PUSH_RESULT) == 0 &&
            desc->target_regs == 0 &&
            ((dest_mode =
                  (unsigned char)(desc->dest.type & SHC_EA_MODE_MASK)) == 0 ||
             (dest_mode == SHC_EA_REG &&
              SHCGEN_IS_TEMP_REG(desc->dest.base)))) {
            desc->emit_flags |= SHCGEN_NO_DEFER_POST;
        }
        if ((node->desc->selection_flags & SHCGEN_FMAC_PAIR) != 0) {
            if ((node->op == SHCGEN_IL_ADD || node->op == SHCGEN_IL_A_ADD) &&
                SHCGEN_FPU_LEVEL() != 0) {
                emit_fmac_node_code(node);
            } else {
                report_stage_message(SHCGEN_MSG_BAD_OPERATOR, g_msg_filn,
                                     g_msg_line, g_msg_listno, 0);
            }
        } else {
            handler = g_emit_handler_by_op[node->op];
            if (handler == 0) {
                report_stage_message(SHCGEN_MSG_BAD_OPERATOR, g_msg_filn,
                                     g_msg_line, g_msg_listno, 0);
            } else if (handler != SHCGEN_SKIP_OPERATOR_HANDLER) {
                if (node->op == SHCGEN_IL_ARG && node->desc->builtin != 0 &&
                    node->desc->builtin != SHCGEN_BUILTIN_ASM) {
                    emit_node_operands_and_template(node);
                } else {
                    (*handler)(node);
                }
            }
        }
        // A result goes on from here in one of two ways. With
        // SHCGEN_INDIRECT_RESULT it is stored through the address that
        // load_node_address_register loads. Otherwise
        // move_node_result_to_destination moves it to its dest or the stack, or
        // to a target register where it has no dest. The same call moves a
        // saved operand to its push or to saved_reg_ea. A dest alone doesn't
        // call it with SHCGEN_SKIP_DEST_MOVE.
        desc = node->desc;
        if ((desc->emit_flags & SHCGEN_INDIRECT_RESULT) != 0) {
            if ((desc->value.type & SHC_EA_MODE_MASK) != 0 &&
                (desc->dest.type & SHC_EA_MODE_MASK) != 0) {
                load_node_address_register(node);
                store_node_value_through_address(node);
            }
        } else if (((desc->value.type & SHC_EA_MODE_MASK) != 0 &&
                    ((READ_DEST_MODE(desc, dest_mode) != 0 &&
                      (desc->emit_flags & SHCGEN_SKIP_DEST_MOVE) == 0) ||
                     (desc->eval_flags & SHCGEN_PUSH_RESULT) != 0 ||
                     (desc->eval_flags & SHCGEN_FORCE_VALUE_PUSH) != 0 ||
                     (desc->ftarget_regs != 0 &&
                      DEST_MODE(desc, dest_mode) == 0) ||
                     (desc->target_regs != 0 &&
                      DEST_MODE(desc, dest_mode) == 0))) ||
                   (SHCGEN_EA_MODE_OR_NONE(desc->saved_ea) != 0 &&
                    (SHCGEN_EA_MODE_OR_NONE(desc->saved_reg_ea) != 0 ||
                     (desc->emit_flags & SHCGEN_PUSH_SAVED) != 0))) {
            move_node_result_to_destination(node);
        }
        // A condition branches on its value here unless its handler did. The
        // children of !, ?: and comma branch for them. A comparison, && and ||
        // branch themselves, but not with SHCGEN_SKIP_TEMPLATE.
        op = node->op;
        if (node->desc->usage == SHCGEN_USE_CONDITION && op != SHCGEN_IL_NOT &&
            op != SHCGEN_IL_COND && op != SHCGEN_IL_COMMA &&
            ((op != SHCGEN_IL_EQ && op != SHCGEN_IL_NE && op != SHCGEN_IL_LE &&
              op != SHCGEN_IL_GE && op != SHCGEN_IL_LT && op != SHCGEN_IL_GT &&
              op != SHCGEN_IL_AND && op != SHCGEN_IL_OR) ||
             (node->desc->emit_flags & SHCGEN_SKIP_TEMPLATE) != 0)) {
            emit_branch_on_node_value(node);
        }
        desc = node->desc;
        if (desc->usage == SHCGEN_USE_DISCARD &&
            (desc->eval_flags & SHCGEN_HAS_SIDE_EFFECTS) != 0 &&
            (op == SHCGEN_IL_ASTER || op == SHCGEN_IL_QUALIFY ||
             (op == SHCGEN_IL_ID &&
              (desc->emit_flags & SHCGEN_SKIP_TEMPLATE) != 0))) {
            signed char type;

            // A discarded dereference, member or variable with side effects is
            // still read, into template_regs[0], the one register that its
            // planning reserved. The load's destination and its scratch are
            // separate operands for it, since each is freed below.
            operands[0] = &desc->value;
            operands[1] =
                new_ea_operand(SHC_EA_REG, desc->template_regs[0], -1, 0, 0, 0);
            operands[2] = new_ea_operand(
                SHC_EA_REG, node->desc->template_regs[0], -1, 0, 0, 0);
            // The load reads one unit of a struct or array, as wide as its
            // alignment. It reads a double, a long double or an FPU float as a
            // long. node->type holds that unit's type until it is done. Through
            // type_slot VC4 keeps saved_type in memory, as the originals do.
            type = (signed char)node->type;
            type_slot = &saved_type;
            *type_slot = type;
            if ((type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
                (type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
                if (SHCGEN_ALIGN_IS_1(type)) {
                    node->type = SHCGEN_TY_CHAR;
                } else if (SHCGEN_ALIGN_IS_2(type)) {
                    node->type = SHCGEN_TY_SHORT;
                } else if (SHCGEN_ALIGN_IS_4(type)) {
                    node->type = SHCGEN_TY_INT;
                }
            } else {
                if ((base_type = type & SHCGEN_TY_BASE_MASK) ==
                        SHCGEN_TY_DOUBLE ||
                    base_type == SHCGEN_TY_LONG_DOUBLE) {
                    node->type = SHCGEN_TY_INT;
                } else if (SHCGEN_FPU_LEVEL() != 0 &&
                           base_type == SHCGEN_TY_FLOAT) {
                    node->type = SHCGEN_TY_INT;
                }
            }
            tmpl = select_transfer_template(
                1, SHCGEN_TRANSFER_LOAD, operands[0], operands[1], operands[2],
                (signed char)node->type, node->desc->usage, node);
            if (tmpl != 0) {
                SHCGEN_CLEAR_OPERANDS_FROM_3(operands)
                emit_template_record_sequence_for_node(
                    node, tmpl->entries, operands, (signed char)node->type);
            }
            // load_reg keeps operands[1] across the restore, as the originals
            // do. With operands[1] freed directly, VC4's function is 1 to 8
            // bytes longer. In R10, 23 of the original's 1206 bytes differ. VC6
            // builds from either.
            load_reg = operands[1];
            node->type = *type_slot;
            free_ea(load_reg);
            free_ea(operands[2]);
        }
    }
    // nested_release marks the ADD for SHCPEP. emit_call_node makes the same
    // test for a call's arguments.
    if (node->desc->usage == SHCGEN_USE_DISCARD &&
        (tmpl = node->desc->tmpl) != 0 &&
        (tmpl->flags & SHCGEN_TMPL_DISCARD_STACK_8) != 0) {
        nested_release = (unsigned char)(g_nested_operand_emit == 1 ||
                                         g_stmt_pushed_operand == 1);
        operands[0] = copy_ea(&g_ea_imm8);
        operands[1] = copy_ea(&g_ea_r15);
        emit_psd_for_node(SHC_OP_ADD, -1, nested_release, SHC_SIZE_LONG,
                          operands[0], operands[1], 0);
    }
#if defined(SHC_SF3)
    shcgen_or_index_end(or_index_owner);
#endif
}

#if SHC_RELEASE >= 5111

// Whether the statement reads reg's value from the register cache, as
// g_stmt_reused_regs records. That mask holds GPRs, sign-extended, so an FR
// or DR counts only where R15's bit is set.
#if defined(_MSC_VER)
static __forceinline int statement_reuses_register(signed char reg)
#else
static int statement_reuses_register(signed char reg)
#endif
{
    unsigned int mask;

    if (reg <= SHC_REG_FR15 && reg >= 0) {
        mask = SHCGEN_REG_BIT(reg);
    } else {
        mask = (unsigned int)(SHCGEN_REG_BIT(reg - SHC_REG_DR0) |
                              SHCGEN_REG_BIT(reg - SHC_REG_DR0 + 1))
               << 16;
    }
    return (mask & (unsigned int)(int)g_stmt_reused_regs) != 0;
}
#endif

#define VALUE_LABEL(d) ((d)->value.labels != 0 ? (d)->value.labels->lab0 : 0)

// VC6 builds the originals of R04 and later only with the walk's step, end and
// first in one struct, which keeps them together across the nth_operand
// calls.
#if SHC_VC6
#define OPERAND_STEP range.step
#define OPERAND_END range.end
#define OPERAND_FIRST range.first
#else
#define OPERAND_STEP step
#define OPERAND_END end
#define OPERAND_FIRST first
#endif

void SHC_CDECL emit_node_operands_and_template(shcgen_node *node)
{
#if SHC_VC6
    struct {
        int step;
        int end;
        int first;
    } range;
#endif
    int n;
#if !SHC_VC6
    int first;
    int end;
    int step;
#endif
    signed char saved_nested_emit;
    short pop_regs_left;
    shcgen_tmpl_header *tmpl;
#if SHC_RELEASE >= 5103
    shcgen_node *callee;
#endif
    short regs_left;
    shcgen_ea *operands[SHCGEN_OPERAND_SLOTS];
    unsigned short reg_bit;
    unsigned short pop_reg_bit;
    shcgen_node_desc *desc;

    SHCGEN_HOST_INIT(saved_nested_emit, 0);
    desc = node->desc;
    if (((desc->emit_flags & SHCGEN_SKIP_TEMPLATE) == 0 && desc->tmpl != 0 &&
         (desc->tmpl->flags & SHCGEN_TMPL_EMITS_OPERANDS) == 0) ||
        (desc->emit_flags & SHCGEN_FORCE_OPERANDS) != 0) {
        if ((desc->eval_flags & SHCGEN_RIGHT_FIRST) != 0) {
            n = count_operands(node);
            OPERAND_END = 0;
            OPERAND_STEP = -1;
        } else {
            // nth_operand counts from 1, so end is one past the last operand.
            // The walk leaves out E_ARG, an ARG's last child.
            if (node->op == SHCGEN_IL_ARG) {
                OPERAND_END = count_operands(node);
            } else {
                OPERAND_END = count_operands(node) + 1;
            }
            n = 1;
            OPERAND_STEP = 1;
        }
        tmpl = node->desc->tmpl;
        // An operand that tmpl pushes is still on the stack while a later
        // operand's call releases its arguments. g_nested_operand_emit marks
        // such a release nested.
        if (tmpl != 0 && tmpl->push_mode != 0) {
            saved_nested_emit = g_nested_operand_emit;
            g_nested_operand_emit = 1;
        }
        OPERAND_FIRST = n;
        while (n != OPERAND_END) {
#if SHC_RELEASE >= 5103
            if (OPERAND_FIRST == n) {
                SHCGEN_ADD_BUSY_REGS(nth_operand(node, n), node);
            } else {
                SHCGEN_ADD_BUSY_REGS(nth_operand(node, n),
                                     nth_operand(node, n - OPERAND_STEP));
            }
#endif
            emit_node_code(nth_operand(node, n));
            // An operand's address register is loaded once the next operand is
            // emitted. The last operand's isn't loaded here, and a CALL's
            // operands load none. The one operand of an increment or a
            // decrement loads its own at once.
            if (OPERAND_FIRST != n && node->op != SHCGEN_IL_CALL) {
                load_node_address_register(nth_operand(node, n - OPERAND_STEP));
            } else if ((signed char)node->op >= SHCGEN_IL_PRI &&
                       (signed char)node->op <= SHCGEN_IL_POD) {
                load_node_address_register(nth_operand(node, n));
            }
            n += OPERAND_STEP;
        }
#if SHC_RELEASE >= 5103
        // From R03 on, a CALL that isn't a builtin gets a call record, but for
        // a direct call of _builtin_strcmp. The call is direct where the
        // callee's result is an address of one label, which names the
        // function.
        if (node->op == SHCGEN_IL_CALL && node->desc->builtin == 0) {
            callee = node->child;
            desc = callee->desc;
            if (((SHCGEN_RESULT_EA(desc)->type & SHC_EA_MODE_MASK) ==
                     SHCGEN_EA_DIRECT_MEMORY ||
                 (SHCGEN_RESULT_EA(desc)->type & SHC_EA_MODE_MASK) ==
                     SHC_EA_IMMEDIATE) &&
                SHCGEN_SINGLE_CALL_LABEL(desc)) {
                if (strcmp(g_symbol_table[SHCGEN_ABS_INDEX(VALUE_LABEL(desc))]
                               .name,
                           "_builtin_strcmp") != 0) {
                    record_call_registers(node, node->child);
                }
            } else {
                record_call_registers(node, callee);
            }
        }
#endif
        tmpl = node->desc->tmpl;
        if (tmpl != 0 && tmpl->push_mode != 0) {
            g_nested_operand_emit = saved_nested_emit;
        }
    }

    desc = node->desc;
    if ((desc->emit_flags & SHCGEN_SKIP_TEMPLATE) == 0) {
        if (desc->tmpl != 0) {
            operands[0] = 0;
            operands[1] = 0;
            operands[2] = 0;
            SHCGEN_CLEAR_OPERANDS_FROM_3(operands)
            regs_left = (short)desc->saved_regs;
            if (regs_left != 0) {
                reg_bit = SHCGEN_REG_BIT(SHC_REG_SP);
                do {
                    // VC4.0 builds R01's original only with reg_bit copied to
                    // bit_value and bit_value tested below, though the test of
                    // an unsigned value is always true. The shifting bit then
                    // stays in DI, and the remaining set in BX.
#if SHC_VC4 && SHC_RELEASE == 5101
                    unsigned int bit_value = reg_bit;
#define PUSH_MASK bit_value
#else
#define PUSH_MASK ((int)reg_bit)
#endif
                    if ((PUSH_MASK & (int)regs_left) != 0) {
                        emit_psd_for_node(
                            SHC_OP_MOV, -1, 0, SHC_SIZE_LONG,
                            new_ea_operand(SHC_EA_REG,
                                           (int)mask_to_register(PUSH_MASK), -1,
                                           0, 0, 0),
                            copy_ea(&g_ea_push), 0);
                        regs_left = (short)(regs_left ^ (short)reg_bit);
                    }
#undef PUSH_MASK
#if SHC_VC4 && SHC_RELEASE == 5101
                    if (bit_value >= 0) {
                        reg_bit >>= 1;
                    }
#else
                    reg_bit >>= 1;
#endif
                } while (regs_left != 0);
            }
            desc = node->desc;
            // g_template_value_unused marks the records of a post-increment or
            // post-decrement whose value has no destination and no target
            // register, so that SHCPEP may defer it. The register cache then
            // forgets the value's register at the statement's end. From R11 on,
            // a register that the statement reads from the cache is never
            // marked.
            if ((desc->tmpl->flags & SHCGEN_TMPL_POST_UPDATE) != 0 &&
                (desc->emit_flags & SHCGEN_NO_DEFER_POST) == 0 &&
#if SHC_RELEASE >= 5111
                !statement_reuses_register(desc->value.base) &&
#endif
                (desc->dest.type & SHC_EA_MODE_MASK) == 0 &&
                desc->target_regs == 0) {
                g_template_value_unused = 1;
                g_stmt_invalidate_mask |=
                    (unsigned short)SHCGEN_REG_BIT(node->desc->value.base);
            }
            emit_template_record_sequence_for_node(
                node, node->desc->tmpl->entries, operands,
                (int)(signed char)node->type);
            g_template_value_unused = 0;
            pop_regs_left = (short)node->desc->saved_regs;
            if (pop_regs_left != 0) {
                pop_reg_bit = SHCGEN_R0_MASK;
                do {
                    if (((int)pop_reg_bit & (int)pop_regs_left) != 0) {
                        emit_psd_for_node(SHC_OP_MOV, -1, 0, SHC_SIZE_LONG,
                                          copy_ea(&g_ea_pop),
                                          new_ea_operand(SHC_EA_REG,
                                                         (int)mask_to_register(
                                                             (int)pop_reg_bit),
                                                         -1, 0, 0, 0),
                                          0);
                        pop_regs_left =
                            (short)(pop_regs_left ^ (short)pop_reg_bit);
                    }
                    pop_reg_bit <<= 1;
                } while (pop_regs_left != 0);
            }
        } else {
            report_stage_message(SHCGEN_MSG_MISSING_TEMPLATE, g_msg_filn,
                                 (unsigned int)g_msg_line, (int)g_msg_listno,
                                 0);
        }
    }
}

#undef OPERAND_FIRST
#undef OPERAND_END
#undef OPERAND_STEP

void SHC_CDECL store_node_value_through_address(shcgen_node *node)
{
    shcgen_ea *opnds[SHCGEN_OPERAND_SLOTS];
    shcgen_tmpl_header *tmpl;

    opnds[0] = &node->desc->value;
    opnds[1] = node->desc->mem_ea;
    load_slot_register_operands(SHCGEN_REGS_TRANSFER, node, opnds);
    tmpl = select_transfer_template(0, SHCGEN_TRANSFER_AUTO, opnds[0], opnds[1],
                                    opnds[2], (signed char)node->type,
                                    node->desc->usage, node);
    if (tmpl != 0) {
        emit_template_record_sequence_for_node(node, tmpl->entries, opnds,
                                               (signed char)node->type);
    }
    free_slot_register_operands(SHCGEN_REGS_TRANSFER, opnds);
}

int SHC_CDECL constant_condition_is_zero(shcgen_node *node)
{
    int is_zero;
    shcgen_node_desc *desc;
#if !defined(_MSC_VER)
    unsigned int words[2];
#endif

    is_zero = 0;
    desc = node->desc;
    if ((desc->value.type & SHC_EA_MODE_MASK) != SHC_EA_IMMEDIATE ||
        desc->value.labels == 0) {
        if (!SHCGEN_IS_FLOATING(node->type)) {
            fold_int_eq(&desc->value.disp, g_zero_constant, &is_zero);
        } else {
            switch (node->type & SHCGEN_TY_BASE_MASK) {
            case SHCGEN_TY_FLOAT:
                fold_float_eq((unsigned int *)&desc->value.disp,
                              (unsigned int *)g_zero_constant, &is_zero);
                break;
            case SHCGEN_TY_DOUBLE:
            case SHCGEN_TY_LONG_DOUBLE:
                fold_double_eq(SHCGEN_READ_DOUBLE(words, desc->value),
                               (unsigned int *)g_zero_constant, &is_zero);
                break;
            default:
                report_stage_message(SHCGEN_MSG_BAD_OPERAND_TYPE, g_msg_filn,
                                     (unsigned int)g_msg_line,
                                     (int)g_msg_listno, 0);
                break;
            }
        }
    }
    return is_zero;
}

void SHC_CDECL emit_branch_on_node_value(shcgen_node *node)
{
    shcgen_node_desc *desc;
    signed char opnd_class;
    unsigned char base_type;
    shcgen_tmpl_entry *entries;
    shcgen_ea *opnds[SHCGEN_OPERAND_SLOTS];
    signed char true_op;
    signed char false_op;
    shcgen_ea *label_opnd;

    desc = node->desc;
    opnd_class = desc->opnd_class;
    if (opnd_class == SHCGEN_OPND_CONSTANT) {
        if (constant_condition_is_zero(node) != 0 &&
            node->desc->false_label != 0) {
            label_opnd = new_label_operand(node->desc->false_label);
            emit_psd_for_node(SHC_OP_JUMP, node->desc->cond_regs[0], 0,
                              SHC_SIZE_LONG, label_opnd, 0, 0);
            return;
        }
        if (constant_condition_is_zero(node) == 0 &&
            node->desc->true_label != 0) {
            label_opnd = new_label_operand(node->desc->true_label);
            emit_psd_for_node(SHC_OP_JUMP, node->desc->cond_regs[0], 0,
                              SHC_SIZE_LONG, label_opnd, 0, 0);
            return;
        }
    } else {
        if ((desc->eval_flags & SHCGEN_CONDITION_READY) == 0) {
            base_type = (unsigned char)(node->type & SHCGEN_TY_BASE_MASK);
            if (base_type == SHCGEN_TY_DOUBLE) {
                entries = SHCGEN_DOUBLE_IN_REGS(g_request)
                              ? g_test_double_fpu_entries
                              : g_test_double_soft_entries;
            } else if (base_type == SHCGEN_TY_FLOAT) {
                if (SHCGEN_FPU_LEVEL() != 0) {
                    entries = g_test_float_fpu_entries;
                } else {
                    // SHLL drops the sign bit, so -0.0 tests as zero too.
                    // Only a temporary may be shifted in place. The other
                    // template loads the float into cond_regs[0] first.
                    entries = (opnd_class == SHCGEN_OPND_TEMP)
                                  ? g_test_float_soft_reg_entries
                                  : g_test_float_soft_mem_entries;
                }
            } else if (opnd_class == SHCGEN_OPND_TEMP ||
                       opnd_class == SHCGEN_OPND_FIXED) {
                if (base_type == SHCGEN_TY_CHAR ||
                    base_type == SHCGEN_TY_SHORT) {
                    entries = (opnd_class == SHCGEN_OPND_TEMP)
                                  ? g_test_short_reg_entries
                                  : g_test_short_fixed_reg_entries;
                } else {
                    entries = g_test_int_reg_entries;
                }
            } else if (base_type == SHCGEN_TY_CHAR ||
                       base_type == SHCGEN_TY_SHORT) {
                entries = g_test_short_mem_entries;
            } else {
                entries = g_test_int_mem_entries;
            }
            opnds[0] = 0;
            opnds[1] = 0;
            opnds[2] = 0;
            SHCGEN_CLEAR_OPERANDS_FROM_3(opnds)
            // R10's descriptors have no mode_flags.
#if SHC_RELEASE >= 5026
            if (SHCGEN_TRACK_PR(g_request)) {
                desc->mode_flags |= SHCGEN_EMIT_CONDITION;
            }
#endif
            emit_template_record_sequence_for_node(node, entries, opnds,
                                                   (signed char)node->type);
        }
        // T is set when the value is zero, except after _builtin_tas,
        // whose result T holds.
        if (node->op == SHCGEN_IL_CALL &&
            node->desc->builtin == SHCGEN_BUILTIN_TAS) {
            true_op = SHC_OP_JUMPT;
            false_op = SHC_OP_JUMPF;
        } else {
            true_op = SHC_OP_JUMPF;
            false_op = SHC_OP_JUMPT;
        }
        if (node->desc->true_label != 0) {
            label_opnd = new_label_operand(node->desc->true_label);
            emit_psd_for_node((int)true_op, node->desc->cond_regs[0], 0,
                              SHC_SIZE_LONG, label_opnd, 0, 0);
            return;
        }
        label_opnd = new_label_operand(node->desc->false_label);
        emit_psd_for_node((int)false_op, node->desc->cond_regs[0], 0,
                          SHC_SIZE_LONG, label_opnd, 0, 0);
    }
}
