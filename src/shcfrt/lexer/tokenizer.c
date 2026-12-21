// Top-level macro-expanding token stream, adjacent string-literal
// concatenation, raw buffer token scanner for directives and macro rescans, and
// #include header-name scanner.
#include "shcfrt/trace.h"
#include "shcfrt_crt.h"
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"
#include "shcfrt_macro.h"
#include "shcfrt_token.h"

#define MSG_BAD_CHAR_CLASS 4150

void SHC_CDECL get_next_token(void)
{
    char *p;
    int i;

#if !defined(_MSC_VER)
    // next_parser_tok has already rotated the previous g_cur_tok into
    // g_peek_tok, so any string literal still sitting in g_cur_tok is two
    // tokens old and safe to retire.
    if (g_cur_tok->lit_kind == SHCFRT_STRING && g_cur_tok->text != 0) {
        retire_string_token(g_cur_tok->text);
    }
#endif
    zero_dwords(g_cur_tok, SHCFRT_TOKEN_WORDS);
    if (g_eof_flag == 1) {
        g_cur_tok->eof_flag = -1;
        g_cur_tok->file_no = g_cur_file_ctx->file_rec->tag;
        g_cur_tok->line_no = get_src_line_num(g_input_line_buf);
        g_cur_tok->list_no = get_list_line_num(g_input_line_buf);
        return;
    }
    do {
        if (g_has_saved_tok == 1) {
            copy_dwords(&g_saved_tok, g_cur_tok, SHCFRT_TOKEN_WORDS);
            g_has_saved_tok = 0;
        } else {
            if (g_in_macro_expansion == 1 && expand_macro_token(0) == 0) {
                copy_dwords(g_macro_tok, g_cur_tok, SHCFRT_TOKEN_WORDS);
            } else {
                fetch_and_expand_token();
            }
            if ((g_cur_tok->eof_flag == 0 &&
                 g_cur_tok->lit_kind != SHCFRT_STRING) ||
                g_cur_tok->eof_flag == -1) {
                if (g_macro_origin_flag == 1) {
                    copy_dwords(g_cur_tok, &g_saved_tok, SHCFRT_TOKEN_WORDS);
                    g_has_saved_tok = 1;
                    g_macro_origin_flag = 0;
                    zero_dwords(g_cur_tok, SHCFRT_TOKEN_WORDS);
                    g_cur_tok->lit_kind = SHCFRT_STRING;
                    g_cur_tok->text = g_str_lit_buf;
                    g_cur_tok->len = (int)g_str_lit_len;
                    g_cur_tok->expr_flags |= SHCFRT_EXPR_START;
                    g_cur_tok->file_no = g_str_file_no;
                    g_cur_tok->line_no = g_str_line_no;
                    g_cur_tok->list_no = g_str_col_no;
                } else {
                    break;
                }
            }
        }
    } while (g_macro_origin_flag == 1);

    // From R03 on, Windows shrinks each finished string literal buffer to its
    // exact byte length; native builds keep the shcfrt_literal_buffer wrapper
    // intact for array-type lifetime tracking.
#if SHC_RELEASE >= 5103 && defined(_MSC_VER)
    if (g_cur_tok->lit_kind == SHCFRT_STRING) {
        p = (char *)stock_malloc((unsigned int)(g_cur_tok->len + 1));
        if (p == 0) {
            report_cmn_message(g_cur_file_ctx->file_rec->name,
                               g_cur_file_ctx->line_no, SHC_MSG_MEMORY_OVERFLOW,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        } else {
            c_memmove(p, g_cur_tok->text, (unsigned int)(g_cur_tok->len + 1));
            stock_free(g_cur_tok->text);
            g_cur_tok->text = p;
        }
    }
#endif
    if ((g_debug_flags & SHCFRT_DBG_TOKENS) != 0) {
        stock_printf(TRACE_TOKEN_PTR, g_cur_tok->text);
        stock_printf(TRACE_TOKEN_LENGTH, g_cur_tok->len);
        stock_printf(TRACE_SYMBOL_TABLE_PTR, g_cur_tok->sym.scanner);
        i = g_cur_tok->len;
        p = g_cur_tok->text;
        stock_printf(TRACE_CUT_TOKEN);
        while (i > 0) {
            stock_printf("%c", (int)*p);
            ++p;
            --i;
        }
        stock_printf("\n\n");
    }
}

void SHC_CDECL fetch_and_expand_token(void)
{
    char *p;
    int i;

    for (;;) {
        scan_next_raw_token();
        if (g_cur_tok->eof_flag != 0 || g_cur_tok->kind != SHCFRT_MACRO_NAME) {
            break;
        }
        if ((g_debug_flags & SHCFRT_DBG_TOKENS) != 0) {
            stock_printf(TRACE_TOKEN_PTR, g_cur_tok->text);
            stock_printf(TRACE_TOKEN_LENGTH, g_cur_tok->len);
            stock_printf(TRACE_SYMBOL_TABLE_PTR, g_cur_tok->sym.scanner);
            i = g_cur_tok->len;
            p = g_cur_tok->text;
            stock_printf(TRACE_CUT_TOKEN);
            while (i > 0) {
                stock_printf("%c", (int)*p);
                ++p;
                --i;
            }
            stock_printf("\n\n");
            stock_printf(TRACE_WD_VARC, (signed char)g_cur_tok->kind);
            stock_printf(TRACE_WD_CLSC, (int)g_cur_tok->storage_class);
            stock_printf(TRACE_WD_TYPC, (int)g_cur_tok->type_spec);
            stock_printf(TRACE_WD_CTRC_LINE, (signed char)g_cur_tok->stmt_kw);
            stock_printf(TRACE_WD_ARTC, (int)g_cur_tok->arith_op);
            stock_printf(TRACE_WD_CMPC, (int)g_cur_tok->rel_op);
            stock_printf(TRACE_WD_SFTC, (int)g_cur_tok->shift_op);
            stock_printf(TRACE_WD_LOGC_LINE, (signed char)g_cur_tok->logic_op);
            stock_printf(TRACE_WD_ASSC, (signed char)g_cur_tok->assign_op);
            stock_printf(TRACE_WD_OTHC, (signed char)g_cur_tok->punct_op);
            stock_printf(TRACE_WD_DELC, (signed char)g_cur_tok->delim_kind);
            stock_printf(TRACE_WD_STAC_LINE,
                         (signed char)g_cur_tok->expr_flags);
            stock_printf(TRACE_WD_EXPC, (signed char)g_cur_tok->unary_flags);
            stock_printf(TRACE_WD_CONC, (signed char)g_cur_tok->lit_kind);
            stock_printf(TRACE_WD_CODC, (signed char)g_cur_tok->const_type);
            stock_printf(TRACE_WD_TOKF_LINE, (signed char)g_cur_tok->flags_34);
            stock_printf(TRACE_WD_SIDC, (signed char)g_cur_tok->tok_class);
            stock_printf(TRACE_WD_PCDC, (signed char)g_cur_tok->op_sub);
            stock_printf(TRACE_WD_KEYC, (int)g_cur_tok->dir_code);
            stock_printf(TRACE_WD_MREC_LINE, (int)g_cur_tok->mrec);
            stock_printf(TRACE_FILE_NO, (int)g_cur_tok->file_no);
            stock_printf(TRACE_LINE_NO, (unsigned int)g_cur_tok->line_no);
            stock_printf(TRACE_LIST_NO, g_cur_tok->list_no);
        }
        copy_dwords(g_cur_tok, g_macro_tok, SHCFRT_TOKEN_WORDS);
        if (expand_macro_token(0) == 0) {
            copy_dwords(g_macro_tok, g_cur_tok, SHCFRT_TOKEN_WORDS);
            break;
        }
    }
}

void SHC_CDECL scan_next_raw_token(void)
{
    char *tok_start SHCFRT_NATIVE_INIT(0);
#if SHC_RELEASE < 5101
    int is_comment;
#endif

    g_scan_sub_mode = 0;
    g_lex_ptr = g_line_ptr;
    do {
        g_scan_tok = g_cur_tok;
        zero_dwords(g_scan_tok, SHCFRT_TOKEN_WORDS);
        g_rescan_flag = 0;
        if (skip_whitespace() == -1) {
            g_scan_tok->eof_flag = -1;
        } else {
#if SHC_RELEASE >= 5101
            if (*g_lex_ptr == '/' &&
                (g_lex_ptr[1] == '*' || g_lex_ptr[1] == '/')) {
                if (skip_comment_body() == -1) {
                    g_scan_tok->eof_flag = -1;
                } else {
                    g_rescan_flag = 1;
                }
            }
#else
            // R10 to R32 keep the '*' test's result in is_comment, and step
            // g_lex_ptr by that result. With the step and the call inside the
            // test, VC4.1 emits 473 bytes instead of 491.
            if (*g_lex_ptr == '/') {
                ++g_lex_ptr;
                refill_src_line();
                if (*g_lex_ptr == '*') {
                    is_comment = 1;
                    g_lex_ptr += is_comment;
                } else {
                    --g_lex_ptr;
                    is_comment = 0;
                }
                if (is_comment == 1) {
                    if (skip_comment_body() == -1) {
                        g_scan_tok->eof_flag = -1;
                    } else {
                        g_rescan_flag = 1;
                    }
                }
            }
#endif
            if (g_rescan_flag == 1) {
                continue;
            }
            if (g_scan_tok->eof_flag != -1) {
                tok_start = g_lex_ptr;
                refill_src_line();
                switch (g_cur_char_class) {
                case SHCFRT_CHAR_LETTER:
                    scan_ident();
                    resolve_ident_tok();
                    break;
                case SHCFRT_CHAR_DIGIT:
                    scan_number();
                    break;
                default:
                    if (*g_lex_ptr == '.') {
                        ++g_lex_ptr;
                        refill_src_line();
                        if (g_cur_char_class == SHCFRT_CHAR_DIGIT) {
                            --g_lex_ptr;
                            refill_src_line();
                            scan_number();
                        } else {
                            --g_lex_ptr;
                            refill_src_line();
                            scan_punctuator();
                        }
                    } else if (*g_lex_ptr == '"') {
                        scan_string_lit_tok();
                    } else if (*g_lex_ptr == '\'') {
                        scan_char_lit();
                    } else {
                        scan_punctuator();
                    }
                    break;
                }
            }
        }
    } while (g_rescan_flag == 1);

#if !defined(_MSC_VER)
    // When input ends before any token starts, Windows passes the uninitialized
    // tok_start slot; substitute g_lex_ptr on native builds.
    if (g_scan_tok->eof_flag == -1) {
        tok_start = g_lex_ptr;
    }
#endif
    if (g_scan_tok->eof_flag == 0 && g_scan_tok->lit_kind != SHCFRT_STRING &&
        g_scan_tok->kind != SHCFRT_NAME) {
        g_scan_tok->len = (int)(g_lex_ptr - tok_start);
        g_scan_tok->text = tok_start;
        if (g_scan_tok->kind == SHCFRT_MACRO_NAME) {
            g_scan_tok->raw_len = (int)(g_lex_ptr - tok_start);
        }
    }
    g_scan_tok->file_no = g_cur_file_ctx->file_rec->tag;
    g_scan_tok->line_no = get_src_line_num(tok_start);
    g_scan_tok->list_no = get_list_line_num(tok_start);
    g_line_ptr = g_lex_ptr;
}

char *SHC_CDECL scan_token(char *pos, shcfrt_token *tok, unsigned char mode,
                           unsigned char kw_suppress)
{
    char *p;
    int i;

    g_scan_macro_mode = (signed char)mode;
    g_kw_suppress_flag = kw_suppress;
    g_scan_sub_mode = SHCFRT_SCAN_SUBTOKEN;
    g_lex_ptr = pos;
    do {
        g_scan_tok = tok;
        zero_dwords(tok, SHCFRT_TOKEN_WORDS);
        g_rescan_flag = 0;
        refill_src_line();
        switch (g_cur_char_class) {
        case SHCFRT_CHAR_LETTER:
            scan_ident();
            resolve_ident_tok();
            break;
        case SHCFRT_CHAR_DIGIT:
            scan_number();
            break;
        case SHCFRT_CHAR_PUNCT:
            if (*g_lex_ptr == '.') {
                ++g_lex_ptr;
                refill_src_line();
                if (g_cur_char_class == SHCFRT_CHAR_DIGIT) {
                    --g_lex_ptr;
                    refill_src_line();
                    scan_number();
                } else {
                    --g_lex_ptr;
                    refill_src_line();
                    scan_punctuator();
                }
            } else if (*g_lex_ptr == '"') {
                scan_string_lit_tok();
            } else if (*g_lex_ptr == '\'') {
                scan_char_lit();
#if SHC_RELEASE >= 5101
            } else if (*g_lex_ptr == '/' &&
                       (g_lex_ptr[1] == '*' || g_lex_ptr[1] == '/')) {
#else
            } else if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                g_lex_ptr += 2;
#endif
                if (skip_comment_body() == -1) {
                    g_scan_tok->tok_class = SHCFRT_COMMENT_EOF;
                } else {
                    g_scan_tok->tok_class = SHCFRT_SPACE;
                }
            } else {
                scan_punctuator();
            }
            break;
        case SHCFRT_CHAR_SPACE:
            if (*g_lex_ptr == '\n') {
                g_scan_tok->tok_class = SHCFRT_NEWLINE;
            } else {
                skip_whitespace();
                g_scan_tok->tok_class = SHCFRT_SPACE;
            }
            break;
        default:
            report_cmn_message(g_cur_file_ctx->file_rec->name,
                               g_cur_file_ctx->line_no, MSG_BAD_CHAR_CLASS, 0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
    } while (g_rescan_flag == 1);

    if (g_scan_tok->eof_flag == 0 &&
        (g_scan_tok->text == 0 || g_scan_tok->kind == SHCFRT_MACRO_NAME)) {
        if (g_scan_tok->kind == SHCFRT_MACRO_NAME) {
            g_scan_tok->raw_len = (int)(g_lex_ptr - pos);
        } else {
            g_scan_tok->text = pos;
            g_scan_tok->len = (int)(g_lex_ptr - pos);
        }
    }
    g_scan_tok->file_no = g_cur_file_ctx->file_rec->tag;
    g_scan_tok->line_no = get_src_line_num(pos);
    g_scan_tok->list_no = get_list_line_num(pos);
    if ((g_debug_flags & SHCFRT_DBG_TOKENS) != 0) {
        stock_printf(TRACE_TOKEN_PTR, g_scan_tok->text);
        stock_printf(TRACE_TOKEN_LENGTH, g_scan_tok->len);
        stock_printf(TRACE_SYMBOL_TABLE_PTR, g_scan_tok->sym.scanner);
        i = g_scan_tok->len;
        p = g_scan_tok->text;
        stock_printf(TRACE_CUT_TOKEN);
        while (i > 0) {
            stock_printf("%c", (int)*p);
            ++p;
            --i;
        }
        stock_printf("\n\n");
        stock_printf(TRACE_TWDPTR_VARC, (signed char)g_scan_tok->kind);
        stock_printf(TRACE_TWDPTR_CLSC, (int)g_scan_tok->storage_class);
        stock_printf(TRACE_TWDPTR_TYPC, (int)g_scan_tok->type_spec);
        stock_printf(TRACE_TWDPTR_CTRC_LINE, (signed char)g_scan_tok->stmt_kw);
        stock_printf(TRACE_TWDPTR_ARTC, (int)g_scan_tok->arith_op);
        stock_printf(TRACE_TWDPTR_CMPC, (int)g_scan_tok->rel_op);
        stock_printf(TRACE_TWDPTR_SFTC, (int)g_scan_tok->shift_op);
        stock_printf(TRACE_TWDPTR_LOGC_LINE, (signed char)g_scan_tok->logic_op);
        stock_printf(TRACE_TWDPTR_ASSC, (signed char)g_scan_tok->assign_op);
        stock_printf(TRACE_TWDPTR_OTHC, (signed char)g_scan_tok->punct_op);
        stock_printf(TRACE_TWDPTR_DELC, (signed char)g_scan_tok->delim_kind);
        stock_printf(TRACE_TWDPTR_STAC_LINE,
                     (signed char)g_scan_tok->expr_flags);
        stock_printf(TRACE_TWDPTR_EXPC, (signed char)g_scan_tok->unary_flags);
        stock_printf(TRACE_TWDPTR_CONC, (signed char)g_scan_tok->lit_kind);
        stock_printf(TRACE_TWDPTR_CODC, (signed char)g_scan_tok->const_type);
        stock_printf(TRACE_TWDPTR_TOKF_LINE, (signed char)g_scan_tok->flags_34);
        stock_printf(TRACE_TWDPTR_SIDC, (signed char)g_scan_tok->tok_class);
        stock_printf(TRACE_TWDPTR_PCDC, (signed char)g_scan_tok->op_sub);
        stock_printf(TRACE_TWDPTR_KEYC, (int)g_scan_tok->dir_code);
        stock_printf(TRACE_TWDPTR_MREC_LINE, (int)g_scan_tok->mrec);
        stock_printf(TRACE_FILE_NO, (int)g_scan_tok->file_no);
        stock_printf(TRACE_LINE_NO, (unsigned int)g_scan_tok->line_no);
        stock_printf(TRACE_LIST_NO, g_scan_tok->list_no);
    }
    g_scan_sub_mode = 0;
    g_scan_macro_mode = 0;
    g_kw_suppress_flag = 0;
    return g_lex_ptr;
}

void SHC_CDECL scan_include_header_name(char *pos)
{
    char *open_pos;
    char *name_start;
#if SHC_RELEASE >= 5031
    char *invalid;
#endif
    char end_ch;
#if SHC_RELEASE >= 5101
    unsigned char saved_mode;
#endif

#if SHC_RELEASE >= 5031
    invalid = 0;
#endif
    g_lex_ptr = pos;
    do {
        g_rescan_flag = 0;
        refill_src_line();
        while (*g_lex_ptr == ' ' || *g_lex_ptr == '\t' || *g_lex_ptr == '\v' ||
               *g_lex_ptr == '\f') {
            ++g_lex_ptr;
            refill_src_line();
        }
        // Where a comment ends the input, each arm stores 0 in g_rescan_flag,
        // which the loop has already cleared. The originals make these stores.
        // Without them, VC4.1 emits 1 to 12 fewer bytes, and VC6 emits 416
        // instead of 419.
#if SHC_RELEASE >= 5101
        if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
            saved_mode = g_scan_sub_mode;
            g_scan_sub_mode = SHCFRT_SCAN_SUBTOKEN;
            if (skip_comment_body() == -1) {
                g_rescan_flag = 0;
            } else {
                g_rescan_flag = 1;
            }
            g_scan_sub_mode = saved_mode;
        } else if (*g_lex_ptr == '/' && g_lex_ptr[1] == '/') {
            saved_mode = g_scan_sub_mode;
            g_scan_sub_mode = SHCFRT_SCAN_SUBTOKEN;
            if (skip_comment_body() == -1) {
                g_rescan_flag = 0;
            }
            g_scan_sub_mode = saved_mode;
        }
#else
        if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
            g_lex_ptr += 2;
            skip_comment_body();
            if (g_eof_flag != 1) {
                g_rescan_flag = 1;
            } else {
                g_rescan_flag = 0;
            }
        }
#endif
    } while (g_rescan_flag == 1);

    g_inc_hdr_start = g_lex_ptr;
    if (*g_lex_ptr == '"' || *g_lex_ptr == '<') {
        end_ch = (char)((*g_lex_ptr == '"') ? '"' : '>');
        open_pos = g_lex_ptr;
        name_start = g_lex_ptr + 1;
        g_lex_mode = SHCFRT_LEX_HEADER_NAME;
        g_lex_ptr = name_start;
        refill_src_line();
        while (*g_lex_ptr != end_ch && *g_lex_ptr != '\n') {
            g_lex_ptr += get_mb_char_bytes((int)*g_lex_ptr);
            refill_src_line();
        }
        g_lex_mode = SHCFRT_LEX_NORMAL;
        g_inc_hdr_end = g_lex_ptr;
        if (*g_lex_ptr == end_ch) {
            g_inc_hdr_kind = (short)((end_ch == '"') ? SHCFRT_HDR_QUOTED
                                                     : SHCFRT_HDR_ANGLED);
#if SHC_RELEASE >= 5031
            if (validate_basename_chars(name_start,
                                        (int)(g_lex_ptr - open_pos) - 1,
                                        &invalid) == 0) {
                g_lex_ptr = invalid;
#else
            if (validate_basename_chars(name_start,
                                        (int)(g_lex_ptr - open_pos) - 1) == 0) {
#endif
#if defined(_MSC_VER)
                // Only this call pushes open_pos; the cdecl callee takes no
                // parameters and inspects g_lex_ptr.
                ((void(SHC_CDECL *)(char *))check_mb_or_invalid_char)(open_pos);
#else
                check_mb_or_invalid_char();
#endif
            }
        } else {
            g_inc_hdr_kind = (short)((end_ch == '"') ? -SHCFRT_HDR_QUOTED
                                                     : -SHCFRT_HDR_ANGLED);
        }
    } else {
        g_inc_hdr_end = g_lex_ptr;
        if (g_eof_flag == 1) {
            g_inc_hdr_kind = SHCFRT_HDR_EOF;
        } else {
            g_inc_hdr_kind = SHCFRT_HDR_NONE;
        }
    }
}
