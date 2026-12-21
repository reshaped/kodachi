// Declaration initializer parsing and .int emission. Static objects and
// automatic aggregates serialize their initial values into .int (automatic
// aggregates through an unnamed static copied by an emitted assignment).
#include "shcfrt/trace.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

#if !defined(_MSC_VER)
#define IP_NEXT_MEMBER(m) ((m) != 0 ? (m)->stnextp : 0)
#else
#define IP_NEXT_MEMBER(m) ((m)->stnextp)
#endif
#define IP_BIT_FIELD(m) ((m) != 0 && (m)->stbitflg != 0)
#define IP_FIXED_ARRAY(t)                                                      \
    ((t) != 0 && TB_IS_ARRAY((t)->tbtype) && (t)->info_08.tbeleno != 0)
#define IP_STRING_TOO_LONG(t, len)                                             \
    ((t)->info_08.tbeleno != 0 && (len) - 1 > (t)->info_08.tbeleno)

short SHC_CDECL init2(shcfrt_sym *sym)
{
    shcfrt_sym *var = sym;
    shcfrt_type *tp;
    short dsym_no SHCFRT_NATIVE_INIT(0);
    short init_mode;
    short err;
    short is_const_init;
    int str_len;
    shcfrt_sym *dsym;
    int elem_cnt;
    shcfrt_expr *expr_out SHCFRT_NATIVE_INIT(0);
    short need_end_tag SHCFRT_NATIVE_INIT(0);
    shcfrt_type *t;
    shcfrt_expr *lhs;
    shcfrt_expr *rhs;
    shcfrt_expr *assign;
    int sub_elems;
#if SHC_VC6
    shcfrt_type *array;
#else
    shcfrt_type **element;
#endif
    shcfrt_init_frame *parent_frame;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_INIT2_START);
    }

    g_bf_cont_flag = 0;
    g_union_pad_size = 0;

    if (var->vrmode == VRMODE_GLOBAL || var->vrmode == VRMODE_FILE_STATIC ||
        var->vrmode == VRMODE_BLOCK_STATIC || is_STRCT(sym->vttypep) != 0 ||
        is_ARRY(sym->vttypep) != 0) {
        is_const_init = 1;
        g_expr_err_flags |= SHCFRT_EXPR_INITIALIZER;
        init_mode = 0;
        if (var->vrmode == VRMODE_GLOBAL || var->vrmode == VRMODE_FILE_STATIC ||
            var->vrmode == VRMODE_BLOCK_STATIC) {
            sym->vrflag |= VR_INITIALIZED;
            if ((sym->vrflag2 & VR2_GLOBAL_REG) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_GLOBAL_REGISTER_TYPE, 0);
                sym->vrflag2 &= ~VR2_GLOBAL_REG;
            }
            SHCFRT_SECTION_NO(sym) = g_cur_secno;
            buf_write(g_init_stream, &sym->vrsymtno, 2);
            need_end_tag = 0;
            if (g_cur_tok->delim_kind != SHCFRT_LBRACE &&
                is_STRCT(sym->vttypep) == 0 && is_ARRY(sym->vttypep) == 0) {
                buf_write(g_init_stream, &g_il_tag_init_start, 1);
                need_end_tag = 1;
            }
        } else {
            t = sym->vttypep;
            if ((t->tbflag & TF_KIND) == TF_UNION) {
                while (t != 0 && (t->tbflag & TF_KIND) == TF_UNION) {
                    t = get_struct_members(t)->sttypep;
                }
            }
            dsym_no = cat_dsym(t, &dsym);
            buf_write(g_init_stream, &dsym_no, 2);
            if (((t->tbflag & TF_KIND) == TF_STRUCT ||
                 TB_IS_ARRAY(t->tbtype)) &&
                (t->tbtype & TB_CONST) == 0) {
                dsym->vrflag |= VR_INIT_COPY;
            }
            need_end_tag = 0;
            init_mode = 2;
        }
    } else {
        is_const_init = 0;
        init_mode = 1;
    }

    g_inbt_top = 0;
    g_inbt_count = 0;
    g_union_pad_flag = 0;
    tp = var->vttypep;
    str_len = 0;
    elem_cnt = 0;

    if ((tp->tbflag & TF_KIND) == TF_UNION) {
        t = tp;
        g_union_pad_flag = 1;
        while (tp != 0 && (tp->tbflag & TF_KIND) == TF_UNION) {
            tp = get_struct_members(tp)->sttypep;
        }
        if (var->vrmode == VRMODE_GLOBAL || var->vrmode == VRMODE_FILE_STATIC ||
            var->vrmode == VRMODE_BLOCK_STATIC) {
            // VC6, R04 to R13, builds init2 only with the union's size in a
            // local first. Without it, init2 is 1,317 bytes, not 1,310. With
            // it, VC4.1's initizer differs in R10 to R01.
#if SHC_VC6
            int total = get_size(t);
            g_union_pad_size = total - get_size(tp);
#else
            g_union_pad_size = get_size(t) - get_size(tp);
#endif
        }
    }

    set_inbt(tp);
    err = initizer(tp, is_const_init, &expr_out, &elem_cnt, &str_len);
    while (g_inbt_top != 0 && g_inbt_top->parent != 0) {
        rst_inbt();
    }

    if (err == 0) {
        if (is_const_init == 0) {
            lhs = alloc_expr_node();
            lhs->op = AST_SYMBOL;
            lhs->data.value.variable.number = sym->vrsymtno;
            lhs->data.extra.symbol_flag = 0;
            lhs->data.extra.flags.variable_mode = VRMODE_FILE_STATIC;
            if (tp != 0) {
                lhs->typep = tp;
            } else {
                lhs->typep = 0;
            }
#if SHC_RELEASE >= 5031
            lhs->tbtype = effective_type(tp);
#else
            lhs->tbtype = (signed char)tp->tbtype;
#endif
            assign = mk_assp(lhs, expr_out);
            emit_ast_expr_stmt(assign);
            free_expr_tree(0, assign);
        } else {
            if (need_end_tag == 1) {
                buf_write(g_init_stream, &g_il_tag_init_end, 1);
            }
            g_expr_err_flags &= ~SHCFRT_EXPR_INITIALIZER;
            if (init_mode == 2) {
                lhs = alloc_expr_node();
                lhs->op = AST_SYMBOL;
                lhs->data.value.variable.number = sym->vrsymtno;
                lhs->data.extra.symbol_flag = 0;
                lhs->data.extra.flags.variable_mode = VRMODE_FILE_STATIC;
                if (tp != 0) {
                    lhs->typep = tp;
                } else {
                    lhs->typep = 0;
                }
                rhs = alloc_expr_node();
                rhs->op = AST_SYMBOL;
                rhs->data.value.variable.number = dsym_no;
                rhs->data.extra.symbol_flag = 0;
                rhs->data.extra.flags.variable_mode = var->vrmode;
                if (tp != 0) {
                    rhs->typep = tp;
                } else {
                    rhs->typep = 0;
                }
                assign = alloc_expr_node();
                assign->op = AST_ASSIGN;
                if (tp != 0) {
                    assign->typep = tp;
                } else {
                    assign->typep = 0;
                }
#if SHC_RELEASE >= 5031
                lhs->tbtype = rhs->tbtype = assign->tbtype = effective_type(tp);
#else
                lhs->tbtype = rhs->tbtype = assign->tbtype =
                    (signed char)tp->tbtype;
#endif
                link_ast_children(2, assign, lhs, rhs, 0);
                emit_ast_expr_stmt(assign);
                free_expr_tree(0, assign);
            }
            buf_flush(g_init_stream);
            // Fill an unknown outer array bound from the string length or
            // initialized element count.
            //
            // VC6, R04 to R13, builds init2 only with the array in a local and
            // tp walked down its elements. From the pointer to next_type, 248
            // of init2's 1,310 bytes differ. VC4.1 builds R10 to R03 only from
            // that pointer.
#if SHC_VC6
            array = tp;
            if (TB_IS_ARRAY(tp->tbtype)) {
                sub_elems = 1;
                tp = array->link.next_type;
                while (TB_IS_ARRAY(tp->tbtype)) {
                    sub_elems *= tp->info_08.tbeleno;
                    tp = tp->link.next_type;
                }
                if (sub_elems != 0) {
                    if (array->info_08.tbeleno == 0) {
                        if (str_len != 0) {
                            array->info_08.tbeleno = str_len;
                        } else {
                            array->info_08.tbeleno = g_inbt_top->elements;
                        }
                        if (SHCFRT_MAX_OBJECT_SIZE / array->info_08.tbeleno <
                            get_size(array->link.next_type)) {
#else
            if (TB_IS_ARRAY(tp->tbtype)) {
                element = &tp->link.next_type;
                sub_elems = 1;
                t = *element;
                while (TB_IS_ARRAY(t->tbtype)) {
                    sub_elems *= t->info_08.tbeleno;
                    t = t->link.next_type;
                }
                if (sub_elems != 0) {
                    if (tp->info_08.tbeleno == 0) {
                        if (str_len != 0) {
                            tp->info_08.tbeleno = str_len;
                        } else {
                            tp->info_08.tbeleno = g_inbt_top->elements;
                        }
                        if (get_size(*element) >
                            SHCFRT_MAX_OBJECT_SIZE / tp->info_08.tbeleno) {
#endif
                            emit_diag_by_file_id(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ARRAY_SIZE_OVERFLOW, 0);
                            fatal_exit(SHC_STAGE_STATUS_FATAL);
                        }
                    } else {
#if SHC_VC6
                        sub_elems *= array->info_08.tbeleno;
#else
                        sub_elems *= tp->info_08.tbeleno;
#endif
                        if (str_len != 0 && str_len - 1 > sub_elems) {
                            emit_diag_by_file_id(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_TOO_MANY_INITIALIZERS, 0);
                            err = -1;
                        }
                    }
                }
            }
        }
    } else if (is_const_init != 0) {
        g_expr_err_flags &= ~SHCFRT_EXPR_INITIALIZER;
    }

    while (g_inbt_top != 0) {
        parent_frame = g_inbt_top->parent;
        stock_free(g_inbt_top);
        g_inbt_top = parent_frame;
    }
    g_union_pad_size = 0;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_INIT2_END);
    }
    return err;
}

short SHC_CDECL initizer(shcfrt_type *tp, short is_const_init,
                         shcfrt_expr **expr_out_p, int *elem_cnt_p,
                         int *str_len_p)
{
    short empty_brace;
    short in_array SHCFRT_NATIVE_INIT(0);
    shcfrt_expr *expr SHCFRT_NATIVE_INIT(0);
    // VC4.1 builds initizer in R10 to R03 only from these orders of
    // declarations, which differ by release.
#if SHC_RELEASE >= 5031
    shcfrt_type *cur_tp SHCFRT_NATIVE_INIT(0);
#else
    shcfrt_type *unbraced_type;
#endif
    int sub_str_len;
    int saved_union_padding;
    shcfrt_const_value ival;
    short err;
    shcfrt_init_frame *saved_frame;
#if SHC_RELEASE >= 5031
    shcfrt_type *unbraced_type;
#endif
#if SHC_RELEASE >= 5101
    shcfrt_member *next_mem;
    shcfrt_member *mem SHCFRT_NATIVE_INIT(0);
    short idx;
#else
    shcfrt_member *mem SHCFRT_NATIVE_INIT(0);
    shcfrt_member *next_mem;
    short idx;
#endif
#if SHC_RELEASE < 5031
    shcfrt_type *cur_tp SHCFRT_NATIVE_INIT(0);
#endif
    short count_flag;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_INITIZER_START);
    }

    err = 0;
    saved_union_padding = 0;
    saved_frame = 0;

    if ((g_cur_tok->expr_flags & SHCFRT_EXPR_START) != 0) {
        expr = parse_assign_expr_top();
        if (expr == 0) {
            err = -1;
        } else {
            if (is_const_init != 0) {
                // String literals either populate a char array or pool as an
                // address for char * / void *.
                if ((expr->flags_01 & EXPR_STRING) != 0) {
                    if (TB_IS_ARRAY(tp->tbtype) && tp->link.next_type != 0 &&
                        TB_BASE(tp->link.next_type->tbtype) == TB_CHAR) {
                        put_istr(tp->info_08.tbeleno,
                                 expr->data.extra.string.length,
                                 expr->data.value.ref.high.text);
                        *str_len_p = expr->data.extra.string.length;
                    } else if (TB_BASE(tp->tbtype) == TB_POINTER &&
                               tp->link.next_type != 0 &&
                               (TB_BASE(tp->link.next_type->tbtype) ==
                                    TB_CHAR ||
                                TB_BASE(tp->link.next_type->tbtype) ==
                                    TB_VOID)) {
                        ival.value.address.symbol =
                            put_stre(expr->data.extra.string.length,
                                     expr->data.value.ref.high.text);
                        ival.value.address.offset = 0;
#if SHC_RELEASE >= 5031
                        ival.tbtype = (unsigned char)effective_type(tp);
#else
                        ival.tbtype = tp->tbtype;
#endif
                        put_ival(&ival);
                    } else {
                        if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                            stock_printf(TRACE_INIT_MARK_1);
                        }
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            SHCFRT_MSG_BAD_INITIALIZER_TYPE, 0);
                        err = -1;
                    }
                    free_expr_tree(0, expr);
                } else if (TB_IS_ARRAY(tp->tbtype)) {
                    if (check_init_const_expr(&expr) == 0) {
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            SHCFRT_MSG_INITIALIZER_NOT_CONSTANT, 0);
                        err = -1;
                    } else {
                        if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                            stock_printf(TRACE_INIT_MARK_2);
                        }
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            SHCFRT_MSG_BAD_INITIALIZER_TYPE, 0);
                        err = -1;
                    }
                } else {
                    err = sm_cnst(expr, tp, &ival);
                    if ((g_inbt_top->typep->tbflag & TF_KIND) == TF_STRUCT) {
                        idx = 1;
                        mem = get_struct_members(g_inbt_top->typep);
                        while (idx < g_inbt_top->elements && mem != 0) {
                            idx++;
                            mem = mem->stnextp;
                        }
                    }
                    if (err == 1) {
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            SHCFRT_MSG_INITIALIZER_NOT_CONSTANT, 0);
                        err = -1;
                    } else if (err == 2) {
                        if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                            stock_printf(TRACE_INIT_MARK_3);
                        }
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            SHCFRT_MSG_BAD_INITIALIZER_TYPE, 0);
                        err = -1;
                    } else if (TB_BASE(ival.tbtype) == TB_POINTER &&
                               ival.value.address.symbol != 0 &&
                               (get_size(tp) != 4 ||
                                ((g_inbt_top->typep->tbflag & TF_KIND) ==
                                     TF_STRUCT &&
                                 IP_BIT_FIELD(mem)))) {
                        // Relocated symbol addresses require a full 4-byte
                        // non-bit-field slot in .int.
                        emit_diag_by_file_id(
                            g_cur_tok->file_no, g_cur_tok->line_no,
                            SHCFRT_MSG_BAD_INITIALIZER_TYPE, 0);
                        err = -1;
                    } else {
                        if (err == 3) {
                            emit_diag_by_file_id(g_cur_tok->file_no,
                                                 g_cur_tok->line_no,
                                                 SHCFRT_MSG_PRECISION_LOST, 0);
                            err = 0;
                        }
                        // Braced scalars borrow their parent's frame during
                        // put_ival so member and bit-field state stay live.
                        if ((g_inbt_top->flags & SHCFRT_INIT_BRACED_SCALAR) !=
                            0) {
                            saved_frame = g_inbt_top;
                            g_inbt_top = g_inbt_top->parent;
                        }
                        put_ival(&ival);
                        if (saved_frame != 0) {
                            g_inbt_top = saved_frame;
                            g_bf_cont_flag = 0;
                        }
                    }
                }
                if (err == 0 && g_union_pad_size != 0 &&
                    (g_inbt_top->typep->tbflag & TF_KIND) != TF_STRUCT &&
                    !TB_IS_ARRAY(g_inbt_top->typep->tbtype)) {
                    buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                    buf_write(g_init_stream, &g_union_pad_size, 4);
                    g_union_pad_size = 0;
                }
            } else {
                *expr_out_p = expr;
            }
            sub_inbt(tp);
        }
