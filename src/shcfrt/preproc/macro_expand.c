// Top-level macro expansion rescan loop, pool-buffer prepending, argument
// token appending, hide-set and predefined-macro dispatch, and object-like
// macro body pasting.
#include "shcfrt_io.h"
#include "shcfrt_pragma.h"

#define MSG_BAD_PREDEF_MACRO 4100

int SHC_CDECL expand_macro_token(int mode)
{
    int expanded_flag;
    char sp_ch;
    unsigned char is_str SHCFRT_NATIVE_INIT(0);
    int ret;
    int tok_len;
    char *dst_end;

    sp_ch = ' ';
    if (g_in_macro_expansion == 0) {
        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
            emit_source_listing_line(
                g_cur_line_buf,
                (int)((g_line_ptr - g_macro_tok->raw_len) - g_cur_line_buf),
                (int)get_src_line_num(g_cur_line_buf), 0,
                get_list_line_num(g_cur_line_buf));
            g_cur_line_buf = g_line_ptr - g_macro_tok->raw_len;
        }
        if (g_macro_tok->sym.macro->subkind != SHCFRT_MACRO_FUNCTION) {
            g_arg_multiline_flag = 1;
        } else {
            g_arg_multiline_flag = 0;
        }
        // VC4.1 builds its originals only with the flag set and then cleared:
        // from the comparison, it has 1054 bytes for 1061. VC6 builds the
        // originals of R04 and later only from the comparison: from the
        // other, 1048 for 1039.
#if SHC_VC4
        g_exp_if_mode = 1;
        if (mode == 0) {
            g_exp_if_mode = 0;
        }
#else
        g_exp_if_mode = mode != 0;
#endif
        g_arg_eof_abort_flag = 0;
        g_tok_file_id = g_macro_tok->file_no;
        g_tok_line_no = g_macro_tok->line_no;
        g_tok_list_no = g_macro_tok->list_no;
        g_exp_pool_buf[SHCFRT_MACRO_END] = '\n';
        g_exp_buf_ptr = &g_exp_pool_buf[SHCFRT_MACRO_END];
        g_in_macro_expansion = 1;
        g_hide_sp = g_hide_stack;
        g_macro_arg_out = 0;
        g_macro_arg_src = 0;
        g_macro_arg_buf[0] = '\0';
        g_line_ptr = dispatch_macro_expand(g_line_ptr, g_exp_work_buf,
                                           g_macro_tok, &expanded_flag,
                                           &g_exp_work_buf[SHCFRT_MACRO_END]);
        g_exp_saved_line_ptr = g_line_ptr;
        g_cur_line_buf = g_line_ptr;
        push_macro_hide_entry(g_macro_tok, g_exp_buf_ptr, g_exp_pool_buf);
        push_macro_arg_to_buf(g_exp_work_buf);
        g_exp_cur_tok = &g_exp_tok_a;
        fetch_next_macro_tok(&g_exp_tok_a);
    }
    dst_end = g_exp_work_buf;
    tok_len = g_exp_cur_tok->len;
    if (tok_len < SHCFRT_LINE_END) {
        stock_strncpy(dst_end, g_exp_cur_tok->text, (unsigned int)tok_len);
        dst_end = &g_exp_work_buf[g_exp_cur_tok->len];
        *dst_end = '\n';
        is_str = (unsigned char)(*g_exp_cur_tok->text == '"');
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_MACRO_OVERFLOW, 0);
        g_exp_work_buf[0] = '\n';
        tok_len = 0;
    }
    if (g_exp_cur_tok->tok_class == SHCFRT_NEWLINE ||
        g_exp_cur_tok->tok_class == SHCFRT_COMMENT_EOF || tok_len <= 0) {
        g_in_macro_expansion = 0;
        g_cur_line_buf = g_line_ptr = g_exp_saved_line_ptr;
        ret = -1;
    } else {
        g_exp_cur_tok =
            g_exp_cur_tok == &g_exp_tok_a ? &g_exp_tok_b : &g_exp_tok_a;
        fetch_next_macro_tok(g_exp_cur_tok);
        // Concatenate adjacent macro-expanded string literals in place; the
        // capacity check precedes stripping the two meeting '"' delimiters, so
        // joined literals overflow two bytes earlier than raw source
        // literals.
        while (is_str == 1 && *g_exp_cur_tok->text == '"') {
            tok_len += g_exp_cur_tok->len;
            if (tok_len < SHCFRT_LINE_END) {
                dst_end--;
                tok_len -= 2;
                g_exp_cur_tok->text++;
                g_exp_cur_tok->len--;
                stock_strncpy(dst_end, g_exp_cur_tok->text,
                              (unsigned int)g_exp_cur_tok->len);
                dst_end += g_exp_cur_tok->len;
                *dst_end = '\n';
            } else {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_MACRO_OVERFLOW, 0);
                g_exp_work_buf[0] = '\n';
                tok_len = 0;
                is_str = 0;
            }
            fetch_next_macro_tok(g_exp_cur_tok);
        }
        if (tok_len <= 0) {
            g_in_macro_expansion = 0;
            g_cur_line_buf = g_line_ptr = g_exp_saved_line_ptr;
            ret = -1;
        } else {
            g_exp_cur_tok->text =
                stock_strncpy(g_exp_tok_copy_buf, g_exp_cur_tok->text,
                              (unsigned int)g_exp_cur_tok->len);
            if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
                emit_source_listing_line(g_exp_work_buf, tok_len, g_tok_line_no,
                                         g_arg_multiline_flag, g_tok_list_no);
            }
            if (g_exp_space_flag == 1) {
                if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
                    emit_source_listing_line(&sp_ch, 1, g_tok_line_no,
                                             g_arg_multiline_flag,
                                             g_tok_list_no);
                }
                g_exp_space_flag = 0;
            }
            if (mode != 0) {
                scan_token(g_exp_work_buf, g_macro_tok, 1, 1);
            } else {
                scan_token(g_exp_work_buf, g_macro_tok, 1, 0);
            }
            ret = 0;
        }
    }
    if (ret == -1) {
        while (g_hide_sp > g_hide_stack) {
            stock_free((g_hide_sp - 1)->name);
            g_hide_sp--;
        }
        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
            emit_source_listing_line(0, 0, 0, g_arg_multiline_flag, 0);
        }
    }
    return ret;
}

