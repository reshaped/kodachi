// #pragma dispatch, #pragma interrupt list and (sp=, tn=) option parsers,
// #pragma asm..#pragma endasm raw .asl block capture, section-list lookup, and
// #line source-location remapping.
#include "shcfrt_io.h"
#include "shcfrt_pragma.h"
#include "shcfrt_sema.h"

#define PUNCT_AMPERSAND 0x0c
#define TRAP_NUMBER_MAX 0xffU

#define MSG_BAD_INTERRUPT_TARGET 2700
#define MSG_DUPLICATE_INTERRUPT 2701
#define MSG_DUPLICATE_INTERRUPT_OPT 2702
#define MSG_BAD_INTERRUPT_SP_TYPE 2705
#define MSG_BAD_INTERRUPT_SP_SYM 2706
#define MSG_INTERRUPT_TN_RANGE 2707
#define MSG_ASM_IN_OBJECT_MODE 2708
#define MSG_SECTION_IN_FUNCTION 2709
#define MSG_INLASM_IN_OBJECT_MODE 2808

#if SHC_RELEASE >= 5101
#define LINE_NAME_LIMIT 0xfb
#else
#define LINE_NAME_LIMIT 0x80
#endif
#define LINE_NUMBER_LIMIT 0x7fff

void SHC_CDECL parse_pragma_directive(void)
{
    int declared_size SHCFRT_NATIVE_INIT(0);
    shcfrt_token kw_tok;
    shcfrt_token arg_tok;
    shcfrt_asm_block *node;

    g_line_ptr = scan_token(g_line_ptr, &kw_tok, 1, 1);
    while (kw_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &kw_tok, 1, 1);
    }
    if (kw_tok.dir_code == PRAGMA_INTERRUPT) {
        parse_pragma_interrupt_list();
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_ASM) {
        g_line_ptr = scan_token(g_line_ptr, &arg_tok, 0, 1);
        while (arg_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &arg_tok, 0, 1);
        }
        if (arg_tok.delim_kind == SHCFRT_LPAREN) {
            if (parse_inlasm_size_arg(&declared_size) != 0) {
                // arg_tok still holds '(', so the newline check below fires
                // a second 2001 diagnostic and skips raw-assembly capture.
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_SYNTAX, 0);
            } else {
                g_line_ptr = scan_token(g_line_ptr, &arg_tok, 0, 1);
                while (arg_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &arg_tok, 0, 1);
                }
            }
        } else {
            declared_size = 0;
        }
        if (arg_tok.tok_class != SHCFRT_NEWLINE) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            g_line_read_status = flush_listing_and_read_line();
            return;
        }
        if (g_cmn_info->code_mode == SHCFRT_OBJECT_CODE) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_ASM_IN_OBJECT_MODE, 0);
        } else {
            node = (shcfrt_asm_block *)stock_malloc(sizeof(shcfrt_asm_block));
            if (node == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            if (g_asmb_head != 0 && g_asmb_tail != 0) {
                g_asmb_tail->next = node;
                g_asmb_tail = node;
            } else {
                g_asmb_tail = node;
                g_asmb_head = node;
            }
            node->next = 0;
            node->file_no = (short)g_tok_file_id;
            node->line_no = (unsigned short)g_tok_line_no;
            node->list_no = (short)g_tok_list_no;
            buf_flush(g_asm_out_buf);
            node->file_off = (int)stock_ftell(g_asm_out_buf->fp);
            node->declared_size = declared_size;
            g_asmb_active = 1;
        }
        g_asmb_size_pos = 0;
        g_asmb_body_len = 0;
        g_line_read_status = flush_listing_and_read_line();
        capture_pragma_block_body();
    } else if (kw_tok.dir_code == PRAGMA_ENDASM) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, SHCFRT_MSG_SYNTAX,
                             0);
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_SECTION) {
        if (g_block_level == 0) {
            handle_pragma_section();
        } else {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_SECTION_IN_FUNCTION, 0);
        }
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_INLINE) {
        if (g_cmn_info->nestinline != 0) {
            parse_pragma_inline_list();
        }
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_INLINE_ASM) {
        if (g_cmn_info->code_mode == SHCFRT_OBJECT_CODE) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_INLASM_IN_OBJECT_MODE, 0);
        } else {
            parse_pragma_inlasm_list();
        }
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_GBR_BASE) {
        parse_pragma_gbr_list(0);
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_GBR_BASE1) {
        parse_pragma_gbr_list(1);
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_NOREGSAVE) {
        parse_pragma_attr_list(SHCFRT_ATTR_NOREGSAVE);
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_NOREGALLOC) {
        parse_pragma_attr_list(SHCFRT_ATTR_NOREGALLOC);
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_REGSAVE) {
        parse_pragma_attr_list(SHCFRT_ATTR_REGSAVE);
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_ABS16) {
        parse_pragma_abs16_list();
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_GLOBAL_REGISTER) {
        parse_pragma_global_register();
        g_line_read_status = flush_listing_and_read_line();
    } else if (kw_tok.dir_code == PRAGMA_ALIGNDATA8) {
        // R10 and R03+ accept aligndata8 on any CPU; R26 through R01 ignore it
        // unless targeting SH-4. R01 gates aligndata32 to SH-4 as well.
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5103
        parse_pragma_align8_list();
#else
        if (g_cmn_info->cpu == SHCFRT_CPU_SH4) {
            parse_pragma_align8_list();
        }
#endif
        g_line_read_status = flush_listing_and_read_line();
#if SHC_RELEASE >= 5101
    } else if (kw_tok.dir_code == PRAGMA_ALIGNDATA32) {
#if SHC_RELEASE == 5101
        if (g_cmn_info->cpu == SHCFRT_CPU_SH4) {
            parse_pragma_align32_list();
        }
#else
        parse_pragma_align32_list();
#endif
        g_line_read_status = flush_listing_and_read_line();
#endif
    } else {
        g_line_read_status = flush_listing_and_read_line();
    }
}

