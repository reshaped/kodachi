// Parse a parameter's direct declarator, named or abstract, and an old-style
// function's identifier list.
#include "shcfrt/trace.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_sema.h"

shcfrt_type *SHC_CDECL ambgd3(shcfrt_type *ty, shcfrt_decl_name *nm)
{
    short err;
    shcfrt_type *inner_ty;
    short prm_cnt;
    short varargs;
    shcfrt_proto_arg *prm_list;
    int ary_dim;
    shcfrt_expr *expr;
    shcfrt_const_value ival;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_AMBGD3_START);
    }
    inner_ty = 0;
    err = 0;
    if (g_cur_tok->kind != 0) {
        mk_nmblk(nm);
        next_parser_tok();
        if (g_cur_tok->eof_flag != 0) {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
        } else if ((g_cur_tok->decl_flags & SHCFRT_DECL_SUFFIX_START) != 0) {
            ty = drp1(ty);
        }
    } else {
        if (g_cur_tok->delim_kind == SHCFRT_LPAREN) {
            next_parser_tok();
            if (g_cur_tok->eof_flag != 0) {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                err = SHCFRT_ERR_FAILED;
            } else if ((g_cur_tok->decl_flags & SHCFRT_DECL_ABSTRACT_START) !=
                       0) {
                inner_ty = ambgd2(0, nm);
                if (g_cur_tok->eof_flag != 0) {
                    err = SHCFRT_ERR_FAILED;
                } else if (g_cur_tok->delim_kind != SHCFRT_RPAREN) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = skp_tk(SHCFRT_DELIM_RPAREN, SHCFRT_DELIM_SEMICOLON |
                                                          SHCFRT_DELIM_COMMA |
                                                          SHCFRT_DELIM_LBRACE);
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
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = SHCFRT_ERR_FAILED;
                } else {
                    varargs = 0;
                    prm_cnt = 0;
                    if (g_cur_tok->storage_class != 0 ||
                        g_cur_tok->type_spec != 0) {
                        prm_list = prmtyls(&prm_cnt, &varargs);
                    } else {
                        prm_list = 0;
                    }
                    if (g_cur_tok->eof_flag != 0) {
                        err = SHCFRT_ERR_FAILED;
                    } else if (g_cur_tok->delim_kind != SHCFRT_RPAREN) {
                        emit_diag_with_len_str(g_cur_tok->file_no,
                                               g_cur_tok->line_no,
                                               SHCFRT_MSG_ILLEGAL_TOKEN,
                                               g_cur_tok->text, g_cur_tok->len);
                        err =
                            skp_tk(SHCFRT_DELIM_RPAREN,
                                   SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_COMMA |
                                       SHCFRT_DELIM_LBRACE);
                    } else {
                        next_parser_tok();
                        if (g_cur_tok->eof_flag != 0) {
                            emit_diag_with_len_str(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                g_cur_tok->len);
                            err = SHCFRT_ERR_FAILED;
                        } else {
                            ty = mk_prtty(ty, prm_list, varargs);
                        }
                    }
                }
            } else {
                next_parser_tok();
                if (g_cur_tok->eof_flag != 0) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err = SHCFRT_ERR_FAILED;
                } else {
                    if ((g_cur_tok->expr_flags & SHCFRT_EXPR_START) != 0) {
                        expr = parse_const_expr_top();
                        if (expr == 0) {
                            ary_dim = 1;
                        } else {
                            err = sm_cnst(expr, 0, &ival);
                            if (err != 0) {
                                emit_diag_by_file_id(
                                    g_cur_tok->file_no, g_cur_tok->line_no,
                                    SHCFRT_MSG_BAD_ARRAY_SIZE, 0);
                                ary_dim = 1;
                            } else {
                                ary_dim = ival.value.integer;
                                if (ary_dim == 0) {
                                    emit_diag_by_file_id(
                                        g_cur_tok->file_no, g_cur_tok->line_no,
                                        SHCFRT_MSG_BAD_ARRAY_SIZE, 0);
                                    ary_dim = 1;
                                }
                            }
                        }
                    } else {
                        ary_dim = 0;
                    }
                    if (g_cur_tok->eof_flag != 0) {
                        err = SHCFRT_ERR_FAILED;
                    } else if (g_cur_tok->delim_kind != SHCFRT_RBRACKET) {
                        emit_diag_with_len_str(g_cur_tok->file_no,
                                               g_cur_tok->line_no,
                                               SHCFRT_MSG_ILLEGAL_TOKEN,
                                               g_cur_tok->text, g_cur_tok->len);
                        err = skp_tk(
                            0, SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_COMMA |
                                   SHCFRT_DELIM_LBRACE | SHCFRT_DELIM_RPAREN);
                    } else {
                        next_parser_tok();
                        if (g_cur_tok->eof_flag != 0) {
                            emit_diag_with_len_str(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                g_cur_tok->len);
                            err = SHCFRT_ERR_FAILED;
                        } else {
                            if (sm_eary(ary_dim) != 0) {
                                emit_diag_by_file_id(
                                    g_cur_tok->file_no, g_cur_tok->line_no,
                                    SHCFRT_MSG_BAD_ARRAY_SIZE, 0);
                                ary_dim = 1;
                            }
                            ty = mk_aryty(ty, ary_dim);
                        }
                    }
                }
            }
        }
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_AMBGD3_END);
    }
    if (ty != 0 && inner_ty != 0) {
        return mrg_ty(ty, inner_ty);
    } else if (inner_ty != 0) {
        return inner_ty;
    }
    return ty;
}

shcfrt_proto_arg *SHC_CDECL prmidls(short *cnt_out, short *vararg_out)
{
    short err;
    shcfrt_proto_arg *prm_list;
    shcfrt_decl_name *nm;

    (void)vararg_out;
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_PRMIDLS_START);
    }
    err = 0;
    prm_list = 0;
    do {
        nm = (shcfrt_decl_name *)stock_malloc(
            (unsigned int)sizeof(shcfrt_decl_name));
        if (nm == 0) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_MEMORY_OVERFLOW, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        mk_nmblk(nm);
        prm_list = mk_prtls(prm_list, 0, nm, 0);
        next_parser_tok();
        if (g_cur_tok->eof_flag != 0) {
            err = SHCFRT_ERR_FAILED;
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
        } else if (g_cur_tok->delim_kind != SHCFRT_RPAREN) {
            if (g_cur_tok->delim_kind == SHCFRT_COMMA) {
                (*cnt_out)++;
                if (*cnt_out > SHCFRT_MAX_FUNC_PARAMS - 1) {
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
                } else if (g_cur_tok->kind == 0) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    err =
                        skp_tk(0, SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_LBRACE |
                                      SHCFRT_DELIM_RPAREN);
                }
            } else {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                err = skp_tk(0, SHCFRT_DELIM_SEMICOLON | SHCFRT_DELIM_LBRACE |
                                    SHCFRT_DELIM_RPAREN);
            }
        }
    } while (err == 0 && g_cur_tok->kind != 0);
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_PRMIDLS_END);
    }
    return prm_list;
}
