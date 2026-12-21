// Scan g_cmdline_buf into g_tok's tokens, and give each a lower-case copy.
// Splice a subcommand file's text into the line.
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_options.h"

// What read_subcommand_file allocates beyond the file's size and extra_len.
// The leading space and the NUL take two of these bytes.
#define SHCPRM_SUBCOMMAND_SLACK 8

void SHC_CDECL advance_lexer_token(void)
{
    char *tok;

    tok = scan_next_token();
    if (tok != 0) {
        push_token_history(tok);
        g_tok.lower = dup_lowercase_string(tok);
        g_tok.len = (int)strlen(tok);
        g_tok.token_count++;
    } else {
        push_token_history(0);
        g_tok.len = 0;
    }
    g_tok.parsed_num = 0L;
    g_tok.mode = SHCPRM_SCAN_WORD;
    if (g_tok.subcmd_end_pos != 0 &&
        g_tok.tok_start_pos >= g_tok.subcmd_end_pos) {
        g_tok.subcmd_end_pos = 0;
    }
}

short SHC_CDECL read_subcommand_file(char **out_buf, const char *path,
                                     int extra_len)
{
    shc_file *fp;
    long file_size;
    int pos;
    char *buf;

    fp = stock_fopen(path, g_str_mode_r);
    if (fp == 0) {
        *out_buf = 0;
        return 0;
    }
    stock_fseek(fp, 0L, SHCPRM_SEEK_END);
    file_size = stock_ftell(fp);
    stock_fseek(fp, 0L, SHCPRM_SEEK_SET);
    buf = (char *)alloc_zeroed_or_fatal((int)file_size + extra_len +
                                        SHCPRM_SUBCOMMAND_SLACK);
    buf[0] = ' ';
    pos = 1;
    while ((buf[pos] = (char)SHCPRM_GETC(fp)) != (char)-1) {
        if (buf[pos] == '\n' || buf[pos] == '\t') {
            buf[pos] = ' ';
        }
        pos++;
    }
    buf[pos] = '\0';
    *out_buf = buf;
    if (stock_fclose(fp) != 0) {
        *out_buf = 0;
        return 0;
    }
    return (short)pos;
}

char *SHC_CDECL scan_next_token(void)
{
    char *tok;
    int pos;
    int k;
    int stop;
    int i;
    int len;

    if (g_tok.lex_eof == 1) {
        return 0;
    }
    // pos counts the leading white space, then indexes the delimiters, and
    // then is the offset the token ends at. VC4.1 and VC6 build the original
    // only with the one local. With the count in a local of its own, each
    // builds 20 bytes more in every release, and reserves a stack slot. With
    // the index in i, VC6 builds 8 bytes more.
    pos = 0;
    g_tok.was_quoted = 0;
    while (g_cmdline_buf[g_tok.lex_pos] != '\0' &&
           SHCPRM_IS_ASCII(g_cmdline_buf[g_tok.lex_pos]) &&
           SHCPRM_ISSPACE(g_cmdline_buf[g_tok.lex_pos])) {
        pos++;
        g_tok.lex_pos++;
    }
    g_tok.leading_spaces = pos;
    g_tok.tok_start_pos = g_tok.lex_pos;
    if (g_cmdline_buf[g_tok.lex_pos] == '\0') {
        g_tok.lex_eof = 1;
        g_tok.kind = SHCPRM_TOKEN_END;
        return 0;
    }
    if (g_cmdline_buf[g_tok.lex_pos] != '=' ||
        g_tok.mode != SHCPRM_SCAN_VALUE) {
        for (pos = 0; pos < (int)g_tok.delim_count; pos++) {
            if (g_cmdline_buf[g_tok.lex_pos] == g_tok.delim_chars[pos]) {
                break;
            }
        }
        if (pos < (int)g_tok.delim_count) {
            tok = (char *)alloc_zeroed_or_fatal(2);
            tok[0] = g_cmdline_buf[g_tok.lex_pos++];
            tok[1] = '\0';
            g_tok.kind = SHCPRM_TOKEN_DELIMITER;
            return tok;
        }
#if SHC_RELEASE >= 5103
        if (g_cmdline_buf[g_tok.lex_pos] == '"') {
            g_tok.mode = SHCPRM_SCAN_VALUE;
        }
#endif
    }
    switch (g_tok.mode) {
    case SHCPRM_SCAN_WORD:
        pos = (int)g_tok.lex_pos;
        stop = 0;
        while (stop == 0) {
            for (i = 0; i < (int)g_tok.delim_count; i++) {
                if ((g_cmdline_buf[pos] == g_tok.delim_chars[i] &&
                     g_cmdline_buf[pos] != *g_tok.delim_slash &&
                     g_cmdline_buf[pos] != *g_tok.delim_dash) ||
                    g_cmdline_buf[pos] == '\0') {
                    stop = 1;
                    break;
                }
            }
            if (stop == 0) {
                pos++;
            }
        }
        break;
    case SHCPRM_SCAN_VALUE:
        if (g_cmdline_buf[g_tok.lex_pos] == '"') {
            g_tok.lex_pos++;
            g_tok.was_quoted = 1;
            g_tok.tok_start_pos = g_tok.lex_pos;
            pos = (int)g_tok.lex_pos;
            while (g_cmdline_buf[pos] != '\0' && g_cmdline_buf[pos] != '"') {
                pos++;
            }
        } else {
            pos = (int)g_tok.lex_pos;
            stop = 0;
            while (stop == 0) {
                for (i = 0; i < (int)g_tok.delim_count; i++) {
                    if ((g_cmdline_buf[pos] == g_tok.delim_chars[i] &&
                         g_cmdline_buf[pos] != '=' &&
                         g_cmdline_buf[pos] != *g_tok.delim_slash &&
                         g_cmdline_buf[pos] != *g_tok.delim_dash) ||
                        g_cmdline_buf[pos] == '\0') {
                        stop = 1;
                        break;
                    }
                }
                if (stop == 0) {
                    pos++;
                }
            }
        }
        break;
    case SHCPRM_SCAN_TO_SPACE:
        pos = (int)g_tok.lex_pos;
        while (!SHCPRM_ISSPACE(g_cmdline_buf[pos]) &&
               g_cmdline_buf[pos] != '\0') {
            pos++;
        }
        break;
    case SHCPRM_SCAN_TO_END:
        pos = (int)g_tok.lex_pos;
        while (g_cmdline_buf[pos] != '\0') {
            pos++;
        }
        break;
    }
    g_tok.lex_pos = (short)pos;
    tok = (char *)alloc_zeroed_or_fatal(pos - (int)g_tok.tok_start_pos + 1);
    len = 0;
    k = (int)g_tok.tok_start_pos;
    while (k < pos) {
        tok[len] = g_cmdline_buf[k];
        k++;
        len++;
    }
    tok[len] = '\0';
    g_tok.kind = SHCPRM_TOKEN_TEXT;
    if (g_tok.was_quoted == 1 && g_cmdline_buf[pos] == '"') {
        g_tok.lex_pos++;
    }
    return tok;
}

