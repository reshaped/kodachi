// Comment, whitespace, integer/floating numeric, character literal, and
// identifier spelling scanners.
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"
#include "shcfrt_token.h"

#define FLOAT_POINT_OR_EXPONENT (SHCFRT_FLOAT_POINT | SHCFRT_FLOAT_EXPONENT)

#define MSG_FLOAT_LIT_OVERFLOW 1012
#define MSG_FLOAT_LIT_UNDERFLOW 1015

int SHC_CDECL skip_comment_body(void)
{
    // VC4.1 builds R28's original only with status declared first. With
    // done first, status is in EDI and done in ESI, where the original has
    // ESI and EDI. The other VC4.1 builds need done first, and VC6 builds
    // from either.
#if SHC_RELEASE == 5028
    int status;
    int done;
#else
    int done;
    int status;
#endif

    g_lex_mode = SHCFRT_LEX_COMMENT;
    done = 0;
    status = 0;
#if SHC_RELEASE >= 5101
    if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
        g_lex_ptr += 2;
#endif
        if (g_cmn_info->nested_comments != 0) {
            g_comment_depth = 1;
        }
        if (refill_src_line() == SHCFRT_LINE_EOF) {
            status = -1;
        }
        while (done == 0 && status == 0) {
            if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                ++g_lex_ptr;
                if (refill_src_line() == SHCFRT_LINE_EOF) {
                    status = -1;
                }
                if (g_cmn_info->nested_comments != 0) {
                    if (g_comment_depth <= SHCFRT_COMMENT_OVERFLOW - 1) {
                        ++g_comment_depth;
                        if (g_comment_depth == SHCFRT_COMMENT_OVERFLOW) {
                            report_cmn_message(g_cur_file_ctx->file_rec->name,
                                               g_cur_file_ctx->line_no,
                                               SHCFRT_MSG_COMMENT_DEPTH, 0);
                        }
                    }
                    ++g_lex_ptr;
                    if (refill_src_line() == SHCFRT_LINE_EOF) {
                        status = -1;
                    }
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
            } else if (*g_lex_ptr == '*' && g_lex_ptr[1] == '/') {
                ++g_lex_ptr;
                if (refill_src_line() == SHCFRT_LINE_EOF) {
                    status = -1;
                }
                if (g_cmn_info->nested_comments != 0) {
                    // At depth 256 the first closing delimiter decrements
                    // twice, closing a 256-deep nested comment one delimiter
                    // early.
                    if (g_comment_depth == SHCFRT_COMMENT_OVERFLOW) {
                        --g_comment_depth;
                    }
                    --g_comment_depth;
                    if (g_comment_depth == 0) {
                        done = 1;
                    }
                    ++g_lex_ptr;
                    if (done != 1 && refill_src_line() == SHCFRT_LINE_EOF) {
                        status = -1;
                    }
                } else {
                    done = 1;
                }
            } else {
                g_lex_ptr += get_mb_char_bytes((int)*g_lex_ptr);
                if (refill_src_line() == SHCFRT_LINE_EOF) {
                    status = -1;
                }
            }
        }
        if (done == 0) {
            report_cmn_message(g_cur_file_ctx->file_rec->name,
                               g_cur_file_ctx->line_no,
                               SHCFRT_MSG_UNCLOSED_COMMENT, 0);
        } else if (g_cmn_info->nested_comments == 0) {
            ++g_lex_ptr;
        }
        g_lex_mode = SHCFRT_LEX_NORMAL;
        return status;
#if SHC_RELEASE >= 5101
    } else if (*g_lex_ptr == '/' && g_lex_ptr[1] == '/') {
        g_lex_ptr += 2;
        while (done == 0 && status == 0) {
            if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_COMMENT_DELIMITER, "/*");
                ++g_lex_ptr;
            } else if (*g_lex_ptr == '*' && g_lex_ptr[1] == '/') {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_COMMENT_DELIMITER, "*/");
                ++g_lex_ptr;
            } else if (*g_lex_ptr != '\n') {
                if (refill_src_line() == SHCFRT_LINE_EOF) {
                    status = -1;
                } else {
                    g_lex_ptr += get_mb_char_bytes((int)*g_lex_ptr);
                }
            } else {
                done = 1;
            }
        }
        g_lex_mode = SHCFRT_LEX_NORMAL;
        return status;
    }
#if !defined(_MSC_VER) || defined(__clang__)
    // Callers enter only on a comment delimiter; return a sentinel for host
    // and Clang checks where Windows cl.exe falls off the unreachable end.
    return -1;
