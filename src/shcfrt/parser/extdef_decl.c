// Parse an external declaration or function definition, and a list of
// declarators with their initializers.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

void SHC_CDECL extdef(void)
{
    signed char scls;
    short decl_flag SHCFRT_NATIVE_INIT(0);
    short implicit_int;
    shcfrt_decl_name nm;
    short skip_err;
    short init_err;
    shcfrt_type *base_tp;
    shcfrt_type *dr_tp;
    shcfrt_sym *sym;
    shcfrt_expr *node;
    shcfrt_asm_block *pr;
    shcfrt_inline_pragma *inline_pragma;
    shcfrt_inline_asm *asm_pragma;
    shcfrt_pragma_attr *pattr;
    // VC4.1 builds the originals only with the token's file number read
    // through tok. With g_cur_tok, it emits 2015 bytes instead of 2016, and no
    // count of names settles it. VC6 builds either.
    shcfrt_token *tok;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_EXTDEF_START);
    }

    skip_err = 0;
    sym = 0;
    g_decl_syntax_err = 0;
    base_tp = 0;
    scls = 0;

    if (g_cur_tok->storage_class != 0 || g_cur_tok->type_spec != 0) {
        base_tp = dnspecls(&scls, &decl_flag);
        if (g_cur_tok->eof_flag != 0) {
            tok = g_cur_tok;
            emit_diag_with_len_str(tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            skip_err = skp_tk(SHCFRT_DELIM_SEMICOLON, 0);
        }
    } else if ((g_cur_tok->decl_flags & SHCFRT_DECL_START) == 0) {
        tok = g_cur_tok;
        emit_diag_with_len_str(tok->file_no, g_cur_tok->line_no,
                               SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                               g_cur_tok->len);
        skip_err = skp_tk(SHCFRT_DELIM_SEMICOLON, 0);
    }

    if (skip_err == 0 && g_cur_tok->eof_flag == 0) {
        if ((scls & SHCFRT_CLASS_BIT_AUTO) != 0 ||
            (scls & SHCFRT_CLASS_BIT_REGISTER) != 0) {
            tok = g_cur_tok;
            emit_diag_by_file_id(tok->file_no, g_cur_tok->line_no,
                                 SHCFRT_MSG_BAD_STORAGE_CLASS, 0);
            scls = SHCFRT_CLASS_BIT_EXTERN;
        }
        if ((g_cur_tok->decl_flags & SHCFRT_DECL_START) != 0) {
            implicit_int = 0;
            if (base_tp == 0) {
                base_tp = alc_bty(SHCFRT_TYPE_BIT_INT);
                if (scls == 0) {
                    implicit_int = 1;
                }
            }
            nm.name_ptr = 0;
            dr_tp = dr(base_tp, &nm);
            if (g_cur_tok->eof_flag != 0) {
                tok = g_cur_tok;
                emit_diag_with_len_str(tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
            } else if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
                if (implicit_int != 0 && g_decl_syntax_err == 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_NO_TYPE_OR_CLASS, 0);
                }
                sym = 0;
                if (nm.name_ptr != 0) {
                    if (sm_dclfun(dr_tp) != 0) {
                        emit_diag_by_file_id(nm.file_no, nm.line_no,
                                             SHCFRT_MSG_NO_PARAM_TYPE, 0);
                    }
                    // Each branch completes the symbol it declares. VC6
                    // builds R04's original only with sm_cmplt in each: from
                    // one call after them, it has 1856 bytes for 1897.
                    // VC4.1, R10 to R03, builds the originals only with the
                    // one call: from a call in each, it has 2058 bytes for
                    // 2016.
#if SHC_VC6
                    if ((scls & SHCFRT_CLASS_BIT_TYPEDEF) != 0) {
                        sym = cat_tpdef(dr_tp, &nm);
                        sm_cmplt(sym);
                    } else if (TB_BASE(dr_tp->tbtype) == TB_FUNCTION) {
                        sym = cat_prot(dr_tp, scls, &nm);
                        sm_cmplt(sym);
                    } else {
                        sym = cat_sym(dr_tp, scls, &nm);
                        sm_cmplt(sym);
                    }
#else
                    if ((scls & SHCFRT_CLASS_BIT_TYPEDEF) != 0) {
                        sym = cat_tpdef(dr_tp, &nm);
                    } else if (TB_BASE(dr_tp->tbtype) == TB_FUNCTION) {
                        sym = cat_prot(dr_tp, scls, &nm);
                    } else {
                        sym = cat_sym(dr_tp, scls, &nm);
                    }
                    sm_cmplt(sym);
#endif
                    emit_dbg_sym_record(sym);
                }
                next_parser_tok();
            } else if (g_cur_tok->storage_class == 0 &&
                       g_cur_tok->type_spec == 0 &&
                       g_cur_tok->delim_kind != SHCFRT_LBRACE) {
                if (nm.name_ptr != 0) {
                    if (implicit_int != 0 && g_decl_syntax_err == 0) {
                        emit_diag_by_file_id(g_cur_tok->file_no,
                                             g_cur_tok->line_no,
                                             SHCFRT_MSG_NO_TYPE_OR_CLASS, 0);
                    }
                    if (sm_dclfun(dr_tp) != 0) {
                        emit_diag_by_file_id(nm.file_no, nm.line_no,
                                             SHCFRT_MSG_NO_PARAM_TYPE, 0);
                    }
                    if ((scls & SHCFRT_CLASS_BIT_TYPEDEF) != 0) {
                        sym = cat_tpdef(dr_tp, &nm);
                    } else if (TB_BASE(dr_tp->tbtype) == TB_FUNCTION) {
                        sym = cat_prot(dr_tp, scls, &nm);
                    } else {
                        sym = cat_sym(dr_tp, scls, &nm);
                    }
                    init_err = 0;
                    if (g_cur_tok->assign_op == SHCFRT_ASSIGN) {
                        next_parser_tok();
                        if (sm_init(sym, scls) != 0) {
                            skip_err = skp_tk(SHCFRT_DELIM_SEMICOLON, 0);
                        } else if (g_cur_tok->delim_kind != SHCFRT_LBRACE &&
                                   (g_cur_tok->expr_flags &
                                    SHCFRT_EXPR_START) == 0) {
                            emit_diag_with_len_str(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                g_cur_tok->len);
                            skip_err = skp_tk(SHCFRT_DELIM_SEMICOLON, 0);
                        } else {
                            set_defn(sym);
                            init_err = init2(sym);
                        }
                    }
                    if (skip_err == 0) {
                        if (init_err == 0) {
                            sm_cmplt(sym);
                        }
                        emit_dbg_sym_record(sym);
                        if (g_cur_tok->delim_kind == SHCFRT_COMMA) {
                            next_parser_tok();
                            if (g_cur_tok->eof_flag == 0) {
                                initdrls(base_tp, &scls, 0, &decl_flag);
                            }
                        }
                        if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
                            next_parser_tok();
                        } else {
                            emit_diag_with_len_str(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                g_cur_tok->len);
                            skp_tk(SHCFRT_DELIM_SEMICOLON, 0);
                        }
                    }
                }
            } else {
                if (TB_BASE(dr_tp->tbtype) != TB_FUNCTION) {
                    emit_diag_with_len_str(g_cur_tok->file_no,
                                           g_cur_tok->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN,
                                           g_cur_tok->text, g_cur_tok->len);
                    skip_err = skp_tk(SHCFRT_DELIM_SEMICOLON, 0);
                } else if (g_cur_tok->storage_class != 0 ||
                           g_cur_tok->type_spec != 0) {
                    if (dr_tp->info_0c.proto_args == 0) {
                        emit_diag_by_file_id(g_cur_tok->file_no,
                                             g_cur_tok->line_no,
                                             SHCFRT_MSG_NO_PARAM_NAME, 0);
                        skp_tk(0, SHCFRT_DELIM_LBRACE);
                        if (g_cur_tok->eof_flag != 0) {
                            skip_err = 4;
                        }
                    } else if (sm_argdf(dr_tp->info_0c.proto_args) != 0) {
                        emit_diag_by_file_id(g_cur_tok->file_no,
                                             g_cur_tok->line_no,
                                             SHCFRT_MSG_DUPLICATE_PARAMETER, 0);
                        skp_tk(0, SHCFRT_DELIM_LBRACE);
                        if (g_cur_tok->eof_flag != 0) {
                            skip_err = 4;
                        }
                    } else {
                        dnls(dr_tp->info_0c.proto_args);
                        if (g_cur_tok->eof_flag != 0) {
                            skip_err = 4;
                        } else if (g_cur_tok->delim_kind != SHCFRT_LBRACE) {
                            emit_diag_with_len_str(
                                g_cur_tok->file_no, g_cur_tok->line_no,
                                SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                g_cur_tok->len);
                            skp_tk(0, SHCFRT_DELIM_LBRACE);
                            if (g_cur_tok->eof_flag != 0) {
                                skip_err = 4;
                            }
                        }
                    }
                }
                if (skip_err == 0) {
                    if (dr_tp->info_0c.proto_args != 0) {
                        dr_tp = cat_args(dr_tp);
                    }
                    if (sm_dclfun(dr_tp) != 0) {
                        emit_diag_by_file_id(nm.file_no, nm.line_no,
                                             SHCFRT_MSG_NO_PARAM_TYPE, 0);
                    }
                    sym = cat_func(dr_tp, scls, &nm);
                    // Emit top-level #pragma asm blocks whose listing line
                    // precedes the function declarator's identifier before
                    // opening AST_FUNCTION.
                    while (g_asmb_head != 0 &&
                           g_asmb_head->list_no < nm.list_no) {
                        SHCFRT_EMIT_QUEUED_ASM(node, pr);
                    }
                    node = alloc_expr_node();
                    g_leaf_func_flag = SHCFRT_CALL_LEAF;
                    g_cur_func_flags = 0;
                    node->op = AST_FUNCTION;
                    node->typep = dr_tp;
                    node->data.file_no = nm.file_no;
                    node->data.line_no = (unsigned short)nm.line_no;
                    node->list_no = nm.list_no;
                    node->data.value.variable.number = sym->vrsymtno;
                    // Activate inline node tracking for #pragma inline or
                    // #pragma regsave, or attach g_cur_inlasm so
                    // parse_compound_stmt captures the body into .asl.
                    inline_pragma =
                        find_pragma_inline_sym(nm.name_ptr, nm.name_len);
                    if (inline_pragma != 0) {
                        inline_pragma->definition_pending = 1;
                    } else {
                        asm_pragma =
                            find_pragma_inlasm_sym(nm.name_ptr, nm.name_len);
                        if (asm_pragma != 0) {
                            g_cur_inlasm = asm_pragma;
                        } else {
                            pattr =
                                find_pragma_attr_sym(nm.name_ptr, nm.name_len);
                            if (pattr != 0 &&
                                (pattr->attr & SHCFRT_ATTR_REGSAVE) != 0) {
                                pattr->definition_pending = 1;
                            }
                        }
                    }
                    emit_ast_expr_stmt(node);
                    emit_dbg_sym_record(sym);
                    emit_dbg_scope_record(SHCFRT_DB1_SCOPE_FUNCTION);
                    parse_compound_stmt(node, sym->vttypep);
                    emit_dbg_scope_record(SHCFRT_DB1_SCOPE_FUNCTION_END);
                    if (TB_BASE(dr_tp->link.next_type->tbtype) != TB_VOID &&
                        node->data.extra.flags.has_return == 0) {
                        emit_diag_by_file_id(node->data.file_no,
                                             node->data.line_no,
                                             SHCFRT_MSG_NO_RETURN_VALUE, 0);
                    }
                    free_expr_tree(0, node);
                }
            }
        } else if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {
            if (decl_flag == 0 && g_decl_syntax_err == 0) {
                emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                     SHCFRT_MSG_EMPTY_DECLARATION, 0);
            }
            next_parser_tok();
        } else {
            emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                   SHCFRT_MSG_ILLEGAL_TOKEN, g_cur_tok->text,
                                   g_cur_tok->len);
            skp_tk(SHCFRT_DELIM_SEMICOLON, 0);
        }
    }

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_EXTDEF_END);
        dump_symbol_entry(sym, "extdef()");
    }
}

