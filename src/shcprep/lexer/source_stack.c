// The stack of open source files and the numbers their names get.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

#define NAME_SPACE(len) SHCPREP_WORD_BYTES((len) + 1)

// The file tag owns the name. Keep at least one NUL past its count.
// Both copies use intern_file_name's in and out cursors.
#define SET_NAME(node, text, count)                                            \
    do {                                                                       \
        int i;                                                                 \
                                                                               \
        (node)->len = (short)(count);                                          \
        (node)->name = stock_malloc((unsigned int)NAME_SPACE(count));          \
        out = (node)->name;                                                    \
        in = (text);                                                           \
        for (i = 0; i < (count); ++i) {                                        \
            *out++ = *in;                                                      \
            ++in;                                                              \
        }                                                                      \
        while (i < NAME_SPACE(count)) {                                        \
            *out++ = '\0';                                                     \
            ++i;                                                               \
        }                                                                      \
    } while (0)

shc_cmn_file_tag *SHC_CDECL intern_file_name(const char *name, int len)
{
    shc_cmn_file_tag *tag;
    shc_cmn_file_tag *next;
    shc_cmn_file_tag *added;
    int found;
    char *out;
    const char *in;

    if (g_cmn_info->file_tags == 0) {
        g_cmn_info->file_tags = stock_malloc(sizeof(*tag));
        tag = g_cmn_info->file_tags;
        if (tag == 0) {
            emit_diag_by_file_name(g_cmn_info->src_file, 0,
                                   SHC_MSG_MEMORY_OVERFLOW, 0);
            finish_and_exit(SHC_STAGE_STATUS_FATAL);
        }
        tag->next = 0;
        tag->tag = 1;
        SET_NAME(tag, name, len);
    } else {
        tag = g_cmn_info->file_tags;
        found = 0;
        do {
            next = tag->next;
            if (compare_sized_strings(len, tag->len, name, tag->name) == 0) {
                found = 1;
            } else if (next != 0) {
                tag = next;
            }
        } while (found == 0 && next != 0);

        if (next == 0 && found == 0) {
            added = stock_malloc(sizeof(*added));
            tag->next = added;
            if (added == 0) {
                REPORT_LINE(SHC_MSG_MEMORY_OVERFLOW, 0);
                finish_and_exit(SHC_STAGE_STATUS_FATAL);
            }
            added->next = 0;
            added->tag = (short)(tag->tag + 1);
            SET_NAME(added, name, len);
            tag = added;
        }
    }
    return tag;
}

short SHC_CDECL init_source_file(void)
{
    int len;
    char *p;

    len = 0;
    p = g_cmn_info->src_file;
    while (*p != '\0') {
        ++len;
        ++p;
    }
    g_cur_file_ctx = g_file_stack_base;
    g_total_lines_read = 0;
    g_cur_reopen = g_reopen_stack_base;
    return (short)open_include_file(g_cmn_info->src_file, len + 1);
}

void SHC_CDECL push_file_ctx(const char *name, int len, shc_file *fp)
{
    ++g_include_depth;
    if (g_include_depth > SHCPREP_MAX_DEPTH) {
        REPORT_LINE(SHCPREP_MSG_INCLUDE_DEPTH, 0);
        finish_and_exit(SHC_STAGE_STATUS_FATAL);
    }
    if (g_include_depth != 1) {
        ++g_cur_file_ctx;
        g_cur_file_ctx->list_no = g_cur_file_ctx[-1].list_no;
    } else {
        g_cur_file_ctx->list_no = 0;
    }
    g_cur_file_ctx->file_node = intern_file_name(name, len);
    g_cur_file_ctx->fp = fp;
    g_cur_file_ctx->line_no = 0;
}

void SHC_CDECL pop_file_ctx(void)
{
    --g_include_depth;
    if (g_include_depth != 0) {
        --g_cur_file_ctx;
        g_cur_file_ctx->list_no = g_cur_file_ctx[1].list_no;
    }
}

void SHC_CDECL pop_and_close_file(void)
{
    int status;

    if (stock_fclose(g_cur_file_ctx->fp) != 0) {
        REPORT_LINE(SHCPREP_MSG_SOURCE_CLOSE_FAILED, 0);
        finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
    } else {
        pop_file_ctx();
    }

    // A descendant may have reopened the parent's stream. Only the
    // saved slot has its new handle.
    if (g_include_depth >= SHCPREP_FIRST_SAVED_DEPTH &&
        g_include_depth <= SHCPREP_LAST_SAVED_DEPTH) {
        g_cur_file_ctx->fp =
            g_reopen_stack[SHCPREP_REOPEN_INDEX(g_include_depth)].fp;
    }
    if (g_include_depth >= SHCPREP_CLOSE_DEPTH &&
        g_include_depth <= SHCPREP_MAX_DEPTH - 1) {
        g_cur_reopen->fp =
            stock_fopen(g_cur_reopen->file_node->name, g_str_mode_reopen);
        status = stock_fseek(g_cur_reopen->fp, g_cur_reopen->file_pos,
                             SHCPREP_SEEK_SET);
        if (g_cur_reopen->fp == 0 || status != 0) {
            emit_diag_by_file_name(g_cur_reopen->file_node->name,
                                   g_cur_file_ctx->line_no,
                                   SHCPREP_MSG_SOURCE_SEEK_FAILED, 0);
            finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
        }
        if (g_include_depth > SHCPREP_CLOSE_DEPTH) {
            --g_cur_reopen;
        }
        g_reopen_depth = 0;
    }
}