#if !defined(_MSC_VER)
        release_initializer_literals();
#endif
    } else {
        empty_brace = 1;
        unbraced_type = 0;
        next_parser_tok();
        if (g_cur_tok->eof_flag != 0) {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            err = -1;
        } else if (is_const_init != 0 &&
                   (g_inbt_top->flags & SHCFRT_INIT_BRACED_SCALAR) == 0) {
            buf_write(g_init_stream, &g_il_tag_init_start, 1);
        }

        while (err == 0 && ((g_cur_tok->expr_flags & SHCFRT_EXPR_START) != 0 ||
                            g_cur_tok->delim_kind == SHCFRT_LBRACE)) {
            empty_brace = 0;
            cur_tp = get_mtype(&in_array);
            if (cur_tp == 0) {
                while (err == 0 && cur_tp == 0) {
                    if (is_const_init != 0 && g_union_pad_size != 0) {
                        buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                        buf_write(g_init_stream, &g_union_pad_size, 4);
                        g_union_pad_size = 0;
                    }
                    if (g_inbt_top->braced == 1) {
                        break;
                    }
                    if (is_const_init != 0) {
                        g_gap_bytes = g_inbt_top->remaining_bytes;
                        if (g_gap_bytes > 0) {
                            buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                            buf_write(g_init_stream, &g_gap_bytes, 4);
                        }
                    }
                    err = rst_inbt();
                    if (unbraced_type != 0) {
                        unbraced_type = 0;
                    }
                    if (err == 0) {
                        cur_tp = get_mtype(&in_array);
                    }
                }
            }

            if (err == 0) {
                if (cur_tp == 0) {
                    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                        stock_printf(TRACE_INIT_MARK_1);
                    }
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_TOO_MANY_INITIALIZERS, 0);
                    err = -1;
                } else {
                    put_struct_init_gap(cur_tp, 1);
                    if ((cur_tp->tbflag & TF_KIND) == TF_STRUCT ||
                        TB_IS_ARRAY(cur_tp->tbtype)) {
                        if (g_cur_tok->delim_kind == SHCFRT_LBRACE) {
                            sub_inbt(cur_tp);
                            unbraced_type = 0;
                            set_inbt(cur_tp);
                            count_flag = (short)(((cur_tp->tbflag & TF_KIND) ==
                                                  TF_STRUCT)
                                                     ? 1
                                                     : 0);
                        } else if (g_cur_tok->lit_kind == SHCFRT_STRING) {
                            count_flag = 1;
                            unbraced_type = cur_tp;
                            while ((cur_tp->tbflag & TF_KIND) == TF_STRUCT ||
                                   TB_IS_ARRAY(cur_tp->tbtype)) {
                                // VC6, R04 to R13, builds initizer only from
                                // the split test, with one put_struct_init_gap
                                // call after the chain. From the joined test,
                                // over 1,100 of its 2,758 bytes differ. VC4.1
                                // builds R10 to R32 only from the joined test,
                                // and R01 and R03 from either. Both forms pad
                                // before the same members.
#if SHC_VC6
                                if ((cur_tp->tbflag & TF_KIND) == TF_STRUCT) {
                                    sub_inbt(cur_tp);
                                    set_inbt(cur_tp);
                                    cur_tp = get_mtype(&in_array);
                                } else if ((cur_tp->link.next_type->tbflag &
                                            TF_KIND) == TF_STRUCT ||
                                           TB_IS_ARRAY(cur_tp->link.next_type
                                                           ->tbtype)) {
#else
                                if ((cur_tp->tbflag & TF_KIND) == TF_STRUCT ||
                                    (cur_tp->link.next_type->tbflag &
                                     TF_KIND) == TF_STRUCT ||
                                    TB_IS_ARRAY(
                                        cur_tp->link.next_type->tbtype)) {
#endif
                                    sub_inbt(cur_tp);
                                    set_inbt(cur_tp);
                                    cur_tp = get_mtype(&in_array);
#if !SHC_VC6
                                    put_struct_init_gap(cur_tp, 0);
#endif
                                } else if (TB_BASE(cur_tp->link.next_type
                                                       ->tbtype) ==
                                           TB_POINTER) {
                                    sub_inbt(cur_tp);
                                    set_inbt(cur_tp);
                                    cur_tp = get_mtype(&in_array);
                                    break;
                                } else {
                                    if (unbraced_type == cur_tp) {
                                        unbraced_type = 0;
                                        count_flag = 0;
                                    }
                                    if (g_union_pad_flag == 1) {
                                        g_union_pad_flag = 0;
                                    } else {
                                        saved_union_padding = g_union_pad_size;
                                        g_union_pad_size = 0;
                                    }
                                    break;
                                }
#if SHC_VC6
                                put_struct_init_gap(cur_tp, 0);
#endif
                            }
                        } else {
                            sub_inbt(cur_tp);
                            unbraced_type = cur_tp;
                            // VC6, R04 to R13, builds initizer only from this
                            // while loop. From the for loop with its break,
                            // initizer is 2,752 bytes, not 2,758. VC4.1
                            // builds R10 to R03 only from the for loop.
#if SHC_VC6
                            set_inbt(cur_tp);
                            cur_tp = get_mtype(&in_array);
                            while ((cur_tp->tbflag & TF_KIND) == TF_STRUCT ||
                                   TB_IS_ARRAY(cur_tp->tbtype)) {
                                put_struct_init_gap(cur_tp, 0);
                                sub_inbt(cur_tp);
                                set_inbt(cur_tp);
                                cur_tp = get_mtype(&in_array);
                            }
#else
                            for (;;) {
                                set_inbt(cur_tp);
                                cur_tp = get_mtype(&in_array);
                                if ((cur_tp->tbflag & TF_KIND) != TF_STRUCT &&
                                    !TB_IS_ARRAY(cur_tp->tbtype)) {
                                    break;
                                }
                                put_struct_init_gap(cur_tp, 0);
                                sub_inbt(cur_tp);
                            }
#endif
                            count_flag = 1;
                        }
                    } else {
                        if (g_cur_tok->delim_kind == SHCFRT_LBRACE) {
                            if ((g_inbt_top->typep->tbflag & TF_KIND) !=
                                    TF_STRUCT &&
                                !TB_IS_ARRAY(g_inbt_top->typep->tbtype)) {
                                if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                                    stock_printf(TRACE_INIT_MARK_4);
                                }
                                emit_diag_by_file_id(
                                    g_cur_tok->file_no, g_cur_tok->line_no,
                                    SHCFRT_MSG_BAD_INITIALIZER_TYPE, 0);
                                err = -1;
                                break;
                            }
                            if ((g_inbt_top->typep->tbflag & TF_KIND) ==
                                TF_STRUCT) {
                                mem = get_struct_members(g_inbt_top->typep);
                                idx = 1;
                                next_mem = IP_NEXT_MEMBER(mem);
                                if (mem != 0) {
                                    while (mem != 0 &&
                                           idx < g_inbt_top->elements) {
                                        idx++;
                                        mem = next_mem;
                                        next_mem = IP_NEXT_MEMBER(next_mem);
                                    }
                                }
                                // VC6, R04 to R13, builds initizer only
                                // with mem's offset on the left. From the
                                // other order, initizer is 2,777 bytes, not
                                // 2,758. VC4.1 builds R01's only from the
                                // other order.
                                if (mem != 0 && IP_BIT_FIELD(mem) &&
                                    next_mem != 0 && IP_BIT_FIELD(next_mem) &&
#if SHC_VC6
                                    mem->ststroff == next_mem->ststroff) {
#else
                                    next_mem->ststroff == mem->ststroff) {
#endif
                                    g_bf_cont_flag = 1;
                                }
                            }
                            sub_inbt(cur_tp);
                            unbraced_type = 0;
                            set_inbt(cur_tp);
                            g_inbt_top->flags |= SHCFRT_INIT_BRACED_SCALAR;
                        }
                        count_flag = 1;
                    }

                    sub_str_len = 0;
                    err = initizer(cur_tp, is_const_init, &expr, elem_cnt_p,
                                   &sub_str_len);
                    if (saved_union_padding != 0) {
                        g_union_pad_size = saved_union_padding;
                    }
                    if (in_array != 0 && sub_str_len != 0 && count_flag == 0 &&
                        g_inbt_top->typep->link.next_type != 0) {
                        if (IP_FIXED_ARRAY(g_inbt_top->typep->link.next_type)) {
                            if (IP_STRING_TOO_LONG(
                                    g_inbt_top->typep->link.next_type,
                                    sub_str_len)) {
                                emit_diag_by_file_id(
                                    g_cur_tok->file_no, g_cur_tok->line_no,
                                    SHCFRT_MSG_TOO_MANY_INITIALIZERS, 0);
                                err = -1;
                            }
                            *elem_cnt_p += g_inbt_top->typep->link.next_type
                                               ->info_08.tbeleno;
                        }
                    }
                    if (err == 0 && sub_str_len != 0 &&
                        TB_IS_ARRAY(cur_tp->tbtype)) {
                        if (IP_STRING_TOO_LONG(cur_tp, sub_str_len)) {
                            emit_diag_by_file_id(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_TOO_MANY_INITIALIZERS, 0);
                            err = -1;
                        } else if (cur_tp->info_08.tbeleno == 0) {
                            cur_tp->info_08.tbeleno = sub_str_len;
                        }
                    }
                    if ((g_inbt_top->flags & SHCFRT_INIT_ARRAY_STRING) != 0) {
                        g_inbt_top->elements = cur_tp->info_08.tbeleno;
                    }
                    if (is_const_init == 0) {
                        *expr_out_p = expr;
                    }
                    if (in_array != 0 && count_flag != 0) {
                        (*elem_cnt_p)++;
                    }
                    if (err != 0) {
                        continue;
                    }
                    if (g_cur_tok->delim_kind == SHCFRT_COMMA) {
                        next_parser_tok();
                    } else {
                        if (unbraced_type != 0 && get_mtype(&in_array) == 0) {
                            if (is_const_init != 0 && g_union_pad_size != 0) {
                                buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                                buf_write(g_init_stream, &g_union_pad_size, 4);
                                g_union_pad_size = 0;
                            }
                            if (is_const_init != 0) {
                                g_gap_bytes = g_inbt_top->remaining_bytes;
                                if (g_gap_bytes > 0) {
                                    buf_write(g_init_stream, &g_il_tag_zero_pad,
                                              1);
                                    buf_write(g_init_stream, &g_gap_bytes, 4);
                                }
                            }
                            rst_inbt();
                        }
                        break;
                    }
                }
            } else {
                if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                    stock_printf(TRACE_INIT_MARK_2);
                }
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_TOO_MANY_INITIALIZERS, 0);
                err = -1;
            }
        }

        if (err == 0) {
            if (g_cur_tok->eof_flag == 0 &&
                g_cur_tok->delim_kind == SHCFRT_RBRACE && empty_brace == 0) {
                if (is_const_init != 0) {
                    g_gap_bytes = get_gap();
                    g_union_pad_size = get_ungap();
                    if (g_union_pad_size != 0) {
                        g_gap_bytes += g_union_pad_size;
                    }
                    if (g_gap_bytes != 0) {
                        buf_write(g_init_stream, &g_il_tag_zero_pad, 1);
                        buf_write(g_init_stream, &g_gap_bytes, 4);
                        if (in_array != 0 && cur_tp != 0) {
                            g_gap_bytes -= g_union_pad_size;
                            if (g_gap_bytes > 0) {
                                *elem_cnt_p += g_gap_bytes / get_size(cur_tp);
                            }
                        }
                        g_union_pad_size = 0;
                    }
                    if ((g_inbt_top->flags & SHCFRT_INIT_BRACED_SCALAR) == 0) {
                        buf_write(g_init_stream, &g_il_tag_init_end, 1);
                    }
                    while (g_inbt_top != 0 && g_inbt_top->braced == 0) {
                        rst_inbt();
                    }
                    rst_inbt();
                }
                next_parser_tok();
            } else {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                err = -1;
            }
        }
    }

    if (err != 0) {
        skp_tk(0, SHCFRT_DELIM_SEMICOLON);
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_INITIZER_END);
    }
    return err;
}
