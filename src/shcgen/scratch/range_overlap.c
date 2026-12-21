#include "shcgen_reg_file.h"

int SHC_CDECL live_range_lists_overlap(shcgen_reg_range *left,
                                       shcgen_reg_range *right)
{
    int overlap;
    shcgen_reg_range *candidate;

    // The inner loop tests overlap even though it breaks as soon as overlap is
    // set. Without that test, the function has 68 bytes, not 76, in VC4's
    // releases. In VC6's, 55 of its 74 bytes differ.
    overlap = 0;
    while (!overlap && left != 0 && right != 0) {
        for (candidate = right; !overlap && candidate != 0;
             candidate = candidate->next) {
            if (left->start < candidate->start) {
                if (left->end >= candidate->start) {
                    overlap = 1;
                    break;
                }
            } else if (left->start <= candidate->end) {
                overlap = 1;
                break;
            }
        }
        left = left->next;
    }
    return overlap;
}
