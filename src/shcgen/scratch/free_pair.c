#include "shcgen_reg_choice.h"

int SHC_CDECL has_free_register_pair(unsigned short used, unsigned short range)
{
    int found;
    int first_reg;
    int past_last;
    unsigned short active;

    found = 0;
    for (first_reg = 0; first_reg < 16; first_reg++) {
        if (((short)range & (1 << first_reg)) != 0) {
            break;
        }
    }
    past_last = first_reg;
    while (past_last < 16 && (((short)range & (1 << past_last)) != 0)) {
        past_last++;
    }
    active = (unsigned short)(used & range);
    // VC6 builds the originals of R04 and later only with first_reg cut to a
    // short before the add. Without the cast, the function has 128 bytes, not
    // 120.
    while (first_reg < past_last - 1) {
        if ((((short)active & (1 << first_reg)) == 0) &&
            (((short)active & (1 << ((short)first_reg + 1))) == 0)) {
            found = 1;
            break;
        }
        first_reg += 2;
    }
    return found;
}