void SHC_CDECL parse_pragma_interrupt_list(void)
{
    shcfrt_token ident_tok;
    shcfrt_token punct_tok;
    char err_name[SHCFRT_IDENT_MAX + 1];
    shcfrt_sym *sym;
    shcfrt_pragma_interrupt *node;
    shcfrt_pragma_interrupt *p;
    short err_flag;

    err_flag = 0;
    g_line_ptr = scan_token(g_line_ptr, &punct_tok, 0, 0);
    while (punct_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &punct_tok, 0, 0);
    }
    if (punct_tok.delim_kind == SHCFRT_LPAREN) {
        g_line_ptr = scan_token(g_line_ptr, &ident_tok, 0, 0);
        while (ident_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &ident_tok, 0, 0);
        }
        while ((ident_tok.kind == SHCFRT_NAME ||
                ident_tok.kind == SHCFRT_MACRO_NAME) &&
               err_flag == 0) {
            sym = (shcfrt_sym *)lookup_sym(ident_tok.hash, SHCFRT_FIND_GLOBAL,
                                           ident_tok.text, ident_tok.len, 1);
            if (find_pragma_intr_sym(ident_tok.text, ident_tok.len) != 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_DUPLICATE_INTERRUPT, 0);
                err_flag = 1;
            } else if (find_pragma_inline_sym(ident_tok.text, ident_tok.len) !=
                           0 ||
                       find_pragma_inlasm_sym(ident_tok.text, ident_tok.len) !=
                           0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_PRAGMA_ATTR_CONFLICT, 0);
                err_flag = 1;
            } else if ((sym != 0 &&
                        sym->vtnamec != SHCFRT_NAME_UNDEFINED_FUNCTION &&
                        (sym->vtnamec != SHCFRT_NAME_OBJECT ||
                         sym->vrmode != VRMODE_EXTERN)) ||
                       is_reserved_keyword(ident_tok.text, ident_tok.len) !=
                           0) {
                stock_strncpy(err_name, ident_tok.text,
                              (unsigned int)ident_tok.len);
                err_name[ident_tok.len] = '\0';
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_INTERRUPT_TARGET, err_name);
                err_flag = 1;
            } else {
                node = (shcfrt_pragma_interrupt *)stock_malloc(
                    sizeof(shcfrt_pragma_interrupt));
                if (node == 0) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHC_MSG_MEMORY_OVERFLOW, 0);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                zero_dwords(node, (int)(sizeof(shcfrt_pragma_interrupt) / 4));
                node->name =
                    (char *)stock_malloc((unsigned int)(ident_tok.len + 1));
                if (node->name == 0) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHC_MSG_MEMORY_OVERFLOW, 0);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                node->name_len = (short)ident_tok.len;
                stock_strncpy(node->name, ident_tok.text,
                              (unsigned int)node->name_len);
                node->name[node->name_len] = '\0';
                g_line_ptr = scan_token(g_line_ptr, &punct_tok, 0, 0);
                while (punct_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &punct_tok, 0, 0);
                }
                if (punct_tok.delim_kind == SHCFRT_LPAREN) {
                    err_flag = parse_interrupt_opts(node);
                    if (err_flag != 0) {
                        stock_free(node->name);
                        stock_free(node);
                    } else {
                        g_line_ptr = scan_token(g_line_ptr, &punct_tok, 0, 0);
                        while (punct_tok.tok_class == SHCFRT_SPACE) {
                            g_line_ptr =
                                scan_token(g_line_ptr, &punct_tok, 0, 0);
                        }
                    }
                }
                if (err_flag == 0) {
                    // ')' is treated identically to ',' so additional names
                    // before end-of-line are appended as well.
                    if (punct_tok.delim_kind == SHCFRT_RPAREN ||
                        punct_tok.delim_kind == SHCFRT_COMMA) {
                        if (g_intr_func_type == 0) {
                            g_intr_func_type = alloc_type_node(
                                TB_FUNCTION, alc_bty(SHCFRT_TYPE_BIT_VOID));
                            g_intr_func_type->info_08.fn.tbargno = 1;
                            g_intr_func_type->info_08.fn.tbpargno = 1;
                            g_intr_func_type->info_0c.proto_args = mk_prtls(
                                0, alc_bty(SHCFRT_TYPE_BIT_VOID), 0, 0);
                            g_intr_func_type->info_08.fn.tbfunflg =
                                FN_PROTOTYPE;
                        }
                        g_line_ptr = scan_token(g_line_ptr, &ident_tok, 0, 0);
                        while (ident_tok.tok_class == SHCFRT_SPACE) {
                            g_line_ptr =
                                scan_token(g_line_ptr, &ident_tok, 0, 0);
                        }
                        if (g_pragma_intr_list == 0) {
                            g_pragma_intr_list = node;
                        } else {
                            for (p = g_pragma_intr_list; p->next != 0;
                                 p = p->next) {
                            }
                            p->next = node;
                        }
                    } else {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
                        stock_free(node->name);
                        stock_free(node);
                        err_flag = 1;
                    }
                }
            }
        }
        if (err_flag == 0 && ident_tok.tok_class != SHCFRT_NEWLINE) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
    }
}

