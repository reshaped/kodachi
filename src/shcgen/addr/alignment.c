#include "shcgen_addr.h"

short SHC_CDECL displacement_aligned_for_type(shcgen_node *access,
                                              unsigned char disp)
{
    short aligned;

    aligned = 1;
    if (SHCGEN_ALIGN_IS_2(access->type)) {
        if ((disp & 1) != 0) {
            aligned = 0;
        }
    } else if (SHCGEN_ALIGN_IS_4(access->type)) {
        if ((disp & 3) != 0) {
            aligned = 0;
        }
    }
    return aligned;
}
