#include "shcgen_reg_choice.h"

short SHC_CDECL two_bit_mask_bit_position(int mask, short want_low)
{
    short low_bit;
    short second_bit;
    short bit;
    short set_bits;

    set_bits = 0;
    low_bit = -1;
    second_bit = -1;
    for (bit = 0; bit < 32; bit++) {
        if ((mask & 1) != 0) {
            if (set_bits == 0) {
                low_bit = bit;
            } else if (set_bits == 1) {
                second_bit = bit;
            } else {
                low_bit = -1;
                break;
            }
            set_bits++;
        }
        mask >>= 1;
    }
    if (low_bit != -1 && second_bit == -1) {
        low_bit = -1;
    }
    return want_low ? low_bit : second_bit;
}