#endif
#endif
}

int SHC_CDECL skip_whitespace(void)
{
    int status;

    status = 0;
    g_lex_mode = SHCFRT_LEX_SPACE;
    if (refill_src_line() == SHCFRT_LINE_EOF) {
        status = -1;
    }
    while (status == 0 && g_cur_char_class == SHCFRT_CHAR_SPACE &&
           *g_lex_ptr != '\n') {
        ++g_lex_ptr;
        if (refill_src_line() == SHCFRT_LINE_EOF) {
            status = -1;
        }
    }
    g_lex_mode = SHCFRT_LEX_NORMAL;
    return status;
}

void SHC_CDECL scan_number(void)
{
    char *endp;
    unsigned char *fp_val;
    int hex_ndig;

    g_lex_mode = SHCFRT_LEX_NUMBER;
    if (*g_lex_ptr == '.') {
        g_num_start = g_lex_ptr;
        scan_float_part();
    } else {
        if (*g_lex_ptr != '0') {
            g_num_start = g_lex_ptr;
            g_num_kind = SHCFRT_NUM_DECIMAL;
            while (g_cur_char_class == SHCFRT_CHAR_DIGIT) {
                ++g_lex_ptr;
                refill_src_line();
            }
            g_num_end = g_lex_ptr;
        } else {
            while (*g_lex_ptr == '0') {
                ++g_lex_ptr;
                refill_src_line();
            }
            if (*g_lex_ptr != 'x' && *g_lex_ptr != 'X') {
                if (g_cur_char_class == SHCFRT_CHAR_DIGIT) {
                    // Leading 0 followed by '8' or '9' records g_num_end
                    // before the non-octal digit and continues scanning digits
                    // only in case '.' or 'e'/'E' makes the token floating.
                    g_num_start = g_lex_ptr - 1;
                    while (g_cur_char_class == SHCFRT_CHAR_DIGIT &&
                           *g_lex_ptr <= '7') {
                        ++g_lex_ptr;
                        refill_src_line();
                    }
                    g_num_end = g_lex_ptr;
                    g_num_kind = SHCFRT_NUM_OCTAL;
                    while (g_cur_char_class == SHCFRT_CHAR_DIGIT) {
                        ++g_lex_ptr;
                        refill_src_line();
                    }
                } else {
                    g_num_start = g_lex_ptr - 1;
                    g_num_end = g_lex_ptr;
                    g_num_kind = SHCFRT_NUM_OCTAL;
                }
            } else {
                g_num_start = g_lex_ptr - 1;
                hex_ndig = 0;
                g_num_kind = SHCFRT_NUM_HEX;
                ++g_lex_ptr;
                refill_src_line();
                while ((*g_lex_ptr >= 'A' && *g_lex_ptr <= 'F') ||
                       (*g_lex_ptr >= 'a' && *g_lex_ptr <= 'f') ||
                       g_cur_char_class == SHCFRT_CHAR_DIGIT) {
                    ++g_lex_ptr;
                    refill_src_line();
                    ++hex_ndig;
                }
                if (hex_ndig == 0) {
                    g_num_kind = SHCFRT_NUM_OCTAL;
                    --g_lex_ptr;
                }
                g_num_end = g_lex_ptr;
            }
        }
        if (g_num_kind == SHCFRT_NUM_OCTAL ||
            g_num_kind == SHCFRT_NUM_DECIMAL) {
            scan_float_part();
        }
    }
    if (g_num_kind == SHCFRT_NUM_FLOAT) {
        g_fp_err_code = 0;
        fp_val = parse_float_literal(g_num_start, &endp);
        // parse_float_literal never produces 0x4b4, 0x4ba, or 0x4c4.
        if (g_fp_err_code == SHCFRT_FP_RANGE ||
            g_fp_err_code == SHCFRT_FP_OVERFLOW || g_fp_err_code == 0x4b4 ||
            g_fp_err_code == SHCFRT_FP_EXP_RANGE || g_fp_err_code == 0x4ba) {
            if (g_kw_suppress_flag != 1) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   MSG_FLOAT_LIT_OVERFLOW, 0);
            }
        } else if (g_fp_err_code == SHCFRT_FP_UNDERFLOW ||
                   g_fp_err_code == 0x4c4) {
            if (g_kw_suppress_flag != 1) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   MSG_FLOAT_LIT_UNDERFLOW, 0);
            }
        } else if (g_fp_err_code == SHCFRT_FP_TOO_MANY_DIGITS) {
            if (g_kw_suppress_flag != 1) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_FLOAT_DIGITS, 0);
            }
        }
        g_scan_tok->expr_flags |= SHCFRT_EXPR_START;
        g_scan_tok->lit_kind = SHCFRT_FLOAT;
        if (*g_lex_ptr == 'F' || *g_lex_ptr == 'f') {
#if SHC_RELEASE >= 5103
            if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_DOUBLE) {
                c_memmove(g_scan_tok->fp.bytes, fp_val, 8);
            } else {
                c_memmove(g_scan_tok->fp.bytes, fp_val, 4);
            }
