// Reserved _builtin_* name checks, #include stream opening with ancestor
// file-handle multiplexing, request file-tag interning, and trigraph
// replacement.
#include "shcfrt_crt.h"
#include "shcfrt_disc.h"
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"
#include "shcfrt_macro.h"

short SHC_CDECL is_reserved_keyword(char *name, int len)
{
    short i;
    short found;

    found = 0;
    if (name != 0 && len > 0) {
        for (i = 0; i < SHCFRT_BUILTIN_SYM_COUNT; ++i) {
            if (len == g_builtin_sym_tbl[i].name_len &&
                stock_strncmp(name, g_builtin_sym_tbl[i].name,
                              (unsigned int)len) == 0) {
                found = 1;
            }
        }
    }
    return found;
}

int SHC_CDECL open_include_file(char *path, int name_len)
{
    shc_file *fp;
    int ret;

#if SHC_RELEASE >= 5103
    fp = stock_fopen(path, "rb");
#else
    fp = stock_fopen(path, "r");
#endif
    // Once an includer reaches depth 6..30, close the ancestor four levels
    // below so at most six source streams stay open simultaneously.
    if (g_reopen_flag != g_include_depth && fp != 0) {
        if (g_include_depth >= SHCFRT_CLOSING_DEPTH_FIRST &&
            g_include_depth <= SHCFRT_CLOSING_DEPTH_LAST) {
            if (g_include_depth >= SHCFRT_CLOSING_DEPTH_SECOND) {
                ++g_cur_reopen;
            }
            // The outer test already makes this comparison. VC4.1 builds the
            // originals only with both tests. With the outer test alone, it
            // emits 8 fewer bytes. VC6 builds either.
            if (g_reopen_flag != g_include_depth) {
                if (stock_fclose(g_cur_reopen->fp) != 0) {
                    report_cmn_message(g_cur_file_ctx->file_rec->name,
                                       g_cur_file_ctx->line_no,
                                       SHCFRT_MSG_SOURCE_CLOSE_FAILED, 0);
                    fatal_exit(SHC_STAGE_STATUS_INTERNAL);
                }
                g_reopen_flag = g_include_depth;
            }
        }
    }
    if (fp == 0) {
        return 1;
    }
    if (g_include_depth >= SHCFRT_SAVED_DEPTH_FIRST &&
        g_include_depth <= SHCFRT_SAVED_DEPTH_LAST) {
#if SHC_RELEASE >= 5104
        g_reopen_stack[g_include_depth - SHCFRT_SAVED_DEPTH_FIRST].fp =
            g_cur_file_ctx->fp;
        g_reopen_stack[g_include_depth - SHCFRT_SAVED_DEPTH_FIRST].file_node =
            g_cur_file_ctx->file_rec;
        g_reopen_stack[g_include_depth - SHCFRT_SAVED_DEPTH_FIRST].file_pos =
            stock_ftell(g_cur_file_ctx->fp);
#else
        g_reopen_stack[g_include_depth].fp = g_cur_file_ctx->fp;
        g_reopen_stack[g_include_depth].file_node = g_cur_file_ctx->file_rec;
        g_reopen_stack[g_include_depth].file_pos =
            stock_ftell(g_cur_file_ctx->fp);
#endif
    }
    push_file_ctx(path, name_len, fp);
#if SHC_RELEASE >= 5031
    if (g_cmn_info->dwi_enabled != 0 && g_include_depth > 1) {
        append_include_log(g_include_depth - 2,
                           g_cur_file_ctx->file_rec->tag - 1);
    }
#endif
    ret = refill_input_line();
    if (ret == SHCFRT_LINE_DIRECTIVE) {
        ret = process_directive_line();
    }
    return ret;
}

shc_cmn_file_tag *SHC_CDECL intern_file_name(const char *name, int len)
{
    shc_cmn_file_tag *node;
    shc_cmn_file_tag *next_node;
    shc_cmn_file_tag *new_node;
    char *dst;
    const char *src;
    int i;
    int found;

    if (g_cmn_info->file_tags == 0) {
        g_cmn_info->file_tags =
            (shc_cmn_file_tag *)stock_malloc(sizeof(shc_cmn_file_tag));
        node = g_cmn_info->file_tags;
        if (node == 0) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_MEMORY_OVERFLOW,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        node->next = 0;
        node->tag = 1;
        node->len = (short)len;
        // The original does not null-check this name buffer allocation.
        node->name = (char *)stock_malloc((unsigned int)((len + 4) & ~3));
        dst = node->name;
        src = name;
        for (i = 0; i < len; ++i) {
            *dst++ = *src;
            ++src;
        }
        for (; i < ((len + 4) & ~3); ++i) {
            *dst++ = '\0';
        }
    } else {
        node = g_cmn_info->file_tags;
        found = 0;
        do {
            next_node = node->next;
            if (compare_sized_strings(len, node->len, name, node->name) == 0) {
                found = 1;
            } else if (next_node != 0) {
                node = next_node;
            }
        } while (found == 0 && next_node != 0);
        if (next_node == 0 && found == 0) {
            new_node =
                (shc_cmn_file_tag *)stock_malloc(sizeof(shc_cmn_file_tag));
            node->next = new_node;
            if (new_node == 0) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHC_MSG_MEMORY_OVERFLOW, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            }
            new_node->next = 0;
            new_node->tag = (short)(node->tag + 1);
            new_node->len = (short)len;
            new_node->name =
                (char *)stock_malloc((unsigned int)((len + 4) & ~3));
            dst = new_node->name;
            src = name;
            for (i = 0; i < len; ++i) {
                *dst++ = *src;
                ++src;
            }
            for (; i < ((len + 4) & ~3); ++i) {
                *dst++ = '\0';
            }
            node = new_node;
        }
    }
    return node;
}

int SHC_CDECL replace_trigraphs_short(char *buf, int len)
{
    char *end;
    char *dst;
    char *src;
    // Where limit is declared decides the copy loop's registers and test
    // under VC4.1. R28's original needs it before idx: after found, its
    // counters move from ECX and EBP to EBP and EBX. R32's and R03's need it
    // after found: before idx, R03's tests CMP EDI,EBX and JB, where the
    // original has CMP EBX,EDI and JA.
#if SHC_RELEASE < 5031
    char *limit;
#endif
    int idx;
    int found;
#if SHC_RELEASE >= 5031 && !SHC_VC6
    char *limit;
#endif

    if (len >= 3) {
        end = buf + len - 3;
        while (end >= buf) {
            if (buf[0] == '?' && buf[1] == '?') {
                found = 0;
                idx = 0;
                while (g_trigraph_table[idx].trig != ' ' && found == 0) {
                    if (buf[2] == g_trigraph_table[idx].trig) {
                        found = 1;
                    }
                    ++idx;
                }
                if (found == 1) {
                    buf[0] = g_trigraph_table[idx - 1].repl;
                    dst = buf + 1;
                    src = buf + 3;
                    // VC6 builds the originals of R04 and later only with
                    // end + 3 tested in place: with limit it has 192 bytes
                    // for 206. VC4.1 builds R10's, R28's and R32's only with
                    // limit. Without it, R10's tests CMP EBX,EDI and JA,
                    // where the original has CMP EDI,EBX and JB.
#if SHC_VC6
                    while (end + 3 >= src) {
#else
                    limit = end + 3;
                    while (limit >= src) {
#endif
                        *dst++ = *src;
                        ++src;
                    }
                    end -= 2;
                    len -= 2;
                }
            }
            ++buf;
        }
    }
    return len;
}