short SHC_CDECL parse_interrupt_opt_kw(shcfrt_token *tok)
{
    short code;

    code = 0;
    if ((tok->kind == SHCFRT_NAME || tok->kind == SHCFRT_MACRO_NAME) &&
        tok->len == 2) {
        if (stock_strncmp(tok->text, g_sp_kw_str, 2U) == 0) {
            code = SHCFRT_INTR_HAS_SP;
        } else if (stock_strncmp(tok->text, g_tn_kw_str, 2U) == 0) {
            code = SHCFRT_INTR_HAS_TN;
        }
    }
    return code;
}

short SHC_CDECL parse_interrupt_opts(shcfrt_pragma_interrupt *node)
{
    shcfrt_token val_tok;
    shcfrt_token kw_tok;
    shcfrt_token line_tok;
#if SHC_RELEASE >= 5031
    char exp_buf[SHCFRT_LINE_SIZE];
#else
    char *exp_buf;
#endif
    char *dst;
    char *scan_p;
    shcfrt_sym *sym;
    unsigned char mode;
    short err_flag;
    short opt_flags;

#if SHC_RELEASE < 5031
    exp_buf = (char *)stock_malloc(SHCFRT_LINE_SIZE);
    if (exp_buf == 0) {
        emit_diag_by_file_id((int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
#endif

    err_flag = 0;
    dst = exp_buf;
    g_line_ptr = scan_token(g_line_ptr, &kw_tok, 1, 1);
    while (kw_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &kw_tok, 1, 1);
    }
    opt_flags = parse_interrupt_opt_kw(&kw_tok);
    if (opt_flags != 0) {
        while (opt_flags != 0) {
            if (err_flag != 0) {
                break;
            }
            g_line_ptr = scan_token(g_line_ptr, &line_tok, 0, 1);
            while (line_tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &line_tok, 0, 1);
            }
            if (line_tok.assign_op == 1) {
                g_line_ptr = scan_token(g_line_ptr, &line_tok, 0, 1);
                while (line_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &line_tok, 0, 1);
                }
                while (line_tok.tok_class != SHCFRT_NEWLINE &&
                       line_tok.tok_class != SHCFRT_COMMENT_EOF &&
                       line_tok.delim_kind != SHCFRT_RPAREN &&
                       line_tok.delim_kind != SHCFRT_COMMA) {
                    if (line_tok.kind == SHCFRT_MACRO_NAME) {
                        copy_dwords(&line_tok, g_macro_tok, SHCFRT_TOKEN_WORDS);
                        while (expand_macro_token(1) == 0) {
                            stock_strncpy(dst, g_macro_tok->text,
                                          (unsigned int)g_macro_tok->len);
                            dst += g_macro_tok->len;
                            *dst++ = ' ';
                        }
                    } else if (line_tok.tok_class == SHCFRT_SPACE) {
                        *dst++ = ' ';
                    } else {
                        stock_strncpy(dst, line_tok.text,
                                      (unsigned int)line_tok.len);
                        dst += line_tok.len;
                    }
                    g_line_ptr = scan_token(g_line_ptr, &line_tok, 0, 1);
                }
                if (line_tok.delim_kind == SHCFRT_COMMA ||
                    line_tok.delim_kind == SHCFRT_RPAREN) {
                    *dst++ = '\n';
                    scan_p = scan_token(exp_buf, &val_tok, 0, 1);
                    while (val_tok.tok_class == SHCFRT_SPACE) {
                        scan_p = scan_token(scan_p, &val_tok, 0, 1);
                    }
                    if (opt_flags == SHCFRT_INTR_HAS_TN &&
                        (node->flags & SHCFRT_INTR_HAS_TN) == 0) {
                        if (val_tok.lit_kind == SHCFRT_INTEGER) {
                            node->tn_val = val_tok.int_val;
                            scan_p = scan_token(scan_p, &val_tok, 0, 1);
                            while (val_tok.tok_class == SHCFRT_SPACE) {
                                scan_p = scan_token(scan_p, &val_tok, 0, 1);
                            }
                            if ((unsigned int)node->tn_val > TRAP_NUMBER_MAX) {
                                emit_diag_by_file_id(g_tok_file_id,
                                                     g_tok_line_no,
                                                     MSG_INTERRUPT_TN_RANGE, 0);
                                err_flag = 1;
                            } else if (val_tok.tok_class != SHCFRT_NEWLINE) {
                                emit_diag_by_file_id(
                                    g_tok_file_id, g_tok_line_no,
                                    SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
                                err_flag = 1;
                            } else {
                                node->flags |= (unsigned char)opt_flags;
                            }
                        } else {
                            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                                 SHCFRT_MSG_INTERRUPT_SYNTAX,
                                                 0);
                            err_flag = 1;
                        }
                    } else if (opt_flags == SHCFRT_INTR_HAS_SP &&
                               (node->flags & SHCFRT_INTR_HAS_SP) == 0) {
                        if (val_tok.lit_kind == SHCFRT_INTEGER) {
                            node->sp.int_val = val_tok.int_val;
                            scan_p = scan_token(scan_p, &val_tok, 0, 1);
                            while (val_tok.tok_class == SHCFRT_SPACE) {
                                scan_p = scan_token(scan_p, &val_tok, 0, 1);
                            }
                            if (val_tok.tok_class != SHCFRT_NEWLINE) {
                                emit_diag_by_file_id(
                                    g_tok_file_id, g_tok_line_no,
                                    SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
                                err_flag = 1;
                            } else {
                                node->flags |= (unsigned char)opt_flags;
                            }
                        } else if (val_tok.kind == SHCFRT_NAME ||
                                   val_tok.punct_op == PUNCT_AMPERSAND) {
                            opt_flags |= SHCFRT_INTR_SP_SYMBOL;
                            if (val_tok.punct_op == PUNCT_AMPERSAND) {
                                scan_p = scan_token(scan_p, &val_tok, 0, 1);
                                while (val_tok.tok_class == SHCFRT_SPACE) {
                                    scan_p = scan_token(scan_p, &val_tok, 0, 1);
                                }
                                opt_flags |= SHCFRT_INTR_SP_ADDRESS;
                            }
                            if (val_tok.kind == SHCFRT_NAME) {
                                sym = (shcfrt_sym *)lookup_sym(
                                    val_tok.hash, SHCFRT_FIND_GLOBAL,
                                    val_tok.text, val_tok.len, 1);
                                if (sym != 0 &&
                                    sym->vtnamec == SHCFRT_NAME_OBJECT) {
                                    mode = sym->vttypep->tbtype;
                                    if ((opt_flags & SHCFRT_INTR_SP_ADDRESS) !=
                                        0) {
                                        if (TB_BASE(mode) == TB_VOID ||
                                            TB_BASE(mode) == TB_FUNCTION) {
                                            emit_diag_by_file_id(
                                                g_tok_file_id, g_tok_line_no,
                                                MSG_BAD_INTERRUPT_SP_TYPE, 0);
                                            err_flag = 1;
                                        } else {
                                            node->flags |=
                                                (unsigned char)opt_flags;
                                            node->sp.sym_id = sym->vrsymtno;
                                        }
                                    } else {
                                        if (TB_BASE(mode) != TB_POINTER &&
                                            !TB_IS_ARRAY(mode)) {
                                            emit_diag_by_file_id(
                                                g_tok_file_id, g_tok_line_no,
                                                MSG_BAD_INTERRUPT_SP_TYPE, 0);
                                            err_flag = 1;
                                        } else {
                                            if (TB_IS_ARRAY(mode)) {
                                                opt_flags |=
                                                    SHCFRT_INTR_SP_ADDRESS;
                                            }
                                            node->flags |=
                                                (unsigned char)opt_flags;
                                            node->sp.sym_id = sym->vrsymtno;
                                        }
                                    }
                                    if (err_flag == 0) {
                                        scan_p =
                                            scan_token(scan_p, &val_tok, 0, 1);
                                        while (val_tok.tok_class ==
                                               SHCFRT_SPACE) {
                                            scan_p = scan_token(scan_p,
                                                                &val_tok, 0, 1);
                                        }
                                        if (val_tok.tok_class !=
                                            SHCFRT_NEWLINE) {
                                            emit_diag_by_file_id(
                                                g_tok_file_id, g_tok_line_no,
                                                SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
                                            err_flag = 1;
                                        }
                                    }
                                } else {
                                    emit_diag_by_file_id(
                                        g_tok_file_id, g_tok_line_no,
                                        MSG_BAD_INTERRUPT_SP_SYM, 0);
                                    err_flag = 1;
                                }
                            } else {
                                emit_diag_by_file_id(
                                    g_tok_file_id, g_tok_line_no,
                                    SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
                                err_flag = 1;
                            }
                        } else {
                            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                                 SHCFRT_MSG_INTERRUPT_SYNTAX,
                                                 0);
                            err_flag = 1;
                        }
                    } else {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             MSG_DUPLICATE_INTERRUPT_OPT, 0);
                        err_flag = 1;
                    }
                } else {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
                    err_flag = 1;
                }
                opt_flags = 0;
                if (err_flag == 0 && line_tok.delim_kind == SHCFRT_COMMA) {
                    dst = exp_buf;
                    g_line_ptr = scan_token(g_line_ptr, &kw_tok, 0, 1);
                    while (kw_tok.tok_class == SHCFRT_SPACE) {
                        g_line_ptr = scan_token(g_line_ptr, &kw_tok, 0, 1);
                    }
                    opt_flags = parse_interrupt_opt_kw(&kw_tok);
                    if (opt_flags == 0) {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
                        err_flag = 1;
                    }
                }
            } else {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
                err_flag = 1;
            }
        }
        if (err_flag == 0 && line_tok.delim_kind != SHCFRT_RPAREN) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
            err_flag = 1;
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_INTERRUPT_SYNTAX, 0);
        err_flag = 1;
    }
#if SHC_RELEASE < 5031
    stock_free(exp_buf);
#endif
    return err_flag;
}

