// The folds of the comparisons.
#include "shcgen_fold.h"

// kind must be t & SHCGEN_TY_KIND_MASK. SIGNED_EQUALITY tests whether t
// compares as signed. For ordering comparisons, the originals make three more
// type checks. A pointer or function base type has the pointer kind. So all
// three checks pass when SIGNED_EQUALITY holds. Without those checks, VC4.1's
// fold_constant_comparison has 1320 bytes, not 1392. VC6's function has 1328,
// not 1400.
#define SIGNED_EQUALITY(t, kind)                                               \
    (((t) & SHCGEN_TY_UNSIGNED) == 0 && (kind) != SHCGEN_TY_ARRAY &&           \
     (kind) != SHCGEN_TY_POINTER)
#define SIGNED_ORDER(t, kind)                                                  \
    (SIGNED_EQUALITY(t, kind) &&                                               \
     ((t) & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_POINTER &&                       \
     ((t) & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_FUNCTION &&                      \
     (kind) != SHCGEN_TY_ARRAY)

// Fold one comparison by the type of its left operand: by fold_signed where
// is_signed holds, and else by fold_OP_unsigned, fold_float_OP or
// fold_double_OP. Its breaks leave the switch it stands in. In a do-while they
// would leave only that, and VC6 then builds 28 bytes more.
#define FOLD_COMPARISON(op, is_signed, fold_signed)                            \
    {                                                                          \
        type = left->type;                                                     \
        kind = (unsigned char)(type & SHCGEN_TY_KIND_MASK);                    \
        if (!SHCGEN_IS_FLOATING(type)) {                                       \
            if (is_signed(type, kind)) {                                       \
                status = fold_signed(SHCGEN_INT_VALUE(left),                   \
                                     SHCGEN_INT_VALUE(right),                  \
                                     SHCGEN_INT_VALUE(out));                   \
                break;                                                         \
            }                                                                  \
            status = fold_##op##_unsigned(SHCGEN_WORD_VALUE(left),             \
                                          SHCGEN_WORD_VALUE(right),            \
                                          SHCGEN_INT_VALUE(out));              \
            break;                                                             \
        }                                                                      \
        if (SHCGEN_USES_FLOAT_WORD(type)) {                                    \
            status = fold_float_##op(SHCGEN_WORD_VALUE(left),                  \
                                     SHCGEN_WORD_VALUE(right),                 \
                                     SHCGEN_INT_VALUE(out));                   \
            break;                                                             \
        }                                                                      \
        if (SHCGEN_USES_DOUBLE_WORDS(type)) {                                  \
            status =                                                           \
                fold_double_##op(SHCGEN_READ_DOUBLE(lhs, left->desc->value),   \
                                 SHCGEN_READ_DOUBLE(rhs, right->desc->value),  \
                                 SHCGEN_INT_VALUE(out));                       \
        }                                                                      \
    }

short SHC_CDECL fold_constant_comparison(int op, shcgen_node *left,
                                         shcgen_node *right, shcgen_node *out)
{
    short status;
    unsigned char kind;
    unsigned char type;
    SHCGEN_DOUBLE_LOCAL(lhs)
    SHCGEN_DOUBLE_LOCAL(rhs)

    status = 0;
    // fold_constant_node passes op as a signed char. The originals switch on
    // its low byte. With switch (op), VC4.1's function has 1388 bytes, not
    // 1392. VC6's function has 1392, not 1400.
    switch ((unsigned char)op) {
    case SHCGEN_IL_EQ:
        FOLD_COMPARISON(eq, SIGNED_EQUALITY, fold_int_eq);
        break;
    case SHCGEN_IL_NE:
        FOLD_COMPARISON(ne, SIGNED_EQUALITY, fold_int_ne);
        break;
    case SHCGEN_IL_LT:
        FOLD_COMPARISON(lt, SIGNED_ORDER, fold_int_lt);
        break;
    case SHCGEN_IL_LE:
        FOLD_COMPARISON(le, SIGNED_ORDER, fold_int_le);
        break;
    case SHCGEN_IL_GT:
        FOLD_COMPARISON(gt, SIGNED_ORDER, fold_int_gt);
        break;
    case SHCGEN_IL_GE:
        FOLD_COMPARISON(ge, SIGNED_ORDER, fold_ge_signed);
        break;
    }
    return status;
}
