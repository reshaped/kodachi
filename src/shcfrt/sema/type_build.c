// Declarator and specifier type construction, declarator-to-base merging,
// tag and typedef lookup helpers, and automatic scalar initializer nodes.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

#define ARRAY_SIZE_OVERFLOWS(type, count)                                      \
    (SHCFRT_MAX_OBJECT_SIZE / (count) < get_size(type))

shcfrt_type *SHC_CDECL mk_aryty(shcfrt_type *tp, int count)
{
    shcfrt_type *new_tp;
    shcfrt_type *cur;
    int elem_sz;
    short align_code;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_ARYTY_START);
    }
    if (tp != 0 && TB_IS_ARRAY(tp->tbtype)) {
        // The new array goes at the head of tp's run. Each array then takes
        // the bound of the one below it, and the innermost takes count.
        if (count == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_INCOMPLETE_ARRAY, 0);
            count = 1;
        }
        if (tp->tbdmno >= SHCFRT_MAX_ARRAY_DIMS) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_ARRAY_DIMENSIONS, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        } else {
            if (tp->info_08.tbeleno != 0) {
                elem_sz = get_size(tp);
            } else {
                elem_sz = tp->info_0c.tbelesz;
            }
            if (SHCFRT_MAX_OBJECT_SIZE / count < elem_sz) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_ARRAY_SIZE_OVERFLOW, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
#if SHC_RELEASE >= 5031
            new_tp = alloc_type_node(effective_type(tp), tp);
#else
            new_tp = alloc_type_node((signed char)tp->tbtype, tp);
#endif
            new_tp->tbdmno = (signed char)(tp->tbdmno + 1);
            for (cur = new_tp; cur->link.next_type != 0 &&
                               TB_IS_ARRAY(cur->link.next_type->tbtype);
                 cur = cur->link.next_type) {
                cur->info_08.tbeleno = cur->link.next_type->info_08.tbeleno;
            }
            cur->info_08.tbeleno = count;
            set_arys(new_tp);
            tp = new_tp;
            if (get_mods(new_tp) > SHCFRT_MAX_DERIVED_MODS) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_DERIVED_TYPE_DEPTH, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
        }
    } else if (tp != 0 && TB_BASE(tp->tbtype) == TB_FUNCTION) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ARRAY_OF_FUNCTIONS, 0);
    } else if (tp != 0 && TB_BASE(tp->tbtype) == TB_VOID) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_VOID, 0);
        tp = alc_bty(SHCFRT_TYPE_BIT_INT);
    } else {
        elem_sz = get_size(tp);
        if (tp != 0) {
#if SHC_RELEASE >= 5031
            switch (get_type_alignment(effective_type(tp))) {
#else
            switch (get_type_alignment((signed char)tp->tbtype)) {
#endif
            case 2:
                align_code = TB_ARRAY_ALIGN2;
                break;
            case 4:
                align_code = TB_ARRAY_ALIGN4;
                break;
            default:
                align_code = TB_ARRAY_ALIGN1;
                break;
            }
        } else {
            align_code = TB_ARRAY_ALIGN1;
        }
        if (tp != 0) {
            tp = alloc_type_node(align_code, tp);
        } else {
            tp = alloc_type_node(align_code, (shcfrt_type *)&g_dummy_type_blk);
            tp->link.next_type = 0;
            if (elem_sz == 0) {
                elem_sz = 1;
            }
        }
        if (count != 0 && SHCFRT_MAX_OBJECT_SIZE / count < elem_sz) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_ARRAY_SIZE_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        tp->info_08.tbeleno = count;
        tp->info_0c.tbelesz = elem_sz;
        tp->tbdmno = 1;
        if (get_mods(tp) > SHCFRT_MAX_DERIVED_MODS) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_DERIVED_TYPE_DEPTH, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_ARYTY_END);
    }
    return tp;
}

