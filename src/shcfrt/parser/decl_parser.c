// Parse pointers, type names, abstract and parameter declarators and
// parameter type lists, and skip tokens after a declaration's syntax
// error.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

shcfrt_type *SHC_CDECL point(shcfrt_type *tp)
{
    short err;
    short qual_bits;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_POINT_START);
    }
    err = 0;
    do {
        next_parser_tok();
        if (g_cur_tok->eof_flag != 0) {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            err = SHCFRT_ERR_FAILED;
        } else {
            if (g_cur_tok->type_spec == SHCFRT_SPEC_CONST ||
                g_cur_tok->type_spec == SHCFRT_SPEC_VOLATILE) {
                parse_type_qual_list(&qual_bits);
                if (g_cur_tok->eof_flag != 0) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = SHCFRT_ERR_FAILED;
                }
            } else {
                qual_bits = 0;
            }
            tp = mk_point(tp, qual_bits);
        }
    } while (err == 0 && g_cur_tok->delim_kind == SHCFRT_STAR);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_POINT_END);
    }
    return tp;
}

shcfrt_type *SHC_CDECL tyspecls(short *spec_bits)
{
    shcfrt_type *tp;
    short flag;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_TYSPECLS_START);
    }
    *spec_bits = 0;
    tp = 0;
    flag = 0;
    do {
        if (g_cur_tok->type_spec == SHCFRT_SPEC_CONST ||
            g_cur_tok->type_spec == SHCFRT_SPEC_VOLATILE) {
            tp = parse_type_qualifier(tp, spec_bits, &flag);
        } else {
            tp = tyspec(tp, spec_bits, &flag);
        }
    } while (g_cur_tok->type_spec != 0);
    // Before R31, a qualifier on a struct, union or enum wraps the tag's type
    // in an indirect node, TF_INDIRECT, and an incomplete struct or union
    // reports SHCFRT_MSG_QUALIFIED_INCOMPLETE first.
#if SHC_RELEASE < 5031
    if (tp != 0 &&
        (TB_IS_RECORD(tp->tbtype) || (tp->tbflag & TF_KIND) == TF_ENUM) &&
        (tp->tbtype & TB_QUAL_MASK) != 0 && (tp->tbflag & TF_INDIRECT) == 0) {
        if (TB_IS_RECORD(tp->tbtype) && tp->link.next_type == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_QUALIFIED_INCOMPLETE, 0);
        }
        tp = alloc_type_node((signed char)tp->tbtype, tp);
        tp->tbflag |= TF_INDIRECT;
    }
#endif
    // Matches the original exit trace spelling, which names point() here.
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_POINT_END);
    }
    return tp;
}

shcfrt_type *SHC_CDECL type_name(void)
{
    shcfrt_type *tp;
    short qual_bits;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_TYPE_NAME_START);
    }
    tp = tyspecls(&qual_bits);
    if ((g_cur_tok->decl_flags & SHCFRT_DECL_ABSTRACT_START) != 0) {
        tp = abstdr(tp);
    }
    if (tp != 0) {
        tp->tbrefcnt++;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_TYPE_NAME_END);
    }
    return tp;
}

shcfrt_type *SHC_CDECL abstdr(shcfrt_type *base_tp)
{
    shcfrt_type *decl_tp;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ABSTDR_START);
    }
    decl_tp = 0;
    if ((g_cur_tok->decl_flags & SHCFRT_DECL_ABSTRACT_START) != 0) {
        decl_tp = abstd2(decl_tp);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ABSTDR_END);
    }
    if (decl_tp != 0) {
        return mrg_ty(base_tp, decl_tp);
    }
    return base_tp;
}

shcfrt_type *SHC_CDECL abstd2(shcfrt_type *tp)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ABSTD2_START);
    }
    if (g_cur_tok->delim_kind == SHCFRT_STAR) {
        tp = point(tp);
    }
    if ((g_cur_tok->decl_flags & SHCFRT_DECL_SUFFIX_START) != 0) {
        tp = abstd3(tp);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ABSTD2_END);
    }
    return tp;
}

