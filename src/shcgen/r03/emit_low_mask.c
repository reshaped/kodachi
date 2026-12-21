// Two template macros that mask by a power-of-two divisor less one, for R03's
// and later releases' signed % and %= by such a divisor. value is the divisor,
// an immediate whose disp is 1 << n, and the mask is (1 << n) - 1. Each
// function gives its instruction copies of value and dst, and leaves both to
// the caller.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_psd.h"

void SHC_CDECL emit_low_mask_and(shcgen_node *node, shcgen_ea *value,
                                 shcgen_ea *dst)
{
    shcgen_ea *mask;
    short bits;

    mask = copy_ea(value);
    bits = single_bit_position(value->disp);
    mask->disp = (unsigned int)SHCGEN_REG_BIT(bits) - 1U;
    emit_psd_for_node(SHC_OP_AND, -1, 0, SHC_SIZE_LONG, mask, copy_ea(dst),
                      node);
}

void SHC_CDECL emit_low_mask_move(shcgen_node *node, shcgen_ea *value,
                                  shcgen_ea *dst)
{
    shcgen_ea *mask;
    short bits;

    mask = copy_ea(value);
    bits = single_bit_position(value->disp);
    mask->disp = (unsigned int)SHCGEN_REG_BIT(bits) - 1U;
    emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, mask, copy_ea(dst),
                      node);
}