void SHC_CDECL fetch_next_macro_tok(shcfrt_token *tok)
{
    int expanded_flag;
#if SHC_RELEASE >= 5031
    char work_buf[SHCFRT_MACRO_SIZE];
#else
    char *work_buf;

    work_buf = (char *)stock_malloc(SHCFRT_MACRO_SIZE);
    if (work_buf == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
#endif

    expanded_flag = 1;
    g_exp_buf_ptr = scan_token(g_exp_buf_ptr, tok, 0, 1);
    if (tok->tok_class == SHCFRT_SPACE) {
        g_exp_space_flag = 1;
        g_exp_buf_ptr = scan_token(g_exp_buf_ptr, tok, 0, 1);
        while (tok->tok_class == SHCFRT_SPACE) {
            g_exp_buf_ptr = scan_token(g_exp_buf_ptr, tok, 0, 1);
        }
    } else {
        g_exp_space_flag = 0;
    }
    pop_macro_hide_set(g_exp_buf_ptr, g_exp_pool_buf);
    while (tok->kind == SHCFRT_MACRO_NAME && expanded_flag == 1) {
        g_macro_arg_src = 0;
        g_macro_arg_out = 0;
        g_macro_arg_buf[0] = '\0';
        g_exp_buf_ptr =
            dispatch_macro_expand(g_exp_buf_ptr, work_buf, tok, &expanded_flag,
                                  work_buf + SHCFRT_MACRO_END);
        pop_macro_hide_set(g_exp_buf_ptr, g_exp_pool_buf);
        if (expanded_flag == 1) {
            push_macro_hide_entry(tok, g_exp_buf_ptr, g_exp_pool_buf);
            push_macro_arg_to_buf(work_buf);
            g_exp_buf_ptr = scan_token(g_exp_buf_ptr, tok, 0, 1);
            while (tok->tok_class == SHCFRT_SPACE) {
                g_exp_buf_ptr = scan_token(g_exp_buf_ptr, tok, 0, 1);
            }
        }
    }
#if SHC_RELEASE < 5031
    stock_free(work_buf);
#endif
}

char *SHC_CDECL append_macro_arg_tok(char *dst, shcfrt_token *tok, char *limit,
                                     int *err_flag)
{
    int len;

    if (*err_flag == 0) {
        len = tok->len;
        if (tok->tok_class == SHCFRT_SPACE) {
            len = 1;
        }
        if (dst + len > limit) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_MACRO_OVERFLOW, 0);
            len = 0;
            *err_flag = 1;
        }
        if (tok->tok_class == SHCFRT_SPACE) {
            // VC4.1 builds its originals only with the loop turned into a
            // do-while under a test, and a return of its own: from the while
            // loop, 47 of 141 bytes differ. VC6 builds the originals of R04
            // and later only from the while loop: from the other, 144 bytes
            // for 152.
#if SHC_VC4
            if (len > 0) {
                do {
                    stock_strncpy(dst, " ", 1U);
                    dst++;
                    len--;
                } while (len != 0);
                dst += len;
                return dst;
            }
#else
            while (len > 0) {
                stock_strncpy(dst, " ", 1U);
                dst++;
                len--;
            }
#endif
        } else {
            stock_strncpy(dst, tok->text, (unsigned int)len);
        }
        dst += len;
        return dst;
    }
#if !defined(_MSC_VER) || defined(__clang__)
    return dst;
#endif
}

