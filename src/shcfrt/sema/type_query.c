// Type size and alignment queries, indirect record/enum resolution,
// null-pointer constant predicates, usual arithmetic conversions, and
// redeclaration compatibility checks.
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

#define FLOAT_SIZE_INDEX 5
#define DOUBLE_SIZE_INDEX 6
#define LDOUBLE_SIZE_INDEX 7
#define POINTER_SIZE_INDEX 8

int SHC_CDECL get_type_size(shcfrt_type *tp)
{
#if SHC_VC6
    signed char index;
#endif
    int sz;

    if ((g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) != 0) {
        g_type_size_table[DOUBLE_SIZE_INDEX] = 4;
#if SHC_RELEASE >= 5026
    } else if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE) {
        g_type_size_table[DOUBLE_SIZE_INDEX] = 4;
        g_type_size_table[LDOUBLE_SIZE_INDEX] = 4;
    } else if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_DOUBLE) {
        g_type_size_table[FLOAT_SIZE_INDEX] = 8;
#endif
    }
    // VC6, R04 to R13, builds get_type_size only with the index in a signed
    // char and the size compared as unsigned. Without them it shifts and
    // masks all of EAX and branches with jne, where the original has sar
    // al,3, and al,0x1f, movsx eax,al and ja. With them, VC4.1's
    // types_compatible_decl and usual_arith_conv below differ.
#if SHC_VC6
    index = (signed char)((effective_type(tp) >> TB_CODE_SHIFT) & TB_CODE_MASK);
    sz = g_type_size_table[(int)index];
    if ((unsigned int)sz <= 0U) {
#else
#if SHC_RELEASE >= 5031
    sz = g_type_size_table[(signed char)((effective_type(tp) >> TB_CODE_SHIFT) &
                                         TB_CODE_MASK)];
#else
    sz = g_type_size_table[(
        signed char)(((signed char)tp->tbtype >> TB_CODE_SHIFT) &
                     TB_CODE_MASK)];
#endif
    if (sz == 0) {
#endif
        if (TB_IS_RECORD(tp->tbtype)) {
            sz = resolve_struct_type(tp)->info_08.tbstsize;
        } else if (TB_IS_ARRAY(tp->tbtype)) {
#if SHC_RELEASE >= 5031
            if (tp->link.next_type != 0) {
                sz = get_type_size(tp->link.next_type);
                sz *= tp->info_08.tbeleno;
            } else
#endif
            {
                sz = tp->info_08.tbeleno * tp->info_0c.tbelesz;
            }
            if (sz == 0) {
                sz = g_type_size_table[POINTER_SIZE_INDEX];
            }
        } else {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_SIZELESS_TYPE, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        }
    }
    return sz;
}

shcfrt_expr *SHC_CDECL make_pointee_size_const(shcfrt_expr *ptr_expr)
{
    shcfrt_expr *node;

    node = alloc_expr_node();
    node->op = AST_CONSTANT;
    node->tbtype = TB_ULONG;
    node->data.value.integer = get_type_size(ptr_expr->typep->link.next_type);
    return node;
}

int SHC_CDECL is_indexable_expr(shcfrt_expr *expr)
{
    shcfrt_type *elem_tp;

    return (TB_BASE(expr->tbtype) == TB_POINTER &&
            TB_BASE((elem_tp = expr->typep->link.next_type)->tbtype) !=
                TB_VOID &&
            TB_BASE(elem_tp->tbtype) != TB_FUNCTION &&
            (!TB_IS_RECORD(elem_tp->tbtype) ||
             get_struct_members(elem_tp) != 0) &&
            // The originals read the element type through expr again here.
            // With elem_tp, VC4.1 emits 94 bytes instead of 102, and 99 of
            // VC6's 102 bytes differ.
            (!TB_IS_ARRAY(expr->typep->link.next_type->tbtype) ||
             expr->typep->link.next_type->info_08.tbeleno != 0)) ||
           TB_IS_ARRAY(expr->tbtype);
}

int SHC_CDECL is_void_ptr_null_const(shcfrt_expr *expr)
{
    if (is_void_ptr_expr(expr) != 0 && ast_count_children(expr) == 1 &&
        is_int_zero_const_expr(expr->first_child) != 0) {
        return 1;
    }
    return 0;
}

int SHC_CDECL is_int_zero_const_expr(shcfrt_expr *expr)
{
    int is_zero;

    if (check_int_const_expr(expr) != 0) {
        eval_const_expr(expr);
        if (expr->op == AST_CONSTANT && TB_IS_INTEGER(expr->tbtype) &&
            expr->data.value.integer == 0) {
            is_zero = 1;
        } else {
            is_zero = 0;
        }
        // VC4.1 builds the originals only with the test's result kept in
        // is_zero. With a return under the test, it emits 55 bytes instead of
        // 66. VC6 builds either.
        if (is_zero != 0) {
            return 1;
        }
    }
    return 0;
}

int SHC_CDECL is_pointer_or_array_type(int tbtype)
{
    if (TB_BASE(tbtype) == TB_POINTER || TB_IS_ARRAY(tbtype) ||
        TB_BASE(tbtype) == TB_FUNCTION) {
        return 1;
    }
    return 0;
}

int SHC_CDECL is_void_ptr_expr(shcfrt_expr *expr)
{
    if (TB_BASE(expr->tbtype) == TB_POINTER &&
        TB_BASE(expr->typep->link.next_type->tbtype) == TB_VOID) {
        return 1;
    }
    return 0;
}

