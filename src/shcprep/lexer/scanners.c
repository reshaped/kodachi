// One scanner for each kind of token but the operators.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_fp.h"
#include "shcprep_io.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

#include <string.h>

#define IS_HEX(ch)                                                             \
    (((ch) >= '0' && (ch) <= '9') || ((ch) >= 'A' && (ch) <= 'F') ||           \
     ((ch) >= 'a' && (ch) <= 'f'))

int SHC_CDECL skip_comment(void)
{
    int status;
    int done;

    g_lex_mode = SHCPREP_LEX_COMMENT;
    done = 0;
    status = 0;
    if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
        if (g_cmn_info->cpp_info->preprocessor == 1) {
            if (g_in_macro_expansion != 1) {
                emit_pp_raw_line(g_cur_line_buf,
                                 (int)(g_lex_ptr - g_cur_line_buf), 0,
                                 SHCPREP_PP_TEXT);
                emit_pp_raw_line(g_str_space, 1, 0, SHCPREP_PP_TEXT);
            }
            g_cur_line_buf = g_lex_ptr + 2;
        }
        g_lex_ptr += 2;
        if (g_cmn_info->nested_comments) {
            g_comment_depth = 1;
        }
        if (advance_lex_char() == -1) {
            status = -1;
        }
        while (done == 0 && status == 0) {
            if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                ++g_lex_ptr;
                if (g_cmn_info->cpp_info->preprocessor == 1) {
                    g_cur_line_buf = g_lex_ptr;
                }
                if (advance_lex_char() == -1) {
                    status = -1;
                }
                if (g_cmn_info->nested_comments) {
                    if (g_comment_depth <= SHCPREP_COMMENT_OVERFLOW - 1) {
                        ++g_comment_depth;
                        if (g_comment_depth == SHCPREP_COMMENT_OVERFLOW) {
                            REPORT_LINE(SHCPREP_MSG_COMMENT_DEPTH, 0);
                        }
                    }
                    ++g_lex_ptr;
                    if (g_cmn_info->cpp_info->preprocessor == 1) {
                        g_cur_line_buf = g_lex_ptr;
                    }
                    if (advance_lex_char() == -1) {
                        status = -1;
                    }
                } else {
                    REPORT_LINE(SHCPREP_MSG_COMMENT_DELIMITER,
                                g_str_comment_open);
                }
            } else if (*g_lex_ptr == '*' && g_lex_ptr[1] == '/') {
                if (g_cmn_info->cpp_info->preprocessor == 1) {
                    g_cur_line_buf = g_lex_ptr + 2;
                }
                ++g_lex_ptr;
                if (advance_lex_char() == -1) {
                    status = -1;
                }
                if (g_cmn_info->nested_comments) {
                    if (g_comment_depth == SHCPREP_COMMENT_OVERFLOW) {
                        --g_comment_depth;
                    }
                    --g_comment_depth;
                    if (g_comment_depth == 0) {
                        done = 1;
                    }
                    ++g_lex_ptr;
                    if (done != 1 && advance_lex_char() == -1) {
                        status = -1;
                    }
                } else {
                    done = 1;
                }
            } else {
                g_lex_ptr += get_mb_char_bytes(*g_lex_ptr);
                if (g_cmn_info->cpp_info->preprocessor == 1 &&
                    *g_lex_ptr == '\n') {
                    g_cur_line_buf = g_lex_ptr;
                }
                if (advance_lex_char() == -1) {
                    status = -1;
                }
            }
        }
        if (done == 0) {
            REPORT_LINE(SHCPREP_MSG_UNCLOSED_COMMENT, 0);
        } else if (g_cmn_info->nested_comments == 0) {
            ++g_lex_ptr;
        }
        g_lex_mode = 0;
        return status;
    }
    if (*g_lex_ptr == '/' && g_lex_ptr[1] == '/') {
        if (g_cmn_info->cpp_info->preprocessor == 1 &&
            g_in_macro_expansion != 1) {
            emit_pp_raw_line(g_cur_line_buf, (int)(g_lex_ptr - g_cur_line_buf),
                             0, SHCPREP_PP_TEXT);
            emit_pp_raw_line(g_str_space, 1, 0, SHCPREP_PP_TEXT);
        }
        g_lex_ptr += 2;
        while (done == 0 && status == 0) {
            if (*g_lex_ptr == '/' && g_lex_ptr[1] == '*') {
                REPORT_LINE(SHCPREP_MSG_COMMENT_DELIMITER, g_str_comment_open);
                ++g_lex_ptr;
            } else if (*g_lex_ptr == '*' && g_lex_ptr[1] == '/') {
                REPORT_LINE(SHCPREP_MSG_COMMENT_DELIMITER, g_str_comment_close);
                ++g_lex_ptr;
            } else if (*g_lex_ptr != '\n') {
                if (advance_lex_char() == -1) {
                    status = -1;
                } else {
                    g_lex_ptr += get_mb_char_bytes(*g_lex_ptr);
                }
            } else {
                done = 1;
                if (g_cmn_info->cpp_info->preprocessor == 1) {
                    g_cur_line_buf = g_lex_ptr;
                }
            }
        }
        g_lex_mode = 0;
        return status;
    }
