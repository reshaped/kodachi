// Semantic checks for object initializers, storage classes, array bounds,
// prototype and redeclaration compatibility, record members, and void types.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

short SHC_CDECL sm_init(shcfrt_sym *sym, signed char storage_cls)
{
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_INIT_START);
    }
    status = 0;
    if (g_block_level != 0 && (storage_cls & SHCFRT_CLASS_BIT_EXTERN) != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_EXTERN_INITIALIZED, 0);
        status = -1;
    }
    if ((sym->vrflag & VR_INITIALIZED) != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_INITIALIZED_TWICE, 0);
        status = -1;
    } else if (TB_BASE(sym->vttypep->tbtype) == TB_FUNCTION ||
               (storage_cls & SHCFRT_CLASS_BIT_TYPEDEF) != 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ASSIGN_LVALUE, "=");
        status = -1;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_INIT_END);
    }
    return status;
}

short SHC_CDECL sm_class(signed char cls_val, signed char *out_cls)
{
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_CLASS_START);
    }
    if (*out_cls != 0) {
        status = -1;
    } else {
        status = 0;
        *out_cls = cls_val;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_CLASS_END);
    }
    return status;
}

short SHC_CDECL sm_eary(int count)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_EARY_START);
        stock_printf(TRACE_SM_EARY_END);
    }
    return (short)((count < 0) ? -1 : 0);
}

short SHC_CDECL sm_itype(shcfrt_type *src_ty, shcfrt_type *dst_ty,
                         shcfrt_expr *expr)
{
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_ITYPE_START);
    }
    status = -1;
    if (src_ty == 0) {
        src_ty = alc_bty(SHCFRT_TYPE_BIT_INT);
    }
    if (dst_ty == 0) {
        status = -1;
    } else if (types_compatible_init(src_ty, dst_ty) != 0) {
        status = 0;
    } else if (TB_IS_ARITHMETIC(src_ty->tbtype) &&
               TB_IS_ARITHMETIC(dst_ty->tbtype)) {
        status = 0;
    } else if (TB_BASE(dst_ty->tbtype) == TB_POINTER) {
        if (is_pointer_or_array_type((signed char)src_ty->tbtype) != 0) {
            status = 0;
            // Testing link.next_type against TB_VOID also skips
            // SHCFRT_MSG_INCOMPATIBLE_POINTER for a function returning
            // void.
            if ((src_ty->link.next_type == 0 ||
                 TB_BASE(src_ty->link.next_type->tbtype) != TB_VOID) &&
                (dst_ty->link.next_type == 0 ||
                 TB_BASE(dst_ty->link.next_type->tbtype) != TB_VOID)) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_INCOMPATIBLE_POINTER, 0);
            }
        } else if (is_int_zero_const_expr(expr) != 0) {
            status = 0;
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_ITYPE_END);
    }
    return status;
}

short SHC_CDECL sm_protd(shcfrt_type *lhs, shcfrt_type *rhs)
{
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_PROTD_START);
    }
    status = (short)(types_compatible_decl(lhs, rhs) == 0);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_PROTD_END);
    }
    return status;
}

short SHC_CDECL sm_protf(shcfrt_type *lhs, shcfrt_type *rhs)
{
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_PROTF_START);
    }
    status = (short)(types_compatible_func(lhs, rhs) == 0);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_PROTF_END);
    }
    return status;
}

