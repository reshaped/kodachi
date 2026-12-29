// The handler for unary *.
#include "shcgen_addr.h"
#include "shcgen_expr.h"
#include "shcgen_r0.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"
#include "shcgen_template_plan.h"
#include "shcgen_tree.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// Whether n's value goes in a floating-point register.
#define FP_VALUE(n)                                                            \
    ((((n)->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&                  \
      SHCGEN_FPU_LEVEL() != 0) ||                                              \
     (((n)->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&                 \
      SHCGEN_DOUBLE_IN_REGS(g_request)))

// Whether n, an FP_VALUE, takes an FR and not a DR, and whether reg is a DR.
// R10 assigns no DR.
#if SHCGEN_DECODE_FR_PAIRS
#define TAKES_FR(n) (((n)->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT)
#define IS_DR(reg) ((reg) <= SHC_REG_DR14 && (reg) >= SHC_REG_DR0)
#else
#define TAKES_FR(n) 1
#define IS_DR(reg) 0
#endif

// Whether @Rn+ or @-Rn moves s bytes. Only an SH-4 that keeps doubles in DRs
// moves 8.
#define IS_POSTINC_PREDEC_SIZE(s)                                              \
    ((s) == 1 || (s) == 2 || (s) == 4 ||                                       \
     (SHCGEN_DOUBLE_IN_REGS(g_request) && (s) == 8))

// The mode and the class of the child's value. VC6 builds R04 to R13 only with
// both read again at each use, and VC4.1 builds R10 to R32 only with them in
// ea_kind and opnd_class. R03 builds from either.
#if SHC_VC6
#define POINTER_MODE (operand->type & SHC_EA_MODE_MASK)
#define POINTER_CLASS desc->opnd_class
#else
#define POINTER_MODE ea_kind
#define POINTER_CLASS opnd_class
#endif

// TAKE_ARRAY_RESULT is SHCGEN_TAKE_RESULT, and CHARGED_DESC is node's
// descriptor. VC4.1 builds R10 only with the result copied through two locals,
// and R26 to R03 only with CHARGED_DESC kept in desc. From the other, R10 has
// 1832 bytes for 1834, and 41 of R03's 2121 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5010
#define TAKE_ARRAY_RESULT(node, child)                                         \
    {                                                                          \
        SHCGEN_INHERIT_OPERAND((node)->desc, (child)->desc);                   \
        desc = (child)->desc;                                                  \
        operand = desc->mem_ea;                                                \
        copy_ea_into(&(node)->desc->value, SHCGEN_RESULT_FROM(desc, operand)); \
        (node)->desc->opnd_class = (child)->desc->opnd_class;                  \
    }
#define CHARGED_DESC node->desc
#else
#define TAKE_ARRAY_RESULT(node, child)                                         \
    SHCGEN_TAKE_RESULT((node)->desc, (child)->desc)
#define CHARGED_DESC (desc = node->desc)
#endif

// Charge bits, of an FR or a DR, to node as a temporary.
#define CHARGE_FPR(bits)                                                       \
    {                                                                          \
        CHARGED_DESC->fbusy_regs |= (unsigned short)(bits);                    \
        g_used_fpr_mask |= node->desc->fbusy_regs;                             \
        node->desc->ftemp_regs |= (unsigned short)(bits);                      \
    }

void SHC_CDECL prepare_dereference_node(shcgen_node *node)
{
    shcgen_node *child;
    shcgen_node *parent;
    shcgen_node_desc *desc;
    shcgen_ea *operand;
    shcgen_label_ref *ref;
    int val_size;
    unsigned char ea_kind;
    signed char opnd_class;
    short reg;
    unsigned short mask;
    signed char access_type;

    child = node->child;
    SHCGEN_BEGIN_SIBLING_VIA(desc, child, node);
    prepare_node(child);
    // An array's value is its address, the child's own.
    if ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
        TAKE_ARRAY_RESULT(node, child);
        if ((child->desc->eval_flags & SHCGEN_HAS_DEREF) != 0) {
            node->desc->eval_flags |= SHCGEN_HAS_DEREF;
        }
        node->desc->emit_flags |= SHCGEN_FORCE_OPERANDS;
    } else {
        val_size = node_value_size(node);
        parent = node->parent;
        // A read of *p++ becomes @Rn+. The target *--p of an assignment
        // whose result goes unused becomes @-Rn. p must be an ID in register
        // Rn, and its step must equal the access size.
        if ((node->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_STRUCT &&
            ((node->desc->usage != SHCGEN_USE_LOCATION &&
              node->desc->usage != SHCGEN_USE_DISCARD &&
              child->op == SHCGEN_IL_POI) ||
             (parent != 0 && parent->op == SHCGEN_IL_ASSIGN &&
              parent->desc->usage == SHCGEN_USE_DISCARD &&
              node->desc->usage == SHCGEN_USE_LOCATION &&
              child->op == SHCGEN_IL_PRD)) &&
            IS_POSTINC_PREDEC_SIZE(val_size) && val_size == child->val &&
            child->child != 0 && child->child->op == SHCGEN_IL_ID &&
            (child->child->desc->value.type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
            // The addressing mode updates p's register itself, so the child
            // needs none of its own.
            release_node_registers(child);
            if (child->op == SHCGEN_IL_PRD) {
                fill_ea(&node->desc->value, SHC_EA_PREDEC,
                        (int)child->child->desc->value.base, -1, 0, 0, 0);
            } else {
                fill_ea(&node->desc->value, SHC_EA_POSTINC,
                        (int)child->child->desc->value.base, -1, 0, 0, 0);
            }
        } else {
            node->desc->emit_flags |= SHCGEN_FORCE_OPERANDS;
            desc = child->desc;
            opnd_class = desc->opnd_class;
            // In the else branch, a constant address becomes direct memory. So
            // does the address of one symbol in $G0 or $G1. The originals
            // retest ref even though it is nonzero when the symbol test reads
            // it. Without the retest, the function is 8 bytes shorter in VC4's
            // releases. In VC6's, it is 4 bytes longer.
            if (POINTER_CLASS != SHCGEN_OPND_CONSTANT &&
                !((ea_kind = (unsigned char)((operand = &desc->value)->type &
                                             SHC_EA_MODE_MASK)) ==
                      SHC_EA_IMMEDIATE &&
                  (ref = desc->value.labels) != 0 && ref->lab1 == 0 &&
                  ((g_symbol_table[SHCGEN_ABS_INDEX(ref ? (int)ref->lab0 : 0)]
                        .attr &
                    SHCGEN_ATTR_GBR_MASK) != 0
#if defined(SHC_SF3)
                   ||
                   (node->parent != 0 && shcgen_store_value_first(node->parent))
#endif
                       ))) {
                // Where node is no function, an address operand without its
                // SHCGEN_EA_ADDRESS names node's memory. An indexed one serves
                // so only as a location, such as a store's target. An indexed
                // read goes below, where it moves at node's width.
                if ((POINTER_MODE == SHC_EA_INDEXED &&
                     node->desc->usage == SHCGEN_USE_LOCATION) ||
                    (POINTER_MODE != SHC_EA_INDEXED &&
                     (operand->type & SHCGEN_EA_ADDRESS) != 0 &&
                     (node->type & SHCGEN_TY_BASE_MASK) !=
                         SHCGEN_TY_FUNCTION)) {
                    SHCGEN_INHERIT_REGS(node->desc, child->desc, opnd_class,
                                        node->desc->emit_flags);
                    node->desc->frame_top = child->desc->frame_top;
                    desc = child->desc;
                    copy_ea_into(&node->desc->value, SHCGEN_RESULT_EA(desc));
                    node->desc->opnd_class = child->desc->opnd_class;
                    node->desc->value.type &= (unsigned char)~SHCGEN_EA_ADDRESS;
                } else {
                    if (opnd_class != SHCGEN_OPND_TEMP &&
                        opnd_class != SHCGEN_OPND_FIXED) {
                        // reg gets the value itself from an indexed read, and
                        // the pointer from any other mode.
                        if (!FP_VALUE(node) &&
                            SHCGEN_EA_MODE_IS(&node->desc->dest, SHC_EA_REG)) {
                            reg = node->desc->dest.base;
                        } else {
                            mask = node->desc->target_regs;
                            if (mask != 0) {
                                reg = mask_to_register((int)(short)mask);
                            } else {
                                if (operand_access_needs_r0(
                                        operand, SHCGEN_TY_POINTER) != 0) {
                                    mask = SHCGEN_R0_MASK;
                                } else {
                                    mask = node->desc->pref_regs;
                                }
                                if ((child->desc->value.type &
                                     SHC_EA_MODE_MASK) == SHC_EA_INDEXED &&
                                    FP_VALUE(node)) {
                                    desc = node->desc;
                                    ea_kind = (unsigned char)(desc->dest.type &
                                                              SHC_EA_MODE_MASK);
                                    if (SHCGEN_MODE_IS(ea_kind, SHC_EA_REG)) {
                                        reg = desc->dest.base;
                                    } else if (desc->ftarget_regs != 0) {
                                        reg = float_mask_to_register(
                                            (int)(short)desc->ftarget_regs);
                                    } else if (TAKES_FR(node)) {
                                        reg = choose_float_register(
                                            ((int)result_reg_exclusion_mask(
                                                 node) >>
                                             16),
                                            (int)(short)desc->fpref_regs);
                                        if (reg == -1) {
                                            reg = choose_float_register(
                                                0, (int)(short)
                                                       node->desc->fpref_regs);
                                        }
                                    } else {
                                        reg = choose_float_register_pair(
                                            ((int)result_reg_exclusion_mask(
                                                 node) >>
                                             16),
                                            (int)(short)desc->fpref_regs);
                                        if (reg == -1) {
                                            reg = choose_float_register_pair(
                                                0, (int)(short)
                                                       node->desc->fpref_regs);
                                        }
                                    }
                                } else {
                                    reg = choose_general_register(
                                        (int)result_reg_exclusion_mask(node),
                                        (int)(short)mask, 0);
                                    if (reg == -1) {
                                        reg = choose_general_register(
                                            0, (int)(short)mask, 0);
                                    }
                                }
                            }
                        }
                        fill_ea(&child->desc->dest, SHC_EA_REG, (int)reg, -1, 0,
                                0, 0);
                        if ((child->desc->value.type & SHC_EA_MODE_MASK) ==
                            SHC_EA_INDEXED) {
                            child->desc->value.type &=
                                (unsigned char)~SHCGEN_EA_ADDRESS;
                            access_type = (signed char)node->type;
                        } else {
                            access_type = SHCGEN_TY_POINTER;
                        }
                        plan_operand_transfer(
                            &child->desc->value, &child->desc->dest,
                            SHCGEN_SLOT_TRANSFER, child,
                            SHCGEN_MACRO_LOAD_REGISTER, (int)access_type,
                            (int)result_reg_exclusion_mask(child),
                            (int)ea_register_mask(&child->desc->value), node);
                    } else {
                        reg = SHCGEN_RESULT_EA(desc)->base;
                    }
                    if ((child->desc->value.type & SHC_EA_MODE_MASK) ==
                        SHC_EA_INDEXED) {
                        child->desc->emit_flags |= SHCGEN_MOVE_AS_PARENT_TYPE;
                        fill_ea(&node->desc->value, SHC_EA_REG, (int)reg, -1, 0,
                                0, 0);
                    } else {
                        fill_ea(&node->desc->value, SHC_EA_DISP, (int)reg, -1,
                                0, 0, 0);
                    }
                    // VC4.1 builds R10 to R03 only with the FPRs first, and VC6
                    // R04 to R13 only with the GPRs second. From the other, 25
                    // of R03's 2121 bytes differ, and 1372 of R04's 2011.
#if SHC_VC4
                    if (IS_DR(reg)) {
                        CHARGE_FPR(SHCGEN_DR_PAIR_BITS(reg));
                    } else if (reg <= SHC_REG_FR15 && reg >= SHC_REG_FR0) {
                        CHARGE_FPR(SHCGEN_REG_BIT(reg - SHC_REG_FR0));
                    } else {
                        SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
                    }
#else
                    if (IS_DR(reg)) {
                        SHCGEN_TAKE_TEMP_DR(node->desc, reg);
                    } else if (reg > SHC_REG_FR15 || reg < SHC_REG_FR0) {
                        SHCGEN_TAKE_TEMP_GPR(node->desc, reg);
                    } else {
                        SHCGEN_TAKE_TEMP_FR(node->desc, reg);
                    }
#endif
                }
            } else {
                SHCGEN_INHERIT_REGS(node->desc, child->desc, opnd_class,
                                    node->desc->emit_flags);
                node->desc->frame_top = child->desc->frame_top;
                desc = child->desc;
                copy_ea_into(&node->desc->value, SHCGEN_RESULT_EA(desc));
                node->desc->opnd_class = child->desc->opnd_class;
                node->desc->value.type = SHCGEN_EA_WITH_MODE(
                    node->desc->value.type, SHCGEN_EA_DIRECT_MEMORY);
            }
        }
        desc = node->desc;
        operand = &desc->value;
        if ((desc->value.type & SHC_EA_MODE_MASK) != SHC_EA_REG) {
            node->desc->opnd_class = SHCGEN_OPND_OTHER;
        } else if (SHCGEN_IS_TEMP_REG(operand->base)) {
            node->desc->opnd_class = SHCGEN_OPND_TEMP;
        } else {
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
        }
        if ((node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FUNCTION) {
            node->desc->value.type |= SHCGEN_EA_ADDRESS;
        }
        node->desc->eval_flags |= SHCGEN_HAS_DEREF;
    }
    node->desc->emit_flags |= SHCGEN_SKIP_TEMPLATE;
}
