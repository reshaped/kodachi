// The keywords' installation, character classes, multibyte characters and
// the cursor over a line.
#include "shc_cmn_options.h"
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_operators.h"
#include "shcprep_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

void SHC_CDECL init_keywords(void)
{
    int i;
    char *name;
    shcprep_keyword_slot *slot;

    for (i = 0; i < SHCPREP_INIT_KEYWORDS; ++i) {
        if (g_cmn_info->cpp_info->ecpp == 0 &&
            g_kw_init_table[i].ecpp_only == 1) {
            continue;
        }
        name =
            alloc_aligned_copy(g_kw_init_table[i].len, g_kw_init_table[i].name);
        slot = (shcprep_keyword_slot *)insert_symbol(
            hash_identifier(name, g_kw_init_table[i].len), SHCPREP_SYM_KEYWORD,
            name, g_kw_init_table[i].len, 0);
        copy_dwords(&g_kw_init_table[i].kind, &slot->keyword.kind, 4);
        slot->keyword.kw_index = g_kw_init_table[i].kw_index;
        slot->keyword.kw_code = g_kw_init_table[i].kw_code;
    }
}

#define EUC_SS2 0x8e
#define EUC_SS3 0x8f

int SHC_CDECL is_mb_lead_char(char ch)
{
    unsigned char lead;

    if (g_cmn_info->input_encoding != SHC_ENCODING_EUC) {
        return (unsigned char)ch & 0x80;
    }
    lead = (unsigned char)ch;
    // The original retains the EUC shift tests after testing bit 7.
    if ((lead & 0x80) != 0 || lead == EUC_SS2 || lead == EUC_SS3) {
        return 1;
    }
    return 0;
}

int SHC_CDECL get_mb_char_bytes(char ch)
{
    unsigned char lead;

    lead = (unsigned char)ch;
    if ((lead & 0x80) == 0) {
        return 1;
    }
    if (g_cmn_info->input_encoding != SHC_ENCODING_EUC) {
        if (lead >= SHCPREP_SJIS_SINGLE_MIN &&
            lead <= SHCPREP_SJIS_SINGLE_MAX) {
            return 1;
        }
        return 2;
    }
    return lead == EUC_SS3 ? 3 : 2;
}

void SHC_CDECL copy_mb_char(char *dst, const char *src)
{
    const char *read;
    char left;

    left = (char)get_mb_char_bytes(*src);
    // VC6 builds R04 to R13 only with a cursor apart from src.
    // VC6 keeps read in ECX. With src stepped instead, VC6 counts
    // left in ECX. VC4.1 builds either.
    read = src;
    while (left) {
        *dst = *read;
        ++dst;
        ++read;
        --left;
    }
}

int SHC_CDECL get_mb_char_columns(const char *p)
{
    unsigned char lead;

    lead = (unsigned char)*p;
    if (g_cmn_info->input_encoding != SHC_ENCODING_EUC) {
        if ((lead >= SHCPREP_SJIS_SINGLE_MIN &&
             lead <= SHCPREP_SJIS_SINGLE_MAX) ||
            ((unsigned char)p[0] == 0x85 && (unsigned char)p[1] >= 0x40 &&
             (unsigned char)p[1] <= 0xfc) ||
            ((unsigned char)p[0] == 0x86 && (unsigned char)p[1] >= 0x40 &&
             (unsigned char)p[1] <= 0x9e)) {
            return 1;
        }
        return 2;
    }
    return *p == (char)EUC_SS2 ? 1 : 2;
}

int SHC_CDECL classify_cur_char(void)
{
    char ch;

    ch = *g_lex_ptr;
    if ((unsigned int)ch > 0x7f) {
        return SHCPREP_CLASS_OTHER;
    }
    return g_char_table[(int)ch].char_class;
}

