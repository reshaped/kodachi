// The handler for a CAST.
#include "shcgen_addr.h"
#include "shcgen_expr.h"
#include "shcgen_fold.h"
#include "shcgen_frame.h"
#include "shcgen_r0.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"
#include "shcgen_tree.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// n->type as a signed char, which the originals load with MOVSX.
#define SIGNED_TYPE(n) (*(signed char *)&(n)->type)

// Whether t, the type of the MUL's other operand, is unsigned, as 1 or 0. VC4.1
// builds the originals of R26, R28, R01 and R03 only with the answer in a
// local, and R10's and R32's only without one.
#if SHC_VC4 &&                                                                 \
    (SHC_RELEASE == 5010 || SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
#define OTHER_UNSIGNED(t) SHCGEN_UNSIGNED_OPERAND(t)
#else
#define OTHER_UNSIGNED(t) (other_unsigned = SHCGEN_UNSIGNED_OPERAND(t))
#endif

// VC4.1 builds R10's original only with more locals than the other releases'.
// The scratch base and each descriptor go through one, a truth test reads its
// type as a signed char, and operand_kind, which nothing reads, stands among
// them. Without operand_kind, at least 5 of its 2593 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5010
#define TEST_TYPE(n) SIGNED_TYPE(n)
#define IS_SCRATCH_BASE(b) SHCGEN_TEMP_REG_FROM(base = (b), base)
#else
#define TEST_TYPE(n) ((n)->type)
#define IS_SCRATCH_BASE(b) SHCGEN_IS_TEMP_REG(b)
#endif

void SHC_CDECL prepare_cast_node(shcgen_node *node)
{
    // VC4 builds the originals before R04 only with these locals in three
    // orders.
#if SHC_VC4 && SHC_RELEASE == 5010
    int dst_size;
    shcgen_node *child;
    shcgen_node *other;
    shcgen_ea *operand;
    int src_size;
    short reg;
    signed char base;
    int child_handles_result;
    int disp;
    unsigned int operand_kind;
    shcgen_node *parent;
    unsigned char other_type;
    shcgen_node_desc *desc;
    short keep_narrow;
#elif SHC_VC4 && SHC_RELEASE >= 5028 && SHC_RELEASE <= 5101
    int src_size;
    shcgen_node *other;
    shcgen_node *child;
    int dst_size;
    unsigned char other_type;
    short reg;
#if SHC_RELEASE != 5031 && SHC_RELEASE != 5032
    int other_unsigned;
#endif
    shcgen_node *parent;
    int disp;
    shcgen_ea *operand;
    int child_handles_result;
    short keep_narrow;
#else
    int other_unsigned;
    shcgen_node *child;
    int child_handles_result;
    shcgen_node *parent;
    int dst_size;
    unsigned char other_type;
    short keep_narrow;
    int src_size;
    shcgen_ea *operand;
    int disp;
    shcgen_node *other;
    short reg;
#endif

    keep_narrow = 0;
    child = node->child;
    parent = node->parent;
    dst_size = node_value_size(node);
    src_size = node_value_size(child);

    // An int, long or pointer MUL can take a short as a halfword, by
    // mul_fits_16bit_multiply's test. The short's cast then keeps the short
    // type.
    if (parent != 0 && parent->op == SHCGEN_IL_MUL &&
        ((parent->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_INT ||
         (parent->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_LONG ||
         (parent->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER) &&
        (child->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT) {
        other = nth_operand(parent, (operand_index(node) == 1) ? 2 : 1);
        if ((other->op == SHCGEN_IL_CAST &&
             ((((other_type = other->child->type) & SHCGEN_TY_BASE_MASK) ==
               SHCGEN_TY_CHAR) ||
              (other_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT) &&
             (SHCGEN_UNSIGNED_OPERAND(child->type) ==
                  OTHER_UNSIGNED(other_type) ||
              (!SHCGEN_UNSIGNED_OPERAND(child->type) &&
               !((other_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT &&
                 SHCGEN_UNSIGNED_OPERAND(other_type))))) ||
            (
#if defined(SHC_SATURN) || defined(SHC_SF3)
                (shcgen_mul_l() & 4) == 0 &&
#endif
                is_16bit_multiplier_constant(
                    other, SHCGEN_UNSIGNED_OPERAND(child->type)) != 0)) {
            keep_narrow = 1;
            node->type = child->type;
        }
    }
    // A narrowing cast reads the child's result in place: its register, or the
    // low bytes of its memory. Under a right shift or a comparison, which would
    // see the high bits, the cast takes a template.
    if (node->desc->usage != SHCGEN_USE_DISCARD &&
        !SHCGEN_IS_FLOATING(node->type) && !SHCGEN_IS_FLOATING(child->type) &&
        dst_size < src_size && (signed char)parent->op != SHCGEN_IL_SR &&
        (signed char)parent->op != SHCGEN_IL_A_SR &&
        ((signed char)parent->op < SHCGEN_IL_EQ ||
         (signed char)parent->op > SHCGEN_IL_GE)) {
#if SHC_VC4 && SHC_RELEASE == 5010
        desc = node->desc;
        if (SHCGEN_EA_MODE_IS(&desc->dest, SHC_EA_REG)) {
#else
        if (SHCGEN_EA_MODE_IS(&node->desc->dest, SHC_EA_REG)) {
#endif
            copy_ea_into(&child->desc->dest, &node->desc->dest);
        } else if (node->desc->target_regs != 0) {
            reg = mask_to_register((int)(short)node->desc->target_regs);
            fill_ea(&child->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
        }
        SHCGEN_BEGIN_OPERAND(child->desc, node->desc);
        child->desc->pref_regs = node->desc->pref_regs;
        child->desc->fpref_regs = node->desc->fpref_regs;
        prepare_node(child);
        operand = SHCGEN_RESULT_EA(child->desc);
        switch ((signed char)operand->type & SHC_EA_MODE_MASK) {
        case SHC_EA_REG:
#if SHC_VC4 && SHC_RELEASE == 5026
            // This is SHCGEN_TAKE_RESULT_SIGNED_FLAGS with the mode read
            // through child->desc again. VC4.1 builds R26's original only so:
            // otherwise the tests here and below swap EAX and EDX.
            SHCGEN_INHERIT_OPERAND_SIGNED_FLAGS(node->desc, child->desc);
            operand = child->desc->mem_ea;
            copy_ea_into(&node->desc->value,
                         SHCGEN_SELECT_RESULT(
                             child->desc, operand,
                             operand == 0
                                 ? 0
                                 : ((signed char)child->desc->mem_ea->type &
                                    SHC_EA_MODE_MASK)));
            node->desc->opnd_class = child->desc->opnd_class;
#elif SHC_VC4 && SHC_RELEASE == 5010
            SHCGEN_INHERIT_OPERAND_SIGNED_FLAGS(node->desc, child->desc);
            desc = child->desc;
            copy_ea_into(&node->desc->value, SHCGEN_RESULT_EA(desc));
            node->desc->opnd_class = child->desc->opnd_class;
#else
        SHCGEN_TAKE_RESULT_SIGNED_FLAGS(node->desc, child->desc);
#endif
            SHCGEN_EMIT_FLAGS(node->desc) |= SHCGEN_SKIP_TEMPLATE;
            goto narrow_done;
        case SHC_EA_INDIRECT:
        case SHC_EA_DISP:
        case SHCGEN_EA_DIRECT_MEMORY:
            // A volatile load keeps its width. An operand with
            // SHCGEN_EA_ADDRESS is an address, with no bytes to narrow.
            if ((operand->type & (SHC_EA_VOLATILE | SHCGEN_EA_ADDRESS)) == 0) {
                copy_ea_into(&node->desc->value, operand);
                // Big-endian memory holds the low bytes at the high address.
                if (g_request->little_endian == 0) {
                    node->desc->value.disp +=
                        node_value_size(child) - node_value_size(node);
                }
                // MOV.B and MOV.W at a displacement load only into R0, where
                // MOV.L loads any register. So a longword-aligned child that
                // MOV.L reaches loads whole by template. So does a child whose
                // own read needs R0. Neither does where node prefers R0 and the
                // narrowed read needs R0 too. Direct memory always narrows in
                // place.
                disp = 0;
                if (SHCGEN_EA_IS_FRAME(operand)) {
                    disp = frame_operand_sp_displacement(operand);
                } else if (SHCGEN_EA_IS_BASE_RELATIVE(operand)) {
                    disp = operand->disp;
                }
                if ((operand->type & SHC_EA_MODE_MASK) !=
                        SHCGEN_EA_DIRECT_MEMORY &&
                    ((node->desc->pref_regs & SHCGEN_R0_MASK) == 0 ||
                     operand_access_needs_r0(&node->desc->value,
                                             (int)(signed char)node->type) ==
                         0)) {
                    if (!SHCGEN_ALIGN_IS_4(SIGNED_TYPE(child)) ||
                        (disp >= 0 && disp <= SHCGEN_MAX_DISP_LONG)) {
                        if (SHCGEN_ALIGN_IS_4(SIGNED_TYPE(child)) ||
                            operand_access_needs_r0(
                                operand, (int)SIGNED_TYPE(child)) != 0) {
                            node->desc->value.type &=
                                SHCGEN_EA_KEEP_HIGH_NIBBLE;
                            break;
                        }
                    }
                }
                node->desc->busy_regs = child->desc->busy_regs;
                node->desc->fbusy_regs = child->desc->fbusy_regs;
                node->desc->frame_top = child->desc->frame_top;
                node->desc->opnd_class = child->desc->opnd_class;
                SHCGEN_EMIT_FLAGS(node->desc) |= SHCGEN_SKIP_TEMPLATE;
                goto narrow_done;
            }
            break;
        }
        if ((operand->type & SHC_EA_MODE_MASK) == SHC_EA_IMMEDIATE &&
            operand->labels == 0) {
            fold_constant_node(node);
        } else {
            select_node_template(node, &g_cast_select, SHCGEN_SELECT_PAIR, 0,
                                 &node->desc->tmpl);
            apply_template_to_node(node, node->desc->tmpl, SHCGEN_SLOT_TEMPLATE,
                                   0, 0, result_reg_exclusion_mask(node), node);
            node->desc->selection_flags |= SHCGEN_SKIP_OPTIONAL_EXT;
        }
    narrow_done:
        SHCGEN_EMIT_FLAGS(node->desc) |= SHCGEN_FORCE_OPERANDS;
    } else if (node->desc->usage != SHCGEN_USE_DISCARD &&
               !(child->op == SHCGEN_IL_B_QUALIFY &&
                 !SHCGEN_IS_FLOATING(node->type) && dst_size >= src_size) &&
               (dst_size != src_size ||
                (SHCGEN_IS_FLOATING(node->type) &&
                 !SHCGEN_IS_FLOATING(child->type)) ||
                (!SHCGEN_IS_FLOATING(node->type) &&
                 SHCGEN_IS_FLOATING(child->type))) &&
               !keep_narrow) {
        prepare_operator_by_template(node, &g_cast_select, SHCGEN_SELECT_PAIR);
        // Extending an unsigned char or short can't change whether it is zero,
        // so a truth test of one in memory skips the extension.
        if (!SHCGEN_IS_FLOATING(node->type) &&
            !SHCGEN_IS_FLOATING(TEST_TYPE(child)) &&
            node->desc->usage == SHCGEN_USE_CONDITION && dst_size > src_size &&
            SHCGEN_UNSIGNED_OPERAND(TEST_TYPE(child)) &&
            ((TEST_TYPE(child) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR ||
             (TEST_TYPE(child) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT) &&
            (SHCGEN_RESULT_EA(child->desc)->type & SHC_EA_MODE_MASK) !=
                SHC_EA_REG &&
            (SHCGEN_RESULT_EA(child->desc)->type & SHC_EA_MODE_MASK) !=
                SHC_EA_IMMEDIATE) {
            node->desc->selection_flags |= SHCGEN_SKIP_OPTIONAL_EXT;
        }
    } else {
        // Here the cast needs no template. It passes node's destination to the
        // child where it can, and otherwise takes the child's result.
        child_handles_result = 0;
        if (dst_size == src_size &&
            (node->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
            child->desc->eval_flags |= SHCGEN_PUSH_RESULT;
            node->desc->opnd_class = SHCGEN_OPND_OTHER;
            child_handles_result = 1;
        } else if ((SHCGEN_EMIT_FLAGS(node->desc) & SHCGEN_INDIRECT_RESULT) !=
                   0) {
            SHCGEN_EMIT_FLAGS(child->desc) |= SHCGEN_INDIRECT_RESULT;
            copy_ea_into(&child->desc->dest, &node->desc->dest);
            SHCGEN_EMIT_FLAGS(node->desc) &=
                (unsigned char)~SHCGEN_INDIRECT_RESULT;
            node->desc->dest.type &= SHCGEN_EA_KEEP_HIGH_NIBBLE;
            child_handles_result = 1;
        } else {
#if SHC_VC4 && SHC_RELEASE == 5010
            desc = node->desc;
            operand = &desc->dest;
#else
            operand = &node->desc->dest;
#endif
            if ((operand->type & SHC_EA_MODE_MASK) != 0 &&
                ((dst_size != src_size &&
                  (operand->type & SHC_EA_MODE_MASK) == SHC_EA_REG) ||
                 (dst_size == src_size &&
                  !(SHCGEN_EA_IS_BASE_RELATIVE(operand) &&
                    IS_SCRATCH_BASE(node->desc->dest.base))))) {
                copy_ea_into(&child->desc->dest, operand);
                child_handles_result = 1;
            } else if (node->desc->target_regs != 0) {
                reg = mask_to_register((int)(short)node->desc->target_regs);
                fill_ea(&child->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
                fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
                node->desc->opnd_class = SHCGEN_OPND_FIXED;
                child_handles_result = 1;
            } else if (node->desc->ftarget_regs != 0) {
                reg = float_mask_to_register(
                    (int)(short)node->desc->ftarget_regs);
                fill_ea(&child->desc->dest, SHC_EA_REG, reg, -1, 0, 0, 0);
                fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
                node->desc->opnd_class = SHCGEN_OPND_FIXED;
                child_handles_result = 1;
            } else if ((operand->type & SHC_EA_MODE_MASK) != 0 &&
                       // This is a destination through a scratch base, since
                       // the tests above took any other. The size tests settle
                       // nothing, but the originals make them.
                       ((dst_size != src_size &&
                         SHCGEN_EA_IS_BASE_RELATIVE(operand) &&
                         IS_SCRATCH_BASE(node->desc->dest.base)) ||
                        dst_size == src_size)) {
                operand->type &= SHCGEN_EA_KEEP_HIGH_NIBBLE;
                // The child could overwrite a scratch base, so node drops
                // its destination. Without SH-4 register pairs, a double
                // goes through the stack.
                if (SHCGEN_INDIRECT_DOUBLE(node)) {
                    child->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                    node->desc->eval_flags |= SHCGEN_PUSH_RESULT;
                    node->desc->opnd_class = SHCGEN_OPND_OTHER;
                    child_handles_result = 1;
                }
            } else if (node->desc->usage == SHCGEN_USE_DISCARD) {
                child_handles_result = 1;
            }
        }
        SHCGEN_BEGIN_SIBLING(child->desc, node->desc);
        prepare_node(child);
        if (!child_handles_result) {
            // This is SHCGEN_TAKE_RESULT_SIGNED_FLAGS with mem_ea read into
            // operand first. VC4.1 builds R32's and R01's originals only so.
            SHCGEN_INHERIT_OPERAND_SIGNED_FLAGS(node->desc, child->desc);
#if SHC_VC4 && SHC_RELEASE == 5010
            desc = child->desc;
            operand = SHCGEN_RESULT_EA(desc);
            copy_ea_into(&node->desc->value, operand);
#else
            operand = child->desc->mem_ea;
            copy_ea_into(&node->desc->value,
                         SHCGEN_RESULT_FROM(child->desc, operand));
#endif
            node->desc->opnd_class = child->desc->opnd_class;
        }
        SHCGEN_EMIT_OPERANDS_ONLY_SIGNED_FLAGS(node->desc);
    }
}

int SHC_CDECL reuse_operand_value_for_cast(shcgen_node *node)
{
    int reused;
    shcgen_node *child;

    reused = 0;
    child = node->child;
    if ((child->desc->eval_flags & SHCGEN_CONDITION_READY) != 0) {
        SHCGEN_TAKE_RESULT(node->desc, child->desc);
        SHCGEN_EMIT_OPERANDS_ONLY(node->desc);
        reused = 1;
    }
    return reused;
}
