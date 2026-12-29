#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_template_plan.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// COPY_VALUE copies an operand into n's value, sharing its label list. The
// native build copies the whole operand, which a host's wider label pointer
// can make larger than SHCGEN_EA_WORDS. DISP_ADD adds two displacements. The
// native build adds them as unsigned, so that the sum wraps in 32 bits as the
// original's does.
#if defined(_MSC_VER)
#define COPY_VALUE(n, src) copy_words(&(n)->desc->value, (src), SHCGEN_EA_WORDS)
#define DISP_ADD(a, b) ((a) + (b))
#else
#define COPY_VALUE(n, src) ((n)->desc->value = *(src))
#define DISP_ADD(a, b) ((int)((unsigned int)(a) + (unsigned int)(b)))
#endif

// The rules g_add_fold_kind gives a pair of operand classes, and the
// address each makes:
//
//   ADD_KEEP_LEFT, ADD_KEEP_RIGHT   the named operand's mode, with the
//                                   other's displacement and labels added
//   ADD_LEFT_BASE, ADD_RIGHT_BASE   @(R0,Rn) if
//                                   fold_large_displacement_into_r0_index
//                                   makes it, else @(disp,Rn) on the named
//                                   operand's register
//   ADD_REG_SYMBOL                  @(R0,Rn) the same way, else for a sum
//                                   of array type @(disp,Rn)
//   ADD_R0_INDEX, ADD_TWO_REGS      @(R0,Rn) of the two registers, one of
//                                   them R0 already for ADD_R0_INDEX
//   ADD_LOAD_RIGHT, ADD_LOAD_LEFT,  @(R0,Rn) or @(disp,Rn), once the
//   ADD_LOAD_BOTH                   operands named, values in memory, are
//                                   loaded into registers

#define ADD_KEEP_LEFT 1
#define ADD_KEEP_RIGHT 2
#define ADD_R0_INDEX 3
#define ADD_LEFT_BASE 4
#define ADD_RIGHT_BASE 5
#define ADD_REG_SYMBOL 6
#define ADD_TWO_REGS 7
#define ADD_LOAD_RIGHT 8
#define ADD_LOAD_LEFT 9
#define ADD_LOAD_BOTH 10

