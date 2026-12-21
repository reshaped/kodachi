// Narrowing conversion checks and type compatibility predicates for
// assignments, initializers, arguments, and function redeclarations.
#include "shcfrt_sema.h"

int SHC_CDECL check_usual_conv_loss(const shcfrt_expr *dst,
                                    const shcfrt_expr *src)
{
    int loses;
    signed char row;
    signed char column;

    loses = 0;
    if (dst->tbtype != src->tbtype && dst->op != AST_BIT_FIELD &&
        src->op != AST_BIT_FIELD) {
        row = (signed char)((dst->tbtype >> TB_CODE_SHIFT) & TB_CODE_MASK);
        column = (signed char)((src->tbtype >> TB_CODE_SHIFT) & TB_CODE_MASK);
        if ((g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) != 0) {
            loses = g_conv_loss_tbl_f1[row][column];
#if SHC_RELEASE >= 5026
        } else if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE ||
                   g_cmn_info->fpu_precision == SHCFRT_PRECISION_DOUBLE) {
            loses = g_conv_loss_tbl_f2[row][column];
#endif
        } else {
            loses = g_conv_loss_tbl_std[row][column];
        }
    }
    return loses;
}

int SHC_CDECL types_compatible_init(shcfrt_type *lhs, shcfrt_type *rhs)
{
    int ok;
    shcfrt_proto_arg *p1;
    shcfrt_proto_arg *p2;

    ok = 1;
    if ((TB_IS_ARRAY(lhs->tbtype) && TB_BASE(rhs->tbtype) == TB_POINTER) ||
        (TB_BASE(lhs->tbtype) == TB_POINTER && TB_IS_ARRAY(rhs->tbtype)) ||
        (TB_IS_ARRAY(lhs->tbtype) && TB_IS_ARRAY(rhs->tbtype))) {
        lhs = lhs->link.next_type;
        rhs = rhs->link.next_type;
    } else if (TB_BASE(lhs->tbtype) == TB_FUNCTION &&
               TB_BASE(rhs->tbtype) == TB_POINTER) {
        rhs = rhs->link.next_type;
    } else if (TB_BASE(rhs->tbtype) == TB_FUNCTION &&
               TB_BASE(lhs->tbtype) == TB_POINTER) {
        lhs = lhs->link.next_type;
    }
    while (ok == 1 && lhs != 0 && rhs != 0) {
#if SHC_RELEASE >= 5031
        if ((((unsigned char)effective_type(lhs) ^
              (unsigned char)effective_type(rhs)) &
             TB_UNQUALIFIED) == 0 &&
#else
        if (((rhs->tbtype ^ lhs->tbtype) & TB_UNQUALIFIED) == 0 &&
#endif
            ((rhs->tbflag ^ lhs->tbflag) & TF_KIND) == 0) {
#if SHC_RELEASE >= 5031
            switch (TB_BASE(effective_type(lhs))) {
#else
            switch (TB_BASE(lhs->tbtype)) {
#endif
            case TB_RECORD_ALIGN1:
            case TB_RECORD_ALIGN2:
            case TB_RECORD_ALIGN4:
                ok = same_struct_type(lhs, rhs);
                break;
            case TB_ARRAY_ALIGN1:
            case TB_ARRAY_ALIGN2:
            case TB_ARRAY_ALIGN4:
                if (lhs->info_08.tbeleno == rhs->info_08.tbeleno &&
#if SHC_RELEASE >= 5031
                    get_size(lhs->link.next_type) ==
                        get_size(rhs->link.next_type)) {
#else
                    lhs->info_0c.tbelesz == rhs->info_0c.tbelesz) {
#endif
                    ok = 1;
                } else {
                    ok = 0;
                }
                break;
            case TB_FUNCTION:
                if (((rhs->info_08.fn.tbfunflg ^ lhs->info_08.fn.tbfunflg) &
                     FN_PROTO_MASK) == 0) {
                    if ((lhs->info_08.fn.tbfunflg & FN_PROTOTYPE) != 0) {
                        p1 = lhs->info_0c.proto_args;
                        p2 = rhs->info_0c.proto_args;
                        while (((p1 != 0) & (p2 != 0) & ok) != 0) {
                            ok =
                                types_compatible_init(p1->pttypep, p2->pttypep);
                            p1 = p1->ptnext;
                            p2 = p2->ptnext;
                        }
                        ok &= (p1 == 0 && p2 == 0);
                    }
                } else {
                    ok = 0;
                }
                break;
            default:
                if ((lhs->tbflag & TF_KIND) == TF_ENUM) {
                    ok &= (resolve_enum_type(lhs) == resolve_enum_type(rhs));
                }
                break;
            }
            lhs = ((lhs->tbflag & TF_DERIVED) == 0) ? 0 : lhs->link.next_type;
            rhs = ((rhs->tbflag & TF_DERIVED) == 0) ? 0 : rhs->link.next_type;
        } else {
            ok = 0;
        }
    }
    if (lhs != 0 || rhs != 0) {
        ok = 0;
    }
    return ok;
}

int SHC_CDECL types_compatible_func(shcfrt_type *lhs, shcfrt_type *rhs)
{
    int ok;
#if SHC_RELEASE < 5031
    unsigned char kind;
#endif
    shcfrt_proto_arg *p1;
    shcfrt_proto_arg *p2;

    ok = 1;
    while (ok == 1 && lhs != 0 && rhs != 0) {
#if SHC_RELEASE >= 5031
        if (effective_type(lhs) == effective_type(rhs) &&
            ((lhs->tbflag ^ rhs->tbflag) & TF_KIND) == 0) {
#else
        kind = lhs->tbtype;
        if (kind == rhs->tbtype &&
            ((lhs->tbflag ^ rhs->tbflag) & TF_KIND) == 0) {
#endif
#if SHC_RELEASE >= 5031
            switch (TB_BASE(effective_type(lhs))) {
#else
            switch (TB_BASE(lhs->tbtype)) {
#endif
            case TB_RECORD_ALIGN1:
            case TB_RECORD_ALIGN2:
            case TB_RECORD_ALIGN4:
                ok = same_struct_type(lhs, rhs);
                break;
            case TB_ARRAY_ALIGN1:
            case TB_ARRAY_ALIGN2:
            case TB_ARRAY_ALIGN4:
                if (lhs->info_08.tbeleno == rhs->info_08.tbeleno &&
#if SHC_RELEASE >= 5031
                    get_size(lhs->link.next_type) ==
                        get_size(rhs->link.next_type)) {
#else
                    lhs->info_0c.tbelesz == rhs->info_0c.tbelesz) {
#endif
                    ok = 1;
                } else {
                    ok = 0;
                }
                break;
            case TB_FUNCTION:
                if ((lhs->info_08.fn.tbfunflg & FN_PROTOTYPE) != 0) {
                    p1 = lhs->info_0c.proto_args;
                    if (TB_BASE(p1->pttypep->tbtype) == TB_VOID &&
                        ((rhs->info_08.fn.tbfunflg & FN_PROTOTYPE) == 0 ||
                         (rhs->info_08.fn.tbfunflg & FN_VARIADIC) == 0) &&
                        rhs->info_08.fn.tbargno == 0) {
                        break;
                    }
                    p2 = rhs->info_0c.proto_args;
                    while (((p2 != 0) & (p1 != 0) & ok) != 0) {
                        ok = types_compatible_func(p1->pttypep, p2->pttypep);
                        p1 = p1->ptnext;
                        p2 = p2->ptnext;
                    }
                    ok &= (p1 == 0 && p2 == 0 &&
                           ((rhs->info_08.fn.tbfunflg ^
                             lhs->info_08.fn.tbfunflg) &
                            FN_VARIADIC) == 0);
                }
                break;
            default:
                if ((lhs->tbflag & TF_KIND) == TF_ENUM) {
                    ok &= (resolve_enum_type(lhs) == resolve_enum_type(rhs));
                }
                break;
            }
            lhs = ((lhs->tbflag & TF_DERIVED) == 0) ? 0 : lhs->link.next_type;
            rhs = ((rhs->tbflag & TF_DERIVED) == 0) ? 0 : rhs->link.next_type;
        } else {
            ok = 0;
        }
    }
    if (lhs != 0 || rhs != 0) {
        ok = 0;
    }
    return ok;
}
