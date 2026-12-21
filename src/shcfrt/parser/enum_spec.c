// Parse an enum specifier and its enumerators.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

shcfrt_type *SHC_CDECL enumspec(short *out_declares)
{
    shcfrt_decl_name nm;
    int enum_val;
    short has_tag;
    short tag_level;
    short tag_kind;
    short err;
    shcfrt_decl_name *tag_nm_ptr;
    shcfrt_sym *tag_sym;
    shcfrt_type *tp;
    short first_done;
    int length;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ENUMSPEC_START);
    }

    tag_nm_ptr = 0;
    tag_sym = 0;
    tp = 0;
    err = 0;
    has_tag = 0;
    next_parser_tok();

    if (g_cur_tok->kind == 0 && g_cur_tok->delim_kind != SHCFRT_LBRACE) {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        skp_tk(0, SHCFRT_DELIM_SEMICOLON);
        g_decl_syntax_err = 1;
    } else {
        if (g_cur_tok->kind != 0) {
            *out_declares = has_tag = 1;
            mk_nmblk(&nm);
            tag_nm_ptr = &nm;
            next_parser_tok();
            tp = sr_tag(&tag_kind, &nm, &tag_level);
            // An unknown tag needs a list, and either report skips to the
            // next ';'. The kind is tested only against this block's tags, so
            // "enum S" without '{' reuses an outer scope's struct S without a
            // report.
            if (tp == 0) {
                if (g_cur_tok->delim_kind != SHCFRT_LBRACE) {
                    if ((g_cur_tok->decl_flags & SHCFRT_DECL_START) != 0 ||
                        g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
                        emit_diag_by_file_id(g_cur_tok->file_no,
                                             g_cur_tok->line_no,
                                             SHCFRT_MSG_UNDEFINED_TAG, 0);
                        // VC4.1, R10 to R03, builds the originals only with one
                        // skip after the two reports: with a skip in each, it
                        // has 32 to 35 bytes more, or in R32 and R01 11 fewer.
                        // VC6, R04 to R13, builds the original only with a
                        // skip in each: with one after both, it has 15 bytes
                        // fewer.
#if SHC_VC6
                        err = skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                        g_decl_syntax_err = 1;
#endif
                    } else {
                        emit_diag_with_len_str(g_cur_tok->file_no,
                                               g_cur_tok->line_no,
                                               SHCFRT_MSG_ILLEGAL_TOKEN,
                                               g_cur_tok->text, g_cur_tok->len);
#if SHC_VC6
                        err = skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                        g_decl_syntax_err = 1;
                    }
#else
                    }
                    err = skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                    g_decl_syntax_err = 1;
#endif
                } else {
                    tp = alloc_type_node(TB_ENUM, 0);
                    tag_sym = cat_tag(tp, &nm, SHCFRT_TAG_ENUM);
                }
            } else if (tag_kind != SHCFRT_TAG_ENUM &&
                       tag_level == g_block_level) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_TAG_KIND_MISMATCH, 0);
                if (g_cur_tok->delim_kind == SHCFRT_LBRACE) {
                    err = skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                }
            } else if (g_cur_tok->delim_kind == SHCFRT_LBRACE) {
                if (tag_level == g_block_level) {
#if SHC_RELEASE >= 5031
                    if (get_enum_members(tp) != 0) {
#else
                    if (tp->info_08.tbstsize != 0) {
#endif
                        emit_diag_by_file_id(g_cur_tok->file_no,
                                             g_cur_tok->line_no,
                                             SHCFRT_MSG_TAG_REDEFINED, 0);
                        err = skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                    }
                } else {
                    tp = alloc_type_node(TB_ENUM, 0);
                    tag_sym = cat_tag(tp, &nm, SHCFRT_TAG_ENUM);
                }
            } else if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_EMPTY_DECLARATION, 0);
            }
        } else {
            tp = alloc_type_node(TB_ENUM, 0);
            tag_sym = cat_tag(tp, 0, SHCFRT_TAG_ENUM);
        }

        if (err == 0) {
            if (g_cur_tok->delim_kind == SHCFRT_LBRACE) {
                next_parser_tok();
                if (g_cur_tok->eof_flag != 0) {
                    // VC4.1 builds the originals only with the token's length
                    // copied to length, here and below. With g_cur_tok->len,
                    // it emits 8 to 54 more bytes in R10 to R28 and R03. In
                    // R32 and R01 it emits 38 fewer. VC6 builds either.
                    length = g_cur_tok->len;
                    emit_diag_with_len_str(
                        g_cur_tok->file_no, g_cur_tok->line_no,
                        SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text, length);
                } else {
                    enum_val = -1;
                    first_done = 0;
                    *out_declares = 1;
                    do {
                        if (first_done != 0) {
                            next_parser_tok();
                            if (g_cur_tok->eof_flag != 0) {
                                err = SHCFRT_ERR_FAILED;
                                length = g_cur_tok->len;
                                emit_diag_with_len_str(g_cur_tok->file_no,
                                                       g_cur_tok->line_no,
                                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                                       g_cur_tok->text, length);
                                // VC6 builds the originals of R04 and later
                                // only with err set again here: without it, 15
                                // bytes differ. With it, VC4.1 has 8 bytes
                                // more in R32, R01 and R03.
#if SHC_VC6
                                err = SHCFRT_ERR_FAILED;
#endif
                            }
                        }
                        // Through R01, a '}' after a trailing comma goes to
                        // enumtr, which reports it. From R03 on, it ends the
                        // list.
#if SHC_RELEASE >= 5103
                        if (err == 0 &&
                            (g_cur_tok->delim_kind != SHCFRT_RBRACE ||
                             first_done == 0)) {
#else
                        if (err == 0) {
#endif
                            enumtr(tp, &enum_val);
                        }
                        first_done = 1;
                    } while (g_cur_tok->delim_kind == SHCFRT_COMMA);
                    if (err == 0) {
                        if (g_cur_tok->delim_kind == SHCFRT_RBRACE) {
                            next_parser_tok();
                            if (tag_sym != 0) {
                                if (tag_nm_ptr != 0) {
                                    set_line(tag_sym, tag_nm_ptr);
                                }
                                emit_dbg_sym_record(tag_sym);
                            }
                        } else {
                            emit_diag_with_len_str(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                g_cur_tok->len);
                            skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                            g_decl_syntax_err = 1;
                        }
                    }
                }
            } else if (has_tag == 0) {
                length = g_cur_tok->len;
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, length);
                skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                g_decl_syntax_err = 1;
            }
        }
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ENUMSPEC_END);
    }
    return tp;
}

