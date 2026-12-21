// Parser token stream advance, file-tag diagnostic dispatch, and
// phase-dependent fatal termination.
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"
#include "shcfrt_macro.h"
#include "shcfrt_parser.h"

void SHC_CDECL next_parser_tok(void)
{
    shcfrt_token *tmp;

    tmp = g_cur_tok;
    g_cur_tok = g_peek_tok;
    g_peek_tok = tmp;
    if (g_unget_tok_flag == 0) {
        get_next_token();
        if ((g_debug_flags & SHCFRT_DBG_TOKENS) != 0) {
            dump_cur_tok_debug();
        }
    } else {
        g_unget_tok_flag = 0;
    }
}

void SHC_CDECL emit_diag_by_file_id(int file_id, int line, int msg_id,
                                    const char *arg)
{
    shc_cmn_file_tag *node;

#if SHC_RELEASE >= 5026
    if (g_cmn_info->message_all == 0 && msg_id < 1000) {
        return;
    }
#endif
    if (msg_id >= 2000) {
        g_expr_err_flags |= SHCFRT_EXPR_ERROR_RECORDED;
    }
    for (node = g_cmn_info->file_tags; node != 0; node = node->next) {
        if (node->tag == file_id) {
            break;
        }
    }
    if (node != 0) {
        report_cmn_message(node->name, line, msg_id, arg);
    } else {
        report_cmn_message("*******", line, SHCFRT_MSG_UNKNOWN_FILE_ID, 0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
    }
}

void SHC_CDECL emit_diag_with_len_str(int file_id, int line, int msg_id,
                                      const char *str, int len)
{
    int i;

    if (str != 0) {
        for (i = 0; i < len; i++) {
            g_diag_str_buf[i] = str[i];
        }
        g_diag_str_buf[i] = '\0';
    } else {
        g_diag_str_buf[0] = '\0';
    }
    emit_diag_by_file_id(file_id, line, msg_id, g_diag_str_buf);
}

void SHC_CDECL fatal_exit(int code)
{
    switch (g_phase_stage) {
    case SHCFRT_PHASE_STARTUP:
        g_phase_stage = SHCFRT_PHASE_ABORTING;
        if (g_cmn_info != 0) {
            close_and_delete_temp_files();
            // init_frontend sets g_lst_stream just before opening the listing,
            // after opening .ila, .sym, .int, .swi, and the string temporary
            // file; an earlier open failure with list_enabled active faults on
            // null g_lst_stream and enters handle_crash_signal.
            if (g_cmn_info->list_enabled != 0 && g_lst_stream->fp != 0) {
                flush_listing_page();
                stock_fclose(g_lst_stream->fp);
            }
        }
        stock_exit(SHC_STAGE_EXIT_CODE(code));
        break;
    case SHCFRT_PHASE_PARSE:
        g_phase_stage = SHCFRT_PHASE_ABORTING;
        g_cmn_info->source_lines = g_cur_file_ctx->line_no;
        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0 &&
            g_cur_file_ctx->line_no <= SHCFRT_LINE_NO_MAX) {
            emit_source_listing_line(g_cur_line_buf,
                                     (int)strlen(g_cur_line_buf),
                                     (int)get_src_line_num(g_cur_line_buf), 0,
                                     get_list_line_num(g_cur_line_buf));
        }
        g_cur_line_buf += strlen(g_cur_line_buf);
        term_frontend(0, g_drv_argv);
        stock_exit(SHC_STAGE_EXIT_CODE(code));
        break;
    case SHCFRT_PHASE_SHUTDOWN:
        close_and_delete_temp_files();
        stock_exit(SHC_STAGE_EXIT_CODE(code));
        break;
    default:
        stock_exit(SHC_STAGE_EXIT_CODE(code));
        break;
    }
}
