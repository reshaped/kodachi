// ASCII character classification, line transitions during whitespace and
// comments, and Shift-JIS / EUC-JP multibyte validation and transcoding.
#include "shcfrt_io.h"
#include "shcfrt_macro.h"
#include "shcfrt_parser.h"
#include "shcfrt_pragma.h"

#define SJIS_ASCII 1
#define SJIS_KANA 2
#define SJIS_DOUBLE 3
#define EUC_SS2 0x8e

int SHC_CDECL classify_cur_char(void)
{
    // The originals of R04 and later test the byte in AL and widen it only
    // to index g_char_table. VC6 builds that only from a signed char: from
    // an int it widens first and compares EAX with 0x7f. VC4.1 needs the
    // int. From the signed char, R03's has 48 bytes for 50 and the earlier
    // ones 29 for 28.
#if SHC_VC6
    signed char ch;

    ch = (signed char)*g_lex_ptr;
    if ((unsigned char)ch > 0x7fU) {
#else
    int ch;

    ch = *g_lex_ptr;
    if ((unsigned int)ch > 0x7fU) {
#endif
        return 0;
    }
#if SHC_RELEASE >= 5103
    if (g_section_allow_dollar == 1 && *g_lex_ptr == '$') {
        return SHCFRT_CHAR_LETTER;
    }
#endif
    return g_char_table[(int)ch].char_class;
}

void SHC_CDECL format_byte_hex(const char *src, char *dst)
{
    char hi;
    char lo;

    // Keeping src as plain char preserves VC4's nibble mask and avoids a
    // byte-wide MOVSX index load on VC6. VC6 builds the originals of R04 and
    // later only with each index masked from *src again. With hi - 10 and
    // lo - 10, it emits 64 bytes instead of 69. VC4.1 builds either.
    hi = (char)((*src >> 4) & 0x0f);
    if (hi > 9) {
        *dst = g_hex_alpha[((*src >> 4) & 0x0f) - 10];
    } else {
        *dst = (char)(hi + '0');
    }
    ++dst;
    lo = (char)(*src & 0x0f);
    if (lo > 9) {
        *dst = g_hex_alpha[(*src & 0x0f) - 10];
    } else {
        *dst = (char)(lo + '0');
    }
}

int SHC_CDECL refill_src_line(void)
{
    int status;
    char saved_mode;
    shcfrt_token *saved_tok;

    status = SHCFRT_LINE_TEXT;
    g_cur_char_class = (signed char)classify_cur_char();
    if (g_cur_char_class == 0) {
        check_mb_or_invalid_char();
    } else if (*g_lex_ptr == '\n') {
        // The test holds in a comment, or in space outside a subtoken scan.
        // The originals test for a comment in both halves. With the plain
        // form, VC4.1 emits 261 bytes instead of 279. VC6 emits 240 instead of
        // 242.
        if (((g_lex_mode == SHCFRT_LEX_SPACE ||
              g_lex_mode == SHCFRT_LEX_COMMENT) &&
             g_scan_sub_mode != SHCFRT_SCAN_SUBTOKEN) ||
            (g_scan_sub_mode == SHCFRT_SCAN_SUBTOKEN &&
             g_lex_mode == SHCFRT_LEX_COMMENT)) {
            do {
                if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0 &&
                    g_in_macro_expansion == 0) {
                    emit_source_listing_line(
                        g_cur_line_buf, (int)(g_lex_ptr - g_cur_line_buf) + 1,
                        (int)get_src_line_num(g_cur_line_buf), 0,
                        get_list_line_num(g_cur_line_buf));
                }
                status = refill_input_line();
            } while (status == SHCFRT_LINE_TEXT && *g_lex_ptr == '\n');

            if (g_lex_mode == SHCFRT_LEX_SPACE &&
                status == SHCFRT_LINE_DIRECTIVE) {
                saved_mode = (char)g_lex_mode;
                saved_tok = g_scan_tok;
                status = process_directive_line();
                g_scan_tok = saved_tok;
                g_lex_ptr = g_line_ptr;
                g_lex_mode = (unsigned char)saved_mode;
            }
            if (status != SHCFRT_LINE_EOF) {
                status = refill_src_line();
            }
        }
    }
    return status;
}