char *SHC_CDECL dup_lowercase_string(const char *src)
{
    char *out;
    int i;

    out = (char *)alloc_zeroed_or_fatal((int)strlen(src) + 1);
    i = 0;
    while (src[i] != '\0') {
        if (SHCPRM_ISUPPER(src[i])) {
            out[i] = (char)stock_tolower((int)src[i]);
        } else {
            out[i] = src[i];
        }
        i++;
    }
    return out;
}

void SHC_CDECL push_token_history(char *tok)
{
    if (g_tok.lower != 0) {
        stock_free(g_tok.lower);
        g_tok.lower = 0;
    }
    if (g_tok.prev2 != 0) {
        stock_free(g_tok.prev2);
    }
    g_tok.prev2 = g_tok.prev;
    g_tok.prev = g_tok.cur;
    g_tok.cur = tok;
}

void SHC_CDECL concat_prev_and_current_token(void)
{
    char *buf;

    if (g_tok.prev == 0 || g_tok.cur == 0) {
        return;
    }
    buf = dup_string_n(g_tok.prev, (int)strlen(g_tok.prev) + g_tok.len);
    strcat(buf, g_tok.cur);
    stock_free(g_tok.prev);
    g_tok.prev = g_tok.prev2;
    g_tok.prev2 = 0;
    stock_free(g_tok.cur);
    g_tok.cur = buf;
    g_tok.len = (int)strlen(buf);
}

short SHC_CDECL get_token_start_offset(void)
{
    return g_tok.tok_start_pos;
}

int SHC_CDECL splice_subcommand_file(const char *path)
{
    char *new_buf;
    int ok;

    new_buf = 0;
    ok = 1;
    g_tok.subcmd_end_pos = read_subcommand_file(
        &new_buf, path, (int)strlen(g_cmdline_buf) - (int)g_tok.lex_pos);
    if (new_buf != 0) {
        strcat(new_buf, &g_cmdline_buf[g_tok.lex_pos]);
        stock_free(g_cmdline_buf);
        g_cmdline_buf = new_buf;
        g_tok.tok_start_pos = 0;
        g_tok.lex_pos = 0;
    } else {
        ok = 0;
    }
    return ok;
}