shcfrt_type *SHC_CDECL mk_prtty(shcfrt_type *ret_tp, shcfrt_proto_arg *args,
                                short varargs)
{
    shcfrt_type *fn_tp;
    shcfrt_type *arg_tp;
    short arg_cnt;
    shcfrt_proto_arg *cursor;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_PRTTY_START);
    }
    if (ret_tp != 0 && TB_BASE(ret_tp->tbtype) == TB_FUNCTION) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_FUNCTION_RETURNS_FUNCTION, 0);
    } else if (ret_tp != 0 && TB_IS_ARRAY(ret_tp->tbtype)) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_FUNCTION_RETURNS_ARRAY, 0);
    } else {
        if (sm_args(args) != 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_VOID, 0);
        }
        if (args != 0 && args->ptnext == 0) {
            arg_tp = args->pttypep;
            if (arg_tp != 0 && varargs != 0 && sm_voty(arg_tp) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_VOID, 0);
                free_type_node(arg_tp);
                args->pttypep = alc_bty(SHCFRT_TYPE_BIT_INT);
            }
        }
        if (ret_tp != 0) {
            fn_tp = alloc_type_node(TB_FUNCTION, ret_tp);
        } else {
            fn_tp =
                alloc_type_node(TB_FUNCTION, (shcfrt_type *)&g_dummy_type_blk);
            fn_tp->link.next_type = 0;
        }
        fn_tp->info_0c.proto_args = args;
        fn_tp->info_08.fn.tbfunflg = (signed char)(args != 0);
        if (varargs != 0) {
            fn_tp->info_08.fn.tbfunflg |= FN_VARIADIC;
        } else {
            fn_tp->info_08.fn.tbfunflg &= (signed char)~FN_VARIADIC;
        }
        arg_cnt = 0;
        cursor = args;
        while (cursor != 0) {
            arg_cnt++;
            cursor = cursor->ptnext;
        }
        fn_tp->info_08.fn.tbargno = (signed char)arg_cnt;
        fn_tp->info_08.fn.tbpargno = (signed char)arg_cnt;
        ret_tp = fn_tp;
        if (get_mods(fn_tp) > SHCFRT_MAX_DERIVED_MODS) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_DERIVED_TYPE_DEPTH, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_PRTTY_END);
    }
    return ret_tp;
}

shcfrt_type *SHC_CDECL mk_point(shcfrt_type *tp, short qual_bits)
{
    short ptr_code;
    shcfrt_type *res;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_POINT_START);
    }
    if ((qual_bits & SHCFRT_TYPE_BIT_CONST) != 0) {
        ptr_code = (short)(((qual_bits & SHCFRT_TYPE_BIT_VOLATILE) != 0)
                               ? TB_POINTER | TB_CONST | TB_VOLATILE
                               : TB_POINTER | TB_CONST);
    } else {
        ptr_code = (short)(((qual_bits & SHCFRT_TYPE_BIT_VOLATILE) != 0)
                               ? TB_POINTER | TB_VOLATILE
                               : TB_POINTER);
    }
    if (tp != 0) {
        res = alloc_type_node(ptr_code, tp);
    } else {
        res = alloc_type_node(ptr_code, (shcfrt_type *)&g_dummy_type_blk);
        res->link.next_type = 0;
    }
    if (get_mods(res) > SHCFRT_MAX_DERIVED_MODS) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_DERIVED_TYPE_DEPTH, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_POINT_END);
    }
    return res;
}

void SHC_CDECL mk_nmblk(shcfrt_decl_name *name)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_NMBLK_START);
    }
    name->name_len = g_cur_tok->len;
    name->name_ptr = g_cur_tok->text;
    name->name_hash = g_cur_tok->hash;
    name->file_no = g_cur_tok->file_no;
    name->line_no = g_cur_tok->line_no;
    name->list_no = (short)g_cur_tok->list_no;
    name->col_flags = g_cur_tok->flags_34;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_NMBLK_END);
    }
}