void SHC_CDECL enumtr(shcfrt_type *tp, int *val_p)
{
    shcfrt_decl_name nm;
    shcfrt_const_value ival;
    // The debug dump runs even when no identifier produced a symbol; native
    // builds pass null instead of an uninitialized stack slot.
    shcfrt_enum_sym *sym SHCFRT_NATIVE_INIT(0);
    shcfrt_expr *expr;
    shcfrt_token *cur;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ENUMTR_START);
    }

    if (g_cur_tok->kind != 0) {
        mk_nmblk(&nm);
        sym = cat_enum(tp, &nm);
        next_parser_tok();
        if (g_cur_tok->eof_flag != 0) {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
        } else if (g_cur_tok->assign_op == SHCFRT_ASSIGN) {
            next_parser_tok();
            if (g_cur_tok->eof_flag != 0) {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
            } else if ((g_cur_tok->expr_flags & SHCFRT_EXPR_START) != 0) {
                expr = parse_const_expr_top();
                if (expr == 0) {
                    (*val_p)++;
                } else if (sm_cnst(expr, 0, &ival) != 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_BAD_ENUM_VALUE, 0);
                    skp_tk(0, (SHCFRT_DELIM_COMMA | SHCFRT_DELIM_RBRACE));
                    (*val_p)++;
                } else {
                    *val_p = ival.value.integer;
                }
            } else {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                skp_tk(0, (SHCFRT_DELIM_COMMA | SHCFRT_DELIM_RBRACE));
                g_decl_syntax_err = 1;
                (*val_p)++;
            }
        } else {
            (*val_p)++;
            if (g_cur_tok->delim_kind != SHCFRT_COMMA &&
                g_cur_tok->delim_kind != SHCFRT_RBRACE) {
                // VC4.1 builds the originals only with the text read through
                // cur. With g_cur_tok, it emits 603 bytes instead of 595. VC6
                // builds either.
                cur = g_cur_tok;
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN, cur->text,
                                       cur->len);
                skp_tk(0, (SHCFRT_DELIM_COMMA | SHCFRT_DELIM_RBRACE));
                g_decl_syntax_err = 1;
            }
        }
        sym->emmenbrc = *val_p;
        mk_emmem(tp, sym);
    } else {
        emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        skp_tk(0, (SHCFRT_DELIM_COMMA | SHCFRT_DELIM_RBRACE));
        g_decl_syntax_err = 1;
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_ENUMTR_END);
        dump_enum_symbol(sym, "enumtr()");
    }
}
