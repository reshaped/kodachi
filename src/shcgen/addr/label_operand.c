// The operand that a jump to a label takes, in the original's two copies.
#include "shcgen_addr.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"

shcgen_ea *SHC_CDECL make_label_operand(short labno)
{
    shcgen_label_ref *labels;
    shcgen_ea *operand;

    labels = alloc_zeroed(sizeof *labels);
    labels->lab0 = labno;
    operand = alloc_zeroed(sizeof *operand);
    fill_ea(operand, SHC_EA_IMMEDIATE, -1, -1, 0, 0, labels);
    return operand;
}

shcgen_ea *SHC_CDECL new_label_operand(short labno)
{
    shcgen_label_ref *ref;
    shcgen_ea *operand;

    // The null test never fails, since alloc_zeroed ends the run when it can't
    // allocate.
    SHCGEN_HOST_INIT(operand, 0);
    ref = alloc_zeroed(sizeof *ref);
    if (ref != 0) {
        fill_label_ref(ref, labno, 0);
        operand = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, 0, 0, ref);
    } else {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_NO_MEMORY);
    }
    return operand;
}
