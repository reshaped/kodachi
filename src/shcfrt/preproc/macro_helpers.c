// Four-byte record clear/copy primitives, macro parameter lookup, predefined
// macro formatters, hide-set stack push and pop, #pragma inline lookup, and
// right-aligned basename formatting for listing rows.
#include "shcfrt_io.h"
#include "shcfrt_pragma.h"

#define LINE_MACRO_COLUMNS 5
#define MACRO_CHUNK_LIMIT 0x10001
#define MSG_NULL_LISTING_PATH 4429

void SHC_CDECL zero_dwords(void *dst, int count)
{
#if !defined(_MSC_VER)
    // Avoid writing through int * into records holding wider host pointers.
    if (count > 0) {
        memset(dst, 0, (size_t)count * 4);
    }
#else
    int *word = (int *)dst;

    while (count > 0) {
        *word = 0;
        word++;
        count--;
    }
#endif
}

void SHC_CDECL copy_dwords(const void *src, void *dst, int count)
{
    int bytes = count * 4;

    // The originals take src and dst into locals of their own in each pass.
    // With two pointers stepped in a plain loop, VC4.1 emits 31 bytes instead
    // of 32. VC6 emits 39 instead of 35.
    while (bytes > 0) {
        const unsigned char *from = (const unsigned char *)src;
        unsigned char *to = (unsigned char *)dst;

        *to = *from;
        dst = to + 1;
        src = from + 1;
        bytes--;
    }
}

shcfrt_macro_param *SHC_CDECL find_macro_param(const shcfrt_token *tok,
                                               const shcfrt_macro *sym)
{
    shcfrt_macro_param *found;
    shcfrt_macro_param *cur;
    int len;

    found = 0;
    len = tok->len;
    if (len > SHCFRT_MACRO_NAME_LIMIT) {
        len = SHCFRT_MACRO_NAME_LIMIT;
    }
    cur = sym->params;
    while (cur != 0 && found == 0) {
        if (cur->name_len == len &&
            stock_strncmp(cur->name, tok->text, (unsigned int)len) == 0) {
            found = cur;
        }
        cur = cur->next;
    }
    return found;
}

void SHC_CDECL format_line_macro(char *dst)
{
    format_int_padded(g_cur_file_ctx->line_no, dst, LINE_MACRO_COLUMNS);
    dst[LINE_MACRO_COLUMNS] = '\0';
}

void SHC_CDECL format_file_macro(char *dst)
{
    int i;

    *dst = '"';
    dst++;
    for (i = 0; g_cur_file_ctx->file_rec->name[i] != '\0'; i++) {
        if (g_cur_file_ctx->file_rec->name[i] == '\\') {
            *dst = '\\';
            dst++;
        }
        *dst = g_cur_file_ctx->file_rec->name[i];
        dst++;
    }
    *dst = '"';
    dst[1] = '\0';
}

// Reformat g_cmn_info->timestamp ("dd-Mmm-yyyy hh:mm:ss") as "Mmm dd yyyy" for
// __DATE__ and "hh:mm:ss" for __TIME__.
void SHC_CDECL format_date_macro(char *dst)
{
    int i;

    *dst = '"';
    dst++;
    for (i = 3; i < 6; i++) {
        *dst = g_cmn_info->timestamp[i];
        dst++;
    }
    *dst = ' ';
    dst++;
    for (i = 0; i < 2; i++) {
        *dst = g_cmn_info->timestamp[i];
        dst++;
    }
    *dst = ' ';
    dst++;
    for (i = 7; i < 11; i++) {
        *dst = g_cmn_info->timestamp[i];
        dst++;
    }
    *dst = '"';
    dst[1] = '\0';
}

void SHC_CDECL format_time_macro(char *dst)
{
    int i;

    *dst = '"';
    dst++;
    for (i = 12; i < 20; i++) {
        *dst = g_cmn_info->timestamp[i];
        dst++;
    }
    *dst = '"';
    dst[1] = '\0';
}

