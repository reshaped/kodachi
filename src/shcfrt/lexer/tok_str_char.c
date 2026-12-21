// Unclosed-#if end-of-unit reporting, octal/hex/character escape decoding, and
// string/character literal token scanners.
#include "shcfrt_crt.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"
#include "shcfrt_macro.h"
#include "shcfrt_parser.h"

#define MSG_MISSING_ENDIF 2014

#if SHC_RELEASE >= 5101
#define STRING_BUFFER_CAPACITY 0x10000
#else
#define STRING_BUFFER_CAPACITY 0x204
#endif

void SHC_CDECL report_open_conditional(int file_id, int line_no)
{
    if (g_cond_sp != 0) {
        emit_diag_by_file_id(file_id, line_no, MSG_MISSING_ENDIF, 0);
    }
}

int SHC_CDECL parse_octal_escape(void)
{
    int val;
    int count;
    int done;
    char ch;

    val = 0;
    done = 0;
    for (count = 0; count < 3 && done == 0; ++count) {
        ch = *g_lex_ptr;
        if (ch >= '0' && ch <= '7') {
            val = val * 8 + ch - '0';
            ++g_lex_ptr;
            refill_src_line();
        } else {
            done = 1;
        }
    }
    if (val > 0xff) {
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no,
                           SHCFRT_MSG_ESCAPE_VALUE_OVERFLOW, 0);
    }
    return val;
}

int SHC_CDECL parse_escape_seq(void)
{
    char *dst;
    char ch;

    if (g_lex_mode == SHCFRT_LEX_CHAR) {
        dst = g_char_esc_dst;
    } else {
        dst = g_str_lit_ptr;
    }

    if (g_cur_char_class == SHCFRT_CHAR_PUNCT) {
        ch = *g_lex_ptr;
        if (ch == '\'') {
            *dst = '\'';
            return 0;
        }
        if (ch == '"') {
            *dst = '"';
            return 0;
        }
        if (ch == '?') {
            *dst = '?';
            return 0;
        }
        if (ch == '\\') {
            *dst = '\\';
            return 0;
        }
        *dst = ch;
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no, SHCFRT_MSG_UNKNOWN_ESCAPE,
                           0);
        return 0;
    }

    if (g_cur_char_class == SHCFRT_CHAR_LETTER) {
        ch = *g_lex_ptr;
        if (ch == 'a') {
            *dst = '\a';
            return 0;
        }
        if (ch == 'b') {
            *dst = '\b';
            return 0;
        }
        if (ch == 'f') {
            *dst = '\f';
            return 0;
        }
        if (ch == 'n') {
            *dst = '\n';
            return 0;
        }
        if (ch == 'r') {
            *dst = '\r';
            return 0;
        }
        if (ch == 't') {
            *dst = '\t';
            return 0;
        }
        if (ch == 'v') {
            *dst = '\v';
            return 0;
        }
        if (ch == 'x') {
            ++g_lex_ptr;
            refill_src_line();
            ch = *g_lex_ptr;
            if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F') ||
                (ch >= 'a' && ch <= 'f')) {
                *dst = (char)parse_hex_escape();
                --g_lex_ptr;
                return 0;
            }
            --g_lex_ptr;
            *dst = *g_lex_ptr;
            report_cmn_message(g_cur_file_ctx->file_rec->name,
                               g_cur_file_ctx->line_no,
                               SHCFRT_MSG_UNKNOWN_ESCAPE, 0);
            return 0;
        }
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no, SHCFRT_MSG_UNKNOWN_ESCAPE,
                           0);
        *dst = *g_lex_ptr;
        return 0;
    }

    if (g_cur_char_class == SHCFRT_CHAR_DIGIT) {
        ch = *g_lex_ptr;
        if (ch >= '0' && ch <= '7') {
            *dst = (char)parse_octal_escape();
            --g_lex_ptr;
            return 0;
        }
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no, SHCFRT_MSG_UNKNOWN_ESCAPE,
                           0);
        *dst = *g_lex_ptr;
        // VC6 builds the originals of R04 and later only with this jump to
        // the last return. With a return of its own, it lays the block out
        // after the next one and has 459 bytes for 455. VC4.1 builds its
        // originals from either.
        goto done;
    }

    report_cmn_message(g_cur_file_ctx->file_rec->name, g_cur_file_ctx->line_no,
                       SHCFRT_MSG_UNKNOWN_ESCAPE, 0);
    if (is_mb_lead_char((int)*g_lex_ptr) != 0) {
        copy_mb_char_esc(dst);
        return 0;
    }
    *dst = *g_lex_ptr;
done:
    return 0;
}