shcfrt_expr *SHC_CDECL mk_assp(shcfrt_expr *lhs, shcfrt_expr *rhs)
{
    shcfrt_expr *node;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_ASSP_START);
    }
    node = alloc_expr_node();
    node->op = AST_ASSIGN;
    node->tbtype = lhs->tbtype;
    node->typep = lhs->typep;
    if (TB_IS_ARITHMETIC(lhs->tbtype) && TB_IS_ARITHMETIC(rhs->tbtype)) {
        if (((lhs->tbtype ^ rhs->tbtype) & 0xfc) != 0) {
            if (check_usual_conv_loss(lhs, rhs) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_PRECISION_LOST, 0);
            }
            rhs = insert_cast_expr((signed char)lhs->tbtype, rhs);
        }
    } else if (is_pointer_or_array_type((signed char)lhs->tbtype) != 0) {
        if (is_pointer_or_array_type((signed char)rhs->tbtype) != 0) {
            if (types_compatible_init(lhs->typep, rhs->typep) == 0 &&
                is_void_ptr_expr(lhs) == 0 && is_void_ptr_expr(rhs) == 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_INCOMPATIBLE_POINTER, 0);
            }
        } else if (is_int_zero_const_expr(rhs) == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_INITIALIZER_TYPE, 0);
            node->tbtype = TB_INT;
        }
    } else {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_INITIALIZER_TYPE, 0);
    }
    link_ast_children(2, node, lhs, rhs, 0);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MK_ASSP_END);
    }
    return node;
}

shcfrt_type *SHC_CDECL alc_bty(short typbits)
{
    short i;
    shcfrt_type *res;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ALC_BTY_START);
        stock_printf(TRACE_TYPBITS, typbits);
        stock_printf(TRACE_BTYPTBL_10_BTYBIT, g_btyptbl[10].btybit);
    }
    res = 0;
    for (i = 0; g_btyptbl[i].btybit != -1; i++) {
        if (g_btyptbl[i].btybit == typbits) {
            res = g_btyptbl[i].typep;
            break;
        }
    }
    if (res == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_NO_BASIC_TYPE, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ALC_BTY_END);
    }
    return res;
}

shcfrt_type *SHC_CDECL add_ty(shcfrt_type *tp, short qual_bits)
{
#if SHC_RELEASE >= 5031
    signed char flags;
#else
    short found;
    short i;
#endif
    unsigned char tbtype;

#if SHC_RELEASE < 5031
    found = 0;
#endif
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ADD_TY_START);
    }
#if SHC_RELEASE >= 5031
    tbtype = (unsigned char)effective_type(tp);
    flags = tp->tbflag;
#else
    tbtype = tp->tbtype;
#endif
    if ((qual_bits & (SHCFRT_TYPE_BIT_CHAR | SHCFRT_TYPE_BIT_INT)) == 0) {
        if ((qual_bits & SHCFRT_TYPE_BIT_SHORT) != 0) {
            tbtype |= TB_SHORT;
        } else if ((qual_bits & SHCFRT_TYPE_BIT_LONG) != 0) {
            tbtype |= TB_LONG;
        } else if ((qual_bits & SHCFRT_TYPE_BIT_SIGNED) != 0) {
            tbtype &= (unsigned char)~TB_UNSIGNED;
        } else if ((qual_bits & SHCFRT_TYPE_BIT_UNSIGNED) != 0) {
            tbtype |= TB_UNSIGNED;
        } else if ((qual_bits & SHCFRT_TYPE_BIT_FLOAT) != 0) {
            tbtype |= TB_FLOAT;
        } else if ((qual_bits & SHCFRT_TYPE_BIT_DOUBLE) != 0) {
            tbtype |= TB_DOUBLE;
        } else if ((qual_bits & SHCFRT_TYPE_BIT_CONST) != 0) {
            tbtype |= TB_CONST;
#if SHC_RELEASE >= 5031
            flags |= TF_TYPEDEF_CONST;
#endif
        } else if ((qual_bits & SHCFRT_TYPE_BIT_VOLATILE) != 0) {
            tbtype |= TB_VOLATILE;
#if SHC_RELEASE >= 5031
            flags |= TF_TYPEDEF_VOLATILE;
#endif
        } else if ((qual_bits & SHCFRT_TYPE_BIT_VOID) != 0) {
            tbtype |= TB_INT;
        }
    }
