// The folds of +, -, *, / and %.
#include "shcgen_fold.h"

// Fold one operator by the type of its left operand, which names the fold:
// fold_int_OP, fold_OP_unsigned, fold_OP_float or fold_OP_double. Its breaks
// leave the switch it stands in. In a do-while they would leave only that, and
// VC6 then builds 16 bytes more.
#define FOLD_ARITHMETIC(op)                                                    \
    {                                                                          \
        type = left->type;                                                     \
        if (!SHCGEN_IS_FLOATING(type)) {                                       \
            if (SHCGEN_SIGNED_OPERAND(type)) {                                 \
                status = fold_int_##op(SHCGEN_INT_VALUE(left),                 \
                                       SHCGEN_INT_VALUE(right),                \
                                       SHCGEN_INT_VALUE(out));                 \
                break;                                                         \
            }                                                                  \
            status = fold_##op##_unsigned(SHCGEN_WORD_VALUE(left),             \
                                          SHCGEN_WORD_VALUE(right),            \
                                          SHCGEN_WORD_VALUE(out));             \
            break;                                                             \
        }                                                                      \
        if (SHCGEN_USES_FLOAT_WORD(type)) {                                    \
            status = fold_##op##_float(SHCGEN_WORD_VALUE(left),                \
                                       SHCGEN_WORD_VALUE(right),               \
                                       SHCGEN_WORD_VALUE(out));                \
            break;                                                             \
        }                                                                      \
        if (SHCGEN_USES_DOUBLE_WORDS(type)) {                                  \
            status = fold_##op##_double(                                       \
                SHCGEN_READ_DOUBLE(lhs, left->desc->value),                    \
                SHCGEN_READ_DOUBLE(rhs, right->desc->value),                   \
                SHCGEN_DOUBLE_RESULT(result, out->desc->value));               \
            SHCGEN_WRITE_DOUBLE(out->desc->value, result);                     \
        }                                                                      \
    }

short SHC_CDECL fold_constant_arithmetic(int op, shcgen_node *left,
                                         shcgen_node *right, shcgen_node *out)
{
    short status;
    unsigned char type;
    SHCGEN_DOUBLE_LOCAL(lhs)
    SHCGEN_DOUBLE_LOCAL(rhs)
    SHCGEN_DOUBLE_LOCAL(result)

    status = 0;
    // fold_constant_node passes op as a signed char. The originals switch on
    // its low byte. With switch (op), 967 of VC4.1's 1000 bytes differ. With
    // VC6, 942 of 1004 bytes differ.
    switch ((unsigned char)op) {
    case SHCGEN_IL_ADD:
        FOLD_ARITHMETIC(add);
        break;
    case SHCGEN_IL_SUB:
        FOLD_ARITHMETIC(sub);
        break;
    case SHCGEN_IL_MUL:
        FOLD_ARITHMETIC(mul);
        break;
    case SHCGEN_IL_DIV:
        FOLD_ARITHMETIC(div);
        break;
    case SHCGEN_IL_MOD:
        type = left->type;
        if (SHCGEN_SIGNED_OPERAND(type)) {
            status =
                fold_int_mod(SHCGEN_INT_VALUE(left), SHCGEN_INT_VALUE(right),
                             SHCGEN_INT_VALUE(out));
            break;
        }
        status =
            fold_mod_unsigned(SHCGEN_WORD_VALUE(left), SHCGEN_WORD_VALUE(right),
                              SHCGEN_WORD_VALUE(out));
        break;
    }
    return status;
}
