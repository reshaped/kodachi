// Parse a named declarator: its pointers, its name or parenthesized core,
// and its suffixes.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

shcfrt_type *SHC_CDECL dr(shcfrt_type *base_tp, shcfrt_decl_name *nb)
{
    shcfrt_type *decl_tp;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_DR_START);
    }
    decl_tp = 0;
    if ((g_cur_tok->decl_flags & SHCFRT_DECL_START) != 0) {
        decl_tp = dr2(0, nb);
    } else if (g_cur_tok->eof_flag == 0 && g_decl_syntax_err == 0) {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        skp_tk(0, (SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_COMMA |
                   SHCFRT_DELIM_LBRACE));
        g_decl_syntax_err = 1;
    }
    // Matches the original exit trace spelling, which prints START twice.
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_DR_START);
    }
    if (decl_tp != 0) {
        return mrg_ty(base_tp, decl_tp);
    }
    return base_tp;
}

shcfrt_type *SHC_CDECL dr2(shcfrt_type *tp, shcfrt_decl_name *nb)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_DR2_START);
        stock_printf(TRACE_ENUM_VALUE_TYPE, tp);
    }
    if (g_cur_tok->delim_kind == SHCFRT_STAR) {
        tp = point(tp);
    }
    if ((g_cur_tok->decl_flags & SHCFRT_DECL_DIRECT_START) != 0) {
        tp = dr3(tp, nb);
    } else if (g_cur_tok->eof_flag == 0 && g_decl_syntax_err == 0) {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        skp_tk(0, (SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_COMMA |
                   SHCFRT_DELIM_LBRACE));
        g_decl_syntax_err = 1;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ENUM_VALUE_TYPE, tp);
        stock_printf(TRACE_DR2_END);
    }
    return tp;
}

shcfrt_type *SHC_CDECL dr3(shcfrt_type *tp, shcfrt_decl_name *nb)
{
    short err;
    shcfrt_type *inner_tp;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_DR3_START);
        stock_printf(TRACE_ENUM_VALUE_TYPE, tp);
    }
    err = 0;
    inner_tp = 0;
    if (g_cur_tok->delim_kind == SHCFRT_LPAREN) {
        next_parser_tok();
        if (g_cur_tok->eof_flag != 0) {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            err = SHCFRT_ERR_FAILED;
        } else {
            inner_tp = dr2(0, nb);
            if (g_cur_tok->eof_flag != 0) {
                err = SHCFRT_ERR_FAILED;
            } else if (g_cur_tok->delim_kind != SHCFRT_RPAREN) {
                if (g_decl_syntax_err == 0) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = skp_tk(0, (SHCFRT_DELIM_SEMICOLON |
                                     SHCFRT_DELIM_COMMA | SHCFRT_DELIM_LBRACE));
                    g_decl_syntax_err = 1;
                }
            } else {
                next_parser_tok();
                if (g_cur_tok->eof_flag != 0) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = SHCFRT_ERR_FAILED;
                }
            }
        }
    } else {
        mk_nmblk(nb);
        inner_tp = 0;
        next_parser_tok();
        if (g_cur_tok->eof_flag != 0) {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            err = SHCFRT_ERR_FAILED;
        }
    }
    if (err == 0) {
        if ((g_cur_tok->decl_flags & SHCFRT_DECL_SUFFIX_START) != 0) {
            tp = drp1(tp);
        } else if ((g_cur_tok->decl_flags & SHCFRT_DECL_FOLLOW) == 0 &&
                   g_cur_tok->delim_kind != SHCFRT_RPAREN) {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            skp_tk(0, (SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_COMMA |
                       SHCFRT_DELIM_LBRACE));
            g_decl_syntax_err = 1;
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ENUM_TYPE, tp);
        stock_printf(TRACE_TYPEP1, inner_tp);
        stock_printf(TRACE_DR3_END);
    }
    if (tp != 0 && inner_tp != 0) {
        return mrg_ty(tp, inner_tp);
    }
    if (inner_tp != 0) {
        return inner_tp;
    }
    return tp;
}