void SHC_CDECL check_mb_or_invalid_char(void)
{
    char hex_buf[4];
    short valid;
    short rem;
    char *p;
    char *q;

    if ((g_lex_mode == SHCFRT_LEX_COMMENT || g_lex_mode == SHCFRT_LEX_STRING ||
         g_lex_mode == SHCFRT_LEX_HEADER_NAME) &&
        is_mb_lead_char((int)*g_lex_ptr) != 0) {
        p = g_lex_ptr + 1;
        valid = 1;
        if (g_cmn_info->input_encoding == SHCFRT_ENCODING_EUC) {
            rem = (short)(get_mb_char_bytes((int)*g_lex_ptr) - 1);
            while (rem != 0 && valid != 0) {
                if ((*p & 0x80) == 0) {
                    valid = 0;
                } else {
                    ++p;
                }
                --rem;
            }
        }
        if (valid == 0) {
            q = g_lex_ptr;
            hex_buf[2] = '\0';
            format_byte_hex(g_lex_ptr, hex_buf);
            report_cmn_message(g_cur_file_ctx->file_rec->name,
                               g_cur_file_ctx->line_no,
                               SHCFRT_MSG_INVALID_CHARACTER, hex_buf);
            for (; q < p; ++q) {
                *q = ' ';
            }
        }
        g_cur_char_class = SHCFRT_CHAR_SPACE;
    } else if (g_hide_marker_cnt != 0 && *g_lex_ptr == (char)0xff &&
               g_lex_ptr[1] == 0x7f) {
        g_cur_char_class = SHCFRT_CHAR_HIDE_MARKER;
        --g_hide_marker_cnt;
    } else if ((*g_lex_ptr & 0x80) != 0) {
        hex_buf[2] = '\0';
        format_byte_hex(g_lex_ptr, hex_buf);
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no,
                           SHCFRT_MSG_INVALID_CHARACTER, hex_buf);
        // Blank the offending run of high-bit bytes (including any Shift-JIS
        // trail byte) after reporting the first byte once.
        while ((*g_lex_ptr & 0x80) != 0) {
            if (g_cmn_info->input_encoding != SHCFRT_ENCODING_EUC &&
                ((unsigned char)*g_lex_ptr < 0xa0 ||
                 (unsigned char)*g_lex_ptr > 0xdf)) {
                *g_lex_ptr = ' ';
                ++g_lex_ptr;
            }
            *g_lex_ptr = ' ';
            ++g_lex_ptr;
        }
        --g_lex_ptr;
        g_cur_char_class = SHCFRT_CHAR_SPACE;
    } else {
        hex_buf[2] = '\0';
        format_byte_hex(g_lex_ptr, hex_buf);
        *g_lex_ptr = ' ';
        g_cur_char_class = SHCFRT_CHAR_SPACE;
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no,
                           SHCFRT_MSG_INVALID_CHARACTER, hex_buf);
    }
}

int SHC_CDECL is_mb_lead_char(char ch)
{
    if (g_cmn_info->input_encoding != SHCFRT_ENCODING_EUC) {
        return (unsigned char)ch & 0x80U;
    }
    // The originals test for 0x8e and 0x8f even though both pass the
    // high-bit test. Without the two comparisons, VC4.1 emits 36 bytes
    // instead of 49, and 27 of VC6's 43 bytes differ.
    if (((unsigned char)ch & 0x80U) != 0 || (unsigned char)ch == 0x8eU ||
        (unsigned char)ch == 0x8fU) {
        return 1;
    }
    return 0;
}

int SHC_CDECL get_mb_char_bytes(int ch_arg)
{
    unsigned char ch;

    ch = (unsigned char)ch_arg;
    if ((ch & 0x80U) == 0) {
        return 1;
    }
    if (g_cmn_info->input_encoding != SHCFRT_ENCODING_EUC) {
        if (ch >= 0xa0U && ch <= 0xdfU) {
            return 1;
        }
        return 2;
    }
    return (ch == 0x8fU) ? 3 : 2;
}

