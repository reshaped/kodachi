// The folds of !, -, ~ and casts.
#include "shcgen_fold.h"
#include "shcgen_memory.h"

short SHC_CDECL fold_constant_not(shcgen_node *operand, shcgen_node *out)
{
    short status;
    SHCGEN_DOUBLE_LOCAL(words)

    status = 0;
    if (!SHCGEN_IS_FLOATING(operand->type)) {
        if (SHCGEN_SIGNED_OPERAND(operand->type)) {
            status =
                fold_int_not(SHCGEN_INT_VALUE(operand), SHCGEN_INT_VALUE(out));
        } else {
            status = fold_lnot_unsigned(SHCGEN_WORD_VALUE(operand),
                                        SHCGEN_WORD_VALUE(out));
        }
    } else if (SHCGEN_USES_FLOAT_WORD(operand->type)) {
        status =
            fold_lnot_float(SHCGEN_WORD_VALUE(operand), SHCGEN_INT_VALUE(out));
    } else if (SHCGEN_USES_DOUBLE_WORDS(operand->type)) {
        status =
            fold_lnot_double(SHCGEN_READ_DOUBLE(words, operand->desc->value),
                             SHCGEN_INT_VALUE(out));
    }
    return status;
}

short SHC_CDECL fold_constant_unary(int op, shcgen_node *operand,
                                    shcgen_node *out)
{
    short status;
    SHCGEN_DOUBLE_LOCAL(src)
    SHCGEN_DOUBLE_LOCAL(dst)

    status = 0;
    // fold_constant_node passes op as a signed char. The originals switch on
    // its low byte. With switch (op), VC4.1's fold_constant_unary has 263
    // bytes, not 265. With VC6, 3 of 260 bytes differ.
    switch ((unsigned char)op) {
    case SHCGEN_IL_MINUS:
        if (!SHCGEN_IS_FLOATING(operand->type)) {
            if (SHCGEN_SIGNED_OPERAND(operand->type)) {
                status = fold_int_neg(SHCGEN_INT_VALUE(operand),
                                      SHCGEN_INT_VALUE(out));
            } else {
                status = fold_neg_unsigned(SHCGEN_WORD_VALUE(operand),
                                           SHCGEN_WORD_VALUE(out));
            }
        } else if (SHCGEN_USES_FLOAT_WORD(operand->type)) {
            status = fold_neg_float(SHCGEN_WORD_VALUE(operand),
                                    SHCGEN_WORD_VALUE(out));
        } else if (SHCGEN_USES_DOUBLE_WORDS(operand->type)) {
            status =
                fold_neg_double(SHCGEN_READ_DOUBLE(src, operand->desc->value),
                                SHCGEN_DOUBLE_RESULT(dst, out->desc->value));
            SHCGEN_WRITE_DOUBLE(out->desc->value, dst);
        }
        break;
    case SHCGEN_IL_CMPL:
        if (SHCGEN_SIGNED_OPERAND(operand->type)) {
            status =
                fold_int_cmpl(SHCGEN_INT_VALUE(operand), SHCGEN_INT_VALUE(out));
        } else {
            status = fold_bnot_unsigned(SHCGEN_WORD_VALUE(operand),
                                        SHCGEN_WORD_VALUE(out));
        }
        break;
    }
    return status;
}

