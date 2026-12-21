// Physical-to-logical line splicing, Shift-JIS trail-byte backslash
// protection, #include file context stack management, and source/listing
// line-map lookups.
#include "shcfrt_crt.h"
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"
#include "shcfrt_macro.h"

#define MSG_UNFINISHED_SPLICE 2407
#define MSG_SOURCE_READ_FAILED 3020
#define MSG_SOURCE_SEEK_FAILED 4152

int SHC_CDECL read_logical_line(void)
{
    char *buf_ptr;
    int buf_rem;
    int join_next;
    int spliced;
    shcfrt_line_node *node SHCFRT_NATIVE_INIT(&g_line_node_head);
    shcfrt_line_node *p;
    int nread;
    int ret;
    int main_name_len;

    join_next = 0;
    buf_ptr = g_input_line_buf;
    buf_rem = SHCFRT_LINE_SIZE;
    if (g_line_node_head.next != 0) {
        free_line_nodes(g_line_node_head.next);
    }
#if SHC_RELEASE == 5010
    ++g_cur_file_ctx->line_no;
    ++g_cur_file_ctx->list_no;
#else
    if (g_cur_file_ctx->line_no != SHCFRT_LINE_NO_MAX) {
        ++g_cur_file_ctx->line_no;
        ++g_cur_file_ctx->list_no;
    }
#endif
    g_line_map_cur = 0;
    spliced = 0;
    do {
        // Overwrite the preceding backslash-newline pair and record the new
        // physical line's map node before reading so EOF after a trailing
        // backslash reports the expected continuation line.
        if (join_next != 0) {
            buf_ptr -= 2;
            buf_rem += 2;
            spliced = 1;
        }
        join_next = 1;
        if (g_line_map_cur == 0) {
            g_line_map_cur = &g_line_node_head;
            g_line_node_head.next = 0;
            g_line_node_head.line_ptr = buf_ptr;
            g_line_node_head.line_no = (unsigned short)g_cur_file_ctx->line_no;
            g_line_node_head.list_no = g_cur_file_ctx->list_no;
        } else {
            p = g_line_node_head.next;
            node = &g_line_node_head;
            while (p != 0) {
                node = p;
                p = p->next;
            }
            node->next =
                (shcfrt_line_node *)stock_malloc(sizeof(shcfrt_line_node));
            if (node->next == 0) {
                fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
            } else {
                node->next->next = 0;
                node->next->line_ptr = buf_ptr;
                node->next->line_no = (unsigned short)(node->line_no + 1);
                if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
                    node->next->list_no = node->list_no;
                } else {
                    node->next->list_no = node->list_no + 1;
                }
            }
        }
        do {
            nread = read_text_line(buf_ptr, buf_rem, g_cur_file_ctx->fp);
            if (nread == 0) {
                // Conditional groups span across #include boundaries; only
                // popping the main source file terminates translation-unit
                // input.
                pop_and_close_file();
                if (g_include_depth == 0) {
                    if (spliced == 1) {
                        for (p = g_line_node_head.next; p != 0; p = p->next) {
                            node = p;
                        }
                        report_cmn_message(g_cur_file_ctx->file_rec->name,
                                           (int)node->line_no,
                                           MSG_UNFINISHED_SPLICE, 0);
                    }
                    g_eof_flag = 1;
                    g_input_line_buf[0] = '\n';
                    break;
                }
                if (g_preinc_cur != 0 &&
                    (unsigned int)(main_name_len =
                                       (int)strlen(g_cmn_info->src_file)) ==
                        strlen(g_cur_file_ctx->file_rec->name) &&
                    stock_strncmp(g_cmn_info->src_file,
                                  g_cur_file_ctx->file_rec->name,
                                  (unsigned int)main_name_len) == 0) {
                    nread = format_preinclude_line();
#if SHC_RELEASE == 5010
                    if (nread == 0) {
                        ++g_cur_file_ctx->line_no;
                    } else {
                        --g_cur_file_ctx->list_no;
                    }
                } else {
                    ++g_cur_file_ctx->line_no;
                }
#else
                    if (nread == 0) {
                        if (g_cur_file_ctx->line_no != SHCFRT_LINE_NO_MAX) {
                            ++g_cur_file_ctx->line_no;
                        } else {
                            --g_cur_file_ctx->list_no;
                        }
                    }
                } else {
                    if (g_cur_file_ctx->line_no != SHCFRT_LINE_NO_MAX) {
                        ++g_cur_file_ctx->line_no;
                    }
                }
#endif
                g_line_map_cur = &g_line_node_head;
                g_line_node_head.next = 0;
                g_line_node_head.line_ptr = g_input_line_buf;
                g_line_node_head.line_no =
                    (unsigned short)g_cur_file_ctx->line_no;
                g_line_node_head.list_no = g_cur_file_ctx->list_no;
            } else if (nread == SHCFRT_LINE_ERROR) {
                report_cmn_message(
                    g_cur_file_ctx->file_rec->name, g_cur_file_ctx->line_no,
                    MSG_SOURCE_READ_FAILED, g_cur_file_ctx->file_rec->name);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            } else if (nread == SHCFRT_LINE_TOO_LONG) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no,
                                   SHCFRT_MSG_LINE_TOO_LONG, 0);
                fatal_exit(SHC_STAGE_STATUS_FATAL);
            } else {
                ++g_total_lines_read;
#if defined(_MSC_VER)
                if (g_cur_file_ctx->line_no > SHCFRT_LINE_NO_MAX ||
                    get_src_line_num(buf_ptr) < 0) {
#else
                if (g_cur_file_ctx->line_no > SHCFRT_LINE_NO_MAX) {
#endif
                    report_cmn_message(g_cur_file_ctx->file_rec->name,
                                       g_cur_file_ctx->line_no,
                                       SHCFRT_MSG_LINE_NUMBER_OVERFLOW, 0);
                    fatal_exit(SHC_STAGE_STATUS_FATAL);
                }
                if ((g_cmn_info->list_flags & SHC_LIST_SOURCE) != 0) {
                    emit_source_listing_line(buf_ptr, nread,
                                             (int)get_src_line_num(buf_ptr), 0,
                                             get_list_line_num(buf_ptr));
                }
                // Trigraphs replace before testing for a trailing backslash,
                // so "??/" at end of line splices onto the next line.
                nread = replace_trigraphs_short(buf_ptr, nread);
            }
        } while (nread == 0);
        if (g_eof_flag == 1) {
            break;
        }
        buf_rem -= nread;
        buf_ptr += nread;
    } while (nread >= 2 && buf_ptr[-2] == '\\' &&
             check_sjis_line_splice() == 1);

    if (g_eof_flag == 1) {
        ret = SHCFRT_LINE_EOF;
#if SHC_RELEASE == 5010
        --g_cur_file_ctx->line_no;
#else
        if (g_cur_file_ctx->line_no != SHCFRT_LINE_NO_MAX) {
            --g_cur_file_ctx->line_no;
            --g_cur_file_ctx->list_no;
        }
#endif
        g_cmn_info->source_lines = g_cur_file_ctx->line_no;
        g_line_node_head.line_no = (unsigned short)g_cur_file_ctx->line_no;
#if SHC_RELEASE == 5010
        --g_cur_file_ctx->list_no;
#endif
        g_line_node_head.list_no = g_cur_file_ctx->list_no;
    } else {
        ret = SHCFRT_LINE_TEXT;
    }
    g_lex_ptr = g_input_line_buf;
    g_line_ptr = g_input_line_buf;
    g_cur_line_buf = g_input_line_buf;
    g_tok_buf_ptr = g_tok_buf;
    return ret;
}

