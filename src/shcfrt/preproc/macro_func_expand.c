// Function-like macro invocation parsing, raw and expanded actual-argument
// collection across logical lines, and argument count validation.

// VC4.1 builds R26's and R32's expand_func_macro only with shcfrt_pragma.h's
// names declared before shcfrt_io.h's. In the other order, it compares a
// global with CMP EBX,[global] where the original has CMP [global],EBX. The
// blank line keeps clang-format from sorting the two.
#include "shcfrt_pragma.h"

#include "shcfrt_io.h"

#define MSG_ARGUMENT_COUNT 2010

char *SHC_CDECL expand_func_macro(char *scan_ptr, char *out_buf,
                                  shcfrt_macro *def, char *end_limit)
{
    // From R31 on, the three argument buffers of SHCFRT_MACRO_SIZE bytes live
    // on the stack. Earlier releases allocate them on the heap, with a fourth
    // that goes unused, tmp_buf4.
#if SHC_RELEASE >= 5031
    char tmp_exp_buf[SHCFRT_MACRO_SIZE];
    char exp_buf[SHCFRT_MACRO_SIZE];
    char raw_buf[SHCFRT_MACRO_SIZE];
#endif
    shcfrt_macro def_copy;
    shcfrt_token tok;
#if SHC_RELEASE < 5031
    char *tmp_buf4;
#endif
    int arg_count;
#if SHC_RELEASE < 5031
    char *raw_buf;
#endif
    shcfrt_macro_param *arg_head;
    char *exp_limit;
#if SHC_RELEASE < 5031
    char *exp_buf;
#endif
    shcfrt_macro_param *arg_tail;
    char *raw_start;
    char *raw_limit;
    char *saved_arg_out;
    char *trim_lim;
    char *exp_dst;
#if SHC_RELEASE >= 5031
    char *exp_start;
#else
    char *tmp_exp_buf;
#endif
    int paren_depth;
    shcfrt_macro_param *cur_param;
#if SHC_RELEASE < 5031
    char *exp_start;
#endif
    char *raw_dst;
    int err_flag;
    short unexp_flag;
    short single_empty_arg;
    char *cur_ptr;
    char *next_ptr;
    int had_blue_paint;
    char *arg_scan;
    shcfrt_macro_argument *node;
    shcfrt_macro_param *next_node;

#if SHC_RELEASE < 5031
    exp_buf = (char *)stock_malloc(SHCFRT_MACRO_SIZE);
    if (exp_buf == 0) {
        emit_diag_by_file_id((int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    raw_buf = (char *)stock_malloc(SHCFRT_MACRO_SIZE);
    if (raw_buf == 0) {
        emit_diag_by_file_id((int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    tmp_exp_buf = (char *)stock_malloc(SHCFRT_MACRO_SIZE);
    if (tmp_exp_buf == 0) {
        emit_diag_by_file_id((int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    tmp_buf4 = (char *)stock_malloc(SHCFRT_MACRO_SIZE);
    if (tmp_buf4 == 0) {
        emit_diag_by_file_id((int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
#endif
    unexp_flag = 0;
    err_flag = 0;
    single_empty_arg = 0;
    exp_dst = exp_buf;
    exp_start = exp_buf;
    exp_limit = exp_buf + SHCFRT_MACRO_END;
    raw_dst = raw_buf;
    raw_start = raw_buf;
    raw_limit = raw_buf + SHCFRT_MACRO_END;
    saved_arg_out = g_macro_arg_out;
    arg_head = 0;
    arg_tail = 0;
    cur_param = def->params;
    arg_count = 0;
    paren_depth = 0;
    copy_dwords(def, &def_copy, (int)(sizeof(shcfrt_macro) / 4));
    cur_ptr = scan_ptr;
    next_ptr = scan_token(cur_ptr, &tok, 0, 1);
    while (tok.tok_class == SHCFRT_SPACE) {
        next_ptr = scan_token(next_ptr, &tok, 0, 1);
    }
    err_flag = 0;
    if (tok.tok_class == SHCFRT_NEWLINE && g_exp_if_mode == 0) {
        // VC6 builds the originals of R04 and later only with reads through
        // token. With direct reads of tok, it emits 2672 bytes instead of 2737.
        // VC4.1 builds either.
        shcfrt_token *token = &tok;

        next_ptr =
            read_next_macro_line(next_ptr, token, 0, 0, 0, 0, 0, &err_flag);
        if (next_ptr == 0) {
            next_ptr = g_line_ptr;
            cur_ptr = next_ptr;
        } else {
            cur_ptr = next_ptr - token->len;
        }
        g_arg_multiline_flag = 1;
    }
    if (tok.delim_kind == SHCFRT_LPAREN) {
        paren_depth = 1;
        cur_ptr = scan_token(next_ptr, &tok, 0, 1);
        while (tok.tok_class == SHCFRT_SPACE) {
            cur_ptr = scan_token(cur_ptr, &tok, 0, 1);
        }
        if (tok.tok_class == SHCFRT_NEWLINE) {
            if (g_exp_if_mode == 0) {
                cur_ptr = read_next_macro_line(cur_ptr, &tok, 0, 0, 0, 0, 0,
                                               &err_flag);
                if (cur_ptr == 0) {
                    cur_ptr = g_line_ptr;
                }
            } else {
                g_arg_eof_abort_flag = 1;
            }
        }
        if (g_macro_arg_src != 0) {
            if (((cur_ptr - tok.len) - g_macro_arg_src) + g_macro_arg_out >=
                g_macro_arg_buf + SHCFRT_MACRO_END) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_MACRO_OVERFLOW, 0);
                err_flag = 1;
            } else {
                stock_strncpy(
                    g_macro_arg_out, g_macro_arg_src,
                    (unsigned int)((cur_ptr - g_macro_arg_src) - tok.len));
                g_macro_arg_out += (cur_ptr - tok.len) - g_macro_arg_src;
                *g_macro_arg_out = '\n';
                saved_arg_out = g_macro_arg_out;
                g_macro_arg_src = cur_ptr - tok.len;
            }
        }
        while (paren_depth > 0 && tok.tok_class != SHCFRT_NEWLINE &&
               g_eof_flag != 1 && err_flag == 0) {
            if (tok.delim_kind == SHCFRT_LPAREN) {
                exp_dst =
                    append_macro_arg_tok(exp_dst, &tok, exp_limit, &err_flag);
                raw_dst =
                    append_macro_arg_tok(raw_dst, &tok, raw_limit, &err_flag);
                paren_depth++;
                cur_ptr = scan_token(cur_ptr, &tok, 0, 1);
            } else if (tok.delim_kind == SHCFRT_RPAREN && --paren_depth > 0) {
                exp_dst =
                    append_macro_arg_tok(exp_dst, &tok, exp_limit, &err_flag);
                raw_dst =
                    append_macro_arg_tok(raw_dst, &tok, raw_limit, &err_flag);
                cur_ptr = scan_token(cur_ptr, &tok, 0, 1);
            } else if (tok.kind == SHCFRT_MACRO_NAME) {
                // Capture the unexpanded invocation slice in g_macro_arg_buf
                // for raw '#' / '##' operands while expanding into tmp_exp_buf
                // for ordinary parameter substitution.
                if (g_macro_arg_src == 0) {
                    raw_dst = append_macro_arg_tok(raw_dst, &tok, raw_limit,
                                                   &err_flag);
                    g_macro_arg_src = cur_ptr;
                    g_macro_arg_out = g_macro_arg_buf;
                } else {
                    if (g_macro_arg_out + (cur_ptr - g_macro_arg_src) >=
                        g_macro_arg_buf + SHCFRT_MACRO_END) {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             SHCFRT_MSG_MACRO_OVERFLOW, 0);
                        err_flag = 1;
                    } else {
                        stock_strncpy(
                            g_macro_arg_out, g_macro_arg_src,
                            (unsigned int)(cur_ptr - g_macro_arg_src));
                        g_macro_arg_out += cur_ptr - g_macro_arg_src;
                        *g_macro_arg_out = '\n';
                        g_macro_arg_src = cur_ptr;
                        saved_arg_out = g_macro_arg_out - tok.len;
                    }
                }
                if (err_flag == 0) {
                    if ((unsigned char)cur_ptr[0] == SHCFRT_MARKER_LEAD &&
                        cur_ptr[1] == SHCFRT_MARKER_TRAIL) {
                        had_blue_paint = 1;
                    } else {
                        had_blue_paint = 0;
                    }
                    cur_ptr = expand_macro_arg_recursive(
                        cur_ptr, tmp_exp_buf, &tok,
                        tmp_exp_buf + SHCFRT_MACRO_END);
                    if (g_macro_arg_src == 0) {
                        g_macro_arg_src = cur_ptr;
                        g_macro_arg_out = g_macro_arg_buf;
                    }
                    if (g_macro_arg_out + (cur_ptr - g_macro_arg_src) >=
                        g_macro_arg_buf + SHCFRT_MACRO_END) {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             SHCFRT_MSG_MACRO_OVERFLOW, 0);
                        err_flag = 1;
                    } else {
                        stock_strncpy(
                            g_macro_arg_out, g_macro_arg_src,
                            (unsigned int)(cur_ptr - g_macro_arg_src));
                        g_macro_arg_out += cur_ptr - g_macro_arg_src;
                        *g_macro_arg_out = '\n';
                        g_macro_arg_src = cur_ptr;
                        if (saved_arg_out == 0) {
                            arg_scan = g_macro_arg_buf;
                        } else {
                            arg_scan = saved_arg_out;
                        }
                        while (arg_scan < g_macro_arg_out) {
                            arg_scan = scan_token(arg_scan, &tok, 1, 1);
                            raw_dst = append_macro_arg_tok(
                                raw_dst, &tok, raw_limit, &err_flag);
                        }
                        if (had_blue_paint == 1) {
                            stock_strncpy(raw_dst, g_hide_marker_copy, 2U);
                            raw_dst += 2;
                        }
                        saved_arg_out = g_macro_arg_out;
                    }
                }
                if (saved_arg_out == 0) {
                    g_macro_arg_src = 0;
                    g_macro_arg_buf[0] = '\0';
                    g_macro_arg_out = 0;
                }
                if (err_flag == 0) {
                    if (exp_dst + strlen(tmp_exp_buf) <= exp_limit) {
                        stock_strncpy(exp_dst, tmp_exp_buf,
                                      (unsigned int)strlen(tmp_exp_buf));
                        exp_dst += strlen(tmp_exp_buf);
                    } else {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             SHCFRT_MSG_MACRO_OVERFLOW, 0);
                        err_flag = 1;
                    }
                    cur_ptr = scan_token(cur_ptr, &tok, 0, 1);
                }
            } else if ((paren_depth == 1 && tok.delim_kind == SHCFRT_COMMA) ||
                       paren_depth == 0) {
                if (paren_depth == 0 && exp_dst == exp_start &&
                    arg_count == 0) {
                    single_empty_arg = 1;
                } else {
                    arg_count++;
                    if (arg_count > SHCFRT_MACRO_PARAM_LIMIT) {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             SHCFRT_MSG_TOO_MANY_MACRO_PARAMS,
                                             0);
                        abort_listing_line(SHC_STAGE_STATUS_FATAL);
                    }
                }
                if (cur_param != 0) {
                    trim_lim = exp_start + 1;
                    while (exp_dst > trim_lim && exp_dst[-1] == ' ') {
                        exp_dst--;
                    }
                    while (raw_dst > raw_start + 1 && raw_dst[-1] == ' ') {
                        raw_dst--;
                    }
                    *exp_dst++ = '\0';
                    *raw_dst++ = '\0';
                    node = (shcfrt_macro_argument *)stock_malloc(
                        sizeof(shcfrt_macro_argument));
                    if (node == 0) {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             SHC_MSG_MEMORY_OVERFLOW, 0);
                        abort_listing_line(SHC_STAGE_STATUS_FATAL);
                    }
                    copy_dwords(cur_param, &node->param,
                                (int)(sizeof(shcfrt_macro_param) / 4));
                    cur_param = cur_param->next;
                    node->param.next = 0;
                    node->expanded = exp_start;
                    node->raw = raw_start;
                    exp_start = exp_dst;
                    raw_start = raw_dst;
                    if (arg_tail == 0) {
                        arg_head = &node->param;
                    } else {
                        arg_tail->next = &node->param;
                    }
                    arg_tail = &node->param;
                }
                if (paren_depth > 0) {
                    cur_ptr = scan_token(cur_ptr, &tok, 0, 1);
                    while (tok.tok_class == SHCFRT_SPACE) {
                        cur_ptr = scan_token(cur_ptr, &tok, 0, 1);
                    }
                }
            } else {
                exp_dst =
                    append_macro_arg_tok(exp_dst, &tok, exp_limit, &err_flag);
                raw_dst =
                    append_macro_arg_tok(raw_dst, &tok, raw_limit, &err_flag);
                cur_ptr = scan_token(cur_ptr, &tok, 0, 1);
            }
            if (tok.tok_class == SHCFRT_NEWLINE && err_flag == 0) {
                if (g_exp_if_mode == 0) {
                    cur_ptr = read_next_macro_line(cur_ptr, &tok, 1, &exp_dst,
                                                   &exp_limit, &raw_dst,
                                                   &raw_limit, &err_flag);
                    if (cur_ptr == 0) {
                        cur_ptr = g_line_ptr;
                    }
                } else {
                    g_arg_eof_abort_flag = 1;
                }
            }
            if (err_flag != 0) {
                while (tok.tok_class != SHCFRT_NEWLINE && g_eof_flag != 1) {
                    cur_ptr = scan_token(cur_ptr, &tok, 0, 1);
                    while (tok.tok_class == SHCFRT_SPACE) {
                        cur_ptr = scan_token(cur_ptr, &tok, 0, 1);
                    }
                }
            }
        }
        if (arg_count != (int)def->param_cnt &&
            (def->param_cnt != 1 || single_empty_arg != 1)) {
            err_flag = 1;
        }
        if (g_arg_eof_abort_flag == 0) {
            g_arg_multiline_flag = 1;
        }
    } else {
        unexp_flag = 1;
    }
    if (unexp_flag == 0) {
        if (err_flag == 1 && paren_depth == 0) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 MSG_ARGUMENT_COUNT, 0);
            while (cur_param != 0) {
                *exp_dst++ = '\0';
                *raw_dst++ = '\0';
                node = (shcfrt_macro_argument *)stock_malloc(
                    sizeof(shcfrt_macro_argument));
                if (node == 0) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHC_MSG_MEMORY_OVERFLOW, 0);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                copy_dwords(cur_param, &node->param,
                            (int)(sizeof(shcfrt_macro_param) / 4));
                cur_param = cur_param->next;
                node->param.next = 0;
                node->expanded = exp_start;
                exp_start = exp_dst;
                node->raw = raw_start;
                raw_start = raw_dst;
                if (arg_tail == 0) {
                    arg_head = &node->param;
                } else {
                    arg_tail->next = &node->param;
                }
                arg_tail = &node->param;
            }
        }
        def_copy.params = arg_head;
        if (paren_depth != 0) {
            out_buf[0] = '\0';
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            if (g_arg_eof_abort_flag == 1) {
                stock_strncpy(out_buf, def->bucket->name_ptr,
                              (unsigned int)(int)def->bucket->name_len);
                out_buf[def->bucket->name_len] = '(';
                out_buf[def->bucket->name_len + 1] = '\0';
            }
        } else if (def->param_cnt == 0) {
            expand_object_macro(out_buf, def);
        } else if (def->body != 0) {
            substitute_macro_params(out_buf, &def_copy, exp_buf, end_limit);
        } else {
            out_buf[0] = '\0';
        }
        cur_param = arg_head;
        while (cur_param != 0) {
            next_node = cur_param->next;
            stock_free(cur_param);
            cur_param = next_node;
        }
    } else {
        stock_strncpy(out_buf, def->bucket->name_ptr,
                      (unsigned int)(int)def->bucket->name_len);
        out_buf[def->bucket->name_len] = '\0';
    }
#if SHC_RELEASE < 5031
    stock_free(exp_buf);
    stock_free(raw_buf);
    stock_free(tmp_exp_buf);
    stock_free(tmp_buf4);
#endif
    return cur_ptr;
}
