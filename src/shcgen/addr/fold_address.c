#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_io.h"
#include "shcgen_r0.h"
#include "shcgen_scratch_reg.h"

short SHC_CDECL fold_address_add_sub(shcgen_node *node, shcgen_node *left,
                                     shcgen_node *right)
{
    shcgen_node *parent;
    shcgen_node_desc *desc;
    unsigned char mode;
    unsigned char base_type;
    unsigned short fold_result;
    signed char base;
    short reg;
    unsigned short reg_bit;

    fold_result = 0;
    g_r0_index_handled = 0;
    base_type = (unsigned char)(node->type & SHCGEN_TY_BASE_MASK);
    if (base_type == SHCGEN_TY_INT || base_type == SHCGEN_TY_LONG ||
        base_type == SHCGEN_TY_POINTER ||
        (node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
        switch (node->op) {
        case SHCGEN_IL_ADD:
            if (g_r0_candidate != 0) {
                move_r0_candidate_into_r0(node, left, right);
            }
            fold_result = (unsigned short)fold_address_add(node, left, right);
            break;
        case SHCGEN_IL_SUB:
            fold_result = (unsigned short)fold_address_sub(node, left, right);
            break;
        default:
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ADDRESS_FOLD);
            break;
        }
    }
    // Both compilers build the originals only with one exit. With a return for
    // each goto done, VC4.1's function has 876 bytes, not 875, in R26. VC6's
    // function differs in 698 of 905 bytes.
    if ((fold_result & SHCGEN_FOLD_MATCHED) == 0) {
        goto done;
    }

    // displacement_ok_for_dereference judges an indirect or displaced
    // result, and its 1 or 0 replaces fold_result. A result in another mode
    // keeps fold_result, SHCGEN_FOLD_SKIP_DISP_CHECK included.
    parent = node->parent;
    mode = (unsigned char)SHCGEN_EA_MODE(&node->desc->value);
    if (mode == SHC_EA_INDIRECT || mode == SHC_EA_DISP) {
        fold_result = (unsigned short)displacement_ok_for_dereference(
            node, (int)(fold_result & SHCGEN_FOLD_SKIP_DISP_CHECK));
    }
    if (fold_result == 0 || ea_label_list_too_long(&node->desc->value) != 0) {
        goto reject;
    }

    // A dereference of a function can use an indirect or displaced address
    // only through a register other than the frame's, at displacement 0 and
    // without labels.
    desc = node->desc;
    if ((SHCGEN_EA_IS_FRAME(&desc->value) ||
         ((SHCGEN_EA_MODE(&desc->value) == SHC_EA_INDIRECT ||
           SHCGEN_EA_MODE(&desc->value) == SHC_EA_DISP) &&
          (desc->value.disp != 0 || desc->value.labels != 0))) &&
        parent->op == SHCGEN_IL_ASTER &&
        (parent->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FUNCTION) {
        goto reject;
    }
    if (SHCGEN_EA_MODE(&desc->value) == SHC_EA_REG) {
        base = desc->value.base;
        if (SHCGEN_IS_TEMP_REG(base)) {
            desc->opnd_class = SHCGEN_OPND_TEMP;
        } else {
            desc->opnd_class = SHCGEN_OPND_FIXED;
        }
    } else if (SHCGEN_EA_MODE(&desc->value) == SHC_EA_IMMEDIATE &&
               desc->value.labels == 0) {
        desc->opnd_class = SHCGEN_OPND_CONSTANT;
    } else {
        desc->opnd_class = SHCGEN_OPND_OTHER;
    }

    // On a cache hit, the register replaces the folded immediate. The cache
    // slot keeps its own copy of the labels, so the value's copy is freed. A
    // register this expression already reuses is SHCGEN_OPND_FIXED. Otherwise
    // node takes it as SHCGEN_OPND_TEMP and marks the slot in use. Each arm
    // charges the register itself, as in the originals. With one charge before
    // the test, VC4.1's function has 845 bytes, not 875, in R26. VC6's function
    // has 880, not 905.
    reg =
        reuse_register_holding_constant(&node->desc->value, SHCGEN_TY_POINTER);
    if (reg != -1) {
        if (node->desc->value.labels != 0) {
            free_label_ref_list(node->desc->value.labels);
        }
        fill_ea(&node->desc->value, SHC_EA_REG, reg, -1, 0, 0, 0);
        if ((g_gpr_contents[reg].flags & SHCGEN_CACHE_IN_USE) != 0) {
            node->desc->opnd_class = SHCGEN_OPND_FIXED;
            reg_bit = (unsigned short)SHCGEN_REG_BIT(reg);
            node->desc->busy_regs |= reg_bit;
            g_used_gpr_mask |= node->desc->busy_regs;
        } else {
            node->desc->opnd_class = SHCGEN_OPND_TEMP;
            reg_bit = (unsigned short)SHCGEN_REG_BIT(reg);
            node->desc->busy_regs |= reg_bit;
            g_used_gpr_mask |= node->desc->busy_regs;
            node->desc->temp_regs |= reg_bit;
            // VC6 builds R04 and later only with the flags written as a signed
            // char. Through the unsigned field, the function has 880 bytes,
            // not 905. VC4.1 builds the earlier originals either way.
#if SHC_VC6
            *(signed char *)&g_gpr_contents[reg].flags |= SHCGEN_CACHE_IN_USE;
#else
            g_gpr_contents[reg].flags |= SHCGEN_CACHE_IN_USE;
#endif
        }
        node->desc->reused_regs |= reg_bit;
    } else {
        // desc is node->desc already. Both compilers build the originals only
        // with desc set again, here and below. Without those assignments,
        // VC4.1's function has 854 bytes, not 875, in R32. VC6's function has
        // 896, not 905.
        //
        // Both compilers also need node->desc read after each store to
        // desc->busy_regs. With desc instead, VC4.1's function has 868 bytes in
        // R26. VC6's function has 896.
        //
        // The register test's bound is SHC_REG_SP - 1. With reg < SHC_REG_SP,
        // 2 of the function's bytes differ in every release.
        desc = node->desc;
        reg = desc->value.base;
        mode = (unsigned char)SHCGEN_EA_MODE(&desc->value);
        if (mode != 0 && mode != SHCGEN_EA_DIRECT_MEMORY &&
            mode != SHC_EA_IMMEDIATE && mode != SHCGEN_EA_DOUBLE_IMMEDIATE &&
            reg >= 0 && reg <= SHC_REG_SP - 1) {
            reg_bit = (unsigned short)SHCGEN_REG_BIT(reg);
            desc->busy_regs |= reg_bit;
            g_used_gpr_mask |= node->desc->busy_regs;
            node->desc->temp_regs |= reg_bit;
        }
        desc = node->desc;
        // An index in R0 makes R0 busy and a temporary of node, except where
        // move_r0_candidate_into_r0 has seen to R0. g_r0_index_handled says so
        // even where R0 held the candidate already.
        reg = desc->value.index;
        if (SHCGEN_EA_MODE(&desc->value) == SHC_EA_INDEXED &&
            reg == SHC_REG_R0 && g_r0_index_handled == 0) {
            reg_bit = (unsigned short)SHCGEN_REG_BIT(reg);
            desc->busy_regs |= reg_bit;
            g_used_gpr_mask |= node->desc->busy_regs;
            node->desc->temp_regs |= reg_bit;
        }
    }
    node->desc->tmpl = 0;
    SHCGEN_EMIT_FLAGS(node->desc) |= SHCGEN_SKIP_TEMPLATE;
    SHCGEN_EMIT_FLAGS(node->desc) |= SHCGEN_FORCE_OPERANDS;
    goto done;

reject:
    // As in free_node_descriptor_tree, only immediate and direct
    // memory values release their label lists here.
    mode = (unsigned char)SHCGEN_EA_MODE(&node->desc->value);
    if (mode == SHC_EA_IMMEDIATE || mode == SHCGEN_EA_DIRECT_MEMORY) {
        free_label_ref_list(node->desc->value.labels);
    }
    fold_result = 0;
done:
    return (short)fold_result;
}
