// Fold a constant expression for a declaration, case label, or static
// initializer and convert its value to the target type.
#include "shcfrt/trace.h"
#include "shcfrt_crt.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

short SHC_CDECL sm_cnst(shcfrt_expr *expr, shcfrt_type *target_ty,
                        shcfrt_const_value *out)
{
    short err;
    short was_pointer;
    short was_integer;
    shcfrt_expr tmp_node;

#if !defined(_MSC_VER) || defined(__clang__)
    tmp_node.tbtype = 0;
#endif
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_CNST_START);
    }
    err = 0;
    if (target_ty == 0) {
        if (check_int_const_expr(expr) == 0) {
            err = 1;
        }
    } else {
        if (check_init_const_expr(&expr) == 0) {
            err = 1;
        }
    }
    if (err == 0) {
        was_pointer = (short)(TB_BASE(expr->tbtype) == TB_POINTER);
        was_integer = (short)TB_IS_INTEGER(expr->tbtype);
        if (target_ty != 0) {
            // A union initializer populates its first member.
            if ((target_ty->tbflag & TF_KIND) == TF_UNION) {
                while (target_ty != 0 &&
                       (target_ty->tbflag & TF_KIND) == TF_UNION) {
                    target_ty = get_struct_members(target_ty)->sttypep;
                }
            }
            if (sm_itype(expr->typep, target_ty, expr) != 0) {
                err = 2;
            }
        }
        // Folding can convert a pointer expression into an integer or an
        // integer into an address; keep the pre-fold category flags.
        eval_const_expr(expr);
        if (err == 0) {
#if SHC_RELEASE >= 5104
            if ((was_pointer != 0 && TB_IS_INTEGER(expr->tbtype)) ||
                (was_integer != 0 && TB_BASE(expr->tbtype) == TB_POINTER)) {
                out->tbtype = (unsigned char)expr->tbtype;
            } else {
                out->tbtype =
                    (unsigned char)(target_ty != 0 ? effective_type(target_ty)
                                                   : TB_INT);
            }
#else
            if (was_pointer != 0 && TB_IS_INTEGER(expr->tbtype)) {
                out->tbtype = (unsigned char)expr->tbtype;
            } else if (was_integer != 0 &&
                       TB_BASE(expr->tbtype) == TB_POINTER) {
                out->tbtype = (unsigned char)expr->tbtype;
            } else if (target_ty != 0) {
#if SHC_RELEASE >= 5031
                out->tbtype = (unsigned char)effective_type(target_ty);
#else
                out->tbtype = target_ty->tbtype;
#endif
            } else {
                out->tbtype = TB_INT;
            }
#endif

            if (TB_BASE(expr->tbtype) == TB_POINTER) {
                out->value.address.symbol =
                    (short)expr->data.value.ref.high.base;
                out->value.address.offset = expr->data.value.ref.offset;
            } else if (TB_IS_INTEGER(expr->tbtype)) {
                if ((expr->tbtype & TB_UNSIGNED) != 0) {
                    if (SHCFRT_IS_DBL(out->tbtype)) {
                        convert_uint_to_double(expr->data.value.words,
                                               out->value.words);
                    } else if (SHCFRT_IS_LDBL(out->tbtype)) {
                        convert_uint_to_double(expr->data.value.words,
                                               out->value.words);
                    } else if (SHCFRT_IS_FLT(out->tbtype)) {
                        convert_uint_to_float(expr->data.value.words,
                                              out->value.words);
                    } else if (TB_BASE(out->tbtype) == TB_POINTER) {
                        out->tbtype = TB_INT;
                        out->value.integer = expr->data.value.integer;
                    } else {
                        out->value.integer = expr->data.value.integer;
                    }
                } else {
                    if (SHCFRT_IS_DBL(out->tbtype)) {
                        convert_int_to_double(&expr->data.value.integer,
                                              out->value.words);
                    } else if (SHCFRT_IS_LDBL(out->tbtype)) {
                        convert_int_to_double(&expr->data.value.integer,
                                              out->value.words);
                    } else if (SHCFRT_IS_FLT(out->tbtype)) {
                        convert_int_to_float(&expr->data.value.integer,
                                             out->value.words);
                    } else if (TB_BASE(out->tbtype) == TB_POINTER) {
                        out->tbtype = TB_INT;
                        out->value.integer = expr->data.value.integer;
                    } else {
                        out->value.integer = expr->data.value.integer;
                    }
                }
            } else if (SHCFRT_IS_FLT(expr->tbtype)) {
                if (TB_IS_INTEGER(out->tbtype)) {
                    if ((out->tbtype & TB_UNSIGNED) != 0) {
                        convert_float_to_uint(expr->data.value.words,
                                              &out->value.integer);
                    } else {
                        convert_float_to_int(expr->data.value.words,
                                             &out->value.integer);
                    }
                } else if (SHCFRT_IS_DBL(out->tbtype)) {
                    convert_float_to_double(expr->data.value.words,
                                            out->value.words);
                } else if (SHCFRT_IS_LDBL(out->tbtype)) {
                    convert_float_to_double(expr->data.value.words,
                                            out->value.words);
                } else {
                    c_memmove(&out->value, &expr->data, 4);
                }
            } else if (SHCFRT_DBL_AFTER_FLT(expr->tbtype)) {
                if (TB_IS_INTEGER(out->tbtype)) {
                    if ((out->tbtype & TB_UNSIGNED) != 0) {
                        convert_double_to_uint(expr->data.value.words,
                                               &out->value.integer);
                    } else {
                        convert_double_to_int(expr->data.value.words,
                                              &out->value.integer);
                    }
                } else if (SHCFRT_IS_FLT(out->tbtype)) {
                    convert_double_to_float(expr->data.value.words,
                                            out->value.words);
                } else if (SHCFRT_IS_LDBL(out->tbtype)) {
                    copy_double_const(expr->data.value.words, out->value.words);
                } else {
                    c_memmove(&out->value, &expr->data, 8);
                }
            } else if (SHCFRT_IS_LDBL(expr->tbtype)) {
                if (TB_IS_INTEGER(out->tbtype)) {
                    if ((out->tbtype & TB_UNSIGNED) != 0) {
                        convert_double_to_uint(expr->data.value.words,
                                               &out->value.integer);
                    } else {
                        convert_double_to_int(expr->data.value.words,
                                              &out->value.integer);
                    }
                } else if (SHCFRT_IS_FLT(out->tbtype)) {
                    convert_double_to_float(expr->data.value.words,
                                            out->value.words);
                } else if (SHCFRT_DBL_AFTER_FLT(out->tbtype)) {
                    copy_double_const(expr->data.value.words, out->value.words);
                } else {
                    c_memmove(&out->value, &expr->data, 12);
                }
            }

            if (target_ty != 0 && TB_IS_ARITHMETIC(target_ty->tbtype)) {
                // check_usual_conv_loss inspects only op and tbtype, so a
                // temporary AST_SYMBOL node stands in for the target.
                tmp_node.op = AST_SYMBOL;
#if SHC_RELEASE >= 5031
                tmp_node.tbtype = effective_type(target_ty);
#else
                tmp_node.tbtype = (signed char)target_ty->tbtype;
#endif
                if (check_usual_conv_loss(&tmp_node, expr) != 0) {
                    err = 3;
                }
            }
            if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                stock_printf(TRACE_ILTYPE_NEW, (unsigned char)tmp_node.tbtype);
                stock_printf(TRACE_ILTYPE_OLD, (unsigned char)expr->tbtype);
            }
        }
    }
    free_expr_tree(0, expr);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_CNST_END);
    }
    return err;
}
