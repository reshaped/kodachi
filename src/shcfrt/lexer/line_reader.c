// Logical line refill, leading whitespace and comment skipping, #preinclude
// directive injection, and #pragma asm / inline_asm .asl source capture.
#include "shcfrt_crt.h"
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"
#include "shcfrt_macro.h"
#include "shcfrt_pragma.h"

#define MAIN_FILE_TAG 1

int SHC_CDECL refill_input_line(void)
{
    int status SHCFRT_NATIVE_INIT(0);
#if SHC_RELEASE < 5101
    char space_ch;
#endif
    short saw_comment;
    int main_name_len;
    short comment_done;
#if SHC_RELEASE < 5101
    int i;
#endif
    short saved_mode;

#if SHC_RELEASE < 5101
    space_ch = ' ';
#endif
    main_name_len = (int)strlen(g_cmn_info->src_file);
    if ((unsigned int)main_name_len == strlen(g_cur_file_ctx->file_rec->name) &&
        g_cur_file_ctx->file_rec->tag == MAIN_FILE_TAG) {
        if (stock_strncmp(g_cmn_info->src_file, g_cur_file_ctx->file_rec->name,
                          (unsigned int)main_name_len) == 0 &&
            format_preinclude_line() != 0) {
            g_lex_ptr = &g_input_line_buf[1];
            g_line_ptr = &g_input_line_buf[1];
            g_cur_line_buf = g_input_line_buf;
            return SHCFRT_LINE_DIRECTIVE;
        }
    }

    if (g_eof_flag != 1) {
        if (g_inlasm_capturing == 1 && g_cur_inlasm != 0) {
            if (g_cur_inlasm->in_first_line == 0) {
                status = read_logical_line();
            }
        } else {
            status = read_logical_line();
        }
    }
    if (g_eof_flag == 1) {
        status = SHCFRT_LINE_EOF;
    }
    if (g_lex_mode != SHCFRT_LEX_COMMENT && g_eof_flag != 1) {
        do {
            while (*g_lex_ptr == ' ' || *g_lex_ptr == '\t' ||
                   *g_lex_ptr == '\v' || *g_lex_ptr == '\f') {
                ++g_lex_ptr;
            }
            saw_comment = 0;

            // While capturing a #pragma inline_asm body, scan across the line
            // up to a comment opener or closing '}', diagnosing stray
            // closing comment delimiters with 2500.
            if (g_inlasm_capturing == 1) {
                while (*g_lex_ptr != '\n') {
                    if (classify_cur_char() == 0) {
                        saved_mode = (signed char)g_lex_mode;
                        g_lex_mode = SHCFRT_LEX_COMMENT;
                        check_mb_or_invalid_char();
                        g_lex_mode = (unsigned char)saved_mode;
                    }
#if SHC_RELEASE >= 5101
                    if (*g_lex_ptr == '/' &&
                        (g_lex_ptr[1] == '*' || g_lex_ptr[1] == '/')) {
#else
                    if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
#endif
                        break;
                    }
                    if (*g_lex_ptr == '}') {
                        g_inlasm_end_ptr = g_lex_ptr;
                        break;
                    }
                    if (*g_lex_ptr == '*' && g_lex_ptr[1] == '/') {
                        report_cmn_message(g_cur_file_ctx->file_rec->name,
                                           g_cur_file_ctx->line_no,
                                           SHCFRT_MSG_ILLEGAL_TOKEN, "*/");
                        ++g_lex_ptr;
                    }
                    ++g_lex_ptr;
                }
            }

            if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                if (g_cmn_info->nested_comments != 0) {
                    g_comment_depth = 1;
                }
                saw_comment = 1;
                g_lex_ptr += 2;
                comment_done = 0;
                while (comment_done == 0) {
                    if (classify_cur_char() == 0) {
                        saved_mode = (signed char)g_lex_mode;
                        g_lex_mode = SHCFRT_LEX_COMMENT;
                        check_mb_or_invalid_char();
                        g_lex_mode = (unsigned char)saved_mode;
                    }
                    if (*g_lex_ptr == '*' && g_lex_ptr[1] == '/') {
                        g_lex_ptr += 2;
                        if (g_cmn_info->nested_comments != 0) {
                            // At depth 256 the first closing delimiter
                            // decrements twice, terminating a 256-deep nested
                            // comment one delimiter early.
                            if (g_comment_depth == SHCFRT_COMMENT_OVERFLOW) {
                                --g_comment_depth;
                            }
                            --g_comment_depth;
                            if (g_comment_depth == 0) {
                                comment_done = 1;
                            }
                        } else {
                            comment_done = 1;
                        }
                    } else if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                        ++g_lex_ptr;
                        if (g_cmn_info->nested_comments != 0) {
                            if (g_comment_depth <=
                                SHCFRT_COMMENT_OVERFLOW - 1) {
                                ++g_comment_depth;
                                if (g_comment_depth ==
                                    SHCFRT_COMMENT_OVERFLOW) {
                                    report_cmn_message(
                                        g_cur_file_ctx->file_rec->name,
                                        g_cur_file_ctx->line_no,
                                        SHCFRT_MSG_COMMENT_DEPTH, 0);
                                }
                            }
                            ++g_lex_ptr;
                        } else {
                            report_cmn_message(g_cur_file_ctx->file_rec->name,
                                               g_cur_file_ctx->line_no,
                                               SHCFRT_MSG_COMMENT_DELIMITER,
#if SHC_RELEASE >= 5031
                                               "/*"
#else
                                               0
#endif
                            );
                        }
                    } else if (*g_lex_ptr == '\n') {
                        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) !=
                                0 &&
                            g_in_macro_expansion == 0) {
                            emit_source_listing_line(
                                g_cur_line_buf,
                                (int)(g_lex_ptr - g_cur_line_buf) + 1,
                                (int)get_src_line_num(g_lex_ptr),
                                (g_cond_skip_state == 1) ? SHCFRT_MARK_SKIPPED
                                                         : 0,
                                get_list_line_num(g_lex_ptr));
                        }
#if SHC_RELEASE >= 5101
                        if (g_asmb_active == 1) {
                            write_asm_source_line();
                        }
                        if (g_inlasm_capturing == 1) {
                            write_inlasm_source_line();
                        }
#else
                        if (g_asmb_active == 1) {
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
                            buf_write(g_asm_out_buf, g_input_line_buf,
                                      (int)strlen(g_input_line_buf));
                            g_asmb_body_len += (int)strlen(g_input_line_buf);
                        }
                        if (g_inlasm_capturing == 1) {
                            if (g_asmb_size_pos == 0) {
                                buf_write(g_asm_out_buf, &g_cur_inlasm->file_no,
                                          2);
                                buf_write(g_asm_out_buf, &g_cur_inlasm->line_no,
                                          2);
                                buf_write(g_asm_out_buf, &g_cur_inlasm->list_no,
                                          2);
                                buf_flush(g_asm_out_buf);
                                g_asmb_size_pos =
                                    (int)stock_ftell(g_asm_out_buf->fp);
                                buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
                            }
                            for (i = 0; i < g_inlasm_skip_cnt; ++i) {
                                buf_write(g_asm_out_buf, &space_ch, 1);
                            }
                            buf_write(g_asm_out_buf,
                                      g_input_line_buf + g_inlasm_skip_cnt,
                                      (int)strlen(g_input_line_buf +
                                                  g_inlasm_skip_cnt));
                            g_inlasm_skip_cnt = 0;
                            g_asmb_body_len += (int)strlen(g_input_line_buf);
                            if (g_cur_inlasm != 0) {
                                g_cur_inlasm->in_first_line = 0;
                            }
                        }
#endif
                        if (read_logical_line() == SHCFRT_LINE_EOF) {
                            report_cmn_message(g_cur_file_ctx->file_rec->name,
                                               g_cur_file_ctx->line_no,
                                               SHCFRT_MSG_UNCLOSED_COMMENT, 0);
                            break;
                        }
                    } else {
                        g_lex_ptr += get_mb_char_bytes((int)*g_lex_ptr);
                    }
                }
                // g_eof_flag is only ever 0 or 1, so this branch is never
                // taken. The loop visits the synthetic final newline once
                // before g_eof_flag == 1 ends refill_input_line below.
                if (g_eof_flag == -1) {
                    break;
                }