#if !defined(_MSC_VER)
    // Callers establish the opening delimiter. The original returns no
    // value on this unreachable path.
    return status;
#endif
}

int SHC_CDECL skip_whitespace(void)
{
    int status;

    status = 0;
    g_lex_mode = SHCPREP_LEX_WHITESPACE;
    if (advance_lex_char() == -1) {
        status = -1;
    }
    while (status == 0 && g_cur_char_class == SHCPREP_CLASS_SPACE &&
           *g_lex_ptr != '\n') {
        ++g_lex_ptr;
        if (advance_lex_char() == -1) {
            status = -1;
        }
    }
    g_lex_mode = 0;
    return status;
}

#define NUM_DECIMAL 1
#define NUM_OCTAL 2
#define NUM_HEX 3
#define NUM_FLOAT 4

// A sign without exponent digits survives only in g_float_flags.
#define FLOAT_POINT 1
#define FLOAT_EXPONENT 2
#define FLOAT_SIGN 4

#define NUMBER_TAIL()                                                          \
    (g_cur_char_class == SHCPREP_CLASS_DIGIT ||                                \
     g_cur_char_class == SHCPREP_CLASS_LETTER ||                               \
     (g_cur_char_class == SHCPREP_CLASS_PUNCT && *g_lex_ptr == '.'))