shcfrt_proto_arg *SHC_CDECL prmtyls(short *arg_cnt, short *varargs)
{
    // VC4.1 builds R01's original only with nb declared first. In the other
    // order, it swaps ESI and EDI through the function.
#if SHC_VC4 && SHC_RELEASE == 5101
    shcfrt_decl_name *nb;
    shcfrt_type *tp;
#else
    shcfrt_type *tp;
    shcfrt_decl_name *nb;
#endif
    shcfrt_proto_arg *head;
    short err;
    short decl_flag;
    signed char scls;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_PRMTYLS_START);
    }
    err = 0;
    head = 0;
    do {
        nb = (shcfrt_decl_name *)stock_malloc(sizeof(shcfrt_decl_name));
        if (nb == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        nb->name_len = 0;
        nb->name_ptr = 0;
        nb->name_hash = 0;
        nb->file_no = g_cur_tok->file_no;
        nb->line_no = g_cur_tok->line_no;
        nb->list_no = (short)g_cur_tok->list_no;
        nb->col_flags = 0;
        tp = dnspecls(&scls, &decl_flag);
        if (g_cur_tok->eof_flag != 0) {
            err = SHCFRT_ERR_FAILED;
        } else {
            if (tp == 0) {
                tp = alc_bty(SHCFRT_TYPE_BIT_INT);
            }
            if ((scls & ~SHCFRT_CLASS_BIT_REGISTER) != 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_BAD_PARAM_STORAGE_CLASS, 0);
                scls = 0;
            }
            if ((g_cur_tok->decl_flags & SHCFRT_DECL_PARAM_START) != 0) {
                tp = ambgdr(tp, nb);
            }
            if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                dump_type_block(tp, 0x5dc);
            }
            // Array and function parameters decay to pointers. Keep the array
            // node alive when decl_flag is set because it may belong directly
            // to a typedef symbol.
            if (TB_IS_ARRAY(tp->tbtype)) {
                if (decl_flag == 1) {
                    tp = alloc_type_node(TB_POINTER, tp->link.next_type);
                } else {
                    tp = replace_type_node(TB_POINTER, tp);
                }
            } else if (TB_BASE(tp->tbtype) == TB_FUNCTION) {
                tp = alloc_type_node(TB_POINTER, tp);
            }
            head = mk_prtls(head, tp, nb, scls);
            if (g_cur_tok->eof_flag != 0) {
                err = SHCFRT_ERR_FAILED;
            } else if (g_cur_tok->delim_kind == SHCFRT_COMMA) {
                (*arg_cnt)++;
                if (*arg_cnt > SHCFRT_MAX_FUNC_PARAMS - 1) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_MAX_FUNC_PARAMS, 0);
                    fatal_exit(SHC_STAGE_STATUS_FATAL);
                }
                next_parser_tok();
                if (g_cur_tok->eof_flag != 0) {
                    err = SHCFRT_ERR_FAILED;
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                } else if (g_cur_tok->delim_kind == SHCFRT_ELLIPSIS) {
                    *varargs = 1;
                    next_parser_tok();
                    if (g_cur_tok->delim_kind != SHCFRT_RPAREN) {
                        emit_diag_with_len_str(g_cur_tok->file_no,
                                               g_cur_tok->line_no,
                                               SHCFRT_MSG_ILLEGAL_TOKEN,
                                               g_cur_tok->text, g_cur_tok->len);
                        err = skp_tk(0, SHCFRT_DELIM_SEMICOLON |
                                            SHCFRT_DELIM_LBRACE |
                                            SHCFRT_DELIM_RPAREN);
                    }
                } else if (g_cur_tok->storage_class == 0 &&
                           g_cur_tok->type_spec == 0) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err =
                        skp_tk(0, SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_LBRACE |
                                      SHCFRT_DELIM_RPAREN);
                }
            } else if (g_cur_tok->delim_kind != SHCFRT_RPAREN) {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                err = skp_tk(0, SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_LBRACE |
                                    SHCFRT_DELIM_RPAREN);
            }
        }
    } while (err == 0 &&
             (g_cur_tok->storage_class != 0 || g_cur_tok->type_spec != 0));
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_PRMTYLS_END);
    }
    return head;
}

shcfrt_type *SHC_CDECL ambgdr(shcfrt_type *base_tp, shcfrt_decl_name *nb)
{
    shcfrt_type *decl_tp;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_AMBGDR_START);
    }
    decl_tp = 0;
    if ((g_cur_tok->decl_flags & SHCFRT_DECL_PARAM_START) != 0) {
        decl_tp = ambgd2(decl_tp, nb);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_AMBGDR_END);
    }
    if (decl_tp != 0) {
        return mrg_ty(base_tp, decl_tp);
    }
    return base_tp;
}

shcfrt_type *SHC_CDECL ambgd2(shcfrt_type *tp, shcfrt_decl_name *nb)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_AMBGD2_START);
    }
    if (g_cur_tok->delim_kind == SHCFRT_STAR) {
        tp = point(tp);
    }
    if (g_cur_tok->kind != 0 ||
        (g_cur_tok->decl_flags & SHCFRT_DECL_SUFFIX_START) != 0) {
        tp = ambgd3(tp, nb);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_AMBGD2_END);
    }
    return tp;
}

short SHC_CDECL skp_tk(signed char consume_mask, signed char stop_mask)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SKP_TK_START);
    }
    while (g_cur_tok->eof_flag == 0) {
        if (mtch_tk(stop_mask) != 0) {
            break;
        }
        if (mtch_tk(consume_mask) != 0) {
            next_parser_tok();
            break;
        }
        if (mtch_tk(SHCFRT_DELIM_LBRACE) != 0) {
            next_parser_tok();
            skp_tk(0, SHCFRT_DELIM_RBRACE);
        }
        next_parser_tok();
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_SKP_TK_END);
    }
    return (short)((g_cur_tok->eof_flag != 0) ? SHCFRT_ERR_FAILED
                                              : SHCFRT_ERR_SKIPPED);
}
