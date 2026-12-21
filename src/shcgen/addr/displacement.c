// Whether a folded address can stand: its label count, its displacement for
// the access that uses it, and the class its operands fold by.
#include "shcgen_addr.h"

int SHC_CDECL ea_label_list_too_long(shcgen_ea *operand)
{
    int too_long;

    too_long = 0;
    // VC4.1 builds the originals only with operand->type read as a signed char.
    // With an unsigned read, the function has 100 bytes, not 96. VC6 builds
    // either.
    switch ((signed char)operand->type & SHC_EA_MODE_MASK) {
    case SHC_EA_INDIRECT:
    case SHC_EA_IMMEDIATE:
    case SHC_EA_DISP:
    case SHCGEN_EA_DIRECT_MEMORY:
        if (operand->labels != 0) {
            too_long = count_label_refs(operand->labels) >
                       SHCGEN_MAX_FOLDED_LABEL_NODES;
        }
        break;
    }
    return too_long;
}

int SHC_CDECL count_label_refs(const shcgen_label_ref *pair)
{
    int nodes;

    nodes = 0;
    while (pair != 0) {
        nodes++;
        pair = pair->next;
    }
    return nodes;
}

#define ACCESS_TYPE (access->type & SHCGEN_TY_BASE_MASK)
#define ACCESS_KIND (access->type & SHCGEN_TY_KIND_MASK)
// Whether offset is in reach of @(disp,Rn), up to limit, or out of reach of
// ADD #imm.
#define FOLDABLE_OFFSET(limit)                                                 \
    ((offset >= 0 && offset <= (limit)) ||                                     \
     offset >= (SHCGEN_MAX_ADD_IMMEDIATE + 1))

// VC6 builds R04 and later only with one exit from this function and the
// next. With a return for each goto done, this one has 386 bytes, not 378. In
// the next, 221 of its 304 bytes differ. VC4.1 builds the earlier originals
// either way.
short SHC_CDECL displacement_ok_for_dereference(shcgen_node *node,
                                                int skip_disp_check)
{
    shcgen_node *access;
    const shcgen_ea *operand;
    int offset;
    short keep_fold;
    short found_deref;
    short walking;

    keep_fold = 0;
    found_deref = 0;
    walking = 1;
    access = node->parent;
    operand = &node->desc->value;
    offset = operand->disp;
    while (access != 0) {
        switch ((signed char)access->op) {
        case SHCGEN_IL_CAST:
        case SHCGEN_IL_ADD:
        case SHCGEN_IL_SUB:
            if (ACCESS_TYPE != SHCGEN_TY_POINTER &&
                ACCESS_TYPE != SHCGEN_TY_INT && ACCESS_TYPE != SHCGEN_TY_LONG &&
                ACCESS_KIND != SHCGEN_TY_ARRAY) {
                walking = 0;
            }
            break;
        case SHCGEN_IL_ASTER:
            found_deref = 1;
            walking = 0;
            break;
        default:
            walking = 0;
            break;
        }
        if (!walking) {
            break;
        }
        access = access->parent;
    }
    if (found_deref == 1) {
        // The originals test the labels and skip_disp_check separately. With
        // one test of both, VC4.1's function has 426 bytes, not 430. VC6 builds
        // either.
        if (operand->labels != 0) {
            keep_fold = 1;
            goto done;
        }
        if (skip_disp_check != 0) {
            keep_fold = 1;
            goto done;
        }
        // Through a register other than the frame's, an offset that @(disp,Rn)
        // reaches by the access's width stays folded. One past that which ADD
        // #imm can still add stays with the ADD. A larger one folds. An access
        // of any type not listed folds every offset from 0 up. A frame slot's
        // address keeps any offset, since the frame's size isn't known yet.
        // Each offset kept must be aligned for the access.
        if ((((SHCGEN_EA_MODE(operand) == SHC_EA_INDIRECT ||
               SHCGEN_EA_MODE(operand) == SHC_EA_DISP) &&
              operand->base != SHCGEN_FRAME_BASE) &&
             ((ACCESS_TYPE == SHCGEN_TY_CHAR &&
               FOLDABLE_OFFSET(SHCGEN_MAX_DISP_BYTE)) ||
              (ACCESS_TYPE == SHCGEN_TY_SHORT &&
               FOLDABLE_OFFSET(SHCGEN_MAX_DISP_WORD)) ||
              ((ACCESS_TYPE == SHCGEN_TY_INT || ACCESS_TYPE == SHCGEN_TY_LONG ||
                ACCESS_TYPE == SHCGEN_TY_FLOAT ||
                ACCESS_TYPE == SHCGEN_TY_POINTER) &&
               FOLDABLE_OFFSET(SHCGEN_MAX_DISP_LONG)) ||
              (ACCESS_KIND != SHCGEN_TY_INTEGER &&
               ACCESS_TYPE != SHCGEN_TY_FLOAT &&
               ACCESS_TYPE != SHCGEN_TY_POINTER && offset >= 0))) ||
            SHCGEN_EA_IS_FRAME(operand)) {
            keep_fold =
                displacement_aligned_for_type(access, (unsigned char)offset);
        } else {
            // keep_fold is 0 already, but the originals store it again.
            // Without the store, VC4.1's function has 426 bytes, not 430.
            // VC6's function has 394, not 378.
            keep_fold = 0;
        }
        goto done;
    }
    if (SHCGEN_EA_IS_FRAME(operand)) {
        keep_fold = 1;
    }
done:
    return keep_fold;
}