void SHC_CDECL scan_number(void)
{
    char *end;
    unsigned char *bytes;
    int digits;

    g_lex_mode = SHCPREP_LEX_NUMBER;
    if (*g_lex_ptr == '.') {
        g_num_start = g_lex_ptr;
        scan_float_part();
    } else {
        if (*g_lex_ptr != '0') {
            g_num_start = g_lex_ptr;
            g_num_kind = NUM_DECIMAL;
            while (g_cur_char_class == SHCPREP_CLASS_DIGIT) {
                NEXT_BYTE();
            }
            g_num_end = g_lex_ptr;
        } else {
            // Only the last leading zero reaches the conversion.
            while (*g_lex_ptr == '0') {
                NEXT_BYTE();
            }
            if (*g_lex_ptr != 'x' && *g_lex_ptr != 'X') {
                if (g_cur_char_class == SHCPREP_CLASS_DIGIT) {
                    g_num_start = g_lex_ptr - 1;
                    while (g_cur_char_class == SHCPREP_CLASS_DIGIT &&
                           *g_lex_ptr <= '7') {
                        NEXT_BYTE();
                    }
                    g_num_end = g_lex_ptr;
                    g_num_kind = NUM_OCTAL;
                    // An 8 or 9 can belong to a floating constant.
                    while (g_cur_char_class == SHCPREP_CLASS_DIGIT) {
                        NEXT_BYTE();
                    }
                } else {
                    g_num_start = g_lex_ptr - 1;
                    g_num_end = g_lex_ptr;
                    g_num_kind = NUM_OCTAL;
                }
            } else {
                g_num_start = g_lex_ptr - 1;
                digits = 0;
                g_num_kind = NUM_HEX;
                NEXT_BYTE();
                while ((*g_lex_ptr >= 'A' && *g_lex_ptr <= 'F') ||
                       (*g_lex_ptr >= 'a' && *g_lex_ptr <= 'f') ||
                       g_cur_char_class == SHCPREP_CLASS_DIGIT) {
                    NEXT_BYTE();
                    ++digits;
                }
                if (digits == 0) {
                    g_num_kind = NUM_OCTAL;
                    --g_lex_ptr;
                }
                g_num_end = g_lex_ptr;
            }
        }
        if (g_num_kind == NUM_OCTAL || g_num_kind == NUM_DECIMAL) {
            scan_float_part();
        }
    }

    if (g_num_kind == NUM_FLOAT) {
        g_fp_err_code = 0;
        bytes = parse_float_literal(g_num_start, &end);
        if (g_fp_err_code == SHCPREP_FP_RANGE ||
            g_fp_err_code == SHCPREP_FP_OVERFLOW ||
            g_fp_err_code == SHCPREP_FP_OVERFLOW_1204 ||
            g_fp_err_code == SHCPREP_FP_EXP_OVERFLOW ||
            g_fp_err_code == SHCPREP_FP_OVERFLOW_1210) {
            if (g_scan_form != SHCPREP_SCAN_SPELLING) {
                REPORT_LINE(SHCPREP_MSG_FLOAT_OVERFLOW, 0);
            }
        } else if (g_fp_err_code == SHCPREP_FP_UNDERFLOW ||
                   g_fp_err_code == SHCPREP_FP_UNDERFLOW_1220) {
            if (g_scan_form != SHCPREP_SCAN_SPELLING) {
                REPORT_LINE(SHCPREP_MSG_FLOAT_UNDERFLOW, 0);
            }
        } else if (g_fp_err_code == SHCPREP_FP_TOO_MANY_DIGITS) {
            if (g_scan_form != SHCPREP_SCAN_SPELLING) {
                REPORT_LINE(SHCPREP_MSG_MANTISSA_TOO_LONG, 0);
            }
        }
        g_scan_tok->conc = SHCPREP_CONST_FLOAT;
        if (*g_lex_ptr == 'F' || *g_lex_ptr == 'f') {
#if SHC_RELEASE >= 5103
            if (g_cmn_info->fpu_precision == SHCPREP_PRECISION_DOUBLE) {
                c_memmove(g_scan_tok->fp_bytes, bytes, 8);
            } else {
                c_memmove(g_scan_tok->fp_bytes, bytes, 4);
            }
#else
            c_memmove(g_scan_tok->fp_bytes, bytes, 4);
#endif
            g_scan_tok->codc = SHCPREP_TYPE_FLOAT;
            NEXT_BYTE();
        } else if (*g_lex_ptr == 'L' || *g_lex_ptr == 'l') {
            c_memmove(g_scan_tok->fp_bytes, bytes, 12);
            g_scan_tok->codc = SHCPREP_TYPE_LONG_DOUBLE;
            NEXT_BYTE();
        } else {
            c_memmove(g_scan_tok->fp_bytes, bytes, 8);
            g_scan_tok->codc = SHCPREP_TYPE_DOUBLE;
        }
    } else {
        g_scan_tok->conc = SHCPREP_CONST_INT;
        g_lex_ptr = g_num_end;
        g_fp_err_code = 0;
        g_scan_tok->int_val = parse_int_str(g_num_start, &end, 0);
        if (g_fp_err_code == SHCPREP_FP_RANGE &&
            g_scan_form != SHCPREP_SCAN_SPELLING) {
            REPORT_LINE(SHCPREP_MSG_INT_OVERFLOW, 0);
        }

        // A set sign bit puts the magnitude beyond the signed range.
        g_scan_tok->codc = SHCPREP_TYPE_INT;
        if (g_scan_tok->int_val < 0) {
            g_scan_tok->codc = SHCPREP_TYPE_UINT;
        }
        if (*g_lex_ptr == 'U' || *g_lex_ptr == 'u') {
            NEXT_BYTE();
            if (*g_lex_ptr == 'L' || *g_lex_ptr == 'l') {
                g_scan_tok->codc = SHCPREP_TYPE_ULONG;
                NEXT_BYTE();
            } else {
                g_scan_tok->codc = SHCPREP_TYPE_UINT;
            }
        } else if (*g_lex_ptr == 'L' || *g_lex_ptr == 'l') {
            NEXT_BYTE();
            if (*g_lex_ptr == 'U' || *g_lex_ptr == 'u') {
                g_scan_tok->codc = SHCPREP_TYPE_ULONG;
                NEXT_BYTE();
            } else if (g_scan_tok->int_val < 0) {
                g_scan_tok->codc = SHCPREP_TYPE_ULONG;
            } else {
                g_scan_tok->codc = SHCPREP_TYPE_LONG;
            }
        }
    }

    advance_lex_char();
    if (NUMBER_TAIL()) {
        g_scan_tok->invalf = 1;
    }
    while (NUMBER_TAIL()) {
        if (*g_lex_ptr == 'e' || *g_lex_ptr == 'E') {
            NEXT_BYTE();
            if (g_cur_char_class == SHCPREP_CLASS_PUNCT &&
                (*g_lex_ptr == '+' || *g_lex_ptr == '-')) {
                NEXT_BYTE();
            }
        } else {
            NEXT_BYTE();
        }
    }
    g_lex_mode = 0;
}