#if SHC_RELEASE >= 5031
    if (TB_IS_RECORD(tbtype) || (tp->tbflag & TF_KIND) == TF_ENUM) {
        if ((tp->tbflag & (TF_TYPEDEF_CONST | TF_TYPEDEF_VOLATILE)) == 0) {
            tp = copy_type_for_alias(tp);
            flags |= TF_INDIRECT;
        }
    } else if (!TB_IS_ARRAY(tbtype) && TB_BASE(tbtype) != TB_FUNCTION &&
               TB_BASE(tbtype) != TB_POINTER &&
               (tp->tbflag & (TF_TYPEDEF_CONST | TF_TYPEDEF_VOLATILE)) == 0) {
        tp = copy_type_for_alias(tp);
    }
    tp->tbtype = tbtype;
    tp->tbflag = flags;
#else
    if ((tp->tbflag & TF_KIND) != TF_ENUM) {
        for (i = 0; i < SHCFRT_BASIC_TYPE_COUNT; i++) {
            if (g_static_btyp_pool[i].tbtype == tbtype) {
                tp = (shcfrt_type *)&g_static_btyp_pool[i];
                found = 1;
                break;
            }
        }
    }
    if (found == 0) {
        tp->tbtype = tbtype;
    }
#endif
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ADD_TY_END);
    }
    return tp;
}

shcfrt_type *SHC_CDECL sr_tag(short *kind_out, shcfrt_decl_name *name,
                              short *level_out)
{
    shcfrt_sym *sym;
    shcfrt_type *res;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SR_TAG_START);
    }
    sym = (shcfrt_sym *)lookup_sym(name->name_hash, SHCFRT_FIND_TAG,
                                   name->name_ptr, name->name_len, 0);
    if (sym != 0) {
        res = sym->vttypep;
        *kind_out = sym->vrintrno;
        *level_out = sym->vtblokl;
    } else {
        res = 0;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SR_TAG_END);
    }
    return res;
}

int SHC_CDECL get_size(shcfrt_type *tp)
{
    int sz;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_SIZE_START);
    }
    if (tp != 0 && TB_BASE(tp->tbtype) != TB_VOID) {
        sz = get_type_size(tp);
    } else {
        sz = 0;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_SIZE_END);
    }
    return sz;
}

void SHC_CDECL mrg_ary(shcfrt_type *outer, shcfrt_type *inner)
{
    shcfrt_type *cur;
    short outer_dim;
    short inner_dim;
    short k;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MRG_ARY_START);
    }
    outer_dim = outer->tbdmno;
    inner_dim = inner->tbdmno;
    if (inner_dim + outer_dim > SHCFRT_MAX_ARRAY_DIMS) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ARRAY_DIMENSIONS, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    cur = outer;
    while (cur->link.next_type != 0) {
        cur = cur->link.next_type;
    }
    if (inner != 0) {
        if (inner->info_08.tbeleno == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_INCOMPLETE_ARRAY, 0);
            inner->info_08.tbeleno = 1;
        }
        cur->link.next_type = inner;
        inner->tbrefcnt++;
    } else {
        cur->link.next_type = 0;
    }
    for (; outer_dim != 0; outer_dim--) {
        cur = outer;
        for (k = 1; k < outer_dim; k++) {
            cur = cur->link.next_type;
        }
        inner_dim++;
        cur->tbdmno = (signed char)inner_dim;
        if (cur->info_08.tbeleno != 0 &&
            ARRAY_SIZE_OVERFLOWS(cur->link.next_type, cur->info_08.tbeleno)) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_ARRAY_SIZE_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        cur->info_0c.tbelesz = get_size(cur->link.next_type);
#if SHC_RELEASE >= 5031
        cur->tbtype = (unsigned char)effective_type(inner);
#else
        cur->tbtype = inner->tbtype;
#endif
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MRG_ARY_END);
    }
}

void SHC_CDECL set_arys(shcfrt_type *tp)
{
    shcfrt_type *cur;
    short dim;
    short k;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_ARYS_START);
    }
    for (dim = tp->tbdmno; dim != 0; dim--) {
        cur = tp;
        for (k = 1; k < dim; k++) {
            cur = cur->link.next_type;
        }
        if (cur->link.next_type != 0) {
            cur->info_0c.tbelesz = get_size(cur->link.next_type);
        } else {
            cur->info_0c.tbelesz = 1;
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SET_ARYS_END);
    }
}