int SHC_CDECL parse_hex_escape(void)
{
    int val;
    int i;
    int done;
    char ch;
    int digit;

    val = 0;
    done = 0;
    for (i = 0; i < 3 && !done; ++i) {
        ch = *g_lex_ptr;
        if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F') ||
            (ch >= 'a' && ch <= 'f')) {
            if (ch >= '0' && ch <= '9') {
                digit = ch - '0';
            } else if (ch >= 'A' && ch <= 'F') {
                digit = ch - 'A' + 10;
            } else {
                digit = ch - 'a' + 10;
            }
            val = (val << 4) + digit;
            ++g_lex_ptr;
            refill_src_line();
        } else {
            done = 1;
        }
    }
    if (val > 0xff) {
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no,
                           SHCFRT_MSG_ESCAPE_VALUE_OVERFLOW, 0);
    }
    return val;
}

#if !defined(_MSC_VER)
// Wrapper associating a string literal's text buffer with any array type bound
// by the parser so native builds can retire both once the enclosing
// initializer or expression finishes.
typedef struct shcfrt_literal_buffer {
    char text[STRING_BUFFER_CAPACITY];
    shcfrt_type *type;
    struct shcfrt_literal_buffer *next;
} shcfrt_literal_buffer;

static shcfrt_literal_buffer *s_initializer_literals;
static shcfrt_literal_buffer *s_expression_literals;

void SHC_CDECL bind_literal_array_type(char *text, void *type)
{
    ((shcfrt_literal_buffer *)text)->type = (shcfrt_type *)type;
}

void SHC_CDECL retire_string_token(char *text)
{
    shcfrt_literal_buffer *buf;

    if (text == g_str_lit_buf) {
        g_str_lit_buf = 0;
        g_str_lit_ptr = 0;
    }
    buf = (shcfrt_literal_buffer *)text;
    if (buf->type == 0) {
        stock_free(buf);
    } else if ((g_expr_err_flags & SHCFRT_EXPR_INITIALIZER) != 0) {
        buf->next = s_initializer_literals;
        s_initializer_literals = buf;
    } else {
        buf->next = s_expression_literals;
        s_expression_literals = buf;
    }
}

// Release every retired literal buffer and its bound array type on *head.
static void release_literal_list(shcfrt_literal_buffer **head)
{
    shcfrt_literal_buffer *buf;

    while (*head != 0) {
        buf = *head;
        *head = buf->next;
        discard_literal_array_type(buf->type);
        stock_free(buf);
    }
}

void SHC_CDECL release_initializer_literals(void)
{
    release_literal_list(&s_initializer_literals);
}

void SHC_CDECL release_expression_literals(void)
{
    release_literal_list(&s_expression_literals);
    release_literal_list(&s_initializer_literals);
}
#endif