// Whether a dereference of type t lets a sum index with R0 or load an
// operand. Integers, pointers and floats do.
#define INDEXABLE_TYPE(t)                                                      \
    (((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||                       \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER ||                       \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT)

// Mark node's value an address and set result to SHCGEN_FOLD_MATCHED. VC6
// builds R04 and later only with result set first, and VC4 the earlier
// releases only with it set last.
#if SHC_VC6
#define FINISH_INDEXED_SUM(node, result)                                       \
    do {                                                                       \
        (result) = SHCGEN_FOLD_MATCHED;                                        \
        (node)->desc->value.type |= SHCGEN_EA_ADDRESS;                         \
    } while (0)
#else
#define FINISH_INDEXED_SUM(node, result)                                       \
    do {                                                                       \
        (node)->desc->value.type |= SHCGEN_EA_ADDRESS;                         \
        (result) = SHCGEN_FOLD_MATCHED;                                        \
    } while (0)
#endif

// In fold_address_add, the op of the node that stores through the sum, where it
// is tested again. VC4.1 builds R26's original only from store_op, which holds
// it. Those of R10, and of R04 and later, build only with the op read again.
// The rest build from either.
#if SHC_VC4 && SHC_RELEASE == 5026
#define STORE_OP store_op
#else
#define STORE_OP ((signed char)grandparent->op)
#endif

short SHC_CDECL fold_address_add(shcgen_node *node, shcgen_node *left,
                                 shcgen_node *right)
{
    short left_class;
    short right_class;
    short fold_result;
    shcgen_ea *left_ea;
    shcgen_ea *right_ea;
    const shcgen_node *parent;
    short register_class;
    shcgen_ea *const_ea;
    shcgen_node *const_node;
    int saved_content_hit;
    const shcgen_node *grandparent;
    signed char store_op;
    short reg;
    int displacement;

    SHCGEN_HOST_INIT(const_ea, 0);
    SHCGEN_HOST_INIT(register_class, SHCGEN_ADDR_NONE);
    fold_result = 0;
    left_class = classify_address_operand(left);
    right_class = classify_address_operand(right);
    left_ea = SHCGEN_RESULT_EA(left->desc);
    right_ea = SHCGEN_RESULT_EA(right->desc);
    const_node = 0;
    parent = node->parent;

    // A register that the cache shows holding the constant or symbol addend
    // can replace it, where exactly one of the two registers is then R0.
    if ((left_class == SHCGEN_ADDR_R0 || left_class == SHCGEN_ADDR_REG) &&
        (right_class == SHCGEN_ADDR_SYMBOL ||
         right_class == SHCGEN_ADDR_CONSTANT)) {
        register_class = left_class;
        const_node = right;
        const_ea = right_ea;
    } else if ((right_class == SHCGEN_ADDR_R0 ||
                right_class == SHCGEN_ADDR_REG) &&
               (left_class == SHCGEN_ADDR_SYMBOL ||
                left_class == SHCGEN_ADDR_CONSTANT)) {
        register_class = right_class;
        const_node = left;
        const_ea = left_ea;
    }
    if (const_node != 0) {
        saved_content_hit = g_content_hit;
        reg = reuse_register_holding_constant(const_ea, SHCGEN_TY_POINTER);
        if (reg != -1 &&
            ((register_class == SHCGEN_ADDR_R0 && reg != SHC_REG_R0) ||
             (register_class == SHCGEN_ADDR_REG && reg == SHC_REG_R0))) {
            if (const_ea->labels != 0) {
                free_label_ref_list(const_ea->labels);
            }
            // The originals save g_content_hit again here. They also charge the
            // register in each arm below. Without the store, VC4.1's function
            // has 3504 bytes, not 3512. In VC6's, 2946 of its 3424 bytes
            // differ. With one charge, VC4.1's function has 3488 bytes.
            saved_content_hit = g_content_hit;
            fill_ea(const_ea, SHC_EA_REG, reg, -1, 0, 0, 0);
            if ((g_gpr_contents[reg].flags & SHCGEN_CACHE_IN_USE) != 0) {
                const_node->desc->opnd_class = SHCGEN_OPND_FIXED;
                const_node->desc->busy_regs |= (unsigned short)(1 << reg);
                g_used_gpr_mask |= const_node->desc->busy_regs;
            } else {
                const_node->desc->opnd_class = SHCGEN_OPND_TEMP;
                const_node->desc->busy_regs |= (unsigned short)(1 << reg);
                g_used_gpr_mask |= const_node->desc->busy_regs;
                const_node->desc->temp_regs |= (unsigned short)(1 << reg);
                g_gpr_contents[reg].flags |= SHCGEN_CACHE_IN_USE;
            }
            const_node->desc->reused_regs |= (unsigned short)(1 << reg);
            if (parent != 0 && parent->desc != 0) {
                parent->desc->reused_regs |= const_node->desc->reused_regs;
            }
            if (const_node == left) {
                left_class = classify_address_operand(left);
            } else {
                right_class = classify_address_operand(right);
            }
        }
        // A register found but not taken gets g_content_hit back as it was.
        // Its free ranges stay cut at the cached write's stamp.
        g_content_hit = saved_content_hit;
    }

    switch ((signed char)g_add_fold_kind[left_class][right_class]) {
    case ADD_KEEP_LEFT:
        // A frame slot's address folds only if the sum stays on its side
        // of the frame base.
        if (left_class == SHCGEN_ADDR_FRAME &&
            !((left_ea->disp < 0 && DISP_ADD(left_ea->disp, right_ea->disp) <=
                                        SHCGEN_LAST_LOCAL_DISP) ||
              (left_ea->disp >= 0 &&
               DISP_ADD(left_ea->disp, right_ea->disp) >= 0))) {
            break;
        }
        COPY_VALUE(node, left_ea);
        node->desc->value.disp =
            DISP_ADD(node->desc->value.disp, right_ea->disp);
        node->desc->value.labels = combine_label_ref_lists(
            left_ea->labels, right_ea->labels, SHCGEN_LABEL_ADD);
        fold_result = SHCGEN_FOLD_MATCHED;
        break;
    case ADD_KEEP_RIGHT:
        if (right_class == SHCGEN_ADDR_FRAME &&
            !((right_ea->disp < 0 && DISP_ADD(right_ea->disp, left_ea->disp) <=
                                         SHCGEN_LAST_LOCAL_DISP) ||
              (right_ea->disp >= 0 &&
               DISP_ADD(right_ea->disp, left_ea->disp) >= 0))) {
            break;
        }
        COPY_VALUE(node, right_ea);
        node->desc->value.disp =
            DISP_ADD(node->desc->value.disp, left_ea->disp);
        node->desc->value.labels = combine_label_ref_lists(
            left_ea->labels, right_ea->labels, SHCGEN_LABEL_ADD);
        fold_result = SHCGEN_FOLD_MATCHED;
        break;
    case ADD_R0_INDEX:
        // Both operands are registers already. The one that is R0 becomes the
        // index.
        if (parent->op == SHCGEN_IL_ASTER && INDEXABLE_TYPE(parent->type)) {
            COPY_VALUE(node, left_ea);
            if (left_ea->base == SHC_REG_R0) {
                node->desc->value.base = right_ea->base;
            }
            node->desc->value.index = SHC_REG_R0;
            node->desc->value.type =
                SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_INDEXED);
            FINISH_INDEXED_SUM(node, fold_result);
        }
        break;
    case ADD_LEFT_BASE:
        // left's register is the base. A large offset goes into R0 as the
        // index instead, if it can.
        if (left_class == SHCGEN_ADDR_REG && parent->op == SHCGEN_IL_ASTER &&
            INDEXABLE_TYPE(parent->type) &&
            fold_large_displacement_into_r0_index(node, left, right) != 0) {
            fold_result = SHCGEN_FOLD_MATCHED;
            break;
        }
        displacement = DISP_ADD(right_ea->disp, left_ea->disp);
        COPY_VALUE(node, left_ea);
        node->desc->value.disp = displacement;
        node->desc->value.labels = combine_label_ref_lists(
            left_ea->labels, right_ea->labels, SHCGEN_LABEL_ADD);
        node->desc->value.type =
            SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_DISP);
        node->desc->value.type |= SHCGEN_EA_ADDRESS;
        fold_result = SHCGEN_FOLD_MATCHED;
        if (left_ea->disp != 0 && right_ea->disp != 0) {
            fold_result |= SHCGEN_FOLD_SKIP_DISP_CHECK;
        }
        break;
    case ADD_RIGHT_BASE:
        if (right_class == SHCGEN_ADDR_REG && parent->op == SHCGEN_IL_ASTER &&
            INDEXABLE_TYPE(parent->type) &&
            fold_large_displacement_into_r0_index(node, left, right) != 0) {
            fold_result = SHCGEN_FOLD_MATCHED;
            break;
        }
        displacement = DISP_ADD(right_ea->disp, left_ea->disp);
        COPY_VALUE(node, right_ea);
        node->desc->value.disp = displacement;
        node->desc->value.labels = combine_label_ref_lists(
            left_ea->labels, right_ea->labels, SHCGEN_LABEL_ADD);
        node->desc->value.type =
            SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_DISP);
        node->desc->value.type |= SHCGEN_EA_ADDRESS;
        fold_result = SHCGEN_FOLD_MATCHED;
        if (left_ea->disp != 0 && right_ea->disp != 0) {
            fold_result |= SHCGEN_FOLD_SKIP_DISP_CHECK;
        }
        break;
    case ADD_REG_SYMBOL:
        // The symbol's address goes in R0 as the index if it can.
        // Otherwise only a sum of array type keeps it as a displacement.
        if (parent->op == SHCGEN_IL_ASTER && INDEXABLE_TYPE(parent->type) &&
            fold_large_displacement_into_r0_index(node, left, right) != 0) {
            fold_result = SHCGEN_FOLD_MATCHED;
        } else if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
            displacement = DISP_ADD(right_ea->disp, left_ea->disp);
            reg = (left_ea->base != -1) ? left_ea->base : right_ea->base;
            fill_ea(&node->desc->value, SHC_EA_DISP, reg, -1, 0, displacement,
                    combine_label_ref_lists(left_ea->labels, right_ea->labels,
                                            SHCGEN_LABEL_ADD));
            fold_result = SHCGEN_FOLD_MATCHED;
            node->desc->value.type |= SHCGEN_EA_ADDRESS;
        }
        break;
    case ADD_TWO_REGS:
        // right becomes the index in R0 when both operands are
        // SHCGEN_OPND_FIXED and the dereference's type is INDEXABLE_TYPE. A
        // store through the sum stops it if the store needs R0. An assignment
        // that may clobber R0 does, and so does a store whose template
        // excludes R0.
        if (parent->op == SHCGEN_IL_ASTER) {
            if (parent->desc->usage == SHCGEN_USE_LOCATION) {
                grandparent = parent->parent;
                store_op = (signed char)grandparent->op;
                if (store_op == SHCGEN_IL_ASSIGN &&
                    (grandparent->desc->selection_flags &
                     SHCGEN_MAY_CLOBBER_R0) != 0
#if defined(SHC_SF3)
                    && !shcgen_store_index_late(grandparent)
#endif
                ) {
                    break;
                }
#if defined(SHC_SF3)
                if (shcgen_store_rhs_index(grandparent)) {
                    break;
                }
#endif
                if (((STORE_OP >= SHCGEN_IL_PRI && STORE_OP <= SHCGEN_IL_POD) ||
                     (STORE_OP >= SHCGEN_IL_A_ADD &&
                      STORE_OP <= SHCGEN_IL_ASSIGN)) &&
                    grandparent->desc->tmpl != 0 &&
                    (grandparent->desc->tmpl->left_excluded & SHCGEN_R0_MASK) !=
                        0) {
                    break;
                }
            }
            if (INDEXABLE_TYPE(parent->type) &&
                left->desc->opnd_class == SHCGEN_OPND_FIXED &&
                right->desc->opnd_class == SHCGEN_OPND_FIXED) {
                fill_ea(&right->desc->dest, SHC_EA_REG, SHC_REG_R0, -1, 0, 0,
                        0);
                g_r0_used = 1;
                plan_operand_transfer(
                    &right->desc->value, &right->desc->dest,
                    SHCGEN_SLOT_TRANSFER, right, SHCGEN_MACRO_LOAD_REGISTER,
                    (signed char)right->type,
                    ea_register_mask(&left->desc->value) |
                        SHCGEN_GPRS_IN_BOTH(node->desc->busy_regs),
                    ea_register_mask(&left->desc->value), right);
                COPY_VALUE(node, left_ea);
                node->desc->value.index = SHC_REG_R0;
                node->desc->value.type =
                    SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_INDEXED);
                FINISH_INDEXED_SUM(node, fold_result);
            }
        }
        break;
    case ADD_LOAD_RIGHT:
        // Each LOAD rule needs an INDEXABLE_TYPE dereference through the sum
        // and left-first evaluation, and each operand's result must still be
        // its value. Here right loads through its dest into R0 if left is a
        // register other than R0, and otherwise into another register.
        if (parent->op != SHCGEN_IL_ASTER || !INDEXABLE_TYPE(parent->type) ||
            left_ea != &left->desc->value || right_ea != &right->desc->value ||
            (node->desc->eval_flags & SHCGEN_RIGHT_FIRST) != 0) {
            break;
        }
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (shcgen_mem_index_plain(left, right, left_class)) {
            break;
        }