shcfrt_type *SHC_CDECL drp1(shcfrt_type *tp)
{
    shcfrt_const_value eval_res;
    short vararg_flag;
    short has_proto;
    short arg_cnt;
    short err;
    int dim;
    shcfrt_expr *expr;
    shcfrt_proto_arg *args;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_DRP1_START);
        stock_printf(TRACE_ENUM_VALUE_TYPE, tp);
    }
    err = 0;
    do {
        if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
            stock_printf(TRACE_LOOP);
        }
        if (g_cur_tok->delim_kind == SHCFRT_LBRACKET) {
            next_parser_tok();
            if (g_cur_tok->eof_flag != 0) {
                err = SHCFRT_ERR_FAILED;
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
            } else {
                if ((g_cur_tok->expr_flags & SHCFRT_EXPR_START) != 0) {
                    expr = parse_const_expr_top();
                    if (expr == 0) {
                        dim = 1;
                    } else {
                        err = sm_cnst(expr, 0, &eval_res);
                        if (err != 0) {
                            emit_diag_by_file_id(g_cur_tok->file_no,
                                                 g_cur_tok->line_no,
                                                 SHCFRT_MSG_BAD_ARRAY_SIZE, 0);
                            dim = 1;
                        } else {
                            dim = eval_res.value.integer;
                            if (dim == 0) {
                                emit_diag_by_file_id(
                                    g_cur_tok->file_no, g_cur_tok->line_no,
                                    SHCFRT_MSG_BAD_ARRAY_SIZE, 0);
                                dim = 1;
                            }
                        }
                    }
                } else {
                    dim = 0;
                }
                if (g_cur_tok->eof_flag == 0 &&
                    g_cur_tok->delim_kind != SHCFRT_RBRACKET) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = skp_tk(0, (SHCFRT_DELIM_SEMICOLON |
                                     SHCFRT_DELIM_COMMA | SHCFRT_DELIM_LBRACE));
                } else {
                    next_parser_tok();
                    if (g_cur_tok->eof_flag != 0) {
                        err = SHCFRT_ERR_FAILED;
                        emit_diag_with_len_str(g_cur_tok->file_no,
                                               g_cur_tok->line_no,
                                               SHCFRT_MSG_ILLEGAL_TOKEN,
                                               g_cur_tok->text, g_cur_tok->len);
                    } else {
                        if (sm_eary(dim) != 0) {
                            emit_diag_by_file_id(g_cur_tok->file_no,
                                                 g_cur_tok->line_no,
                                                 SHCFRT_MSG_BAD_ARRAY_SIZE, 0);
                            dim = 1;
                        }
                        tp = mk_aryty(tp, dim);
                    }
                }
            }
        } else {
            next_parser_tok();
            if (g_cur_tok->eof_flag != 0) {
                err = SHCFRT_ERR_FAILED;
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
            } else {
                has_proto = 0;
                vararg_flag = 0;
                arg_cnt = 0;
                if (g_cur_tok->kind != 0 && g_cur_tok->type_spec == 0) {
                    args = prmidls(&arg_cnt, &vararg_flag);
                } else if (g_cur_tok->storage_class != 0 ||
                           g_cur_tok->type_spec != 0) {
                    has_proto = 1;
                    args = prmtyls(&arg_cnt, &vararg_flag);
                } else {
                    args = 0;
                }
                if (g_cur_tok->delim_kind != SHCFRT_RPAREN) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = skp_tk(0, (SHCFRT_DELIM_SEMICOLON |
                                     SHCFRT_DELIM_COMMA | SHCFRT_DELIM_LBRACE));
                } else {
                    next_parser_tok();
                    tp = mk_prtty(tp, args, vararg_flag);
                    if (has_proto == 0) {
                        // Clear prototype flags for empty or old-style
                        // identifier lists while retaining tbargno.
                        tp->info_08.fn.tbfunflg &= (signed char)~FN_PROTO_MASK;
                        tp->info_08.fn.tbpargno = 0;
                    }
                }
            }
        }
    } while (err == 0 && (g_cur_tok->delim_kind == SHCFRT_LPAREN ||
                          g_cur_tok->delim_kind == SHCFRT_LBRACKET));
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ENUM_VALUE_TYPE, tp);
        stock_printf(TRACE_DRP1_END);
    }
    return tp;
}