shcfrt_type *SHC_CDECL resolve_struct_type(shcfrt_type *tp)
{
    shcfrt_type *res;

    res = tp;
    if (INDIRECT_TYPE(tp) && tp->link.next_type != 0) {
        res = tp->link.next_type;
    }
    return res;
}

int SHC_CDECL same_struct_type(shcfrt_type *lhs, shcfrt_type *rhs)
{
    return resolve_struct_type(lhs) == resolve_struct_type(rhs);
}

shcfrt_member *SHC_CDECL get_struct_members(shcfrt_type *tp)
{
    return resolve_struct_type(tp)->link.members;
}

unsigned char SHC_CDECL usual_arith_conv(shcfrt_expr **lhs_p,
                                         shcfrt_expr **rhs_p)
{
    unsigned char t1;
    unsigned char t2;
    unsigned char res;

    t1 = (unsigned char)((*lhs_p)->tbtype & TB_UNQUALIFIED);
    t2 = (unsigned char)((*rhs_p)->tbtype & TB_UNQUALIFIED);
    if (t1 > t2) {
        res = t1;
    } else {
        res = t2;
    }
    if (res < TB_INT) {
        res = TB_INT;
    }
    if (res > t1) {
        *lhs_p = insert_cast_expr(res, *lhs_p);
    }
    if (res > t2) {
        *rhs_p = insert_cast_expr(res, *rhs_p);
    }
    return res;
}

int SHC_CDECL types_compatible_decl(shcfrt_type *lhs, shcfrt_type *rhs)
{
    int ok;
    shcfrt_proto_arg *p1;
    shcfrt_proto_arg *p2;

    ok = 1;
    while (ok == 1 && lhs != 0 && rhs != 0) {
#if SHC_RELEASE >= 5031
        if (effective_type(lhs) == effective_type(rhs) &&
            ((lhs->tbflag ^ rhs->tbflag) & TF_KIND) == 0) {
#else
        if (rhs->tbtype == lhs->tbtype &&
            ((rhs->tbflag ^ lhs->tbflag) & TF_KIND) == 0) {
#endif
#if SHC_RELEASE >= 5031
            signed char kind = effective_type(lhs);

            switch (TB_BASE(kind)) {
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
                if (lhs->info_08.tbeleno == 0) {
                    if (rhs->info_08.tbeleno != 0) {
                        lhs->info_08.tbeleno = rhs->info_08.tbeleno;
                    }
                } else if (rhs->info_08.tbeleno == 0) {
                    rhs->info_08.tbeleno = lhs->info_08.tbeleno;
                }
                if (lhs->info_08.tbeleno == rhs->info_08.tbeleno &&
#if SHC_RELEASE >= 5031
                    get_size(lhs->link.next_type) ==
                        get_size(rhs->link.next_type)) {
#else
                    rhs->info_0c.tbelesz == lhs->info_0c.tbelesz) {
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
                        // The originals join the three tests with &. With &&,
                        // VC4.1 emits 20 fewer bytes, and VC6 emits 560 instead
                        // of 569.
                        while (((p1 != 0) & (p2 != 0) & ok) != 0) {
                            ok =
                                types_compatible_decl(p1->pttypep, p2->pttypep);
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

shcfrt_sym *SHC_CDECL get_struct_tag_sym(shcfrt_type *tp)
{
    return resolve_struct_type(tp)->info_0c.tbsymptr;
}

shcfrt_type *SHC_CDECL resolve_enum_type(shcfrt_type *tp)
{
    shcfrt_type *res;

    res = tp;
    if (INDIRECT_TYPE(tp) && tp->info_08.enmems != 0) {
        res = (shcfrt_type *)tp->info_08.enmems;
    }
    return res;
}

shcfrt_enum_member *SHC_CDECL get_enum_members(shcfrt_type *tp)
{
    return resolve_enum_type(tp)->info_08.enmems;
}

shcfrt_sym *SHC_CDECL get_enum_tag_sym(shcfrt_type *tp)
{
    return resolve_enum_type(tp)->info_0c.tbsymptr;
}

int SHC_CDECL get_type_alignment(int tbtype)
{
    switch (TB_BASE(tbtype)) {
    case TB_CHAR:
    case TB_RECORD_ALIGN1:
    case TB_ARRAY_ALIGN1:
        return 1;
    case TB_SHORT:
    case TB_RECORD_ALIGN2:
    case TB_ARRAY_ALIGN2:
        return 2;
    case TB_INT:
    case TB_LONG:
    case TB_FLOAT:
    case TB_DOUBLE:
    case TB_LDOUBLE:
    case TB_POINTER:
    case TB_RECORD_ALIGN4:
    case TB_ARRAY_ALIGN4:
        return 4;
    default:
        return 0;
    }
}

int SHC_CDECL get_alignment_padding(int offset, int tbtype)
{
    int align;
    int rem;
#if SHC_VC6
    int padding;
#endif

    align = get_type_alignment(tbtype);
    if (align != 0) {
        rem = offset % align;
        // VC6, R04 to R13, builds get_alignment_padding only with the result
        // in a local. From return align - rem it emits mov eax,ecx and sub
        // eax,edx, where the original has sub ecx,edx and mov eax,ecx. VC4.1
        // builds R10 to R03 only from the returns.
        if (rem != 0) {
#if SHC_VC6
            padding = align - rem;
        } else {
            padding = 0;
        }
        return padding;
#else
            return align - rem;
        }
        return 0;
#endif
    }
    return 0;
}