// Each arm orders tok's three slots as its originals' frames do. VC4.1's
// builds of R31 and later keep the keyword first: with the directive first,
// R03's has 1386 bytes for 1383. The other builds keep the directive first:
// with the keyword first, R10's has 1446 bytes for 1449 and 109 of VC6's 1290
// differ.
#if SHC_RELEASE >= 5031 && !SHC_VC6
#define ASM_KEYWORD 0
#define ASM_DIRECTIVE 1
#else
#define ASM_DIRECTIVE 0
#define ASM_KEYWORD 1
#endif
#define ASM_END 2

void SHC_CDECL capture_pragma_block_body(void)
{
    shcfrt_token tok[3];
#if SHC_RELEASE >= 5031
    char line_copy[SHCFRT_LINE_SIZE];
#else
    char *line_copy;
#endif
    int done;
    char nl_ch;
    char *p;
    char *after_hash;
    int prefix_len SHCFRT_NATIVE_INIT(0);
    shcfrt_asm_block *cur;

#if SHC_RELEASE < 5031
    line_copy = (char *)stock_malloc(SHCFRT_LINE_SIZE);
    if (line_copy == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
#endif

    nl_ch = '\n';
    done = 0;
    // done starts at 0, so either loop runs its body first. VC6 builds the
    // originals of R04 and later only from the do-while: from the while loop
    // it has 1296 bytes for 1290. VC4.1 builds its originals only from the
    // while loop: from the do-while, R03's has 1390 bytes for 1383.
#if SHC_VC6
    do {
#else
    while (done == 0) {
#endif
        p = g_line_ptr;
        after_hash = p;
        if (g_line_read_status == SHCFRT_LINE_DIRECTIVE) {
            p = scan_token(p, &tok[ASM_DIRECTIVE], 1, 1);
            while (tok[ASM_DIRECTIVE].tok_class == SHCFRT_SPACE) {
                p = scan_token(p, &tok[ASM_DIRECTIVE], 1, 1);
            }
            if (tok[ASM_DIRECTIVE].dir_code == SHCFRT_DIR_PRAGMA) {
                p = scan_token(p, &tok[ASM_KEYWORD], 1, 1);
                while (tok[ASM_KEYWORD].tok_class == SHCFRT_SPACE) {
                    p = scan_token(p, &tok[ASM_KEYWORD], 1, 1);
                }
                if (tok[ASM_KEYWORD].dir_code == PRAGMA_ENDASM) {
                    // Preserve any assembly text preceding '#' on the #pragma
                    // endasm line as a trailing line of the block.
                    if (after_hash != g_input_line_buf + 1) {
                        prefix_len = (int)(after_hash - g_input_line_buf) - 1;
                        stock_strncpy(line_copy, g_input_line_buf,
                                      (unsigned int)prefix_len);
                    }
                    p = scan_token(p, &tok[ASM_END], 0, 1);
                    while (tok[ASM_END].tok_class == SHCFRT_SPACE) {
                        p = scan_token(p, &tok[ASM_END], 0, 1);
                    }
                    if (tok[ASM_END].tok_class == SHCFRT_NEWLINE) {
                        done = 1;
                        if (g_asmb_active == 1 &&
                            after_hash != g_input_line_buf + 1) {
                            if (g_asmb_size_pos == 0) {
                                buf_write(g_asm_out_buf, &g_asmb_tail->file_no,
                                          2);
                                buf_write(g_asm_out_buf, &g_asmb_tail->line_no,
                                          2);
                                buf_write(g_asm_out_buf, &g_asmb_tail->list_no,
                                          2);
                                buf_flush(g_asm_out_buf);
                                g_asmb_size_pos =
                                    (int)stock_ftell(g_asm_out_buf->fp);
                                buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
                            }
                            buf_write(g_asm_out_buf, line_copy, prefix_len);
                            buf_write(g_asm_out_buf, &nl_ch, 1);
                            g_asmb_body_len += prefix_len + 1;
                        }
                        g_asmb_active = 0;
                    } else {
                        emit_diag_by_file_id(g_cur_file_ctx->file_rec->tag,
                                             g_cur_file_ctx->line_no,
                                             SHCFRT_MSG_SYNTAX, 0);
                    }
                } else if (tok[ASM_KEYWORD].dir_code == PRAGMA_ASM) {
                    emit_diag_by_file_id(g_cur_file_ctx->file_rec->tag,
                                         g_cur_file_ctx->line_no,
                                         SHCFRT_MSG_SYNTAX, 0);
                }
            }
        }
        if (g_line_read_status != SHCFRT_LINE_EOF) {
            if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
                emit_source_listing_line(
                    g_cur_line_buf, (int)strlen(g_cur_line_buf),
                    g_cur_file_ctx->line_no,
                    (g_cond_skip_state == 1) ? SHCFRT_MARK_SKIPPED : 0,
                    g_cur_file_ctx->list_no);
            }
            if (g_asmb_active == 1) {
                if (g_asmb_size_pos == 0) {
                    buf_write(g_asm_out_buf, &g_asmb_tail->file_no, 2);
                    buf_write(g_asm_out_buf, &g_asmb_tail->line_no, 2);
                    buf_write(g_asm_out_buf, &g_asmb_tail->list_no, 2);
                    buf_flush(g_asm_out_buf);
                    g_asmb_size_pos = (int)stock_ftell(g_asm_out_buf->fp);
                    buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
                }
                buf_write(g_asm_out_buf, g_input_line_buf,
                          (int)strlen(g_input_line_buf));
                g_asmb_body_len += (int)strlen(g_input_line_buf);
            }
            if (done == 1) {
                if (g_asmb_size_pos != 0) {
                    buf_flush(g_asm_out_buf);
                    stock_fseek(g_asm_out_buf->fp, g_asmb_size_pos,
                                SHCFRT_SEEK_SET);
                    buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
                    buf_flush(g_asm_out_buf);
                    stock_fseek(g_asm_out_buf->fp, 0, SHCFRT_SEEK_END);
                } else if (g_asmb_head != 0) {
                    // An empty #pragma asm..#pragma endasm block writes no .asl
                    // record and drops its queued descriptor.
                    g_asmb_count--;
                    if (g_asmb_head != g_asmb_tail) {
                        cur = g_asmb_head;
                        while (cur != 0 && cur->next != g_asmb_tail) {
                            cur = cur->next;
                        }
                        g_asmb_tail = cur;
                        stock_free(cur->next);
                        cur->next = 0;
                    } else {
                        stock_free(g_asmb_tail);
                        g_asmb_tail = 0;
                        g_asmb_head = 0;
                    }
                }
            }
        }
        g_line_read_status = refill_input_line();
        if (g_line_read_status == SHCFRT_LINE_EOF) {
            if (done == 0) {
                emit_diag_by_file_id(g_cur_file_ctx->file_rec->tag,
                                     g_cur_file_ctx->line_no, SHCFRT_MSG_SYNTAX,
                                     0);
                if (g_asmb_size_pos != 0) {
                    buf_flush(g_asm_out_buf);
                    stock_fseek(g_asm_out_buf->fp, g_asmb_size_pos,
                                SHCFRT_SEEK_SET);
                    buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
                    buf_flush(g_asm_out_buf);
                    stock_fseek(g_asm_out_buf->fp, 0, SHCFRT_SEEK_END);
                }
                cur = g_asmb_head;
                while (cur != 0) {
                    g_asmb_head = cur->next;
                    stock_free(cur);
                    cur = g_asmb_head;
                }
                g_asmb_tail = 0;
                g_asmb_head = 0;
                g_asmb_size_pos = 0;
                g_asmb_body_len = 0;
                g_asmb_active = 0;
                g_asmb_count = 0;
            }
            break;
        }
#if SHC_VC6
    } while (done == 0);
#else
    }
#endif
#if SHC_RELEASE < 5031
    stock_free(line_copy);
#endif
}

