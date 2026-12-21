// The folds of <<, >>, &, ^ and |.
#include "shcgen_fold.h"

// Fold one operator by the signedness of its left operand, with fold_OP_signed
// or fold_OP_unsigned.
#define FOLD_BITWISE(op)                                                       \
    do {                                                                       \
        if (SHCGEN_SIGNED_OPERAND(left->type)) {                               \
            status = fold_##op##_signed(SHCGEN_INT_VALUE(left),                \
                                        SHCGEN_INT_VALUE(right),               \
                                        SHCGEN_INT_VALUE(out));                \
        } else {                                                               \
            status = fold_##op##_unsigned(SHCGEN_WORD_VALUE(left),             \
                                          SHCGEN_WORD_VALUE(right),            \
                                          SHCGEN_WORD_VALUE(out));             \
        }                                                                      \
    } while (0)

short SHC_CDECL fold_constant_bitwise(int op, shcgen_node *left,
                                      shcgen_node *right, shcgen_node *out)
{
    short status;

    status = 0;
    // fold_constant_node passes op as a signed char. The originals switch on
    // its low byte. With switch (op), VC4.1's function has 540 bytes, not 544.
    // With VC6, 504 of 544 bytes differ.
    switch ((unsigned char)op) {
    case SHCGEN_IL_SL:
        FOLD_BITWISE(shl);
        break;
    case SHCGEN_IL_SR:
        FOLD_BITWISE(shr);
        break;
    case SHCGEN_IL_B_AND:
        FOLD_BITWISE(and);
        break;
    case SHCGEN_IL_B_XOR:
        FOLD_BITWISE(xor);
        break;
    case SHCGEN_IL_B_OR:
        FOLD_BITWISE(or);
        break;
    }
    return status;
}
