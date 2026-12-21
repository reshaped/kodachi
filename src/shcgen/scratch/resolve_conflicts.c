#include "shcgen_expr.h"
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"

// The type of the masks whose complements are taken below. VC6 builds R04 and
// later only with them signed, so that it sign-extends them first.
#if SHC_VC6
#define EXCLUSION short
#else
#define EXCLUSION unsigned short
#endif

short SHC_CDECL resolve_operand_register_conflicts(shcgen_node *node,
                                                   shcgen_node *left,
                                                   shcgen_node *right)
{
    EXCLUSION right_excluded;
    EXCLUSION left_regs;
    unsigned short right_regs;
    unsigned short left_saved_regs;
    unsigned short tmpl_left_excl;
    unsigned short tmpl_right_excl;
    EXCLUSION right_temp;
    EXCLUSION left_fregs;
    unsigned short right_fregs;
    unsigned short tmpl_left_fexcl;
    unsigned short tmpl_right_fexcl;
#if SHC_VC4 && SHC_RELEASE == 5010
    shcgen_tmpl_header *float_tmpl;
#endif
    EXCLUSION right_ftemp;
    unsigned short moved;
    int moved_address;
    unsigned short address_mask;
    unsigned short taken;

    moved = 0;
    moved_address = 0;
    address_mask = 0;
    right_excluded = 0;
    // A pushed operand holds no register, so it adds none to these masks.
    // left's saved value keeps its registers busy all the same.
    if (left == 0 || (left->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
        left_regs = 0;
    } else {
        left_regs = (unsigned short)ea_register_mask(&left->desc->value);
    }
    if (right == 0 || (right->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
        right_regs = 0;
    } else {
        right_regs = (unsigned short)ea_register_mask(&right->desc->value);
    }
    if (left != 0 && SHCGEN_EA_MODE_OR_NONE(left->desc->saved_ea) != 0) {
        left_saved_regs =
            (unsigned short)ea_register_mask(left->desc->saved_ea);
    } else {
        left_saved_regs = 0;
    }
    // node can have no template, since a template matrix, indexed by the two
    // operands' classes, can hold an empty cell. For p[n] ^= x << m, the
    // indexed address and the shift both want R0, and no template takes that
    // pair. The template masks are then 0, and the operands' own registers
    // decide what moves.
    tmpl_left_excl =
        node->desc->tmpl != 0 ? node->desc->tmpl->left_excluded : 0;
    tmpl_right_excl =
        node->desc->tmpl != 0 ? node->desc->tmpl->right_excluded : 0;
    right_temp = right != 0 ? right->desc->temp_regs : 0;
    if (left == 0 || (left->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
        left_fregs = 0;
    } else {
        left_fregs =
            (unsigned short)((int)ea_register_mask(&left->desc->value) >> 16);
    }
    if (right == 0 || (right->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
        right_fregs = 0;
    } else {
        right_fregs =
            (unsigned short)((int)ea_register_mask(&right->desc->value) >> 16);
    }
#if SHC_VC4 && SHC_RELEASE == 5010
    // VC4.1 builds R10's original only with this pointer in a local. Otherwise
    // it takes EAX, where the original has EDX.
    float_tmpl = node->desc->tmpl;
    tmpl_left_fexcl = float_tmpl != 0 ? float_tmpl->fexcluded[0] : 0;
    tmpl_right_fexcl = float_tmpl != 0 ? float_tmpl->fexcluded[1] : 0;
#else
    tmpl_left_fexcl =
        node->desc->tmpl != 0 ? node->desc->tmpl->fexcluded[0] : 0;
    tmpl_right_fexcl =
        node->desc->tmpl != 0 ? node->desc->tmpl->fexcluded[1] : 0;
#endif
    right_ftemp = right != 0 ? right->desc->ftemp_regs : 0;
    if (left != 0) {
        left->desc->busy_regs = (unsigned short)(node->desc->busy_regs |
                                                 left_regs | left_saved_regs);
        left->desc->fbusy_regs =
            (unsigned short)(node->desc->fbusy_regs | left_fregs);
        if (right != 0) {
            right->desc->busy_regs =
                (unsigned short)(node->desc->busy_regs | right_regs);
            right->desc->fbusy_regs =
                (unsigned short)(node->desc->fbusy_regs | right_fregs);
        }
    }

    // left's saved value leaves right's temporaries first. A move sets
    // left_saved_regs to the new GPR's bit, or to 0.
    if ((left_saved_regs & right_temp) != 0) {
        left_saved_regs = (unsigned short)move_saved_value_to_new_register(
            node, left, right, (int)(short)right_temp);
        moved = 1;
    }
    // left moves off the registers the template excludes for it. left also
    // moves off right's temporaries, variables' registers aside. A GPR clash
    // with right's temporaries moves left only if right must move too or
    // can't go first. An operand used as a location moves its address.
    //
    // VC6 builds the originals of R04 and later only from g_var_fpr_mask's
    // complement as an int: as a short, 11 of 1202 bytes differ. VC4 builds the
    // earlier ones only from the short.
    if ((tmpl_left_fexcl & left_fregs) != 0 ||
#if SHC_VC6
        (~(int)(short)g_var_fpr_mask & right_ftemp & left_fregs) != 0) {
#else
        ((unsigned short)~g_var_fpr_mask & right_ftemp & left_fregs) != 0) {
#endif
        move_operand_to_new_float_register(node, left, right, 0,
                                           (int)(short)tmpl_left_fexcl);
        moved = 1;
    } else if ((left_regs & tmpl_left_excl) != 0 ||
    // R15 never counts. VC6 builds R04 and later only with its bit joined
    // before the complement, and VC4 the earlier releases only with it
    // masked off after.
#if SHC_VC6
               ((~((int)(short)g_var_gpr_mask | (short)SHCGEN_SP_MASK) &
                 right_temp & left_regs) != 0 &&
#else
               (((unsigned short)~g_var_gpr_mask & right_temp & left_regs &
                 SHCGEN_NON_SP_GPR_MASK) != 0 &&
#endif
                ((tmpl_right_excl & right_regs) != 0 ||
                 try_evaluate_right_operand_first(node, left, right) == 0))) {
        if (left->desc->usage == SHCGEN_USE_LOCATION) {
            address_mask =
                (unsigned short)load_operand_address_into_new_register(
                    node, left, right, (int)(short)tmpl_left_excl);
            moved_address = 1;
        } else if (SHCGEN_LOAD_STORE_FLOAT(left->type) ||
                   SHCGEN_LOAD_STORE_DOUBLE(left->type)) {
            move_operand_to_new_float_register(node, left, right, 0,
                                               (int)(short)tmpl_left_fexcl);
        } else {
            move_operand_to_new_general_register(node, left, right, 0,
                                                 (int)(short)tmpl_left_excl);
        }
        moved = 1;
    }

    // The address went onto the stack or into a frame slot, and its reload
    // will need a GPR. With every GPR but R15 taken, right must give up its
    // own, unless left needs those too. With one GPR free, right must not move
    // into it. R15 counts as taken where the free GPRs are counted.
    if (moved_address == 1 && address_mask == 0) {
        taken = (unsigned short)(g_var_gpr_mask | tmpl_left_excl |
                                 left_saved_regs | right_regs);
        if (taken == SHCGEN_NON_SP_GPR_MASK) {
            if ((right_regs & (tmpl_left_excl | left_saved_regs)) != 0) {
                SHCGEN_REPORT_HERE(SHCGEN_MSG_NO_RELOAD_REGISTER);
            } else {
                right_excluded = right_regs;
            }
        } else if (count_clear_mask_bits((short)(g_var_gpr_mask |
                                                 tmpl_left_excl |
                                                 left_saved_regs | right_regs |
                                                 SHCGEN_SP_MASK)) == 1) {
            right_excluded =
                (short)~(g_var_gpr_mask | tmpl_left_excl | left_saved_regs |
                         right_regs | (short)SHCGEN_SP_MASK);
        }
    } else {
        moved_address = 0;
    }
    if ((right_fregs & tmpl_right_fexcl) != 0) {
        move_operand_to_new_float_register(node, left, right, 1,
                                           (int)(short)tmpl_right_fexcl);
        moved = 1;
    } else if ((right_regs & (right_excluded | tmpl_right_excl)) != 0) {
        if (SHCGEN_LOAD_STORE_FLOAT(right->type) ||
            SHCGEN_LOAD_STORE_DOUBLE(right->type)) {
            move_operand_to_new_float_register(node, left, right, 1,
                                               (int)(short)tmpl_right_fexcl);
        } else {
            move_operand_to_new_general_register(
                node, left, right, 1,
                (int)(short)(right_excluded | tmpl_right_excl));
        }
        moved = 1;
    }
    // moved_address is still 1 only where the address was pushed or put in a
    // frame slot. A GPR from the load needs no reload.
    if (moved_address == 1) {
        reload_operand_address_into_register(node, left, right,
                                             (short)tmpl_left_excl);
    }
    return (short)moved;
}

#undef EXCLUSION