short SHC_CDECL sm_cmplt(shcfrt_sym *sym)
{
    shcfrt_type *tp;
    short first_arr;
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_CMPLT_START);
    }
    status = 0;
    tp = sym->vttypep;
    if ((sym->vrmode == VRMODE_GLOBAL || sym->vrmode == VRMODE_FILE_STATIC ||
         sym->vrmode == VRMODE_BLOCK_STATIC || sym->vrmode == VRMODE_AUTO ||
         sym->vrmode == VRMODE_REGISTER) &&
        (sym->vrflag & VR_INITIALIZED) == 0) {
        first_arr = 1;
        while (tp != 0) {
            if (TB_IS_ARRAY(tp->tbtype) && first_arr != 0) {
                if (tp->info_08.tbeleno == 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_INCOMPLETE_ARRAY, 0);
                    tp->info_08.tbeleno = 1;
                    status = -1;
                    break;
                }
                first_arr = 0;
            } else if (TB_BASE(tp->tbtype) != TB_FUNCTION &&
                       TB_BASE(tp->tbtype) != TB_POINTER) {
                break;
            }
            tp = tp->link.next_type;
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_CMPLT_END);
    }
    return status;
}

short SHC_CDECL sm_gdcl(shcfrt_sym *sym, shcfrt_type *tp,
                        signed char storage_cls)
{
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_GDCL_START);
    }
    status = (short)(types_compatible_decl(sym->vttypep, tp) == 0);
    if (status == 0) {
        sym->vrflag2 &= (signed char)~VR2_HIDDEN;
        if (sym->vrmode == VRMODE_EXTERN &&
            (storage_cls == SHCFRT_CLASS_BIT_STATIC || storage_cls == 0)) {
            sym->vrmode = VRMODE_GLOBAL;
            SHCFRT_SECTION_NO(sym) = g_cur_secno;
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_GDCL_END);
    }
    return status;
}

short SHC_CDECL sm_ldcl(shcfrt_sym *sym, shcfrt_type *tp, int storage_cls)
{
    short status;

    (void)storage_cls;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_LDCL_START);
    }
    status = (short)(types_compatible_decl(sym->vttypep, tp) == 0);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_LDCL_END);
    }
    return status;
}

short SHC_CDECL sm_ecnct(shcfrt_sym *sym, signed char flags)
{
    (void)sym;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_ECNCT_START);
        stock_printf(TRACE_SM_ECNCT_END);
    }
    return (short)((flags & SHCFRT_CLASS_BIT_STATIC) == 0);
}

short SHC_CDECL sm_memder(shcfrt_type *parent_tp, shcfrt_type *mem_tp)
{
    short status;
    short first_arr;
    shcfrt_type *tp;
    shcfrt_type *r1;
    shcfrt_type *r2;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_MEMDER_START);
    }
    status = 0;
    tp = mem_tp;
    first_arr = 1;
    while (tp != 0) {
        if (TB_IS_RECORD(tp->tbtype)) {
            r1 = resolve_struct_type(tp);
            r2 = resolve_struct_type(parent_tp);
            if (r1 == r2 ||
                (r1->info_0c.tbsymptr != 0 &&
                 (r1->info_0c.tbsymptr->vrflag & VR_DEFINING) != 0)) {
                status = -1;
            } else {
                // Overwrites any earlier incomplete-array status when the
                // array's element type is a record.
                status = (short)types_compatible_decl(parent_tp, tp);
            }
            if (status != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_SELF_REFERENCE, 0);
            } else if (get_struct_members(mem_tp) == 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_INCOMPLETE_TAG, 0);
                status = -1;
            }
            break;
        }
        if (sm_strdef(tp) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_INCOMPLETE_TAG, 0);
            status = -1;
            break;
        }
        if (TB_BASE(tp->tbtype) == TB_FUNCTION) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_FUNCTION_MEMBER, 0);
            status = -1;
            break;
        }
        if (TB_IS_ARRAY(tp->tbtype) && first_arr != 0) {
            if (tp->info_08.tbeleno == 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_INCOMPLETE_ARRAY, 0);
                status = -1;
            }
            first_arr = 0;
        } else if (TB_BASE(tp->tbtype) == TB_VOID) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_VOID, 0);
            status = -1;
            break;
        } else if (!TB_IS_ARRAY(tp->tbtype)) {
            break;
        }
        tp = tp->link.next_type;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_MEMDER_END);
    }
    return status;
}