int SHC_CDECL advance_lex_char(void)
{
    int status;
    unsigned char mode;
    shcprep_token *token;

    status = 0;
    g_cur_char_class = (signed char)classify_cur_char();
    if (g_cur_char_class == SHCPREP_CLASS_OTHER) {
        handle_mb_or_invalid_char();
    } else if (*g_lex_ptr == '\n' &&
               (((g_lex_mode == SHCPREP_LEX_WHITESPACE ||
                  g_lex_mode == SHCPREP_LEX_COMMENT) &&
                 g_scan_sub_mode != SHCPREP_SCAN_SUBTOKEN) ||
                (g_scan_sub_mode == SHCPREP_SCAN_SUBTOKEN &&
                 g_lex_mode == SHCPREP_LEX_COMMENT))) {
        do {
            if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0 &&
                g_in_macro_expansion == 0) {
                emit_source_listing_line(
                    g_cur_line_buf, (int)(g_lex_ptr - g_cur_line_buf) + 1,
                    get_src_line_num(g_cur_line_buf), SHCPREP_LIST_KEEP_MARK,
                    get_list_line_num(g_cur_line_buf));
            } else if (g_cmn_info->cpp_info->preprocessor == 1) {
                if (g_scan_sub_mode != SHCPREP_SCAN_SUBTOKEN) {
                    emit_pp_raw_line(g_cur_line_buf,
                                     (int)(g_lex_ptr - g_cur_line_buf) + 1, 0,
                                     SHCPREP_PP_TEXT);
                } else {
                    emit_pp_raw_line(g_cur_line_buf,
                                     (int)(g_lex_ptr - g_cur_line_buf) + 1, 1,
                                     SHCPREP_PP_TEXT);
                }
            }
            // A macro argument keeps only the first newline in a comment.
            if (g_scan_sub_mode == SHCPREP_SCAN_SUBTOKEN &&
                g_lex_mode == SHCPREP_LEX_COMMENT &&
                g_comment_newline_flag == 0) {
                g_comment_newline_flag = 1;
                g_comment_newline_ptr = g_lex_ptr;
            }
            status = refill_input_line();
        } while (status == 0 && *g_lex_ptr == '\n');

        if (g_lex_mode == SHCPREP_LEX_WHITESPACE && status == 1) {
            mode = g_lex_mode;
            token = g_scan_tok;
            status = process_directive_line();
            g_scan_tok = token;
            g_lex_ptr = g_line_ptr;
            g_lex_mode = mode;
        }
        if (status != -1) {
            status = advance_lex_char();
        }
    }
    return status;
}

void SHC_CDECL format_byte_hex(const char *src, char *dst)
{
    char high;
    char low;

    // VC6 builds R04 to R13 only with each index taken again from *src,
    // which it masks in ECX. Indexing with high or low instead extends the
    // single byte with MOVSX. VC4.1 builds either.
    high = (char)((*src >> 4) & 0x0f);
    if (high > 9) {
        *dst = g_hex_alpha[((*src >> 4) & 0x0f) - 10];
    } else {
        *dst = (char)('0' + high);
    }
    ++dst;
    low = (char)(*src & 0x0f);
    if (low > 9) {
        *dst = g_hex_alpha[(*src & 0x0f) - 10];
    } else {
        *dst = (char)('0' + low);
    }
}

void SHC_CDECL handle_mb_or_invalid_char(void)
{
    char hex[3];
    short valid;
    short remaining;
    char *next;
    char *p;

    // In these three modes a multibyte lead takes precedence over both
    // markers. Only EUC-JP checks the high bits of the following bytes.
    if ((g_lex_mode == SHCPREP_LEX_COMMENT ||
         g_lex_mode == SHCPREP_LEX_STRING ||
         g_lex_mode == SHCPREP_LEX_HEADER_NAME) &&
        is_mb_lead_char(*g_lex_ptr) != 0) {
        next = g_lex_ptr + 1;
        valid = 1;
        if (g_cmn_info->input_encoding == SHC_ENCODING_EUC) {
            remaining = (short)(get_mb_char_bytes(*g_lex_ptr) - 1);
            while (remaining != 0 && valid != 0) {
                if ((*next & 0x80) == 0) {
                    valid = 0;
                } else {
                    ++next;
                }
                --remaining;
            }
        }
        if (valid == 0) {
            p = g_lex_ptr;
            hex[2] = '\0';
            format_byte_hex(g_lex_ptr, hex);
            REPORT_LINE(SHCPREP_MSG_INVALID_CHARACTER, hex);
            for (; p < next; ++p) {
                *p = ' ';
            }
        }
        g_cur_char_class = SHCPREP_CLASS_SPACE;
    } else if (g_hide_marker_cnt != 0 && SHCPREP_IS_HIDE_MARKER(g_lex_ptr)) {
        g_cur_char_class = SHCPREP_CLASS_HIDE_MARK;
        --g_hide_marker_cnt;
    } else if (g_end_markers_enabled != 0 && SHCPREP_IS_END_MARKER(g_lex_ptr)) {
        g_cur_char_class = SHCPREP_CLASS_EXPANSION_END;
    } else if ((*g_lex_ptr & 0x80) != 0) {
        hex[2] = '\0';
        format_byte_hex(g_lex_ptr, hex);
        REPORT_LINE(SHCPREP_MSG_INVALID_CHARACTER, hex);
        while ((*g_lex_ptr & 0x80) != 0) {
            if (g_cmn_info->input_encoding != SHC_ENCODING_EUC &&
                ((unsigned char)*g_lex_ptr < SHCPREP_SJIS_SINGLE_MIN ||
                 (unsigned char)*g_lex_ptr > SHCPREP_SJIS_SINGLE_MAX)) {
                *g_lex_ptr = ' ';
                ++g_lex_ptr;
            }
            *g_lex_ptr = ' ';
            ++g_lex_ptr;
        }
        --g_lex_ptr;
        g_cur_char_class = SHCPREP_CLASS_SPACE;
    } else {
        hex[2] = '\0';
        format_byte_hex(g_lex_ptr, hex);
        *g_lex_ptr = ' ';
        g_cur_char_class = SHCPREP_CLASS_SPACE;
        REPORT_LINE(SHCPREP_MSG_INVALID_CHARACTER, hex);
    }
}