void SHC_CDECL scan_string_lit_tok(void)
{
    int pad;

    g_lex_mode = SHCFRT_LEX_STRING;
    if (g_kw_suppress_flag == 1) {
        // Returning early here leaves g_lex_mode at SHCFRT_LEX_STRING instead
        // of restoring SHCFRT_LEX_NORMAL.
        ++g_lex_ptr;
        refill_src_line();
        while (*g_lex_ptr != '"' && *g_lex_ptr != '\n') {
            if (*g_lex_ptr == '\\' &&
                (g_lex_ptr[1] == '"' || g_lex_ptr[1] == '\\')) {
                ++g_lex_ptr;
                refill_src_line();
            }
            g_lex_ptr += get_mb_char_bytes((int)*g_lex_ptr);
            refill_src_line();
        }
        if (*g_lex_ptr == '"') {
            ++g_lex_ptr;
            refill_src_line();
        }
        return;
    }

    if (g_macro_origin_flag == 1) {
        --g_str_lit_len;
        --g_str_lit_ptr;
    } else {
        g_str_file_no = g_cur_file_ctx->file_rec->tag;
        g_str_line_no = get_src_line_num(g_lex_ptr);
        g_str_col_no = get_list_line_num(g_lex_ptr);
#if !defined(_MSC_VER)
        g_str_lit_buf = (char *)stock_malloc(sizeof(shcfrt_literal_buffer));
#else
        g_str_lit_buf = (char *)stock_malloc(STRING_BUFFER_CAPACITY);
#endif
        if (g_str_lit_buf == 0) {
            report_cmn_message(g_cur_file_ctx->file_rec->name,
                               g_cur_file_ctx->line_no, SHC_MSG_MEMORY_OVERFLOW,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        } else {
#if !defined(_MSC_VER)
            bind_literal_array_type(g_str_lit_buf, 0);
#endif
            g_str_lit_ptr = g_str_lit_buf;
            g_str_lit_len = 0;
            g_macro_origin_flag = 1;
        }
    }

    ++g_lex_ptr;
    refill_src_line();
    while (*g_lex_ptr != '"' && *g_lex_ptr != '\n' &&
           g_str_lit_len <= SHCFRT_STRING_MAX) {
        if (*g_lex_ptr == '\\') {
            ++g_lex_ptr;
            refill_src_line();
            parse_escape_seq();
        } else if (is_mb_lead_char((int)*g_lex_ptr) != 0) {
            copy_mb_char_esc(g_str_lit_ptr);
        } else {
            *g_str_lit_ptr = *g_lex_ptr;
        }
        // The originals measure the character once for each of these three
        // sums. With one call's result kept in a local, VC4.1 emits 40 fewer
        // bytes. VC6 emits 784 instead of 810.
        g_str_lit_len += get_mb_char_bytes((int)*g_lex_ptr);
        g_str_lit_ptr += get_mb_char_bytes((int)*g_lex_ptr);
        g_lex_ptr += get_mb_char_bytes((int)*g_lex_ptr);
        refill_src_line();
    }

    if (g_str_lit_len > SHCFRT_STRING_MAX) {
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no,
                           SHCFRT_MSG_STRING_LITERAL_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    } else {
        pad = 4 - g_str_lit_len % 4;
        if (pad > 0) {
            memset(g_str_lit_ptr, 0, (unsigned int)pad);
        }
        ++g_str_lit_len;
        ++g_str_lit_ptr;
        if (*g_lex_ptr != '"') {
            if (g_kw_suppress_flag != 1) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_UNCLOSED_STRING, 0);
            }
        } else {
            ++g_lex_ptr;
        }
    }

    g_lex_mode = SHCFRT_LEX_NORMAL;
    g_scan_tok->lit_kind = SHCFRT_STRING;
    g_scan_tok->eof_flag = 0;
    g_scan_tok->expr_flags |= SHCFRT_EXPR_START;
    g_scan_tok->text = g_str_lit_buf;
    g_scan_tok->len = g_str_lit_len;
}

// Nothing calls this copy of scan_char_lit. Its native arms are that
// function's.
void SHC_CDECL scan_char_lit_tok(void)
{
#if defined(_MSC_VER)
    char ch_tmp;
    int cnt;
#else
    char ch_tmp[3];
    int cnt;
#endif

    ++g_lex_ptr;
    g_lex_mode = SHCFRT_LEX_CHAR;
#if defined(_MSC_VER)
    g_char_esc_dst = &ch_tmp;
#else
    g_char_esc_dst = ch_tmp;
#endif
    refill_src_line();
    cnt = 0;
    g_scan_tok->int_val = 0;
    while (*g_lex_ptr != '\'' && *g_lex_ptr != '\n' && cnt < 4) {
        if (*g_lex_ptr == '\\') {
            ++g_lex_ptr;
            refill_src_line();
            parse_escape_seq();
            g_scan_tok->int_val =
                (int)(((unsigned int)g_scan_tok->int_val << 8) +
                      (unsigned char)*g_char_esc_dst);
        } else {
            g_scan_tok->int_val =
                (int)(((unsigned int)g_scan_tok->int_val << 8) +
                      (unsigned char)*g_lex_ptr);
        }
        ++cnt;
        ++g_lex_ptr;
        refill_src_line();
    }

    if (*g_lex_ptr == '\'') {
        if (cnt == 0) {
            if (g_kw_suppress_flag != 1) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_EMPTY_CHAR_CONST, 0);
            }
        } else if (cnt > 1) {
            if (g_kw_suppress_flag != 1) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_MULTICHAR_CONST, 0);
            }
        }
    } else {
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
    }

    if (*g_lex_ptr == '\'') {
        ++g_lex_ptr;
        refill_src_line();
    }
#if defined(_MSC_VER)
    if ((4 - cnt) * 8 != 0) {
        g_scan_tok->int_val <<= (4 - cnt) * 8;
        g_scan_tok->int_val >>= (4 - cnt) * 8;
    }
#else
    if (cnt != 0 && cnt < 4) {
        g_scan_tok->int_val =
            (int)((unsigned int)g_scan_tok->int_val << ((4 - cnt) * 8));
        g_scan_tok->int_val >>= (4 - cnt) * 8;
    }
#endif
    g_scan_tok->expr_flags |= SHCFRT_EXPR_START;
    g_scan_tok->lit_kind = SHCFRT_CHAR;
    g_scan_tok->const_type = TB_INT;
    g_lex_mode = SHCFRT_LEX_NORMAL;
}