void SHC_CDECL scan_float_part(void)
{
    g_float_flags = 0;
    if (*g_lex_ptr == '.') {
        g_float_flags = FLOAT_POINT;
        NEXT_BYTE();
        while (g_cur_char_class == SHCPREP_CLASS_DIGIT) {
            NEXT_BYTE();
        }
    }
    if (*g_lex_ptr == 'E' || *g_lex_ptr == 'e') {
        NEXT_BYTE();
        if (*g_lex_ptr == '+' || *g_lex_ptr == '-') {
            g_float_flags |= FLOAT_SIGN;
            NEXT_BYTE();
        }
        if (g_cur_char_class == SHCPREP_CLASS_DIGIT) {
            g_float_flags = FLOAT_EXPONENT;
            do {
                NEXT_BYTE();
            } while (g_cur_char_class == SHCPREP_CLASS_DIGIT);
        } else {
            if ((g_float_flags & FLOAT_SIGN) != 0) {
                --g_lex_ptr;
            }
            --g_lex_ptr;
            advance_lex_char();
        }
    }
    if ((g_float_flags & (FLOAT_POINT | FLOAT_EXPONENT)) != 0) {
        g_num_kind = NUM_FLOAT;
        g_num_end = g_lex_ptr;
    }
}

int SHC_CDECL parse_hex_escape(void)
{
    int value;
    int done;
    int overflow;
    char ch;
    int digit;

    value = 0;
    done = 0;
    overflow = 0;
    do {
        ch = *g_lex_ptr;
        if (IS_HEX(ch)) {
            if (ch >= '0' && ch <= '9') {
                digit = ch - '0';
            } else if (ch >= 'A' && ch <= 'F') {
                digit = ch - ('A' - 10);
            } else {
                digit = ch - ('a' - 10);
            }
            // A long escape may wrap even after the first overflow.
            value = (int)(((unsigned int)value << 4) + digit);
            if (overflow == 0 && value > 0xff) {
                overflow = 1;
            }
            ++g_lex_ptr;
            advance_lex_char();
        } else {
            done = 1;
        }
    } while (done == 0);
    if (overflow == 1) {
        REPORT_LINE(SHCPREP_MSG_ESCAPE_OVERFLOW, 0);
    }
    return value;
}

int SHC_CDECL parse_octal_escape(void)
{
    int value;
    int count;
    int done;
    char ch;

    value = 0;
    done = 0;
    for (count = 0; count < 3 && done == 0; ++count) {
        ch = *g_lex_ptr;
        if (ch >= '0' && ch <= '7') {
            value = value * 8 + ch - '0';
            ++g_lex_ptr;
            advance_lex_char();
        } else {
            done = 1;
        }
    }
    if (value > 0xff) {
        REPORT_LINE(SHCPREP_MSG_ESCAPE_OVERFLOW, 0);
    }
    return value;
}

int SHC_CDECL parse_escape_seq(void)
{
    char *out;
    char ch;

    if (g_lex_mode == SHCPREP_LEX_CHAR) {
        out = g_char_esc_dst;
    } else {
        out = g_str_lit_ptr;
    }
    if (g_cur_char_class == SHCPREP_CLASS_PUNCT) {
        ch = *g_lex_ptr;
        if (ch == '\'') {
            *out = '\'';
            return 0;
        }
        if (ch == '"') {
            *out = '"';
            return 0;
        }
        if (ch == '?') {
            *out = '?';
            return 0;
        }
        if (ch == '\\') {
            *out = '\\';
            return 0;
        }
        *out = ch;
        REPORT_LINE(SHCPREP_MSG_UNKNOWN_ESCAPE, 0);
        return 0;
    }

    if (g_cur_char_class == SHCPREP_CLASS_LETTER) {
        ch = *g_lex_ptr;
        if (ch == 'a') {
            *out = '\a';
            return 0;
        }
        if (ch == 'b') {
            *out = '\b';
            return 0;
        }
        if (ch == 'f') {
            *out = '\f';
            return 0;
        }
        if (ch == 'n') {
            *out = '\n';
            return 0;
        }
        if (ch == 'r') {
            *out = '\r';
            return 0;
        }
        if (ch == 't') {
            *out = '\t';
            return 0;
        }
        if (ch == 'v') {
            *out = '\v';
            return 0;
        }
        if (ch == 'x') {
            ++g_lex_ptr;
            advance_lex_char();
            ch = *g_lex_ptr;
            if (IS_HEX(ch)) {
                *out = (char)parse_hex_escape();
                --g_lex_ptr;
                return 0;
            }
            --g_lex_ptr;
            *out = *g_lex_ptr;
            REPORT_LINE(SHCPREP_MSG_UNKNOWN_ESCAPE, 0);
            return 0;
        }
        REPORT_LINE(SHCPREP_MSG_UNKNOWN_ESCAPE, 0);
        *out = *g_lex_ptr;
        return 0;
    }

    if (g_cur_char_class == SHCPREP_CLASS_DIGIT) {
        ch = *g_lex_ptr;
        if (ch >= '0' && ch <= '7') {
            *out = (char)parse_octal_escape();
            --g_lex_ptr;
            return 0;
        }
        REPORT_LINE(SHCPREP_MSG_UNKNOWN_ESCAPE, 0);
        *out = *g_lex_ptr;
        return 0;
    }

    REPORT_LINE(SHCPREP_MSG_UNKNOWN_ESCAPE, 0);
    if (is_mb_lead_char(*g_lex_ptr)) {
        copy_mb_char(out, g_lex_ptr);
    } else {
        *out = *g_lex_ptr;
    }
    return 0;
}