#endif
        if (left_class == SHCGEN_ADDR_REG) {
            reg = SHC_REG_R0;
            g_r0_used = 1;
        } else {
            reg = choose_general_register(
                result_reg_exclusion_mask(node) | SHCGEN_R0_MASK, 0, 0);
            if (reg == -1) {
                reg = choose_general_register(SHCGEN_R0_MASK, 0, 0);
            }
        }
        fill_ea(&right->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
        plan_operand_transfer(
            &right->desc->value, &right->desc->dest, SHCGEN_SLOT_TRANSFER,
            right, SHCGEN_MACRO_LOAD_REGISTER, (signed char)right->type,
            ea_register_mask(left_ea) |
                SHCGEN_GPRS_IN_BOTH(node->desc->busy_regs),
            ea_register_mask(left_ea), right);
        record_variable_in_register(right, reg);
        node->desc->cached_regs |= right->desc->cached_regs;
        if (left_class == SHCGEN_ADDR_REG) {
            COPY_VALUE(node, left_ea);
            node->desc->value.index = SHC_REG_R0;
            node->desc->value.type =
                SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_INDEXED);
        } else if (left_class == SHCGEN_ADDR_R0) {
            COPY_VALUE(node, &right->desc->dest);
            node->desc->value.index = SHC_REG_R0;
            node->desc->value.type =
                SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_INDEXED);
        } else {
            fill_ea(
                &node->desc->value, SHC_EA_DISP, reg, -1, 0, left_ea->disp,
                combine_label_ref_lists(left_ea->labels, 0, SHCGEN_LABEL_ADD));
        }
        node->desc->value.type |= SHCGEN_EA_ADDRESS;
        fold_result = SHCGEN_FOLD_MATCHED | SHCGEN_FOLD_SKIP_DISP_CHECK;
        break;
    case ADD_LOAD_LEFT:
        // left loads into R0 if right is a register other than R0, and
        // otherwise into another register. Its value goes into its dest, from
        // which load_node_address_register loads addr_reg_ea's register.
        // mem_ea, a copy of that register, then stands as left's result.
        if (parent->op != SHCGEN_IL_ASTER || !INDEXABLE_TYPE(parent->type) ||
            left_ea != &left->desc->value || right_ea != &right->desc->value ||
            (node->desc->eval_flags & SHCGEN_RIGHT_FIRST) != 0) {
            break;
        }
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (shcgen_mem_index_plain(left, right, right_class)) {
            break;
        }