short SHC_CDECL fold_constant_cast(shcgen_node *target, shcgen_node *operand,
                                   shcgen_node *out)
{
    short status;
    unsigned char result_type;
    SHCGEN_DOUBLE_LOCAL(src)
    SHCGEN_DOUBLE_LOCAL(dst)

    status = 0;
    if (!SHCGEN_IS_FLOATING(target->type) &&
        !SHCGEN_IS_FLOATING(operand->type)) {
        out->desc->value.disp = operand->desc->value.disp;
    } else {
        if (!SHCGEN_IS_FLOATING(operand->type)) {
            // VC4.1 builds the originals only with target's type in a local
            // here. Through target->type, 3 of the function's 744 bytes differ.
            // No count of names above the function makes it match. VC6 builds
            // either.
            unsigned char target_type = target->type;

            if (SHCGEN_SIGNED_OPERAND(operand->type)) {
                if (SHCGEN_USES_FLOAT_WORD(target_type)) {
                    status = convert_int_to_float(SHCGEN_INT_VALUE(operand),
                                                  SHCGEN_WORD_VALUE(out));
                } else if (SHCGEN_USES_DOUBLE_WORDS(target_type)) {
                    status = convert_int_to_double(
                        SHCGEN_INT_VALUE(operand),
                        SHCGEN_DOUBLE_RESULT(dst, out->desc->value));
                    SHCGEN_WRITE_DOUBLE(out->desc->value, dst);
                }
            } else {
                if (SHCGEN_USES_FLOAT_WORD(target_type)) {
                    status = convert_uint_to_float(SHCGEN_WORD_VALUE(operand),
                                                   SHCGEN_WORD_VALUE(out));
                } else if (SHCGEN_USES_DOUBLE_WORDS(target_type)) {
                    status = convert_uint_to_double(
                        SHCGEN_WORD_VALUE(operand),
                        SHCGEN_DOUBLE_RESULT(dst, out->desc->value));
                    SHCGEN_WRITE_DOUBLE(out->desc->value, dst);
                }
            }
        } else if (SHCGEN_USES_FLOAT_WORD(operand->type)) {
            if (!SHCGEN_IS_FLOATING(target->type)) {
                if (SHCGEN_SIGNED_OPERAND(target->type)) {
                    status = convert_float_to_int(SHCGEN_WORD_VALUE(operand),
                                                  SHCGEN_INT_VALUE(out));
                } else {
                    status = convert_float_to_uint(SHCGEN_WORD_VALUE(operand),
                                                   SHCGEN_INT_VALUE(out));
                }
            } else if (SHCGEN_USES_FLOAT_WORD(target->type)) {
                out->desc->value.disp = operand->desc->value.disp;
            } else if (SHCGEN_USES_DOUBLE_WORDS(target->type)) {
                status = convert_float_to_double(
                    SHCGEN_WORD_VALUE(operand),
                    SHCGEN_DOUBLE_RESULT(dst, out->desc->value));
                SHCGEN_WRITE_DOUBLE(out->desc->value, dst);
            }
        } else if (SHCGEN_USES_DOUBLE_WORDS(operand->type)) {
            if (!SHCGEN_IS_FLOATING(target->type)) {
                if (SHCGEN_SIGNED_OPERAND(target->type)) {
                    status = convert_double_to_int(
                        SHCGEN_READ_DOUBLE(src, operand->desc->value),
                        SHCGEN_INT_VALUE(out));
                } else {
                    status = convert_double_to_uint(
                        SHCGEN_READ_DOUBLE(src, operand->desc->value),
                        SHCGEN_INT_VALUE(out));
                }
            } else if (SHCGEN_USES_FLOAT_WORD(target->type)) {
                status = convert_double_to_float(
                    SHCGEN_READ_DOUBLE(src, operand->desc->value),
                    SHCGEN_WORD_VALUE(out));
            } else if (SHCGEN_USES_DOUBLE_WORDS(target->type)) {
                copy_words(SHCGEN_DOUBLE_RESULT(dst, out->desc->value),
                           SHCGEN_READ_DOUBLE(src, operand->desc->value), 2);
                SHCGEN_WRITE_DOUBLE(out->desc->value, dst);
            }
        }
    }

    result_type = (unsigned char)(out->type & SHCGEN_TY_BASE_MASK);
    if (result_type == SHCGEN_TY_CHAR) {
        if (SHCGEN_SIGNED_OPERAND(out->type)) {
            out->desc->value.disp = (int)(signed char)out->desc->value.disp;
        } else {
            out->desc->value.disp &= 0xff;
        }
    } else if (result_type == SHCGEN_TY_SHORT) {
        if (SHCGEN_SIGNED_OPERAND(out->type)) {
            out->desc->value.disp = (int)(short)out->desc->value.disp;
        } else {
            out->desc->value.disp &= 0xffff;
        }
    }
    return status;
}
