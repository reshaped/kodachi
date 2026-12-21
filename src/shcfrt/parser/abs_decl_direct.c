// Parse a direct abstract declarator and its suffixes.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

shcfrt_type *SHC_CDECL abstd3(shcfrt_type *tp)
{
    shcfrt_const_value cval;
    short has_varargs;
    short arg_cnt;
    short err;
    shcfrt_type *inner;
    shcfrt_proto_arg *params;
    shcfrt_expr *cexpr;
    int dim;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ABSTD3_START);
    }
    err = 0;
    inner = 0;
    if (g_cur_tok->delim_kind == SHCFRT_LPAREN) {
        next_parser_tok();
        if (g_cur_tok->eof_flag != 0) {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            err = SHCFRT_ERR_FAILED;
        } else if ((g_cur_tok->decl_flags & SHCFRT_DECL_ABSTRACT_START) != 0) {
            // '(' followed by '*', '(' or '[' begins a nested abstract
            // declarator rather than an empty or prototyped parameter list.
            inner = abstd2(0);
            if (g_cur_tok->eof_flag != 0) {
                err = SHCFRT_ERR_FAILED;
            } else if (g_cur_tok->delim_kind != SHCFRT_RPAREN) {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                err = skp_tk(0, (SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_COMMA |
                                 SHCFRT_DELIM_RBRACE));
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
        } else {
            unget_parser_tok();
        }
    }

    while (err == 0 && (g_cur_tok->delim_kind == SHCFRT_LPAREN ||
                        g_cur_tok->delim_kind == SHCFRT_LBRACKET)) {
        if (g_cur_tok->delim_kind == SHCFRT_LPAREN) {
            next_parser_tok();
            if (g_cur_tok->eof_flag != 0) {
                err = SHCFRT_ERR_FAILED;
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
            } else {
                has_varargs = 0;
                arg_cnt = 0;
                if (g_cur_tok->storage_class != 0 ||
                    g_cur_tok->type_spec != 0) {
                    params = prmtyls(&arg_cnt, &has_varargs);
                } else {
                    params = 0;
                }
                if (g_cur_tok->delim_kind != SHCFRT_RPAREN) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = skp_tk(0, (SHCFRT_DELIM_SEMICOLON |
                                     SHCFRT_DELIM_COMMA | SHCFRT_DELIM_RBRACE));
                } else {
                    next_parser_tok();
                    if (g_cur_tok->eof_flag != 0) {
                        emit_diag_with_len_str(g_cur_tok->file_no,
                                               g_cur_tok->line_no,
                                               SHCFRT_MSG_ILLEGAL_TOKEN,
                                               g_cur_tok->text, g_cur_tok->len);
                        err = SHCFRT_ERR_FAILED;
                    } else {
                        tp = mk_prtty(tp, params, (int)has_varargs);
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
                // An omitted bound gives 0, an unknown size. A bound that isn't
                // a nonzero constant reports SHCFRT_MSG_BAD_ARRAY_SIZE and
                // becomes 1, and so does one that fails to parse, without the
                // report. After sm_cnst refuses a bound, this array is the
                // last suffix.
                if ((g_cur_tok->expr_flags & SHCFRT_EXPR_START) != 0) {
                    cexpr = parse_const_expr_top();
                    if (cexpr == 0) {
                        dim = 1;
                    } else {
                        err = sm_cnst(cexpr, 0, &cval);
                        if (err != 0) {
                            emit_diag_by_file_id(g_cur_tok->file_no,
                                                 g_cur_tok->line_no,
                                                 SHCFRT_MSG_BAD_ARRAY_SIZE, 0);
                            dim = 1;
                        } else {
                            dim = cval.value.integer;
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
                if (g_cur_tok->eof_flag != 0) {
                    err = SHCFRT_ERR_FAILED;
                } else if (g_cur_tok->delim_kind != SHCFRT_RBRACKET) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = skp_tk(0, (SHCFRT_DELIM_SEMICOLON |
                                     SHCFRT_DELIM_COMMA | SHCFRT_DELIM_RBRACE));
                } else {
                    next_parser_tok();
                    if (g_cur_tok->eof_flag != 0) {
                        emit_diag_with_len_str(g_cur_tok->file_no,
                                               g_cur_tok->line_no,
                                               SHCFRT_MSG_ILLEGAL_TOKEN,
                                               g_cur_tok->text, g_cur_tok->len);
                        err = SHCFRT_ERR_FAILED;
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
        }
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ABSTD3_END);
    }
    if (tp != 0 && inner != 0) {
        return mrg_ty(tp, inner);
    }
    if (inner != 0) {
        return inner;
    }
    return tp;
}
