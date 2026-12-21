// An arithmetic right shift by a constant, made of logical shifts. Only R03 and
// later emit it.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_psd.h"

void SHC_CDECL emit_signed_right_shift(shcgen_node *node, shcgen_ea *count,
                                       shcgen_ea *reg, shcgen_ea **operands)
{
    shcgen_ea *target;
    short done;
    short negative;

    // Each jump reads its scratch register from a copy of operands[0]. The
    // original never frees the copy.
    emit_psd_for_node(SHC_OP_CMP_PZ, -1, 0, SHC_SIZE_LONG, copy_ea(reg), 0,
                      node);
    negative = make_new_label_number();
    target = new_label_operand(negative);
    emit_psd_for_node(SHC_OP_JUMPF, copy_ea(operands[0])->base, 0,
                      SHC_SIZE_LONG, target, 0, node);
    emit_right_shift_by_constant(reg, count->disp, SHCGEN_SHIFT_LOGICAL_RIGHT);
    done = make_new_label_number();
    target = new_label_operand(done);
    emit_psd_for_node(SHC_OP_JUMP, copy_ea(operands[0])->base, 0, SHC_SIZE_LONG,
                      target, 0, node);

    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, negative,
                      (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    emit_psd_for_node(SHC_OP_NOT, -1, 0, SHC_SIZE_LONG, copy_ea(reg),
                      copy_ea(reg), node);
    emit_right_shift_by_constant(reg, count->disp, SHCGEN_SHIFT_LOGICAL_RIGHT);
    emit_psd_for_node(SHC_OP_NOT, -1, 0, SHC_SIZE_LONG, copy_ea(reg),
                      copy_ea(reg), node);
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, done, (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
}
