// The folds of && and ||.
#include "shcgen_fold.h"

short SHC_CDECL fold_constant_logical(int op, shcgen_node *left,
                                      shcgen_node *right, shcgen_node *out)
{
    int left_truth;
    int right_truth;
    short status;
    SHCGEN_DOUBLE_LOCAL(words)

    // The folds of ! write 1 for a zero operand, and ^= 1 turns that into the
    // operand's truth. Each returns a status of 0.
    status = 0;
    SHCGEN_HOST_INIT(left_truth, 0);
    SHCGEN_HOST_INIT(right_truth, 0);
    if (!SHCGEN_IS_FLOATING(left->type)) {
        if (SHCGEN_SIGNED_OPERAND(left->type)) {
            status = fold_int_not(SHCGEN_INT_VALUE(left), &left_truth);
        } else {
            status = fold_lnot_unsigned(SHCGEN_WORD_VALUE(left),
                                        (unsigned int *)&left_truth);
        }
    } else if (SHCGEN_USES_FLOAT_WORD(left->type)) {
        status = fold_lnot_float(SHCGEN_WORD_VALUE(left), &left_truth);
    } else if (SHCGEN_USES_DOUBLE_WORDS(left->type)) {
        status = fold_lnot_double(SHCGEN_READ_DOUBLE(words, left->desc->value),
                                  &left_truth);
    }
    left_truth ^= 1;
    // fold_constant_node passes op as a signed char. The originals test its low
    // byte, here and below. Without the three casts, VC4.1's function has 377
    // bytes, not 375. With VC6, 4 of 396 bytes differ.
    if (((unsigned char)op == SHCGEN_IL_AND && left_truth != 0) ||
        ((unsigned char)op == SHCGEN_IL_OR && left_truth == 0)) {
        if (!SHCGEN_IS_FLOATING(right->type)) {
            if (SHCGEN_SIGNED_OPERAND(right->type)) {
                status = fold_int_not(SHCGEN_INT_VALUE(right), &right_truth);
            } else {
                status = fold_lnot_unsigned(SHCGEN_WORD_VALUE(right),
                                            (unsigned int *)&right_truth);
            }
        } else if (SHCGEN_USES_FLOAT_WORD(right->type)) {
            status = fold_lnot_float(SHCGEN_WORD_VALUE(right), &right_truth);
        } else if (SHCGEN_USES_DOUBLE_WORDS(right->type)) {
            status = fold_lnot_double(
                SHCGEN_READ_DOUBLE(words, right->desc->value), &right_truth);
        }
        right_truth ^= 1;
        // For &&, left_truth is 1 here, so both arms store right_truth. The
        // originals test op all the same. Without the test, VC4.1's function
        // has 334 bytes, not 375. VC6's function has 336, not 396.
        if ((unsigned char)op == SHCGEN_IL_AND) {
            left_truth = left_truth && right_truth;
        } else {
            left_truth = right_truth;
        }
    }
    out->desc->value.disp = left_truth;
    return status;
}