// format_stdc_macro and format_hitachi_macro index dst through i, which
// holds 0. With dst[0] and dst[1], VC4.1 stores the NUL first, and 6 of the
// 12 bytes differ. No count of names settles it.
void SHC_CDECL format_stdc_macro(char *dst)
{
    int i;

    i = 0;
    dst[i] = '1';
    dst[i + 1] = '\0';
}

void SHC_CDECL push_macro_hide_entry(const shcfrt_token *tok, char *end,
                                     char *buffer)
{
    if (g_hide_sp > &g_hide_stack[SHCFRT_HIDE_LIMIT - 1]) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHCFRT_MSG_MACRO_DEPTH, 0);
        abort_listing_line(SHC_STAGE_STATUS_FATAL);
    }
    g_hide_sp->name_len = tok->len;
    g_hide_sp->name = (char *)stock_malloc((unsigned int)tok->len);
    if (g_hide_sp->name == 0) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        abort_listing_line(SHC_STAGE_STATUS_FATAL);
    }
    stock_strncpy(g_hide_sp->name, tok->text, (unsigned int)tok->len);
    g_hide_sp->end = end;
    g_hide_sp->buffer = buffer;
    g_hide_sp->depth = g_macro_depth;
    g_hide_sp++;
}

// Nothing calls the five functions below. substitute_macro_params quotes a #
// argument itself.
short SHC_CDECL is_param_stringized_or_pasted(const shcfrt_macro_param *param,
                                              const shcfrt_macro *sym)
{
    short result;
    char *next_pos;
    char *cur_pos;
    char *prev_pos;
    char *look_pos;
    shcfrt_token cur_tok;
    shcfrt_token look_tok;

    if (sym->body_len == 0 || sym->param_cnt == 0 || param == 0) {
        return 0;
    }
    prev_pos = sym->body;
    cur_pos = prev_pos;
    result = 0;
    next_pos = scan_token(cur_pos, &cur_tok, 1, 1);
    while (cur_tok.tok_class == SHCFRT_SPACE) {
        next_pos = scan_token(next_pos, &cur_tok, 1, 1);
    }
    while (cur_tok.tok_class != SHCFRT_NEWLINE) {
        if (param->name_len == cur_tok.len &&
            stock_strncmp(param->name, cur_tok.text,
                          (unsigned int)cur_tok.len) == 0) {
            look_pos = scan_token(prev_pos, &look_tok, 1, 1);
            while (look_tok.tok_class == SHCFRT_SPACE) {
                look_pos = scan_token(look_pos, &look_tok, 1, 1);
            }
            if (look_tok.op_sub == SHCFRT_STRINGIZE ||
                look_tok.op_sub == SHCFRT_PASTE) {
                result = 1;
            } else {
                look_pos = scan_token(next_pos, &look_tok, 1, 1);
                while (look_tok.tok_class == SHCFRT_SPACE) {
                    look_pos = scan_token(look_pos, &look_tok, 1, 1);
                }
                if (look_tok.op_sub == SHCFRT_PASTE) {
                    result = 1;
                } else {
                    result = 0;
                    break;
                }
            }
        }
        prev_pos = cur_pos;
        cur_pos = next_pos;
        next_pos = scan_token(next_pos, &cur_tok, 1, 1);
        while (cur_tok.tok_class == SHCFRT_SPACE) {
            next_pos = scan_token(next_pos, &cur_tok, 1, 1);
        }
    }
    return result;
}

void SHC_CDECL format_hitachi_macro(char *dst)
{
    int i;

    i = 0;
    dst[i] = '1';
    dst[i + 1] = '\0';
}

short SHC_CDECL measure_stringized_literal(const char *src, char quote,
                                           short *consumed_len)
{
    short out_len;
    const char *p;

    out_len = 0;
    if (quote == '"') {
        out_len = 1;
    }
    out_len++;
    p = src + 1;
    while (*p != quote) {
        if (*p == '\\') {
            out_len += 2;
            p++;
            if (*p == '"' || *p == '\\') {
                out_len += 2;
                p++;
            } else if (quote == '\'' && *p == '\'') {
                out_len++;
                p++;
            }
        } else if (*p == '"') {
            out_len += 2;
            p++;
        } else if (is_mb_lead_char(*p) != 0) {
            out_len = (short)(out_len + get_mb_char_bytes(*p));
            p += get_mb_char_bytes(*p);
        } else {
            out_len++;
            p++;
        }
    }
    if (quote == '"') {
        out_len++;
    }
    out_len++;
    *consumed_len = (short)((p - src) + 1);
    return out_len;
}