short SHC_CDECL classify_address_operand(shcgen_node *operand)
{
    const shcgen_node_desc *desc;
    const shcgen_ea *ea;
    short result;

    desc = operand->desc;
    ea = SHCGEN_RESULT_EA(desc);
    result = SHCGEN_ADDR_NONE;
    if (SHCGEN_EA_MODE(ea) == SHC_EA_IMMEDIATE && ea->labels == 0) {
        result = SHCGEN_ADDR_CONSTANT;
        goto done;
    }
    if (SHCGEN_EA_IS_FRAME(ea) && (ea->type & SHCGEN_EA_ADDRESS) != 0) {
        result = SHCGEN_ADDR_FRAME;
        goto done;
    }
    if ((SHCGEN_EA_MODE(ea) == SHC_EA_IMMEDIATE && ea->labels != 0) ||
        (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY &&
         (ea->type & SHCGEN_EA_ADDRESS) != 0)) {
        result = SHCGEN_ADDR_SYMBOL;
        goto done;
    }
    if ((SHCGEN_EA_MODE(ea) == SHC_EA_INDIRECT ||
         SHCGEN_EA_MODE(ea) == SHC_EA_DISP) &&
        ea->base != SHCGEN_FRAME_BASE && (ea->disp != 0 || ea->labels != 0) &&
        (ea->type & SHCGEN_EA_ADDRESS) != 0) {
        if (ea->base == SHC_REG_R0) {
            result = SHCGEN_ADDR_R0_DISP;
        } else {
            result = SHCGEN_ADDR_REG_DISP;
        }
        goto done;
    }
    if (SHCGEN_EA_MODE(ea) == SHC_EA_REG ||
        ((SHCGEN_EA_MODE(ea) == SHC_EA_INDIRECT ||
          (SHCGEN_EA_MODE(ea) == SHC_EA_DISP && ea->disp == 0 &&
           ea->labels == 0)) &&
         (ea->type & SHCGEN_EA_ADDRESS) != 0)) {
        if (ea->base != SHCGEN_FRAME_BASE) {
            if (ea->base == SHC_REG_R0) {
                result = SHCGEN_ADDR_R0;
            } else {
                result = SHCGEN_ADDR_REG;
            }
            goto done;
        }
    }
    if ((ea->type & SHCGEN_EA_ADDRESS) == 0) {
        if (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY ||
            SHCGEN_EA_MODE(ea) == SHC_EA_INDIRECT ||
            SHCGEN_EA_MODE(ea) == SHC_EA_DISP ||
            SHCGEN_EA_MODE(ea) == SHC_EA_POSTINC ||
            SHCGEN_EA_MODE(ea) == SHC_EA_INDEXED) {
            result = SHCGEN_ADDR_MEMORY;
        }
    }
done:
    return result;
}
