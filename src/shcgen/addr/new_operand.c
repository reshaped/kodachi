#include "shcgen_addr.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"

shcgen_ea *SHC_CDECL new_ea_operand(unsigned char mode, signed char base,
                                    signed char index, int disp,
                                    unsigned char type_flags,
                                    shcgen_label_ref *labels)
{
    shcgen_ea *operand;

    // The null test never fails, as in new_label_operand. fill_ea narrows the
    // type to an unsigned char, but the originals pass it as a signed one.
    // Without the cast, VC4.1's function has 111 bytes, not 110. VC6's
    // function has 122, not 112.
    operand = alloc_zeroed(sizeof *operand);
    if (operand != 0) {
        fill_ea(operand, (signed char)(type_flags | mode), base, index, 0, disp,
                labels);
    } else {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_NO_MEMORY);
    }
    return operand;
}
