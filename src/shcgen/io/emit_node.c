// emit_psd_for_node, by which the emitters of an expression node reach
// emit_psd_instruction.
#include "shcgen_psd.h"

void SHC_CDECL emit_psd_for_node(unsigned short op, signed char tmp,
                                 unsigned char nested_release,
                                 unsigned char size, shcgen_ea *src,
                                 shcgen_ea *dst, shcgen_node *node)
{
    unsigned char misc;

    // The originals test dest for a mode before its volatile bit. With the
    // bit alone, VC4.1's function has 202 bytes, not 210, in R26. In VC6's,
    // 170 of its 208 differ.
    if (node != 0 && ((node->type & SHCGEN_TY_VOLATILE) != 0 ||
                      ((node->desc->dest.type & SHC_EA_MODE_MASK) != 0 &&
                       (node->desc->dest.type & SHC_EA_VOLATILE) != 0))) {
        if (src != 0) {
            if ((src->type & SHC_EA_MODE_MASK) == SHC_EA_INDIRECT ||
                (src->type & SHC_EA_MODE_MASK) == SHC_EA_DISP) {
                src->type |= SHC_EA_VOLATILE;
            }
        }
        if (dst != 0) {
            if ((dst->type & SHC_EA_MODE_MASK) == SHC_EA_INDIRECT ||
                (dst->type & SHC_EA_MODE_MASK) == SHC_EA_DISP) {
                dst->type |= SHC_EA_VOLATILE;
            }
        }
    }

    if (node != 0 && !SHCGEN_SIGNED_OPERAND(node->type) &&
        (op == SHC_OP_MOV_LOC || op == SHCGEN_MACRO_MOV_LOC_BYTE ||
         op == SHCGEN_MACRO_MOV_LOC_WORD || op == SHCGEN_MACRO_MOV_LOC_LONG)) {
        misc = SHCGEN_MOV_LOC_UNSIGNED;
    } else {
        misc = 0;
    }

    emit_psd_instruction(op, tmp, nested_release, size, misc, src, dst);
}
