#include "shcgen_addr.h"

short SHC_CDECL operands_equal(shcgen_ea *a, shcgen_ea *b)
{
    short equal;

    equal = 0;
    if (a != 0 && b != 0 && a->type == b->type && a->base == b->base &&
        a->index == b->index && a->misc == b->misc && a->disp == b->disp &&
        (a->type & SHC_EA_VOLATILE) == 0 && (b->type & SHC_EA_VOLATILE) == 0 &&
        label_lists_equal(a->labels, b->labels) != 0) {
        equal = 1;
    }
    return equal;
}

short SHC_CDECL label_lists_equal(shcgen_label_ref *a, shcgen_label_ref *b)
{
    short equal;

    equal = 0;
    if (a == 0 || b == 0) {
        if (a == 0 && b == 0) {
            equal = 1;
        }
    } else if (a->lab0 == b->lab0 && a->lab1 == b->lab1) {
        equal = label_lists_equal(a->next, b->next);
    }
    return equal;
}