char *SHC_CDECL copy_stringized_literal(char *dst, const char *src, char quote,
                                        short *consumed_len)
{
    char *out;
    const char *p;

    out = dst;
    if (*src == '"') {
        *out = '\\';
        out++;
    }
    *out = *src;
    p = src + 1;
    out++;
    while (*p != quote) {
        if (*p == '\\') {
            *out = '\\';
            out++;
            *out = *p;
            p++;
            out++;
            if (*p == '"' || *p == '\\') {
                *out = '\\';
                out++;
                *out = *p;
                p++;
                out++;
            } else if (quote == '\'' && *p == '\'') {
                *out = *p;
                p++;
                out++;
            }
        } else if (*p == '"') {
            *out = '\\';
            out++;
            *out = *p;
            p++;
            out++;
        } else if (is_mb_lead_char(*p) != 0) {
            copy_mb_char(out, p);
            out += get_mb_char_bytes(*p);
            p += get_mb_char_bytes(*p);
        } else {
            *out = *p;
            p++;
            out++;
        }
    }
    if (quote == '"') {
        *out = '\\';
        out++;
    }
    *out = *p;
    out[1] = '\0';
    p++;
    *consumed_len = (short)(p - src);
    return dst;
}

int SHC_CDECL append_macro_chunk(char *dst, const char *src, int len,
                                 int *overflow, int cur_len)
{
    int ret;

    if (cur_len + len < MACRO_CHUNK_LIMIT) {
        stock_strncpy(dst, src, (unsigned int)len);
        ret = len;
    } else {
        *overflow = 1;
        ret = 0;
    }
    return ret;
}

shcfrt_inline_pragma *SHC_CDECL find_pragma_inline_sym(const char *name,
                                                       int len)
{
    shcfrt_inline_pragma *cur;

    cur = 0;
    if (name != 0 && len >= 0) {
        cur = g_pragma_func_inline_list;
        while (cur != 0) {
            if (len == cur->name_len &&
                stock_strncmp(name, cur->name, (unsigned int)len) == 0) {
                break;
            }
            cur = cur->next;
        }
    }
    return cur;
}

void SHC_CDECL pop_macro_hide_set(char *cursor, char *buffer)
{
    shcfrt_hide_entry *entry;
    shcfrt_hide_entry *top;

    for (entry = g_hide_stack; entry < g_hide_sp; entry++) {
        if (entry->depth > g_macro_depth ||
            (entry->buffer == buffer && entry->end < cursor)) {
#if !defined(_MSC_VER)
            // Step top down before each free so popping slot 0 never forms
            // g_hide_stack - 1 on native builds.
            top = g_hide_sp;
            g_hide_sp = entry;
            while (top > g_hide_sp) {
                top--;
                stock_free(top->name);
            }
#else
            top = g_hide_sp - 1;
            g_hide_sp = entry;
            while (top >= g_hide_sp) {
                stock_free(top->name);
                top--;
            }
#endif
        }
    }
}

void SHC_CDECL format_padded_filename(const char *path, char *out_buf,
                                      int width)
{
    char base[256];
    char *src;
    short len;
    short pad;
    short i;

    src = base;
    if (copy_file_name(base, path) == -1) {
        report_cmn_message(g_cmn_info->src_file, 0, MSG_NULL_LISTING_PATH, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
    len = (short)c_strlen_local(base);
    pad = (short)(width - (len < width ? len : width));
    for (i = 0; i < pad; i++) {
        *out_buf++ = ' ';
    }
    for (; i < width; i++) {
        *out_buf++ = *src++;
    }
}