#else
            c_memmove(g_scan_tok->fp.bytes, fp_val, 4);
#endif
            g_scan_tok->const_type = TB_FLOAT;
            ++g_lex_ptr;
            refill_src_line();
        } else if (*g_lex_ptr == 'L' || *g_lex_ptr == 'l') {
            c_memmove(g_scan_tok->fp.bytes, fp_val, 12);
            g_scan_tok->const_type = TB_LDOUBLE;
            ++g_lex_ptr;
            refill_src_line();
        } else {
            c_memmove(g_scan_tok->fp.bytes, fp_val, 8);
            g_scan_tok->const_type = TB_DOUBLE;
        }
    } else {
        g_scan_tok->lit_kind = SHCFRT_INTEGER;
        g_scan_tok->expr_flags |= SHCFRT_EXPR_START;
        g_lex_ptr = g_num_end;
        g_fp_err_code = 0;
        g_scan_tok->int_val = parse_int_str(g_num_start, &endp, 0);
        if (g_fp_err_code == SHCFRT_INT_ERR_RANGE && g_kw_suppress_flag != 1) {
            report_cmn_message(g_cur_file_ctx->file_rec->name,
                               g_cur_file_ctx->line_no,
                               SHCFRT_MSG_INTEGER_OVERFLOW, 0);
        }
        g_scan_tok->const_type = TB_INT;
        if (g_scan_tok->int_val < 0) {
            g_scan_tok->const_type = TB_UINT;
        }
        if (*g_lex_ptr == 'U' || *g_lex_ptr == 'u') {
            ++g_lex_ptr;
            refill_src_line();
            if (*g_lex_ptr == 'L' || *g_lex_ptr == 'l') {
                g_scan_tok->const_type = TB_ULONG;
                ++g_lex_ptr;
                refill_src_line();
            } else {
                g_scan_tok->const_type = TB_UINT;
            }
        } else if (*g_lex_ptr == 'L' || *g_lex_ptr == 'l') {
            ++g_lex_ptr;
            refill_src_line();
            if (*g_lex_ptr == 'U' || *g_lex_ptr == 'u') {
                g_scan_tok->const_type = TB_ULONG;
                ++g_lex_ptr;
                refill_src_line();
            } else if (g_scan_tok->int_val < 0) {
                g_scan_tok->const_type = TB_ULONG;
            } else {
                g_scan_tok->const_type = TB_LONG;
            }
        }
    }
    g_lex_mode = SHCFRT_LEX_NORMAL;
}

void SHC_CDECL scan_float_part(void)
{
    g_float_flags = 0;
    if (*g_lex_ptr == '.') {
        g_float_flags = SHCFRT_FLOAT_POINT;
        ++g_lex_ptr;
        refill_src_line();
        while (g_cur_char_class == SHCFRT_CHAR_DIGIT) {
            ++g_lex_ptr;
            refill_src_line();
        }
    }
    if (*g_lex_ptr == 'E' || *g_lex_ptr == 'e') {
        ++g_lex_ptr;
        refill_src_line();
        if (*g_lex_ptr == '+' || *g_lex_ptr == '-') {
            g_float_flags |= SHCFRT_FLOAT_EXP_SIGN;
            ++g_lex_ptr;
            refill_src_line();
        }
        if (g_cur_char_class == SHCFRT_CHAR_DIGIT) {
            g_float_flags = SHCFRT_FLOAT_EXPONENT;
            do {
                ++g_lex_ptr;
                refill_src_line();
            } while (g_cur_char_class == SHCFRT_CHAR_DIGIT);
        } else {
            if ((g_float_flags & SHCFRT_FLOAT_EXP_SIGN) != 0) {
                --g_lex_ptr;
            }
            --g_lex_ptr;
            refill_src_line();
        }
    }
    if ((g_float_flags & FLOAT_POINT_OR_EXPONENT) != 0) {
        g_num_kind = SHCFRT_NUM_FLOAT;
        g_num_end = g_lex_ptr;
    }
}

