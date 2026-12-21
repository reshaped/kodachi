// #pragma section directive handler, request section_list insertion (including
// R10's $8 aligned companion section), and directive line-advancing and
// fatal-listing helpers.
#include "shcfrt_io.h"
#include "shcfrt_pragma.h"

#include <ctype.h>

#if defined(_MSC_VER)
#define CTYPE_ARG(c) ((int)(c))
#else
#define CTYPE_ARG(c) ((unsigned char)(c))
#endif

#define SECTION_NAME_LIMIT 31
#define LAST_NAMED_SECTION_ID 67

#define MSG_SECTION_NAME_TOO_LONG 2710
#define MSG_TOO_MANY_SECTIONS 2711
#define MSG_EMPTY_SECTION_LIST 4107

void SHC_CDECL handle_pragma_section(void)
{
    shcfrt_token tok;
    shcfrt_token next_tok;
    short bad_num;
    short sec_id;

#if SHC_RELEASE >= 5103
    g_section_allow_dollar = 1;
#endif
    g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
    while (tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &tok, 0, 1);
    }
    if (tok.tok_class != SHCFRT_NEWLINE) {
        bad_num = 0;
        if (tok.lit_kind == SHCFRT_INTEGER) {
            if (tok.text[0] == '0' ||
                !isdigit(CTYPE_ARG(tok.text[tok.len - 1]))) {
                bad_num = 1;
            }
        }
        if ((tok.lit_kind == SHCFRT_INTEGER && bad_num == 0) ||
            tok.kind == SHCFRT_NAME || tok.kind == SHCFRT_MACRO_NAME) {
            if (tok.len <= SECTION_NAME_LIMIT) {
                g_line_ptr = scan_token(g_line_ptr, &next_tok, 0, 1);
                while (next_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &next_tok, 0, 1);
                }
                if (next_tok.tok_class == SHCFRT_NEWLINE) {
                    sec_id = find_section_name_id(tok.text, (short)tok.len);
                    if (sec_id == 0) {
                        // VC4.1 builds the originals only with sec_count
                        // reached through count. With g_cmn_info->sec_count,
                        // it emits 2 more bytes. VC6 builds either.
                        short *count = &g_cmn_info->sec_count;
                        if (*count < LAST_NAMED_SECTION_ID) {
                            (*count)++;
                            add_section_name_entry(tok.text, (short)tok.len,
                                                   g_cmn_info->sec_count);
#if SHC_RELEASE == 5010
                            // R10 also reserves the next section ID for the
                            // eight-byte aligned <name>$8 companion section.
                            g_cur_secno = g_cmn_info->sec_count++;
#else
                            g_cur_secno = g_cmn_info->sec_count;
#endif
                        } else {
                            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                                 MSG_TOO_MANY_SECTIONS, 0);
                            g_cur_secno = SHCFRT_SECTION_DEFAULT;
                        }
                    } else {
                        g_cur_secno = sec_id;
                    }
                } else {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_SYNTAX, 0);
                    g_cur_secno = SHCFRT_SECTION_DEFAULT;
                }
            } else {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_SECTION_NAME_TOO_LONG, 0);
                g_cur_secno = SHCFRT_SECTION_DEFAULT;
            }
        } else {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                 SHCFRT_MSG_SYNTAX, 0);
            g_cur_secno = SHCFRT_SECTION_DEFAULT;
        }
    } else {
        g_cur_secno = SHCFRT_SECTION_DEFAULT;
    }
#if SHC_RELEASE >= 5103
    g_section_allow_dollar = 0;
#endif
}

void SHC_CDECL add_section_name_entry(char *name, short len, short sec_id)
{
    shc_cmn_section *p;
    shc_cmn_section *node;
#if SHC_RELEASE == 5010
    shc_cmn_section *companion;
#endif

    node = (shc_cmn_section *)stock_calloc(1U, sizeof(*node));
    if (node == 0) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        abort_listing_line(SHC_STAGE_STATUS_FATAL);
    }
#if SHC_RELEASE == 5010
    companion = (shc_cmn_section *)stock_calloc(1U, sizeof(*companion));
    if (companion == 0) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        abort_listing_line(SHC_STAGE_STATUS_FATAL);
    }
#endif
    node->name = (char *)stock_malloc((unsigned int)(len + 1));
    if (node->name == 0) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        abort_listing_line(SHC_STAGE_STATUS_FATAL);
    }
#if SHC_RELEASE == 5010
    companion->name = (char *)stock_malloc((unsigned int)(len + 3));
    if (companion->name == 0) {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                             SHC_MSG_MEMORY_OVERFLOW, 0);
        abort_listing_line(SHC_STAGE_STATUS_FATAL);
    }
#endif
    stock_strncpy(node->name, name, (unsigned int)len);
    node->name[len] = '\0';
    node->name_len = len;
    node->kind = sec_id;
#if SHC_RELEASE == 5010
    node->next = companion;
    stock_strncpy(companion->name, name, (unsigned int)len);
    companion->name[len] = '$';
    companion->name[len + 1] = '8';
    companion->name[len + 2] = '\0';
    companion->name_len = (short)(len + 2);
    companion->kind = (short)(sec_id + 1);
    companion->next = 0;
#else
    node->next = 0;
#endif
    if (g_cmn_info->section_list != 0) {
        for (p = g_cmn_info->section_list; p->next != 0; p = p->next) {
        }
        p->next = node;
        return;
    }
    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_EMPTY_SECTION_LIST,
                         0);
    abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
}

void SHC_CDECL read_next_line_and_emit_nl(void)
{
    g_line_read_status = flush_listing_and_read_line();
}

void SHC_CDECL skip_to_next_line(void)
{
    if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
        emit_source_listing_line(
            g_cur_line_buf, (int)strlen(g_cur_line_buf), g_tok_line_no,
            (g_cond_skip_state == 1) ? SHCFRT_MARK_SKIPPED : 0, g_tok_list_no);
    }
    g_cond_skip_state = 1;
    g_line_read_status = refill_input_line();
    while (g_line_read_status != SHCFRT_LINE_DIRECTIVE &&
           g_line_read_status != SHCFRT_LINE_EOF) {
        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
            emit_source_listing_line(
                g_cur_line_buf, (int)strlen(g_cur_line_buf),
                g_cur_file_ctx->line_no, SHCFRT_MARK_SKIPPED,
                g_cur_file_ctx->list_no);
        }
        g_line_read_status = refill_input_line();
    }
}

void SHC_CDECL abort_listing_line(int code)
{
    if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
        emit_source_listing_line(g_cur_line_buf, (int)strlen(g_cur_line_buf),
                                 g_tok_line_no, 0, g_tok_list_no);
    }
    // Advance g_cur_line_buf to its trailing NUL so fatal_exit does not emit
    // the unfinished line a second time.
    g_cur_line_buf += strlen(g_cur_line_buf);
    fatal_exit(code);
}

int SHC_CDECL flush_listing_and_read_line(void)
{
    if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0) {
        emit_source_listing_line(g_cur_line_buf, (int)strlen(g_cur_line_buf),
                                 g_cur_file_ctx->line_no,
                                 (g_cond_skip_state == 1) ? SHCFRT_MARK_SKIPPED
                                                          : 0,
                                 g_cur_file_ctx->list_no);
    }
    g_line_read_status = refill_input_line();
    return g_line_read_status;
}