char *SHC_CDECL prepend_macro_expansion(char *cur_pos, const char *str,
                                        char *buf_base)
{
    int len;
    char *dst;

    len = (int)strlen(str);
    dst = cur_pos - len;
    if (dst >= buf_base) {
        stock_strncpy(dst, str, (unsigned int)len);
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_MACRO_OVERFLOW, 0);
        dst = cur_pos;
    }
    return dst;
}

void SHC_CDECL push_macro_arg_to_buf(const char *str)
{
    char *dst;
    int len;

    len = (int)strlen(str);
    dst = g_exp_buf_ptr - len;
    if (dst >= g_exp_pool_buf) {
        stock_strncpy(dst, str, (unsigned int)len);
        g_exp_buf_ptr = dst;
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_MACRO_OVERFLOW, 0);
    }
}

char *SHC_CDECL dispatch_macro_expand(char *scan_ptr, char *out_buf,
                                      shcfrt_token *tok, int *expanded_out,
                                      char *end_limit)
{
    int can_expand;
    char *ret_ptr;
    shcfrt_macro *def;
    int cmp_len;
    shcfrt_hide_entry *hidden;
    int pre_idx;

    def = tok->sym.macro;
    can_expand = 1;
    ret_ptr = scan_ptr;
    cmp_len =
        tok->len < SHCFRT_MACRO_NAME_LIMIT ? tok->len : SHCFRT_MACRO_NAME_LIMIT;
    // A trailing two-byte g_hide_marker_copy (0xff, 0x7f) marks a name already
    // painted blue during argument rescanning; consume the marker without
    // expanding the macro.
    if ((unsigned char)scan_ptr[0] == SHCFRT_MARKER_LEAD &&
        scan_ptr[1] == SHCFRT_MARKER_TRAIL) {
        can_expand = 0;
        scan_ptr += 2;
        ret_ptr += 2;
    }
    for (hidden = g_hide_stack; hidden < g_hide_sp && can_expand == 1;
         hidden++) {
        if (hidden->name_len == cmp_len &&
            stock_strncmp(hidden->name, tok->text, (unsigned int)cmp_len) ==
                0) {
            can_expand = 0;
        }
    }
    if (can_expand != 0 && def->subkind != SHCFRT_MACRO_UNDEFINED) {
        g_macro_depth++;
        if (g_macro_depth > SHCFRT_HIDE_LIMIT) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_MACRO_DEPTH, 0);
            abort_listing_line(SHC_STAGE_STATUS_FATAL);
        } else if (def->subkind == SHCFRT_MACRO_FUNCTION) {
            ret_ptr = expand_func_macro(scan_ptr, out_buf, def, end_limit);
        } else if (def->subkind == SHCFRT_MACRO_OBJECT) {
            expand_object_macro(out_buf, def);
        } else if (def->subkind == SHCFRT_MACRO_PREDEFINED) {
            for (pre_idx = 0; pre_idx < 5; pre_idx++) {
                if (stock_strncmp(def->body, g_predef_macros[pre_idx].name,
                                  (unsigned int)(int)def->body_len) == 0) {
                    break;
                }
            }
            switch (pre_idx) {
            case 0:
                format_line_macro(out_buf);
                break;
            case 1:
                format_file_macro(out_buf);
                break;
            case 2:
                format_time_macro(out_buf);
                break;
            case 3:
                format_date_macro(out_buf);
                break;
            case 4:
                format_stdc_macro(out_buf);
                break;
            default:
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_PREDEF_MACRO, 0);
                abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
                break;
            }
        } else {
            out_buf[0] = '\0';
        }
    } else {
        stock_strncpy(out_buf, tok->text, (unsigned int)tok->len);
        out_buf[tok->len] = '\0';
    }
    if (can_expand == 1 && def->subkind != SHCFRT_MACRO_UNDEFINED) {
        g_macro_depth--;
    }
    *expanded_out = can_expand;
    return ret_ptr;
}

void SHC_CDECL expand_object_macro(char *dst, shcfrt_macro *sym)
{
    shcfrt_token tok;
    char *p;
    char *last_nonws;
    unsigned char paste_flag;

    // Copy the object-like replacement body while stripping '##' operators and
    // any surrounding whitespace so adjacent tokens concatenate on rescan.
    paste_flag = 0;
    if (sym->body_len != 0) {
        p = sym->body;
        *(p + sym->body_len) = '\n';
        last_nonws = dst;
        p = scan_token(p, &tok, 1, 1);
        while (tok.tok_class != SHCFRT_NEWLINE) {
            if (tok.op_sub != SHCFRT_PASTE) {
                if (!(paste_flag != 0 && tok.tok_class == SHCFRT_SPACE)) {
                    stock_strncpy(dst, tok.text, (unsigned int)tok.len);
                    dst += tok.len;
                    paste_flag = 0;
                    if (tok.tok_class != SHCFRT_SPACE) {
                        last_nonws = dst;
                    }
                }
            } else {
                paste_flag = 1;
                dst = last_nonws;
            }
            p = scan_token(p, &tok, 1, 1);
        }
    }
    *dst = '\0';
}