short SHC_CDECL mtch_tk(unsigned char mask)
{
    short matched;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MTCH_TK_START);
    }
    if ((mask & SHCFRT_DELIM_SEMICOLON) != 0 &&
        g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
        matched = 1;
    } else if ((mask & SHCFRT_DELIM_COMMA) != 0 &&
               g_cur_tok->delim_kind == SHCFRT_COMMA) {
        matched = 1;
    } else if ((mask & SHCFRT_DELIM_RBRACE) != 0 &&
               g_cur_tok->delim_kind == SHCFRT_RBRACE) {
        matched = 1;
    } else if ((mask & SHCFRT_DELIM_LBRACE) != 0 &&
               g_cur_tok->delim_kind == SHCFRT_LBRACE) {
        matched = 1;
    } else if ((mask & SHCFRT_DELIM_RPAREN) != 0 &&
               g_cur_tok->delim_kind == SHCFRT_RPAREN) {
        matched = 1;
    } else if ((mask & SHCFRT_DELIM_LPAREN) != 0 &&
               g_cur_tok->delim_kind == SHCFRT_LPAREN) {
        matched = 1;
    } else {
        matched = 0;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MTCH_TK_END);
    }
    return matched;
}

shcfrt_type *SHC_CDECL get_tydef(void)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_TYDEF_START);
        stock_printf(TRACE_GET_TYDEF_END);
    }
    if (g_cur_tok->eof_flag == 0 &&
        g_cur_tok->type_spec == SHCFRT_SPEC_TYPEDEF_NAME) {
#if SHC_RELEASE >= 5031
        return g_cur_tok->sym.symbol->data_1c.typedef_type;
#else
        return g_cur_tok->sym.symbol->vttypep;
#endif
    }
    return 0;
}

short SHC_CDECL get_mods(shcfrt_type *tp)
{
    short cnt;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_MODS_START);
    }
    cnt = 0;
    while (tp != 0 &&
           (TB_BASE(tp->tbtype) == TB_FUNCTION || TB_IS_ARRAY(tp->tbtype) ||
            TB_BASE(tp->tbtype) == TB_POINTER)) {
        cnt++;
        tp = tp->link.next_type;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_GET_MODS_END);
    }
    return cnt;
}

