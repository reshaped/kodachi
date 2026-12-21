// Tokens, from the raw scan through macro expansion to the lookahead.
#include "shcprep/trace.h"
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_io.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

#include <stddef.h>

// A dot begins a number only if its next byte is a digit. Both scans
// expect to start on the dot with its character class already set.
#define SCAN_DOT()                                                             \
    do {                                                                       \
        ++g_lex_ptr;                                                           \
        advance_lex_char();                                                    \
        if (g_cur_char_class == SHCPREP_CLASS_DIGIT) {                         \
            --g_lex_ptr;                                                       \
            advance_lex_char();                                                \
            scan_number();                                                     \
        } else {                                                               \
            --g_lex_ptr;                                                       \
            advance_lex_char();                                                \
            scan_punctuator();                                                 \
        }                                                                      \
    } while (0)

#define STARTS_COMMENT(p)                                                      \
    (((p)[0] == '/' && (p)[1] == '*') || ((p)[0] == '/' && (p)[1] == '/'))

// The scanner and the macro trace print the same fields with different
// labels and line breaks.
#define TRACE_FIELDS(label, tok)                                               \
    do {                                                                       \
        stock_printf(TRACE_##label##_VARC, (tok)->varc);                       \
        stock_printf(TRACE_##label##_ARTC, (tok)->artc);                       \
        stock_printf(TRACE_##label##_CMPC, (tok)->cmpc);                       \
        stock_printf(TRACE_##label##_SFTC, (tok)->sftc);                       \
        stock_printf(TRACE_##label##_LOGC, (tok)->logc);                       \
        stock_printf(TRACE_##label##_ASSC, (tok)->assc);                       \
        stock_printf(TRACE_##label##_OTHC, (tok)->othc);                       \
        stock_printf(TRACE_##label##_DELC, (tok)->delc);                       \
        stock_printf(TRACE_##label##_CONC, (tok)->conc);                       \
        stock_printf(TRACE_##label##_CODC, (tok)->codc);                       \
        stock_printf(TRACE_##label##_INVALF, (tok)->invalf);                   \
        stock_printf(TRACE_##label##_SIDC, (tok)->sidc);                       \
        stock_printf(TRACE_##label##_PCDC, (tok)->pcdc);                       \
        stock_printf(TRACE_##label##_KEYC, (tok)->keyc);                       \
        stock_printf(TRACE_##label##_MREC, (tok)->mrec);                       \
        stock_printf(TRACE_FILE_NO, (tok)->file_no);                           \
        stock_printf(TRACE_LINE_NO, (tok)->line_no);                           \
        stock_printf(TRACE_LIST_NO, (tok)->list_no);                           \
    } while (0)

#define TRACE_TEXT(tok)                                                        \
    do {                                                                       \
        char *p;                                                               \
        int i;                                                                 \
        stock_printf(TRACE_TOKEN_PTR, (unsigned long)(tok)->text);             \
        stock_printf(TRACE_TOKEN_LENGTH, (long)(tok)->len);                    \
        stock_printf(TRACE_SYMBOL_TABLE_PTR, (unsigned long)(tok)->symbol);    \
        i = (tok)->len;                                                        \
        p = (tok)->text;                                                       \
        stock_printf(TRACE_CUT_TOKEN);                                         \
        while (i > 0) {                                                        \
            stock_printf("%c", *p);                                            \
            ++p;                                                               \
            --i;                                                               \
        }                                                                      \
        stock_printf("\n\n");                                                  \
    } while (0)

#if !defined(_MSC_VER)
// Translate pos in the copied suffix of a macro expansion back to the
// input line. Leave other positions alone. The original checks only the
// lower bound. In the native build a scan may be in another buffer at a
// higher address.
static char *macro_source_position(char *pos)
{
    char *suffix;
    size_t index;
    size_t offset;

    suffix = g_macro_span->buf_pos;
    index = (size_t)suffix - (size_t)g_exp_pool_buf;
    offset = (size_t)pos - (size_t)suffix;
    if (index < sizeof(g_exp_pool_buf)) {
        if (index > SHCPREP_EXP_TEXT_MAX ||
            offset > SHCPREP_EXP_TEXT_MAX - index) {
            return pos;
        }
    } else {
        // A nested expansion has a private buffer ending at its newline.
        if (offset > SHCPREP_EXP_TEXT_MAX) {
            return pos;
        }
        while (suffix != pos) {
            if (*suffix == '\n' || *suffix == '\0') {
                return pos;
            }
            ++suffix;
        }
    }
    return g_macro_span->src_pos + offset;
}
#endif

char *SHC_CDECL scan_token(char *pos, shcprep_token *tok, unsigned char mode,
                           unsigned char kw_suppress)
{
    char *source;

    g_scan_lookup = mode;
    g_scan_form = kw_suppress;
    source = pos;
    g_scan_sub_mode = SHCPREP_SCAN_SUBTOKEN;
    g_lex_ptr = pos;
#if defined(_MSC_VER)
    if (g_macro_span->active == 1 && pos >= g_macro_span->buf_pos) {
        source = g_macro_span->src_pos + (pos - g_macro_span->buf_pos);
    }
#else
    if (g_macro_span->active == 1) {
        source = macro_source_position(pos);
    }
#endif
    do {
        g_scan_tok = tok;
        zero_dwords(tok, SHCPREP_TOKEN_WORDS);
        g_rescan_flag = 0;
        advance_lex_char();
        switch (g_cur_char_class) {
        case SHCPREP_CLASS_LETTER:
            scan_ident();
            lookup_ident();
            break;
        case SHCPREP_CLASS_DIGIT:
            scan_number();
            break;
        case SHCPREP_CLASS_PUNCT:
            if (*g_lex_ptr == '.') {
                SCAN_DOT();
            } else if (*g_lex_ptr == '"') {
                scan_string_lit();
            } else if (*g_lex_ptr == '\'') {
                scan_char_lit();
            } else if (STARTS_COMMENT(g_lex_ptr)) {
                if (skip_comment() == -1) {
                    g_scan_tok->sidc = SHCPREP_EOF;
                } else {
                    g_scan_tok->sidc = SHCPREP_SPACE;
                }
            } else {
                scan_punctuator();
            }
            break;
        case SHCPREP_CLASS_SPACE:
            if (*g_lex_ptr == '\n') {
                g_scan_tok->sidc = SHCPREP_NEWLINE;
            } else {
                skip_whitespace();
                g_scan_tok->sidc = SHCPREP_SPACE;
            }
            break;
        case SHCPREP_CLASS_EXPANSION_END:
            g_lex_ptr += SHCPREP_MARK_LEN;
            g_scan_tok->sidc = SHCPREP_EXPANSION_END;
            break;
        default:
            REPORT_LINE(SHCPREP_MSG_BAD_CHARACTER_CLASS, 0);
            finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
    } while (g_rescan_flag == 1);

    if (g_scan_tok->eof_flag == 0 &&
        (g_scan_tok->text == 0 || g_scan_tok->varc == SHCPREP_WORD_MACRO)) {
        if (g_scan_tok->varc == SHCPREP_WORD_MACRO) {
            g_scan_tok->raw_len = (int)(g_lex_ptr - pos);
        } else {
            g_scan_tok->text = pos;
            g_scan_tok->len = (int)(g_lex_ptr - pos);
        }
    }
    if ((g_cmn_info->cpp_info->browser || g_cmn_info->debug_enabled) &&
        g_scan_tok->sidc != SHCPREP_SPACE) {
        if (g_macro_span->active == 1) {
            if (SHCPREP_IN_INPUT_LINE(source)) {
                g_scan_tok->attr = get_src_col_attr(source, 0);
            } else {
                g_scan_tok->attr = g_macro_span->invocation_col;
                g_scan_tok->macro_origin = 1;
            }
        } else if (g_scan_tok->varc == SHCPREP_WORD_MACRO &&
                   SHCPREP_IN_INPUT_LINE(g_lex_ptr)) {
            g_scan_tok->attr = get_src_col_attr(pos, 0);
        }
    }
    g_scan_tok->file_no = g_cur_file_ctx->file_node->tag;
    g_scan_tok->line_no = get_src_line_num(source);
    g_scan_tok->list_no = get_list_line_num(source);
    if ((g_debug_flags & SHCPREP_DEBUG_TOKENS) != 0) {
        TRACE_TEXT(g_scan_tok);
        TRACE_FIELDS(TWDPTR, g_scan_tok);
    }
    g_scan_sub_mode = 0;
    g_scan_lookup = 0;
    g_scan_form = 0;
    return g_lex_ptr;
}

void SHC_CDECL scan_next_raw_token(void)
{
    char *start;

    // Before R01 the original leaves start unset. The native build starts
    // it at g_line_ptr then, so that no path reads it unset.
#if SHC_RELEASE >= 5101
    start = 0;
#elif !defined(_MSC_VER)
    start = g_line_ptr;
#endif
    g_scan_sub_mode = 0;
    g_lex_ptr = g_line_ptr;
    do {
        g_scan_tok = g_cur_tok;
        zero_dwords(g_scan_tok, SHCPREP_TOKEN_WORDS);
        g_rescan_flag = 0;
        if (skip_whitespace() == -1) {
            g_scan_tok->eof_flag = -1;
        } else {
            if (STARTS_COMMENT(g_lex_ptr)) {
                if (skip_comment() == -1) {
                    g_scan_tok->eof_flag = -1;
                } else {
                    g_rescan_flag = 1;
                }
            }
            if (g_rescan_flag == 1) {
                continue;
            }
            if (g_scan_tok->eof_flag != -1) {
                start = g_lex_ptr;
                advance_lex_char();
                switch (g_cur_char_class) {
                case SHCPREP_CLASS_LETTER:
                    scan_ident();
                    lookup_ident();
                    break;
                case SHCPREP_CLASS_DIGIT:
                    scan_number();
                    break;
                default:
                    if (*g_lex_ptr == '.') {
                        SCAN_DOT();
                    } else if (*g_lex_ptr == '"') {
                        scan_string_lit();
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
    if (g_scan_tok->eof_flag == -1) {
        start = g_lex_ptr;
    }
#endif
    if (g_scan_tok->eof_flag == 0 && g_scan_tok->conc != SHCPREP_CONST_STRING &&
        g_scan_tok->varc != SHCPREP_WORD_IDENT) {
        g_scan_tok->len = (int)(g_lex_ptr - start);
        g_scan_tok->text = start;
        if (g_scan_tok->varc == SHCPREP_WORD_MACRO) {
            g_scan_tok->raw_len = (int)(g_lex_ptr - start);
        }
    }
    g_scan_tok->file_no = g_cur_file_ctx->file_node->tag;
    g_scan_tok->line_no = get_src_line_num(start);
    g_scan_tok->list_no = get_list_line_num(start);
    if ((g_cmn_info->cpp_info->browser || g_cmn_info->debug_enabled) &&
        g_scan_tok->eof_flag != -1) {
        g_last_tok_attr = get_src_col_attr(start, 0);
        g_scan_tok->attr = g_last_tok_attr;
    } else {
        g_last_tok_attr = 0;
    }
    g_line_ptr = g_lex_ptr;
}

void SHC_CDECL fetch_and_expand_token(void)
{
    for (;;) {
        scan_next_raw_token();
        if (g_cur_tok->eof_flag != 0 || g_cur_tok->varc != SHCPREP_WORD_MACRO) {
            break;
        }
        if ((g_debug_flags & SHCPREP_DEBUG_TOKENS) != 0) {
            TRACE_TEXT(g_cur_tok);
            TRACE_FIELDS(WD, g_cur_tok);
        }
        copy_dwords(g_cur_tok, g_macro_tok, SHCPREP_TOKEN_WORDS);
        if (expand_macro_token(SHCPREP_EXPAND_TEXT) == 0) {
            copy_dwords(g_macro_tok, g_cur_tok, SHCPREP_TOKEN_WORDS);
            break;
        }
    }
}

// The two spelling tables have different strides. Flush the preceding
// text while the original spelling's length still locates its start.
#define OUTPUT_SPELLING(table)                                                 \
    do {                                                                       \
        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0 &&              \
            g_in_macro_expansion == 0) {                                       \
            emit_source_listing_line(                                          \
                g_cur_line_buf,                                                \
                (int)(g_line_ptr - g_cur_tok->len - g_cur_line_buf),           \
                get_src_line_num(g_cur_line_buf), SHCPREP_LIST_KEEP_MARK,      \
                get_list_line_num(g_cur_line_buf));                            \
            g_cur_line_buf = g_line_ptr - g_cur_tok->len;                      \
            emit_source_listing_line((table)[g_cur_tok->kw_index].text,        \
                                     (table)[g_cur_tok->kw_index].len,         \
                                     get_src_line_num(g_cur_line_buf),         \
                                     SHCPREP_LIST_KEEP_MARK,                   \
                                     get_list_line_num(g_cur_line_buf));       \
            g_cur_line_buf = g_line_ptr;                                       \
        } else if (g_cmn_info->cpp_info->preprocessor == 1 &&                  \
                   g_in_macro_expansion == 0) {                                \
            emit_pp_raw_line(                                                  \
                g_cur_line_buf,                                                \
                (int)(g_line_ptr - g_cur_tok->len - g_cur_line_buf), 0,        \
                SHCPREP_PP_TEXT);                                              \
            g_cur_line_buf = g_line_ptr - g_cur_tok->len;                      \
            emit_pp_raw_line((table)[g_cur_tok->kw_index].text,                \
                             (table)[g_cur_tok->kw_index].len, 0,              \
                             SHCPREP_PP_TEXT);                                 \
            g_cur_line_buf = g_line_ptr;                                       \
        }                                                                      \
    } while (0)

void SHC_CDECL get_next_token(void)
{
    unsigned char have_column;
#if SHC_VC6
    // VC6 builds R04 to R13 only through current. Without it, VC6 hoists
    // loads of g_cur_tok above the tests of g_has_saved_tok and have_column.
    // Through current, the first literal's line comes from token. Its file
    // still comes from a second read of g_cur_tok. VC4.1 builds R26 to R03
    // only with g_cur_tok read directly. Through current, VC4.1 keeps the
    // token in ECX and skips a reload.
    shcprep_token *token;
    shcprep_token *const volatile *current = &g_cur_tok;
#endif

    have_column = 0;
    zero_dwords(g_cur_tok, SHCPREP_TOKEN_WORDS);
    if (g_eof_flag == 1) {
        g_cur_tok->eof_flag = -1;
        g_cur_tok->file_no = g_cur_file_ctx->file_node->tag;
        g_cur_tok->line_no = get_src_line_num(g_input_line_buf);
        g_cur_tok->list_no = get_list_line_num(g_input_line_buf);
    } else {
        do {
            if (g_has_saved_tok == 1) {
                copy_dwords(&g_saved_tok, g_cur_tok, SHCPREP_TOKEN_WORDS);
                g_has_saved_tok = 0;
            } else {
                if (g_in_macro_expansion == 1 &&
                    expand_macro_token(SHCPREP_EXPAND_TEXT) == 0) {
                    copy_dwords(g_macro_tok, g_cur_tok, SHCPREP_TOKEN_WORDS);
                    if (g_cur_tok->varc == SHCPREP_WORD_ALT_OP &&
                        g_scan_form == SHCPREP_SCAN_VALUE) {
                        load_alt_word_text();
                    } else if (g_cur_tok->varc == SHCPREP_WORD_DIGRAPH &&
                               g_scan_form == SHCPREP_SCAN_VALUE) {
                        load_digraph_text();
                    }
                } else {
                    fetch_and_expand_token();
                }

                // The first literal fixes the position. Within an expansion
                // the line record belongs to the macro invocation.
#if SHC_VC6
                if (have_column == 0 && (token = *current)->eof_flag == 0 &&
                    token->conc == SHCPREP_CONST_STRING) {
                    g_str_concat_attr = token->attr;
#else
                if (have_column == 0 && g_cur_tok->eof_flag == 0 &&
                    g_cur_tok->conc == SHCPREP_CONST_STRING) {
                    g_str_concat_attr = g_cur_tok->attr;
#endif
                    have_column = 1;
                    if (g_cmn_info->cpp_info->preprocessor == 0) {
                        if (g_in_macro_expansion == 1) {
                            g_line_tracker->pending_line =
                                g_line_tracker->saved_line;
                            g_line_tracker->pending_file =
                                g_line_tracker->saved_file;
                        } else {
#if SHC_VC6
                            g_line_tracker->pending_line = token->line_no;
#else
                            g_line_tracker->pending_line = g_cur_tok->line_no;
#endif
                            g_line_tracker->pending_file = g_cur_tok->file_no;
                        }
                    }
                }

                if ((g_cur_tok->eof_flag == 0 &&
                     g_cur_tok->conc != SHCPREP_CONST_STRING) ||
                    g_cur_tok->eof_flag == -1) {
                    if (g_str_concat_open == 1) {
                        shcprep_token *joined;

                        copy_dwords(g_cur_tok, &g_saved_tok,
                                    SHCPREP_TOKEN_WORDS);
                        g_has_saved_tok = 1;
                        g_str_concat_open = 0;
                        // VC4.1 builds R26's original only with g_cur_tok
                        // passed through joined. With g_cur_tok passed
                        // directly, VC4.1 loads file_no into DX and line_no
                        // into SI. The original uses CX and DX.
                        joined = g_cur_tok;
                        zero_dwords(joined, SHCPREP_TOKEN_WORDS);
                        g_cur_tok->conc = SHCPREP_CONST_STRING;
                        g_cur_tok->text = g_str_concat_buf;
                        g_cur_tok->len = g_str_concat_len;
                        g_cur_tok->file_no = g_str_concat_file_no;
                        g_cur_tok->line_no = g_str_concat_line_no;
                        g_cur_tok->list_no = g_str_concat_list_no;
                        if (g_cmn_info->cpp_info->browser ||
                            g_cmn_info->debug_enabled) {
                            g_cur_tok->attr = g_str_concat_attr;
                            have_column = 0;
                        }
                    } else {
                        break;
                    }
                }
            }
        } while (g_str_concat_open == 1);

#if SHC_RELEASE >= 5103
        if (g_cur_tok->conc == SHCPREP_CONST_STRING) {
            char *text;

            text = stock_malloc(g_cur_tok->len + 1);
            if (text == 0) {
                REPORT_LINE(SHC_MSG_MEMORY_OVERFLOW, 0);
                finish_and_exit(SHC_STAGE_STATUS_FATAL);
            } else {
                c_memmove(text, g_cur_tok->text, g_cur_tok->len + 1);
                stock_free(g_cur_tok->text);
                g_cur_tok->text = text;
            }
        }
#endif
        if ((g_debug_flags & SHCPREP_DEBUG_TOKENS) != 0) {
            TRACE_TEXT(g_cur_tok);
        }
    }

    if (g_cur_tok->varc == SHCPREP_WORD_ALT_OP) {
        OUTPUT_SPELLING(g_alt_word_table);
        load_alt_word_text();
    } else if (g_cur_tok->varc == SHCPREP_WORD_DIGRAPH) {
        OUTPUT_SPELLING(g_digraph_table);
        load_digraph_text();
    }
}

void SHC_CDECL load_alt_word_text(void)
{
    g_cur_tok->len = g_alt_word_table[g_cur_tok->kw_index].len;
    g_cur_tok->text = g_alt_word_table[g_cur_tok->kw_index].text;
}

void SHC_CDECL load_digraph_text(void)
{
    g_cur_tok->len = g_digraph_table[g_cur_tok->kw_index].len;
    g_cur_tok->text = g_digraph_table[g_cur_tok->kw_index].text;
}

void SHC_CDECL advance_token_stream(void)
{
    shcprep_token *saved;

    saved = g_cur_tok;
    g_cur_tok = g_prev_tok;
    g_prev_tok = saved;
    if (g_unget_tok_flag == 0) {
        get_next_token();
        if ((g_debug_flags & SHCPREP_DEBUG_TOKENS) != 0) {
            dump_cur_token_debug();
        }
    } else {
        g_unget_tok_flag = 0;
    }
}