short SHC_CDECL sm_strdef(shcfrt_type *tp)
{
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_STRDEF_START);
    }
    status = 0;
    while (tp != 0) {
        if (TB_BASE(tp->tbtype) == TB_POINTER) {
            break;
        }
        if ((tp->tbflag & TF_KIND) == TF_STRUCT ||
            (tp->tbflag & TF_KIND) == TF_UNION) {
            if (get_struct_members(tp) == 0) {
                status = -1;
            }
            break;
        }
        if (!TB_IS_ARRAY(tp->tbtype) && TB_BASE(tp->tbtype) != TB_FUNCTION) {
            break;
        }
        tp = tp->link.next_type;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_STRDEF_END);
    }
    return status;
}

short SHC_CDECL sm_voty(shcfrt_type *tp)
{
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_VOTY_START);
    }
    status = 0;
    while (tp != 0) {
        if (TB_BASE(tp->tbtype) == TB_POINTER ||
            TB_BASE(tp->tbtype) == TB_FUNCTION) {
            break;
        }
        if (TB_BASE(tp->tbtype) == TB_VOID) {
            status = -1;
            break;
        }
        if (!TB_IS_ARRAY(tp->tbtype)) {
            break;
        }
        tp = tp->link.next_type;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_VOTY_END);
    }
    return status;
}

short SHC_CDECL sm_args(shcfrt_proto_arg *arg)
{
    shcfrt_type *tp;
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_ARGS_START);
    }
    status = 0;
    if (arg != 0) {
        if (arg->ptnext == 0) {
            tp = arg->pttypep;
            if (tp != 0 && arg->ptargnp->name_len != 0 && sm_voty(tp) != 0) {
                status = -1;
                free_type_node(tp);
                arg->pttypep = alc_bty(SHCFRT_TYPE_BIT_INT);
            }
        } else {
            while (arg != 0 && (tp = arg->pttypep) != 0) {
                if (sm_voty(tp) != 0) {
                    status = -1;
                    free_type_node(tp);
                    arg->pttypep = alc_bty(SHCFRT_TYPE_BIT_INT);
                }
                arg = arg->ptnext;
            }
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_ARGS_END);
    }
    return status;
}

short SHC_CDECL sm_dclfun(shcfrt_type *tp)
{
    shcfrt_type *sub;
    shcfrt_proto_arg *arg;
    short status;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_DCLFUN_START);
    }
    status = 0;
    while (tp != 0) {
        if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
            stock_printf(TRACE_TYPEP_TBTYPE, tp->tbtype);
            stock_printf(TRACE_TYPEP, tp);
        }
        if (TB_IS_RECORD(tp->tbtype)) {
            break;
        }
        if (TB_BASE(tp->tbtype) == TB_FUNCTION) {
            arg = tp->info_0c.proto_args;
            while (arg != 0) {
                sub = arg->pttypep;
                if (sub == 0) {
                    status = -1;
                    arg->pttypep = alc_bty(SHCFRT_TYPE_BIT_INT);
                } else {
                    while (sub != 0) {
                        if (TB_IS_RECORD(sub->tbtype)) {
                            break;
                        }
                        if (TB_BASE(sub->tbtype) == TB_FUNCTION) {
                            if (sm_dclfun(sub) != 0) {
                                status = -1;
                            }
                        }
                        sub = sub->link.next_type;
                    }
                }
                if (arg->ptargnp != 0) {
#if !defined(_MSC_VER)
                    shcfrt_decl_name *name = arg->ptargnp;

                    if (name->name_ptr != 0 &&
                        (name->col_flags & SHCFRT_TOK_HAS_BUCKET) == 0) {
                        fre_name(name->name_ptr, 1);
                    }
#endif
                    fre_name(arg->ptargnp, 1);
                    arg->ptargnp = 0;
                }
                arg = arg->ptnext;
            }
        }
        tp = tp->link.next_type;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SM_DCLFUN_END);
    }
    return status;
}