#if SHC_RELEASE >= 5101
#define STRING_SPACE 0x10000
#else
#define STRING_SPACE (SHCPREP_STRING_LIMIT + 4)
#endif

void SHC_CDECL scan_string_lit(void)
{
    int pad;
    int remainder;

    g_lex_mode = SHCPREP_LEX_STRING;
    if (g_scan_form == SHCPREP_SCAN_SPELLING) {
        NEXT_BYTE();
        while (*g_lex_ptr != '"' && *g_lex_ptr != '\n') {
            if (*g_lex_ptr == '\\' &&
                (g_lex_ptr[1] == '"' || g_lex_ptr[1] == '\\')) {
                NEXT_BYTE();
            }
            g_lex_ptr += get_mb_char_bytes(*g_lex_ptr);
            advance_lex_char();
        }
        if (*g_lex_ptr == '"') {
            ++g_lex_ptr;
            // In string mode the end marker would start a multibyte
            // character. Only this case leaves string mode here.
            if (g_end_markers_enabled && SHCPREP_IS_END_MARKER(g_lex_ptr)) {
                g_lex_mode = 0;
            }
            advance_lex_char();
        }
        return;
    }

    if (g_str_concat_open == 1) {
        --g_str_concat_len;
        --g_str_lit_ptr;
    } else {
        g_str_concat_file_no = g_cur_file_ctx->file_node->tag;
        g_str_concat_line_no = get_src_line_num(g_lex_ptr);
        g_str_concat_list_no = get_list_line_num(g_lex_ptr);
        g_str_concat_buf = stock_malloc(STRING_SPACE);
        if (g_str_concat_buf == 0) {
            REPORT_LINE(SHC_MSG_MEMORY_OVERFLOW, 0);
            finish_and_exit(SHC_STAGE_STATUS_FATAL);
        } else {
            g_str_lit_ptr = g_str_concat_buf;
            g_str_concat_len = 0;
            g_str_concat_open = 1;
        }
    }

    NEXT_BYTE();
    while (*g_lex_ptr != '"' && *g_lex_ptr != '\n' &&
           g_str_concat_len <= SHCPREP_STRING_LIMIT) {
        if (*g_lex_ptr == '\\') {
            NEXT_BYTE();
            parse_escape_seq();
        } else if (is_mb_lead_char(*g_lex_ptr)) {
            copy_mb_char(g_str_lit_ptr, g_lex_ptr);
        } else {
            *g_str_lit_ptr = *g_lex_ptr;
        }
        g_str_concat_len += get_mb_char_bytes(*g_lex_ptr);
        g_str_lit_ptr += get_mb_char_bytes(*g_lex_ptr);
        g_lex_ptr += get_mb_char_bytes(*g_lex_ptr);
        advance_lex_char();
    }
    if (g_str_concat_len > SHCPREP_STRING_LIMIT) {
        REPORT_LINE(SHCPREP_MSG_STRING_TOO_LONG, 0);
        finish_and_exit(SHC_STAGE_STATUS_FATAL);
    } else {
        remainder = g_str_concat_len % 4;
        pad = 4 - remainder;
        if (pad > 0) {
            memset(g_str_lit_ptr, 0, pad);
        }
        ++g_str_concat_len;
        ++g_str_lit_ptr;
        if (*g_lex_ptr != '"') {
            if (g_scan_form != SHCPREP_SCAN_SPELLING) {
                REPORT_LINE(SHCPREP_MSG_UNCLOSED_STRING, 0);
            }
        } else {
            ++g_lex_ptr;
        }
    }
    g_lex_mode = 0;
    g_scan_tok->conc = SHCPREP_CONST_STRING;
    g_scan_tok->eof_flag = 0;
    g_scan_tok->text = g_str_concat_buf;
    g_scan_tok->len = g_str_concat_len;
}