#if SHC_RELEASE >= 5101
            } else if (*g_lex_ptr == '/' && g_lex_ptr[1] == '/') {
                saw_comment = 1;
                g_lex_ptr += 2;
                comment_done = 0;
                while (comment_done == 0) {
                    if (classify_cur_char() == 0) {
                        saved_mode = (signed char)g_lex_mode;
                        g_lex_mode = SHCFRT_LEX_COMMENT;
                        check_mb_or_invalid_char();
                        g_lex_mode = (unsigned char)saved_mode;
                    }
                    if (*g_lex_ptr == '\n') {
                        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) !=
                                0 &&
                            g_in_macro_expansion == 0) {
                            emit_source_listing_line(
                                g_cur_line_buf,
                                (int)(g_lex_ptr - g_cur_line_buf) + 1,
                                (int)get_src_line_num(g_cur_line_buf),
                                (g_cond_skip_state == 1) ? SHCFRT_MARK_SKIPPED
                                                         : 0,
                                get_list_line_num(g_cur_line_buf));
                        }
                        if (g_asmb_active == 1) {
                            write_asm_source_line();
                        } else if (g_inlasm_capturing == 1) {
                            write_inlasm_source_line();
                        }
                        if (read_logical_line() == SHCFRT_LINE_EOF) {
                            break;
                        }
                        comment_done = 1;
                    } else if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                        ++g_lex_ptr;
                        report_cmn_message(g_cur_file_ctx->file_rec->name,
                                           g_cur_file_ctx->line_no,
                                           SHCFRT_MSG_COMMENT_DELIMITER, "/*");
                    } else if (*g_lex_ptr == '*' && g_lex_ptr[1] == '/') {
                        ++g_lex_ptr;
                        report_cmn_message(g_cur_file_ctx->file_rec->name,
                                           g_cur_file_ctx->line_no,
                                           SHCFRT_MSG_COMMENT_DELIMITER, "*/");
                    } else {
                        g_lex_ptr += get_mb_char_bytes((int)*g_lex_ptr);
                    }
                }
                if (g_eof_flag == 1) {
                    break;
                }
