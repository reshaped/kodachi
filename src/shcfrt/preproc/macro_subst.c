// Recursive macro-argument expansion, '#' stringizing and '##' token pasting
// during parameter substitution, and multi-line macro argument line refill.
#include "shcfrt_io.h"
#include "shcfrt_pragma.h"

#include <ctype.h>

// Native ctype predicates require an unsigned char value or EOF; Windows
// builds pass the signed char directly promoted to int.
#if defined(_MSC_VER)
#define CTYPE_ARG(c) ((int)(c))
#else
#define CTYPE_ARG(c) ((unsigned char)(c))
#endif

#define MSG_BAD_STRINGIZE_TARGET 4101

// substitute_macro_params's paste_flags, across a ## between two arguments.
// The left argument ends in an identifier byte or in the hide marker.
#define PASTE_LEFT_NAME 0x01
// It ends in the marker, which prev_marker_pos locates.
#define PASTE_LEFT_MARKER 0x02
// The right argument's copy is 2 bytes shorter than the argument.
#define PASTE_RIGHT_STRIPPED 0x04
// The right argument went out already, without its marker.
#define PASTE_RIGHT_COPIED 0x08

char *SHC_CDECL expand_macro_arg_recursive(char *scan_ptr, char *out_p,
                                           shcfrt_token *orig_tok,
                                           char *out_limit)
{
#if SHC_RELEASE >= 5031
    char work_buf[SHCFRT_MACRO_SIZE];
    char pool_buf[SHCFRT_MACRO_SIZE];
    char saved_arg_buf[SHCFRT_MACRO_SIZE];
#endif
    char *saved_arg_src;
#if SHC_RELEASE < 5031
    char *saved_arg_buf;
#endif
    int expanded_flag;
    char *work_end;
    int saved_len;
    char *saved_arg_out;
    shcfrt_token tok;
    short ovf_flag;
#if SHC_RELEASE < 5031
    char *work_buf;
    char *pool_buf;
#endif
    char *pool_ptr;

#if SHC_RELEASE < 5031
    work_buf = (char *)stock_malloc(SHCFRT_MACRO_SIZE);
    if (work_buf == 0) {
        emit_diag_by_file_id((int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    pool_buf = (char *)stock_malloc(SHCFRT_MACRO_SIZE);
    if (pool_buf == 0) {
        emit_diag_by_file_id((int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    saved_arg_buf = (char *)stock_malloc(SHCFRT_MACRO_SIZE);
    if (saved_arg_buf == 0) {
        emit_diag_by_file_id((int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
#endif
    work_end = work_buf + SHCFRT_MACRO_END;
    ovf_flag = 0;
    copy_dwords(orig_tok, &tok, SHCFRT_TOKEN_WORDS);
    pool_ptr = pool_buf + SHCFRT_MACRO_END;
    *pool_ptr = '\n';
    scan_ptr = dispatch_macro_expand(scan_ptr, work_buf, &tok, &expanded_flag,
                                     work_end);
    // Save the outer call's partial raw-argument capture across inner rescans
    // that may overwrite g_macro_arg_buf.
    saved_len = (int)(g_macro_arg_out - g_macro_arg_buf) + 1;
    c_memmove(saved_arg_buf, g_macro_arg_buf, (unsigned int)saved_len);
    saved_arg_out = g_macro_arg_out;
    g_macro_arg_out = 0;
    saved_arg_src = g_macro_arg_src;
    g_macro_arg_src = 0;
    g_macro_arg_buf[0] = '\0';
    if (expanded_flag == 1) {
        push_macro_hide_entry(&tok, pool_ptr, pool_buf);
        pool_ptr = prepend_macro_expansion(pool_ptr, work_buf, pool_buf);
    } else {
        stock_strncpy(out_p, tok.text, (unsigned int)tok.len);
        out_p += tok.len;
        stock_strncpy(out_p, g_hide_marker_copy, 2U);
        out_p += 2;
        // Advance saved_arg_src past any existing hide marker after the
        // unexpanded name; in R10 this steps two bytes unconditionally.
#if SHC_RELEASE == 5010
        saved_arg_src += 2;
#else
        if ((unsigned char)saved_arg_src[0] == SHCFRT_MARKER_LEAD &&
            saved_arg_src[1] == SHCFRT_MARKER_TRAIL) {
            saved_arg_src += 2;
        }
#endif
    }
    pool_ptr = scan_token(pool_ptr, &tok, 0, 1);
    pop_macro_hide_set(pool_ptr, pool_buf);
    while (tok.tok_class != SHCFRT_NEWLINE && ovf_flag == 0) {
        if (tok.kind == SHCFRT_MACRO_NAME) {
            pool_ptr = dispatch_macro_expand(pool_ptr, work_buf, &tok,
                                             &expanded_flag, work_end);
            g_macro_arg_out = 0;
            g_macro_arg_src = 0;
            g_macro_arg_buf[0] = '\0';
            pop_macro_hide_set(pool_ptr, pool_buf);
            if (expanded_flag == 1) {
                push_macro_hide_entry(&tok, pool_ptr, pool_buf);
                pool_ptr =
                    prepend_macro_expansion(pool_ptr, work_buf, pool_buf);
            } else if (out_p + tok.len + 2 <= out_limit) {
                stock_strncpy(out_p, tok.text, (unsigned int)tok.len);
                out_p += tok.len;
                stock_strncpy(out_p, g_hide_marker_copy, 2U);
                out_p += 2;
            } else {
                ovf_flag = 1;
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_MACRO_OVERFLOW, 0);
            }
        } else if (out_p + tok.len <= out_limit) {
            stock_strncpy(out_p, tok.text, (unsigned int)tok.len);
            out_p += tok.len;
        } else {
            ovf_flag = 1;
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_MACRO_OVERFLOW, 0);
        }
        pool_ptr = scan_token(pool_ptr, &tok, 0, 1);
        pop_macro_hide_set(pool_ptr, pool_buf);
    }
    pop_macro_hide_set(pool_ptr + 1, pool_buf);
    *out_p = '\0';
    c_memmove(g_macro_arg_buf, saved_arg_buf, (unsigned int)saved_len);
    g_macro_arg_out = saved_arg_out;
    g_macro_arg_src = saved_arg_src;
#if SHC_RELEASE < 5031
    stock_free(work_buf);
    stock_free(pool_buf);
    stock_free(saved_arg_buf);
#endif
    return scan_ptr;
}

void SHC_CDECL substitute_macro_params(char *out_buf, shcfrt_macro *macro,
                                       char *exp_buf, char *out_limit)
{
    unsigned char paste_pending;
    short ovf_flag;
    char *arg_p;
    char *scan_pos;
    char *last_non_ws;
    const char *marker_scan;
    char *prev_marker_pos SHCFRT_NATIVE_INIT(0);
    shcfrt_token tok;
    short paste_flags;
    shcfrt_macro_argument *arg;
    const char *found;
    char *p;
    char *end_p;
    int copy_len;

    (void)exp_buf;
    paste_flags = 0;
    ovf_flag = 0;
    marker_scan = out_buf;
    paste_pending = 0;
    last_non_ws = out_buf;
    // VC6 builds the originals of R04 and later only with the body stored in
    // scan_pos first: passed straight to scan_token, 22 of 1238 bytes
    // differ. VC4.1 builds its originals from either.
    scan_pos = macro->body;
    scan_pos = scan_token(scan_pos, &tok, 1, 1);
    while (tok.tok_class != SHCFRT_NEWLINE && ovf_flag == 0) {
        if (tok.op_sub == SHCFRT_STRINGIZE) {
            // '#' wraps the raw argument directly in '"' delimiters and strips
            // hide markers without escaping embedded '"' or '\\' bytes.
            scan_pos = scan_token(scan_pos, &tok, 1, 1);
            while (tok.tok_class == SHCFRT_SPACE) {
                scan_pos = scan_token(scan_pos, &tok, 1, 1);
            }
            arg = (shcfrt_macro_argument *)find_macro_param(&tok, macro);
            if (arg == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_STRINGIZE_TARGET, 0);
                abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
            }
            arg_p = arg->raw;
            if (out_buf + strlen(arg_p) + 2 <= out_limit) {
                *out_buf++ = '"';
                p = arg_p;
                while (*p != '\0') {
                    if ((unsigned char)p[0] == SHCFRT_MARKER_LEAD &&
                        p[1] == SHCFRT_MARKER_TRAIL) {
                        p += 2;
                    } else {
                        *out_buf++ = *p++;
                    }
                }
                *out_buf++ = '"';
                last_non_ws = out_buf;
            } else {
                ovf_flag = 1;
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_MACRO_OVERFLOW, 0);
            }
            paste_pending = 0;
        } else if (tok.op_sub == SHCFRT_PASTE) {
            out_buf = last_non_ws;
            paste_pending = 1;
        } else {
            if ((tok.kind == SHCFRT_NAME || tok.kind == SHCFRT_MACRO_NAME) &&
                (arg = (shcfrt_macro_argument *)find_macro_param(&tok,
                                                                 macro)) != 0) {
                p = scan_token(scan_pos, &tok, 1, 1);
                while (tok.tok_class == SHCFRT_SPACE) {
                    p = scan_token(p, &tok, 1, 1);
                }
                if (paste_pending == 0 && tok.op_sub != SHCFRT_PASTE) {
                    arg_p = arg->expanded;
                } else {
                    arg_p = arg->raw;
                }
                if (out_buf + strlen(arg_p) <= out_limit) {
                    if (paste_pending != 0 &&
                        (paste_flags & PASTE_LEFT_NAME) != 0) {
                        if (isalpha(CTYPE_ARG(*arg_p)) || *arg_p == '_') {
                            if ((paste_flags & PASTE_LEFT_MARKER) != 0) {
                                paste_flags &= ~PASTE_LEFT_MARKER;
                                out_buf = prev_marker_pos;
                            }
                            found = find_substring(arg_p, g_hide_marker_copy);
                            if (found != 0) {
                                for (p = arg_p + 1; p != found; p++) {
                                    if (!isalnum(CTYPE_ARG(*p)) && *p != '_') {
                                        break;
                                    }
                                }
                                if (p == found) {
                                    copy_len = (int)(found - arg_p);
                                    stock_strncpy(out_buf, arg_p,
                                                  (unsigned int)copy_len);
                                    end_p = out_buf + copy_len;
                                    // copy_len holds found - arg_p, so the
                                    // test can't pass. VC4.1 builds the
                                    // originals only with it. Without the
                                    // test and its jump, it emits 1163 bytes
                                    // instead of 1158 or 1159. VC6 builds
                                    // either.
                                    if (found - arg_p != copy_len) {
                                        goto buf_overflow;
                                    }
                                    strcpy(end_p, found + 2);
                                    paste_flags |= PASTE_RIGHT_STRIPPED |
                                                   PASTE_RIGHT_COPIED;
                                }
                            }
                            paste_flags &= ~PASTE_LEFT_NAME;
                        }
                    }
                    // On an empty or 1-byte left operand of '##', the Windows
                    // build reads end_p[-1] before arg_p; guard *arg_p and
                    // end_p != arg_p on native builds.
#if !defined(_MSC_VER)
                    if (tok.op_sub == SHCFRT_PASTE && *arg_p != '\0') {
                        end_p = arg_p + strlen(arg_p) - 1;
                        if (end_p != arg_p &&
                            (unsigned char)end_p[-1] == SHCFRT_MARKER_LEAD &&
                            *end_p == SHCFRT_MARKER_TRAIL) {
#else
                    if (tok.op_sub == SHCFRT_PASTE) {
                        end_p = arg_p + strlen(arg_p) - 1;
                        if ((unsigned char)end_p[-1] == SHCFRT_MARKER_LEAD &&
                            *end_p == SHCFRT_MARKER_TRAIL) {
#endif
                            paste_flags |= PASTE_LEFT_NAME | PASTE_LEFT_MARKER;
                            prev_marker_pos = out_buf + strlen(arg_p) - 2;
                        }
                        if (isalnum(CTYPE_ARG(*end_p)) || *end_p == '_') {
                            paste_flags |= PASTE_LEFT_NAME;
                        }
                    }
                    if ((paste_flags & PASTE_RIGHT_COPIED) != 0) {
                        paste_flags &= ~PASTE_RIGHT_COPIED;
                    } else {
                        strcpy(out_buf, arg_p);
                    }
                    out_buf += strlen(arg_p);
                    last_non_ws = out_buf;
                    if ((paste_flags & PASTE_RIGHT_STRIPPED) != 0) {
                        out_buf -= 2;
                        paste_flags &= ~PASTE_RIGHT_STRIPPED;
                    }
                } else {
                    ovf_flag = 1;
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_MACRO_OVERFLOW, 0);
                }
                paste_pending = 0;
            } else if (paste_pending == 0 || tok.tok_class != SHCFRT_SPACE) {
                if (out_buf + tok.len <= out_limit) {
                    stock_strncpy(out_buf, tok.text, (unsigned int)tok.len);
                    out_buf += tok.len;
                    if (tok.tok_class != SHCFRT_SPACE) {
                        last_non_ws = out_buf;
                    }
                } else {
                buf_overflow:
                    ovf_flag = 1;
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_MACRO_OVERFLOW, 0);
                }
                paste_pending = 0;
            }
        }
        scan_pos = scan_token(scan_pos, &tok, 1, 1);
    }
    *out_buf = '\0';
    while ((marker_scan = find_substring(marker_scan, g_hide_marker_copy)) !=
           0) {
        marker_scan += 2;
        g_hide_marker_cnt++;
    }
}

char *SHC_CDECL read_next_macro_line(char *pos, shcfrt_token *tok,
                                     int collect_mode, char **exp_dst,
                                     char **exp_limit, char **raw_dst,
                                     char **raw_limit, int *overflow_flag)
{
    int read_ret;
    int did_read;
    shcfrt_token space_tok;

    did_read = 0;
    while (tok->tok_class == SHCFRT_NEWLINE &&
           SHCFRT_IN_INPUT_LINE(tok->text)) {
        // Preserve unread raw argument text from g_input_line_buf before
        // read_logical_line overwrites the line buffer, replacing the newline
        // with a single space.
        if (g_macro_arg_src != 0 && *overflow_flag == 0) {
            if (g_macro_arg_out + (tok->text - g_macro_arg_src) >=
                &g_macro_arg_buf[SHCFRT_MACRO_END]) {
                *overflow_flag = 1;
            } else {
                stock_strncpy(g_macro_arg_out, g_macro_arg_src,
                              (unsigned int)(tok->text - g_macro_arg_src));
                g_macro_arg_out += tok->text - g_macro_arg_src;
                *g_macro_arg_out = ' ';
                g_macro_arg_out++;
            }
            g_macro_arg_src = g_input_line_buf;
        }
        did_read = 1;
        if (g_eof_flag != 1) {
            if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
                emit_source_listing_line(tok->text, 1, g_tok_line_no, 1,
                                         g_tok_list_no);
            }
            read_ret = read_logical_line();
            pos = g_line_ptr;
            if (read_ret != 0) {
                pos = 0;
                break;
            }
            if (collect_mode != 0) {
                pos = scan_token(pos, tok, 0, 1);
            } else {
                pos = scan_token(pos, tok, 0, 1);
                while (tok->tok_class == SHCFRT_SPACE) {
                    pos = scan_token(pos, tok, 0, 1);
                }
            }
            g_tok_file_id = (int)tok->file_no;
            g_tok_line_no = (int)tok->line_no;
            g_tok_list_no = tok->list_no;
        } else {
            pos = 0;
            break;
        }
    }
    if (did_read != 0 && collect_mode != 0) {
#if !defined(_MSC_VER)
        space_tok.len = 1;
#endif
        space_tok.tok_class = SHCFRT_SPACE;
        *exp_dst = append_macro_arg_tok(*exp_dst, &space_tok, *exp_limit,
                                        overflow_flag);
        *raw_dst = append_macro_arg_tok(*raw_dst, &space_tok, *raw_limit,
                                        overflow_flag);
    }
    return pos;
}