void SHC_CDECL initdrls(shcfrt_type *base_tp, signed char *scls_p,
                        shcfrt_proto_arg *kr_args, short *flag_p)
{
    signed char cont_flag;
    shcfrt_decl_name nm;
    signed char err;
    // VC4.1 builds R01's original only with sym declared first. In the other
    // order, it swaps ESI and EDI through the function.
#if SHC_VC4 && SHC_RELEASE == 5101
    shcfrt_sym *sym;
    shcfrt_type *dr_tp;
#else
    shcfrt_type *dr_tp;
    shcfrt_sym *sym;
#endif

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_INITDRLS_START);
    }

    sym = 0;
    cont_flag = 0;
    err = 0;

    do {
        g_decl_syntax_err = 0;
        if (cont_flag != 0) {
            next_parser_tok();
            if (g_cur_tok->eof_flag != 0) {
                emit_diag_with_len_str(g_cur_tok->file_no, g_cur_tok->line_no,
                                       SHCFRT_MSG_ILLEGAL_TOKEN,
                                       g_cur_tok->text, g_cur_tok->len);
                err = SHCFRT_ERR_FAILED;
            }
        }
        if (err == 0) {
            nm.name_ptr = 0;
            dr_tp = dr(base_tp, &nm);
            if (g_cur_tok->eof_flag != 0) {
                err = SHCFRT_ERR_FAILED;
            } else if (nm.name_ptr != 0) {
                if (kr_args != 0) {
                    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                        dump_type_block(base_tp, 0x7d0);
                    }
                    if (TB_IS_ARRAY(dr_tp->tbtype)) {
                        if (*flag_p == 1) {
                            dr_tp = alloc_type_node(TB_POINTER,
                                                    dr_tp->link.next_type);
                        } else {
                            dr_tp = replace_type_node(TB_POINTER, dr_tp);
                        }
                    } else if (TB_BASE(dr_tp->tbtype) == TB_FUNCTION) {
                        dr_tp = alloc_type_node(TB_POINTER, dr_tp);
                    }
                    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
                        dump_type_block(dr_tp, 0x9c4);
                    }
                    cat_sarg(kr_args, dr_tp, *scls_p, &nm);
                } else {
                    if (sm_dclfun(dr_tp) != 0) {
                        emit_diag_by_file_id(nm.file_no, nm.line_no,
                                             SHCFRT_MSG_NO_PARAM_TYPE, 0);
                    }
                    if ((*scls_p & SHCFRT_CLASS_BIT_TYPEDEF) != 0) {
                        sym = cat_tpdef(dr_tp, &nm);
                    } else if (TB_BASE(dr_tp->tbtype) == TB_FUNCTION) {
                        sym = cat_prot(dr_tp, *scls_p, &nm);
                    } else {
                        sym = cat_sym(dr_tp, *scls_p, &nm);
                    }
                }
            } else {
                sym = 0;
            }
        }
        if (err == 0) {
            if (g_cur_tok->assign_op == SHCFRT_ASSIGN) {
                if (kr_args != 0) {
                    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                         SHCFRT_MSG_PARAM_INITIALIZER, 0);
                    err = (signed char)skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                } else if (sm_init(sym, *scls_p) != 0) {
                    err = (signed char)skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                } else {
                    next_parser_tok();
                    if (g_cur_tok->delim_kind != SHCFRT_LBRACE &&
                        (g_cur_tok->expr_flags & SHCFRT_EXPR_START) == 0) {
                        emit_diag_with_len_str(g_cur_tok->file_no,
                                               g_cur_tok->line_no,
                                               SHCFRT_MSG_ILLEGAL_TOKEN,
                                               g_cur_tok->text, g_cur_tok->len);
                        err = (signed char)skp_tk(0, SHCFRT_DELIM_SEMICOLON);
                    } else {
                        set_defn(sym);
                        err = (signed char)init2(sym);
                    }
                }
            }
        }
        if (err == 0 && kr_args == 0 && sym != 0) {
            sm_cmplt(sym);
            emit_dbg_sym_record(sym);
        }
        cont_flag = 1;
        if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
            dump_symbol_entry(sym, "initdrls()");
        }
    } while (err == 0 && g_cur_tok->delim_kind == SHCFRT_COMMA);

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_INITDRLS_END);
    }
}