#endif
        if (right_class == SHCGEN_ADDR_REG) {
            reg = SHC_REG_R0;
            g_r0_used = 1;
        } else {
            reg = choose_general_register(
                result_reg_exclusion_mask(node) | SHCGEN_R0_MASK, 0, 0);
            if (reg == -1) {
                reg = choose_general_register(SHCGEN_R0_MASK, 0, 0);
            }
        }
        copy_ea_into(&left->desc->dest, &left->desc->value);
        left->desc->addr_reg_ea =
            (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
        fill_ea(left->desc->addr_reg_ea, SHC_EA_REG, reg, -1, 0, 0, 0);
        left->desc->mem_ea = copy_ea(left->desc->addr_reg_ea);
        left->desc->emit_flags |= SHCGEN_SKIP_DEST_MOVE;
        plan_operand_transfer(
            &left->desc->dest, left->desc->addr_reg_ea, SHCGEN_SLOT_ADDRESS,
            left, SHCGEN_MACRO_LOAD_REGISTER, (signed char)left->type,
            ea_register_mask(right_ea) |
                SHCGEN_GPRS_IN_BOTH(node->desc->busy_regs),
            ea_register_mask(right_ea), left);
        record_variable_in_register(left, reg);
        node->desc->cached_regs |= left->desc->cached_regs;
        if (right_class == SHCGEN_ADDR_REG) {
            COPY_VALUE(node, right_ea);
            node->desc->value.index = SHC_REG_R0;
            node->desc->value.type =
                SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_INDEXED);
        } else if (right_class == SHCGEN_ADDR_R0) {
            COPY_VALUE(node, SHCGEN_RESULT_EA(left->desc));
            node->desc->value.index = SHC_REG_R0;
            node->desc->value.type =
                SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_INDEXED);
        } else {
            fill_ea(
                &node->desc->value, SHC_EA_DISP, reg, -1, 0, right_ea->disp,
                combine_label_ref_lists(0, right_ea->labels, SHCGEN_LABEL_ADD));
        }
        node->desc->value.type |= SHCGEN_EA_ADDRESS;
        fold_result = SHCGEN_FOLD_MATCHED | SHCGEN_FOLD_SKIP_DISP_CHECK;
        break;
    case ADD_LOAD_BOTH:
        // Both operands are values in memory. right loads into a register
        // clear of R0 and of left's registers, and then left loads into R0.
        if (parent->op != SHCGEN_IL_ASTER || !INDEXABLE_TYPE(parent->type) ||
            left_ea != &left->desc->value || right_ea != &right->desc->value ||
            (node->desc->eval_flags & SHCGEN_RIGHT_FIRST) != 0) {
            break;
        }