void SHC_CDECL scan_char_lit(void)
{
#if defined(_MSC_VER)
    char ch_buf;
    int count;
#else
    // An unknown escape before a multibyte lead byte copies up to 3 bytes into
    // g_char_esc_dst even though only the first byte packs into int_val.
    char ch_buf[3];
    int count;
#endif

    count = 0;
    g_lex_mode = SHCFRT_LEX_CHAR;
#if defined(_MSC_VER)
    g_char_esc_dst = &ch_buf;
#else
    g_char_esc_dst = ch_buf;
#endif
    ++g_lex_ptr;
    refill_src_line();
    g_scan_tok->int_val = 0;
    while (*g_lex_ptr != '\'' && *g_lex_ptr != '\n' && count < 4) {
        if (*g_lex_ptr == '\\') {
            ++g_lex_ptr;
            refill_src_line();
            parse_escape_seq();
            g_scan_tok->int_val =
                (int)(((unsigned int)g_scan_tok->int_val << 8) +
                      (*g_char_esc_dst & 0xff));
        } else {
            g_scan_tok->int_val =
                (int)(((unsigned int)g_scan_tok->int_val << 8) +
                      (*g_lex_ptr & 0xff));
        }
        ++count;
        ++g_lex_ptr;
        refill_src_line();
    }
    if (*g_lex_ptr != '\'') {
        while (*g_lex_ptr != '\'' && *g_lex_ptr != '\n') {
            ++g_lex_ptr;
            refill_src_line();
        }
        if (*g_lex_ptr == '\'') {
            if (g_kw_suppress_flag != 1) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_CHAR_CONST_TOO_LONG, 0);
            }
        } else {
            if (g_kw_suppress_flag != 1) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_UNCLOSED_CHAR_CONST, 0);
            }
        }
    } else {
        if (count == 0) {
            if (g_kw_suppress_flag != 1) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_EMPTY_CHAR_CONST, 0);
            }
        } else if (count > 1) {
            if (g_kw_suppress_flag != 1) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_MULTICHAR_CONST, 0);
            }
        }
    }
    if (*g_lex_ptr == '\'') {
        ++g_lex_ptr;
        refill_src_line();
    }
    // An empty character literal leaves count at 0, so the original shifts 0
    // by 32. The 32-bit x86 shift masks that count to 0. In C the shift is
    // undefined, so the native build skips it. VC6 builds the originals of
    // R04 and later only from shifts by 3. With multiplications by 8, it
    // emits 427 bytes instead of 416. VC4.1 builds either.
#if !defined(_MSC_VER)
    if (count != 0 && count < 4) {
#else
    if (((4 - count) << 3) != 0) {
#endif
        g_scan_tok->int_val =
            (int)((unsigned int)g_scan_tok->int_val << ((4 - count) << 3));
        g_scan_tok->int_val >>= (4 - count) << 3;
    }
    g_scan_tok->expr_flags |= SHCFRT_EXPR_START;
    g_scan_tok->lit_kind = SHCFRT_CHAR;
    g_scan_tok->const_type = TB_INT;
    g_lex_mode = SHCFRT_LEX_NORMAL;
}

void SHC_CDECL scan_ident(void)
{
    int done;
    int i;

    g_lex_mode = SHCFRT_LEX_IDENT;
    done = 0;
    g_ident_len = 0;
    while (g_ident_len <= SHCFRT_IDENT_MAX && done == 0) {
        if (g_cur_char_class == SHCFRT_CHAR_LETTER ||
            g_cur_char_class == SHCFRT_CHAR_DIGIT) {
            g_ident_buf[g_ident_len] = *g_lex_ptr;
            ++g_lex_ptr;
            refill_src_line();
        } else {
            done = 1;
        }
        ++g_ident_len;
    }
    if (done != 0) {
        --g_ident_len;
    } else {
        g_ident_len = SHCFRT_IDENT_MAX;
    }
    for (i = g_ident_len; i < ((g_ident_len + 3) & ~3); ++i) {
        g_ident_buf[i] = '\0';
    }
    if (done != 1) {
        if (g_kw_suppress_flag != 1) {
            report_cmn_message(g_cur_file_ctx->file_rec->name,
                               g_cur_file_ctx->line_no,
                               SHCFRT_MSG_IDENTIFIER_TRUNCATED, 0);
        }
        while (g_cur_char_class == SHCFRT_CHAR_DIGIT ||
               g_cur_char_class == SHCFRT_CHAR_LETTER) {
            ++g_lex_ptr;
            refill_src_line();
        }
    }
    g_lex_mode = SHCFRT_LEX_NORMAL;
}