shcfrt_type *SHC_CDECL mrg_ty(shcfrt_type *base, shcfrt_type *decl)
{
    short k;
    shcfrt_type *tail;
    shcfrt_type *p;
    shcfrt_type *arr_head;
    short dim;
    unsigned char tail_kind;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MRG_TY_START);
    }
    tail = decl;
    while (tail->link.next_type != 0) {
        tail = tail->link.next_type;
    }
    tail_kind = tail->tbtype;
    if (TB_BASE(tail_kind) == TB_POINTER &&
        TB_BASE(base->tbtype) == TB_FUNCTION && base->info_0c.proto_args != 0 &&
        base->info_0c.proto_args->pttypep == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_NO_PARAM_TYPE, 0);
        decl = copy_type_next(base, tail);
    } else if (TB_BASE(tail_kind) == TB_FUNCTION && TB_IS_ARRAY(base->tbtype)) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_FUNCTION_RETURNS_ARRAY, 0);
        decl = copy_type_next(base, tail);
    } else if (TB_IS_ARRAY(tail_kind) && TB_BASE(base->tbtype) == TB_FUNCTION) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_ARRAY_OF_FUNCTIONS, 0);
        decl = copy_type_next(base, tail);
    } else if (TB_BASE(tail_kind) == TB_FUNCTION &&
               TB_BASE(base->tbtype) == TB_FUNCTION) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_FUNCTION_RETURNS_FUNCTION, 0);
        decl = copy_type_next(base, tail);
    } else if (TB_IS_ARRAY(tail_kind) && TB_BASE(base->tbtype) == TB_VOID) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCFRT_MSG_BAD_VOID, 0);
        tail->link.next_type = alc_bty(SHCFRT_TYPE_BIT_INT);
        alc_bty(SHCFRT_TYPE_BIT_INT)->tbrefcnt++;
    } else {
        if (TB_IS_ARRAY(tail_kind) && TB_IS_ARRAY(base->tbtype)) {
            arr_head = decl;
            p = arr_head;
            while (p != tail) {
                p = arr_head;
                while (p != tail) {
                    if (TB_IS_ARRAY(p->tbtype)) {
                        p = p->link.next_type;
                    } else {
                        arr_head = p->link.next_type;
                        break;
                    }
                }
            }
            mrg_ary(arr_head, base);
        } else {
            if (base != 0) {
                if (TB_IS_ARRAY(tail_kind)) {
                    if (TB_IS_RECORD(base->tbtype)) {
#if SHC_RELEASE >= 5031
                        tail->tbtype |=
                            (unsigned char)(effective_type(base) & 0x18);
#else
                        tail->tbtype |= (unsigned char)(base->tbtype & 0x18);
#endif
                    } else {
#if SHC_RELEASE >= 5031
                        switch (get_type_alignment(effective_type(base))) {
#else
                        switch (get_type_alignment((signed char)base->tbtype)) {
#endif
                        case 2:
                            tail->tbtype |= TB_ALIGN2;
                            break;
                        case 4:
                            tail->tbtype |= TB_ALIGN4;
                            break;
                        }
                    }
                    if (tail->info_08.tbeleno != 0 &&
                        ARRAY_SIZE_OVERFLOWS(base, tail->info_08.tbeleno)) {
                        emit_diag_by_file_id(g_cur_tok->file_no,
                                             g_cur_tok->line_no,
                                             SHCFRT_MSG_ARRAY_SIZE_OVERFLOW, 0);
                        fatal_exit(SHC_STAGE_STATUS_FATAL);
                    }
                    tail->info_0c.tbelesz = get_size(base);
                    arr_head = decl;
                    p = arr_head;
                    while (p != tail) {
                        p = arr_head;
                        while (p != tail) {
                            if (TB_IS_ARRAY(p->tbtype)) {
                                p = p->link.next_type;
                            } else {
                                arr_head = p->link.next_type;
                                break;
                            }
                        }
                    }
                    dim = (short)(arr_head->tbdmno - 1);
                    for (; dim != 0; dim--) {
                        p = arr_head;
                        for (k = 1; k < dim; k++) {
                            p = p->link.next_type;
                        }
                        if (p->info_08.tbeleno != 0 &&
                            ARRAY_SIZE_OVERFLOWS(p->link.next_type,
                                                 p->info_08.tbeleno)) {
                            emit_diag_by_file_id(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ARRAY_SIZE_OVERFLOW, 0);
                            fatal_exit(SHC_STAGE_STATUS_FATAL);
                        }
                        p->info_0c.tbelesz = get_size(p->link.next_type);
                        p->tbtype = tail->tbtype;
                    }
                }
                tail->link.next_type = base;
                base->tbrefcnt++;
            } else {
                tail->link.next_type = 0;
            }
        }
        if (get_mods(decl) > SHCFRT_MAX_DERIVED_MODS) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_DERIVED_TYPE_DEPTH, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_MRG_TY_END);
    }
    return decl;
}

void SHC_CDECL cpy_blk(char *dst, char *src, short len)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CPY_BLK_START);
    }
    while (len != 0) {
        *dst++ = *src++;
        len--;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CPY_BLK_END);
    }
}

shcfrt_proto_arg *SHC_CDECL chg_prot(shcfrt_type *fn_tp, shcfrt_proto_arg *arg)
{
    shcfrt_proto_arg *next;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CHG_PROT_START);
    }
    if (fn_tp->info_08.fn.tbpargno > 0) {
        fn_tp->info_08.fn.tbpargno--;
        fn_tp->info_08.fn.tbargno--;
    } else if (fn_tp->info_08.fn.tbargno > 0) {
        fn_tp->info_08.fn.tbargno--;
    }
    next = arg->ptnext;
    stock_free(arg);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_CHG_PROT_END);
    }
    return next;
}