#endif
            }
            g_line_ptr = g_lex_ptr;
        } while (saw_comment == 1);

        if (g_eof_flag == 1) {
            status = SHCFRT_LINE_EOF;
        } else if (*g_lex_ptr == '#') {
            ++g_lex_ptr;
            g_line_ptr = g_lex_ptr;
            status = SHCFRT_LINE_DIRECTIVE;
        } else {
            status = SHCFRT_LINE_TEXT;
            g_lex_ptr = g_line_ptr;
        }
    }
    return status;
}

#if SHC_RELEASE >= 5101
void SHC_CDECL write_asm_source_line(void)
{
    if (g_asmb_size_pos == 0) {
        buf_write(g_asm_out_buf, &g_asmb_tail->file_no, 2);
        buf_write(g_asm_out_buf, &g_asmb_tail->line_no, 2);
        buf_write(g_asm_out_buf, &g_asmb_tail->list_no, 2);
        buf_flush(g_asm_out_buf);
        g_asmb_size_pos = (int)stock_ftell(g_asm_out_buf->fp);
        buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
    }
    buf_write(g_asm_out_buf, g_input_line_buf, (int)strlen(g_input_line_buf));
    g_asmb_body_len += (int)strlen(g_input_line_buf);
}

void SHC_CDECL write_inlasm_source_line(void)
{
    char space_ch;
    int i;

    space_ch = ' ';
    if (g_asmb_size_pos == 0) {
        buf_write(g_asm_out_buf, &g_cur_inlasm->file_no, 2);
        buf_write(g_asm_out_buf, &g_cur_inlasm->line_no, 2);
        buf_write(g_asm_out_buf, &g_cur_inlasm->list_no, 2);
        buf_flush(g_asm_out_buf);
        g_asmb_size_pos = (int)stock_ftell(g_asm_out_buf->fp);
        buf_write(g_asm_out_buf, &g_asmb_body_len, 4);
    }
    for (i = 0; i < g_inlasm_skip_cnt; ++i) {
        buf_write(g_asm_out_buf, &space_ch, 1);
    }
    buf_write(g_asm_out_buf, g_input_line_buf + g_inlasm_skip_cnt,
              (int)strlen(g_input_line_buf + g_inlasm_skip_cnt));
    g_inlasm_skip_cnt = 0;
    g_asmb_body_len += (int)strlen(g_input_line_buf);
    if (g_cur_inlasm != 0) {
        g_cur_inlasm->in_first_line = 0;
    }
}
#endif