#undef ASM_END
#undef ASM_KEYWORD
#undef ASM_DIRECTIVE

short SHC_CDECL find_section_name_id(char *name, short len)
{
    shc_cmn_section *cur;
    short found_id;
    int cmp;

    found_id = 0;
    for (cur = g_cmn_info->section_list; cur != 0; cur = cur->next) {
        if (cur->name_len == len) {
            cmp = stock_strncmp(cur->name, name, (unsigned int)cur->name_len);
        } else {
            cmp = 1;
        }
        if (cmp == 0) {
            found_id = cur->kind;
            break;
        }
    }
    return found_id;
}

void SHC_CDECL parse_line_directive(void)
{
    shcfrt_token str_tok;
    shcfrt_token num_tok;
    shcfrt_token eol_tok;
    shc_cmn_file_tag *file_node;
    int new_line;
    shcfrt_line_node *lp;
    char *src;
#if SHC_RELEASE >= 5031
    char *dst;
    int fname_len;
#else
    int fname_len;
    char *dst;
#endif

    file_node = g_cur_file_ctx->file_rec;
    new_line = g_cur_file_ctx->line_no;
    g_line_ptr = scan_token(g_line_ptr, &num_tok, 0, 1);
    while (num_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &num_tok, 0, 1);
    }
    if (num_tok.lit_kind == SHCFRT_INTEGER && num_tok.text[0] != '0' &&
        num_tok.int_val > 0 && num_tok.int_val <= LINE_NUMBER_LIMIT) {
        g_line_ptr = scan_token(g_line_ptr, &str_tok, 0, 1);
        while (str_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &str_tok, 0, 1);
        }
        if (str_tok.tok_class == SHCFRT_NEWLINE) {
            new_line = num_tok.int_val - 1;
            lp = g_line_map_cur;
            while (lp != 0) {
                lp->line_no = (unsigned short)new_line;
                lp = lp->next;
            }
        } else if (str_tok.text[0] == '"') {
            src = str_tok.text;
            str_tok.text = (char *)stock_malloc(LINE_NAME_LIMIT + 4U);
            dst = str_tok.text;
            if (str_tok.text != 0) {
                src++;
                fname_len = 0;
                while (*src != '"') {
                    if (*src == '\n') {
                        break;
                    }
                    if (fname_len < LINE_NAME_LIMIT) {
                        *dst++ = *src;
                    }
                    src++;
                    fname_len++;
                }
                fname_len++;
                *dst = '\0';
                str_tok.len = fname_len;
                // An unclosed filename reports 2017 and still updates the
                // active line and file tag once end-of-line follows.
                if (*src != '"') {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_UNCLOSED_FILE_NAME, 0);
                }
            } else {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            if (str_tok.len > LINE_NAME_LIMIT + 1) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_FILE_NAME_TRUNCATED, 0);
                str_tok.len = LINE_NAME_LIMIT + 1;
                str_tok.text[LINE_NAME_LIMIT] = '\0';
            }
            g_macro_origin_flag = 0;
            g_line_ptr = scan_token(g_line_ptr, &eol_tok, 0, 1);
            while (eol_tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &eol_tok, 0, 1);
            }
            if (eol_tok.tok_class == SHCFRT_NEWLINE) {
                new_line = num_tok.int_val - 1;
                lp = g_line_map_cur;
                while (lp != 0) {
                    lp->line_no = (unsigned short)new_line;
                    lp = lp->next;
                }
                file_node = intern_file_name(str_tok.text, str_tok.len);
            } else {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_SYNTAX, 0);
            }
            stock_free(str_tok.text);
        } else {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
        }
    } else if (num_tok.lit_kind == SHCFRT_INTEGER &&
               ((num_tok.text[0] != '0' &&
                 num_tok.int_val > LINE_NUMBER_LIMIT) ||
                num_tok.int_val == 0)) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_BAD_LINE_NUMBER, 0);
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, SHCFRT_MSG_SYNTAX,
                             0);
    }
    if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
        emit_source_listing_line(g_cur_line_buf, (int)strlen(g_cur_line_buf),
                                 g_cur_file_ctx->line_no, 0,
                                 g_cur_file_ctx->list_no);
    }
    g_cur_file_ctx->file_rec = file_node;
    g_cur_file_ctx->line_no = new_line;
    g_line_read_status = refill_input_line();
}
