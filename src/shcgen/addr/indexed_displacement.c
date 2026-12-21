#include "shcgen_addr.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_template_plan.h"

short SHC_CDECL fold_large_displacement_into_r0_index(shcgen_node *node,
                                                      shcgen_node *left,
                                                      shcgen_node *right)
{
    shcgen_node *base_node;
    shcgen_node *offset_node;
    shcgen_node *parent;
    shcgen_ea *operand;
    int offset;
    // VC4.1 builds the originals only with these two in one stack slot, and
    // gives them one only in a union.
    union {
        int r0_available;
        signed char op;
    } state;
    short result;

    if (classify_address_operand(left) == SHCGEN_ADDR_REG) {
        base_node = left;
        offset_node = right;
    } else {
        base_node = right;
        offset_node = left;
    }
    operand = SHCGEN_RESULT_EA(offset_node->desc);
    parent = node->parent;
    offset = operand->disp;
    // Each test that keeps the offset out of R0 goes to done, as in the
    // originals. With a return of 0 for each, VC4.1's function has 721 bytes,
    // not 665, in R26. VC6's function has 682, not 619.
    result = 0;
    if (parent->desc->usage == SHCGEN_USE_LOCATION) {
        // VC6 builds R04 and later only with the store's op read again at each
        // test. VC4.1 builds the earlier releases only with it kept in
        // state.op.
#if SHC_VC6
#define STORE_OP ((signed char)parent->parent->op)
#else
        state.op = (signed char)parent->parent->op;
#define STORE_OP state.op
#endif
        if (STORE_OP == SHCGEN_IL_ASSIGN &&
            (parent->parent->desc->selection_flags & SHCGEN_MAY_CLOBBER_R0) !=
                0) {
            goto done;
        }
        if (((STORE_OP >= SHCGEN_IL_PRI && STORE_OP <= SHCGEN_IL_POD) ||
             (STORE_OP >= SHCGEN_IL_A_ADD && STORE_OP <= SHCGEN_IL_ASSIGN)) &&
            parent->parent->desc->tmpl != 0 &&
            (parent->parent->desc->tmpl->left_excluded & SHCGEN_R0_MASK) != 0) {
            goto done;
        }
    }
#undef STORE_OP
    // An offset without labels stays put if it's negative or within the
    // @(disp,Rn) range for the access width. On a temporary base, an offset
    // that fits ADD #imm stays too. The limits ignore alignment: a long's
    // offset of 58 stays, though @(disp,Rn) can't encode it. An offset with
    // labels isn't known yet, so no limit applies to it. The limits apply only
    // to the access types tested below. Each test of a temporary base repeats
    // the lower limit, which VC4.1 needs. Without the three repeats, the
    // function has 650 bytes, not 665, in R26.
#define ACCESS_TYPE (parent->type & SHCGEN_TY_BASE_MASK)
    if (ACCESS_TYPE == SHCGEN_TY_CHAR && operand->labels == 0) {
        if (offset <= SHCGEN_MAX_DISP_BYTE) {
            goto done;
        }
        if (base_node->desc->opnd_class == SHCGEN_OPND_TEMP &&
            offset > SHCGEN_MAX_DISP_BYTE &&
            offset <= SHCGEN_MAX_ADD_IMMEDIATE) {
            goto done;
        }
    }
    if (ACCESS_TYPE == SHCGEN_TY_SHORT && operand->labels == 0) {
        if (offset <= SHCGEN_MAX_DISP_WORD) {
            goto done;
        }
        if (base_node->desc->opnd_class == SHCGEN_OPND_TEMP &&
            offset > SHCGEN_MAX_DISP_WORD &&
            offset <= SHCGEN_MAX_ADD_IMMEDIATE) {
            goto done;
        }
    }
    if ((ACCESS_TYPE == SHCGEN_TY_INT || ACCESS_TYPE == SHCGEN_TY_LONG ||
         ACCESS_TYPE == SHCGEN_TY_FLOAT || ACCESS_TYPE == SHCGEN_TY_POINTER) &&
        operand->labels == 0) {
        if (offset <= SHCGEN_MAX_DISP_LONG) {
            goto done;
        }
        if (base_node->desc->opnd_class == SHCGEN_OPND_TEMP &&
            offset > SHCGEN_MAX_DISP_LONG &&
            offset <= SHCGEN_MAX_ADD_IMMEDIATE) {
            goto done;
        }
    }
#undef ACCESS_TYPE
    if ((offset_node->desc->dest.type & SHC_EA_MODE_MASK) != 0) {
        goto done;
    }
    // If the base is evaluated second, it must not use R0 as a temporary. VC6
    // builds R04 and later only with offset_node first in these two
    // comparisons. VC4.1 builds the originals only with the conditional's value
    // tested against 0 again. Without that test, the function has 674 bytes,
    // not 665, in R26.
    state.r0_available =
        ((node->desc->eval_flags & SHCGEN_RIGHT_FIRST) != 0
             ? !(offset_node == right &&
                 (left->desc->temp_regs & SHCGEN_R0_MASK) != 0)
             : !(offset_node == left &&
                 (right->desc->temp_regs & SHCGEN_R0_MASK) != 0)) != 0;
    if (state.r0_available) {
        fill_ea(&offset_node->desc->dest, SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
        g_r0_used = 1;
        // Both of the transfer's tries avoid the registers of the base's
        // value, and the first also the sum's busy registers. The address
        // below takes the base's result, which can be a register other than
        // its value's.
        plan_operand_transfer(
            &offset_node->desc->value, &offset_node->desc->dest,
            SHCGEN_SLOT_TRANSFER, offset_node, SHCGEN_MACRO_LOAD_REGISTER,
            (signed char)offset_node->type,
            ea_register_mask(&base_node->desc->value) |
                SHCGEN_GPRS_IN_BOTH(node->desc->busy_regs),
            ea_register_mask(&base_node->desc->value), offset_node);
        // The value shares the label list of the base's result, which
        // free_node_descriptor_tree never frees for an indexed operand. The
        // native build copies the whole operand, which a host's wider label
        // pointer can make larger than SHCGEN_EA_WORDS.
#if defined(_MSC_VER)
        copy_words(&node->desc->value, SHCGEN_RESULT_EA(base_node->desc),
                   SHCGEN_EA_WORDS);
#else
        node->desc->value = *SHCGEN_RESULT_EA(base_node->desc);
#endif
        node->desc->value.index = SHC_REG_R0;
        node->desc->value.type =
            SHCGEN_EA_WITH_MODE(node->desc->value.type, SHC_EA_INDEXED);
        node->desc->value.type |= SHCGEN_EA_ADDRESS;
        result = 1;
    }
done:
    return result;
}