#define CHARACTER_BYTES 4

void SHC_CDECL scan_char_lit(void)
{
#if defined(_MSC_VER)
    // The original addresses the single escaped byte at ESP + 3.
    char escaped;
    int count;

    g_char_esc_dst = &escaped;
#else
    // The decoder can copy a multibyte character on an unknown escape.
    // Only its first byte goes into the constant.
    char escaped[3];
    int count;

    g_char_esc_dst = escaped;
#endif
    count = 0;
    g_lex_mode = SHCPREP_LEX_CHAR;
    NEXT_BYTE();
    g_scan_tok->int_val = 0;
    while (*g_lex_ptr != '\'' && *g_lex_ptr != '\n' &&
           count < CHARACTER_BYTES) {
        if (*g_lex_ptr == '\\') {
            NEXT_BYTE();
            parse_escape_seq();
            g_scan_tok->int_val =
                (int)(((unsigned int)g_scan_tok->int_val << 8) +
                      ((int)*g_char_esc_dst & 0xff));
        } else {
            g_scan_tok->int_val =
                (int)(((unsigned int)g_scan_tok->int_val << 8) +
                      ((int)*g_lex_ptr & 0xff));
        }
        ++count;
        NEXT_BYTE();
    }

    if (*g_lex_ptr != '\'') {
        while (*g_lex_ptr != '\'' && *g_lex_ptr != '\n') {
            NEXT_BYTE();
        }
        if (*g_lex_ptr == '\'') {
            if (g_scan_form != SHCPREP_SCAN_SPELLING) {
                REPORT_LINE(SHCPREP_MSG_CHARACTER_TOO_LONG, 0);
            }
        } else if (g_scan_form != SHCPREP_SCAN_SPELLING) {
            REPORT_LINE(SHCPREP_MSG_UNCLOSED_CHARACTER, 0);
        }
    } else if (count == 0) {
        if (g_scan_form != SHCPREP_SCAN_SPELLING) {
            REPORT_LINE(SHCPREP_MSG_EMPTY_CHARACTER, 0);
        }
    } else if (count > 1) {
        if (g_scan_form != SHCPREP_SCAN_SPELLING) {
            REPORT_LINE(SHCPREP_MSG_MULTIBYTE_CONSTANT, 0);
        }
    }
    if (*g_lex_ptr == '\'') {
        NEXT_BYTE();
    }

    // An empty constant asks x86 to shift by 32, which leaves zero
    // unchanged. Avoid the out-of-range shift in the native build.
#if defined(_MSC_VER)
    if (((CHARACTER_BYTES - count) << 3) != 0) {
#else
    if (count != 0 && count != CHARACTER_BYTES) {
#endif
        g_scan_tok->int_val = (int)((unsigned int)g_scan_tok->int_val
                                    << ((CHARACTER_BYTES - count) << 3));
        g_scan_tok->int_val >>= (CHARACTER_BYTES - count) << 3;
    }
    g_scan_tok->conc = SHCPREP_CONST_CHAR;
    g_scan_tok->codc = SHCPREP_TYPE_INT;
    g_lex_mode = 0;
}

void SHC_CDECL scan_ident(void)
{
    int done;
    int i;

    g_lex_mode = SHCPREP_LEX_IDENT;
    done = 0;
    g_ident_len = 0;
    while (g_ident_len <= SHCPREP_MACRO_NAME_LIMIT && done == 0) {
        if (g_cur_char_class == SHCPREP_CLASS_LETTER ||
            g_cur_char_class == SHCPREP_CLASS_DIGIT) {
            g_ident_buf[g_ident_len] = *g_lex_ptr;
            NEXT_BYTE();
        } else {
            done = 1;
        }
        ++g_ident_len;
    }

    // The last pass counted either the terminator or the first extra
    // byte. Neither belongs to the stored spelling.
    if (done) {
        --g_ident_len;
    } else {
        g_ident_len = SHCPREP_MACRO_NAME_LIMIT;
    }
    for (i = g_ident_len; i < SHCPREP_WORD_BYTES(g_ident_len); ++i) {
        g_ident_buf[i] = 0;
    }
    if (done != 1) {
        if (g_scan_form != SHCPREP_SCAN_SPELLING) {
            REPORT_LINE(SHCPREP_MSG_IDENTIFIER_TRUNCATED, 0);
        }
        while (g_cur_char_class == SHCPREP_CLASS_DIGIT ||
               g_cur_char_class == SHCPREP_CLASS_LETTER) {
            NEXT_BYTE();
        }
    }
    g_lex_mode = 0;
}

#define KEYWORD (((shcprep_keyword_slot *)g_lookup_sym)->keyword)

// The token owns this copy. Both uses share lookup_ident's copy
// cursors and byte count.
#define COPY_IDENTIFIER(buf)                                                   \
    do {                                                                       \
        (buf) = stock_malloc(SHCPREP_WORD_BYTES(g_ident_len));                 \
        if ((buf) == 0) {                                                      \
            REPORT_LINE(SHC_MSG_MEMORY_OVERFLOW, 0);                           \
            finish_and_exit(SHC_STAGE_STATUS_FATAL);                           \
        }                                                                      \
        dst = (buf);                                                           \
        src = g_ident_buf;                                                     \
        for (i = 0; i < g_ident_len; ++i) {                                    \
            *dst = *src;                                                       \
            ++dst;                                                             \
            ++src;                                                             \
        }                                                                      \
        while (i < SHCPREP_WORD_BYTES(g_ident_len)) {                          \
            *dst++ = 0;                                                        \
            ++i;                                                               \
        }                                                                      \
    } while (0)

void SHC_CDECL lookup_ident(void)
{
    shcprep_op_desc *desc;
    char *dst;
    char *src;
    int i;
    char *name;

    g_lex_mode = SHCPREP_LEX_IDENT;
    g_scan_tok->hash = hash_identifier(g_ident_buf, g_ident_len);
    if (g_scan_lookup == SHCPREP_FIND_MACROS) {
        g_scan_tok->symbol = lookup_symbol(g_scan_tok->hash, SHCPREP_SYM_BOTH,
                                           g_ident_buf, g_ident_len, 0);
    } else {
        g_scan_tok->symbol = lookup_symbol(
            g_scan_tok->hash, SHCPREP_SYM_KEYWORD, g_ident_buf, g_ident_len, 0);
    }
    g_lookup_sym = g_scan_tok->symbol;
    if (g_scan_tok->symbol != 0) {
        if (g_lookup_sym->kind == SHCPREP_SYM_MACRO) {
            // A macro precedes the keyword of the same name. The first
            // matching symbol links directly back to its bucket.
            g_scan_tok->varc = SHCPREP_WORD_MACRO;
            g_scan_tok->text = g_lookup_sym->back.bucket->name;
            g_scan_tok->len = g_lookup_sym->back.bucket->name_len;
        } else if (g_lookup_sym->kind == SHCPREP_SYM_KEYWORD) {
            if (g_scan_sub_mode == SHCPREP_SCAN_SUBTOKEN &&
                g_scan_form == SHCPREP_SCAN_SPELLING) {
                if (KEYWORD.dir_op == SHCPREP_DIR_DEFINED) {
                    g_scan_tok->pcdc = SHCPREP_DEFINED;
                } else if (KEYWORD.dir_op != 0) {
                    g_scan_tok->pcdc = SHCPREP_DIRECTIVE_NAME;
                    g_scan_tok->keyc = KEYWORD.dir_op;
                }
                g_scan_tok->text = g_ident_buf;
                g_scan_tok->len = g_ident_len;
                copy_dwords(&KEYWORD.kw_word0, &g_scan_tok->varc, 1);
                copy_dwords(KEYWORD.u.kw_words, &g_scan_tok->assc, 2);
                g_scan_tok->kw_code = KEYWORD.kw_code;
                g_scan_tok->kw_index = KEYWORD.kw_index;
                if (g_scan_tok->kw_index != 0) {
                    g_scan_tok->varc = SHCPREP_WORD_ALT_OP;
                } else {
                    g_scan_tok->varc = SHCPREP_WORD_KEYWORD;
                }
            } else if ((KEYWORD.flags & SHCPREP_KW_ENABLED) == 0) {
                g_scan_tok->varc = SHCPREP_WORD_IDENT;
                // This path already has a nonnull keyword. Its second
                // kind test therefore always selects g_ident_buf.
                if (g_scan_tok->symbol != 0 &&
                    (KEYWORD.flags & SHCPREP_KW_COPY_NAME) == 0) {
                    g_lookup_sym = g_scan_tok->symbol;
                    if (g_lookup_sym->kind != SHCPREP_SYM_KEYWORD) {
                        g_scan_tok->text = KEYWORD.u.ident.rec->name;
                        g_scan_tok->len = g_ident_len;
                    } else {
                        g_scan_tok->text = g_ident_buf;
                        g_scan_tok->len = g_ident_len;
                    }
                } else if (g_scan_form != SHCPREP_SCAN_SPELLING) {
                    COPY_IDENTIFIER(g_scan_tok->text);
                    g_scan_tok->len = g_ident_len;
                }
            } else if (KEYWORD.kw_index != 0) {
                desc = get_alt_op_desc(KEYWORD.kw_index);
                copy_dwords(desc, &g_scan_tok->artc, 3);
                copy_dwords(&desc->sidc, &g_scan_tok->sidc, 1);
                g_scan_tok->kw_index = KEYWORD.kw_index;
                g_scan_tok->kw_code = KEYWORD.kw_code;
                g_scan_tok->op_code = desc->op_code;
                g_scan_tok->varc = SHCPREP_WORD_ALT_OP;
            } else {
                copy_dwords(&KEYWORD.kw_word0, &g_scan_tok->varc, 1);
                copy_dwords(KEYWORD.u.kw_words, &g_scan_tok->assc, 2);
                g_scan_tok->kw_index = KEYWORD.kw_index;
                g_scan_tok->kw_code = KEYWORD.kw_code;
                g_scan_tok->varc = SHCPREP_WORD_KEYWORD;
            }
        } else {
            // lookup_symbol rejects every other kind before returning.
            g_scan_tok->varc = SHCPREP_WORD_IDENT;
            g_scan_tok->text = KEYWORD.u.ident.rec->name;
            g_scan_tok->len = g_ident_len;
        }
    } else {
        g_scan_tok->varc = SHCPREP_WORD_IDENT;
        if (g_scan_form != SHCPREP_SCAN_SPELLING) {
            COPY_IDENTIFIER(name);
            g_scan_tok->text = name;
            g_scan_tok->len = g_ident_len;
        }
    }
    g_lex_mode = 0;
}

#define ALT_WORD_COUNT 11

int SHC_CDECL lookup_alt_word(const char *name, int len)
{
    int row;
    int size;

    row = 1;
    // VC4.1 builds R26's original, which R32 shares, and VC4.0 builds R28's
    // only with len copied to size. Without the copy, VC4.1 keeps name in
    // ESI in place of len and compares with len on the stack. Without it,
    // VC4.0 exchanges EBX and EBP.
    size = len;
    while (row <= ALT_WORD_COUNT) {
        if ((unsigned int)size == strlen(g_alt_word_table[row].word) &&
            stock_strncmp(name, g_alt_word_table[row].word, size) == 0) {
            break;
        }
        ++row;
    }
    if (row > ALT_WORD_COUNT) {
        row = 0;
    }
    return row;
}

shcprep_op_desc *SHC_CDECL get_alt_op_desc(int kw_index)
{
    shcprep_op_desc *desc;

    switch (kw_index) {
    case 1:
        desc = &g_op_table[SHCPREP_PUNCT_AMP];
        break;
    case 2:
        desc = &g_op_table[SHCPREP_PUNCT_LOGICAL_AND];
        break;
    case 3:
        desc = &g_op_table[SHCPREP_PUNCT_PIPE];
        break;
    case 4:
        desc = &g_op_table[SHCPREP_PUNCT_LOGICAL_OR];
        break;
    case 5:
        desc = &g_op_table[SHCPREP_PUNCT_XOR];
        break;
    case 6:
        desc = &g_op_table[SHCPREP_PUNCT_TILDE];
        break;
    case 7:
        desc = &g_op_table[SHCPREP_PUNCT_AND_ASSIGN];
        break;
    case 8:
        desc = &g_op_table[SHCPREP_PUNCT_OR_ASSIGN];
        break;
    case 9:
        desc = &g_op_table[SHCPREP_PUNCT_XOR_ASSIGN];
        break;
    case 10:
        desc = &g_op_table[SHCPREP_PUNCT_NOT];
        break;
    case 11:
        desc = &g_op_table[SHCPREP_PUNCT_NE];
        break;
#if !defined(_MSC_VER)
    default:
        return 0;
#endif
    }
    return desc;
}