#if defined(SHC_SATURN) || defined(SHC_SF3)
        if (shcgen_mem_index_plain(left, right, SHCGEN_ADDR_MEMORY)) {
            break;
        }
#endif
        reg = choose_general_register(result_reg_exclusion_mask(node) |
                                          ea_register_mask(left_ea) |
                                          SHCGEN_R0_MASK,
                                      0, 0);
        if (reg == -1) {
            reg = choose_general_register(
                ea_register_mask(left_ea) | SHCGEN_R0_MASK, 0, 0);
        }
        fill_ea(&right->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
        plan_operand_transfer(
            &right->desc->value, &right->desc->dest, SHCGEN_SLOT_TRANSFER,
            right, SHCGEN_MACRO_LOAD_REGISTER, (signed char)right->type,
            ea_register_mask(left_ea) |
                SHCGEN_GPRS_IN_BOTH(node->desc->busy_regs),
            ea_register_mask(left_ea), right);
        record_variable_in_register(right, reg);
        node->desc->cached_regs |= right->desc->cached_regs;
        // left_ea now names right's result, the base, so both masks of left's
        // transfer below keep it clear. With right's result read at each use
        // instead, VC4.1's function has 3616 bytes, not 3512, in R26. VC6's
        // function has 3532, not 3424.
        left_ea = SHCGEN_RESULT_EA(right->desc);
        copy_ea_into(&left->desc->dest, &left->desc->value);
        left->desc->addr_reg_ea =
            (shcgen_ea *)alloc_zeroed((int)sizeof(shcgen_ea));
        fill_ea(left->desc->addr_reg_ea, SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
        g_r0_used = 1;
        left->desc->mem_ea = copy_ea(left->desc->addr_reg_ea);
        left->desc->emit_flags |= SHCGEN_SKIP_DEST_MOVE;
        plan_operand_transfer(
            &left->desc->dest, left->desc->addr_reg_ea, SHCGEN_SLOT_ADDRESS,
            left, SHCGEN_MACRO_LOAD_REGISTER, (signed char)left->type,
            ea_register_mask(left_ea) |
                SHCGEN_GPRS_IN_BOTH(node->desc->busy_regs),
            ea_register_mask(left_ea), left);
        if (left->op == SHCGEN_IL_ID) {
            record_variable_in_register(left, SHC_REG_R0);
            node->desc->cached_regs |= left->desc->cached_regs;
        }
        COPY_VALUE(node, left_ea);
        node->desc->value.index = SHC_REG_R0;
        node->desc->value.type =
            SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_INDEXED);
        node->desc->value.type |= SHCGEN_EA_ADDRESS;
        fold_result = SHCGEN_FOLD_MATCHED | SHCGEN_FOLD_SKIP_DISP_CHECK;
        break;
    case SHCGEN_NO_ADDRESS_RULE:
        break;
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ADDRESS_FOLD);
        break;
    }
    return fold_result;
}