void SHC_CDECL free_line_nodes(shcfrt_line_node *node)
{
    if (node->next != 0) {
        free_line_nodes(node->next);
    } else {
        g_cur_file_ctx->line_no = node->line_no;
        g_cur_file_ctx->list_no = node->list_no;
    }
    stock_free(node);
}

void SHC_CDECL free_list_recursive(shcfrt_line_node *node)
{
    if (node->next != 0) {
        free_list_recursive(node->next);
    }
    stock_free(node);
}

unsigned short SHC_CDECL get_src_line_num(const char *p)
{
    shcfrt_line_node *prev;
    shcfrt_line_node *cur;

    prev = &g_line_node_head;
    cur = g_line_node_head.next;
#if defined(_MSC_VER)
    while (cur != 0 && cur->line_ptr <= p) {
#else
    // Macro expansion rescans can pass a pointer into another buffer.
    while (cur != 0 && (size_t)cur->line_ptr <= (size_t)p) {
#endif
        prev = cur;
        cur = cur->next;
    }
    return prev->line_no;
}

void SHC_CDECL pop_file_ctx(void)
{
    --g_include_depth;
    if (g_include_depth != 0) {
        --g_cur_file_ctx;
        g_cur_file_ctx->list_no = g_cur_file_ctx[1].list_no;
    }
}

void SHC_CDECL push_file_ctx(const char *name, int len, shc_file *fp)
{
    ++g_include_depth;
    if (g_include_depth > SHCFRT_MAX_INCLUDE_DEPTH) {
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no, SHCFRT_MSG_INCLUDE_DEPTH,
                           0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    if (g_include_depth != 1) {
        ++g_cur_file_ctx;
        g_cur_file_ctx->list_no = g_cur_file_ctx[-1].list_no;
    } else {
        g_cur_file_ctx->list_no = 0;
    }
    g_cur_file_ctx->file_rec = intern_file_name(name, len);
    g_cur_file_ctx->fp = fp;
    g_cur_file_ctx->line_no = 0;
}

void SHC_CDECL pop_and_close_file(void)
{
    int rc;

    if (stock_fclose(g_cur_file_ctx->fp) != 0) {
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no,
                           SHCFRT_MSG_SOURCE_CLOSE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    } else {
        pop_file_ctx();
    }
    if (g_include_depth >= SHCFRT_SAVED_DEPTH_FIRST &&
        g_include_depth <= SHCFRT_SAVED_DEPTH_LAST) {
#if SHC_RELEASE >= 5104
        g_cur_file_ctx->fp =
            g_reopen_stack[g_include_depth - SHCFRT_SAVED_DEPTH_FIRST].fp;
#else
        g_cur_file_ctx->fp = g_reopen_stack[g_include_depth].fp;
#endif
    }
    if (g_include_depth >= SHCFRT_CLOSING_DEPTH_FIRST &&
        g_include_depth <= SHCFRT_CLOSING_DEPTH_LAST) {
        // stock_fseek runs before testing whether stock_fopen returned null;
        // native stock_fseek returns -1 on a null stream.
        g_cur_reopen->fp =
            stock_fopen(g_cur_reopen->file_node->name, g_open_mode_r);
        rc = stock_fseek(g_cur_reopen->fp, g_cur_reopen->file_pos,
                         SHCFRT_SEEK_SET);
        if (g_cur_reopen->fp == 0 || rc != 0) {
            report_cmn_message(g_cur_reopen->file_node->name,
                               g_cur_file_ctx->line_no, MSG_SOURCE_SEEK_FAILED,
                               0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        }
        if (g_include_depth > SHCFRT_CLOSING_DEPTH_FIRST) {
            --g_cur_reopen;
        }
        g_reopen_flag = 0;
    }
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

unsigned char SHC_CDECL check_sjis_line_splice(void)
{
    unsigned char scanning;
    char *p;

    // Shift-JIS trail bytes cover 0x40..0x7e and 0x80..0xfc, which includes
    // 0x5c ('\\'), so walk lead/trail pairs from the start of the buffer.
    scanning = 1;
    p = g_input_line_buf;
    if (g_cmn_info->input_encoding != SHCFRT_ENCODING_EUC) {
        do {
            if (((unsigned char)*p & 0x80U) != 0 &&
                ((unsigned char)*p < 0xa0U || (unsigned char)*p > 0xdfU)) {
                p += 2;
            } else if (*p == '\n' || (*p == '\\' && *(p + 1) == '\n')) {
                scanning = 0;
            } else {
                ++p;
            }
        } while (scanning == 1);
        if (*p == '\\') {
            return 1;
        }
        return 0;
    }
    return 1;
}

int SHC_CDECL get_list_line_num(const char *pos)
{
    shcfrt_line_node *prev;
    shcfrt_line_node *cur;

    prev = &g_line_node_head;
    cur = g_line_node_head.next;
#if defined(_MSC_VER)
    while (cur != 0 && cur->line_ptr <= pos) {
#else
    while (cur != 0 && (size_t)cur->line_ptr <= (size_t)pos) {
#endif
        prev = cur;
        cur = cur->next;
    }
    return prev->list_no;
}