int SHC_CDECL get_mb_char_columns(const char *p)
{
    unsigned char c0;

    c0 = (unsigned char)p[0];
    // The originals read p[0] again here and below, though c0 holds it. With
    // c0 in all three tests, 2 of VC4.1's 87 bytes differ. VC6 emits 80 bytes
    // instead of 82.
    if (g_cmn_info->input_encoding != SHCFRT_ENCODING_EUC) {
        if ((c0 >= 0xa0U && c0 <= 0xdfU) ||
            ((unsigned char)p[0] == 0x85U && (unsigned char)p[1] >= 0x40U &&
             (unsigned char)p[1] <= 0xfcU) ||
            ((unsigned char)p[0] == 0x86U && (unsigned char)p[1] >= 0x40U &&
             (unsigned char)p[1] <= 0x9eU)) {
            return 1;
        }
        return 2;
    }
    return (p[0] == (char)EUC_SS2) ? 1 : 2;
}

int SHC_CDECL convert_sjis_to_euc(unsigned char *dst, unsigned char *src,
                                  int len, int file_no, int line_no)
{
    int step;
    int mb_len;
    unsigned char c1;
    unsigned char c2;
    char hex_buf[5];
    int out_len;

    out_len = 0;
    while (len != 0) {
        switch (classify_sjis_char(src)) {
        case SJIS_ASCII:
            dst[0] = src[0];
            step = 1;
            break;
        case SJIS_KANA:
            dst[0] = EUC_SS2;
            dst[1] = src[0];
            step = 2;
            break;
        case SJIS_DOUBLE:
            c1 = src[0];
            c2 = src[1];
            if (c1 <= 0x9f) {
                if (c2 < 0x9f) {
                    c1 = (unsigned char)(c1 * 2 + 0x1f);
                } else {
                    c1 = (unsigned char)(c1 * 2 + 0x20);
                }
            } else {
                if (c2 < 0x9f) {
                    c1 = (unsigned char)(c1 * 2 - 0x61);
                } else {
                    c1 = (unsigned char)(c1 * 2 - 0x60);
                }
            }
            if (c2 < 0x7f) {
                c2 = (unsigned char)(c2 - 0x1f);
            } else if (c2 < 0x9f) {
                c2 = (unsigned char)(c2 - 0x20);
            } else {
                c2 = (unsigned char)(c2 - 0x7e);
            }
            dst[0] = (unsigned char)(c1 + 0x80);
            dst[1] = (unsigned char)(c2 + 0x80);
            step = 2;
            break;
        default:
            dst[0] = ' ';
            step = 1;
            mb_len = get_mb_char_bytes((int)src[0]);
            switch (mb_len) {
            case 2:
                format_byte_hex((const char *)src + 1, hex_buf + 2);
                // fall through
            case 1:
                format_byte_hex((const char *)src, hex_buf);
                break;
            }
            hex_buf[mb_len * 2] = '\0';
            emit_diag_by_file_id((short)file_no, (unsigned short)line_no,
                                 SHCFRT_MSG_INVALID_MULTIBYTE, hex_buf);
            break;
        }
        out_len += step;
        dst += step;
        // The originals measure the character twice. With one call's result
        // kept in mb_len, VC4.1 emits 316 bytes instead of 329. VC6 emits 336
        // instead of 369.
        len -= get_mb_char_bytes((int)src[0]);
        src += get_mb_char_bytes((int)src[0]);
    }
    return out_len;
}

void SHC_CDECL copy_mb_char_esc(char *dst)
{
    signed char n;
    char *p;

    n = (signed char)get_mb_char_bytes((int)*g_lex_ptr);
    p = g_lex_ptr;
    while (n != 0) {
        *dst = *p;
        ++dst;
        ++p;
        --n;
    }
}
