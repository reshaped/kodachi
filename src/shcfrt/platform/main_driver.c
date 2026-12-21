// Front-end phase driver: loads the .cmn request, opens intermediate streams,
// runs translation-unit parsing, appends deferred pooled strings to .int,
// flushes and closes outputs, and rewrites the request.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_disc.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"
#include "shcfrt_request.h"

#define STR_COPY_CHUNK 0x400

void SHC_CDECL shcfrt_main(int argc, char **argv)
{
    int status;

#if SHC_RELEASE < 5101
    print_banner(SHC_CMN_FRT);
#endif
    g_phase_stage = SHCFRT_PHASE_STARTUP;
    g_debug_flags = 0;
    g_reopen_flag = 0;
    install_signal_handlers(0);
    g_drv_argv = argv;
    g_unused_init_flag = 1;
    g_hide_marker_cnt = 0;
    status = init_frontend(argc, argv);
    g_phase_stage = SHCFRT_PHASE_PARSE;
    if (status == 0) {
        file_parse();
        g_phase_stage = SHCFRT_PHASE_SHUTDOWN;
        term_frontend(argc, argv);
        if (g_cmn_info->err_count != 0) {
            status = SHC_STAGE_STATUS_ERROR;
        } else if (g_cmn_info->warn_count != 0) {
            status = SHC_STAGE_STATUS_WARNING;
        }
    } else {
        if (g_asmb_head == 0) {
            emit_diag_by_file_id(g_cur_file_ctx->file_rec->tag,
                                 g_cur_file_ctx->line_no,
                                 SHCFRT_MSG_EMPTY_TRANSLATION_UNIT, 0);
            status = SHC_STAGE_STATUS_ERROR;
        } else {
            emit_empty_tu();
            if (g_cmn_info->err_count != 0) {
                status = SHC_STAGE_STATUS_ERROR;
            } else if (g_cmn_info->warn_count != 0) {
                status = SHC_STAGE_STATUS_WARNING;
            } else {
                status = 0;
            }
        }
        g_phase_stage = SHCFRT_PHASE_SHUTDOWN;
        term_frontend(argc, argv);
    }
    fatal_exit(status);
}

short SHC_CDECL init_frontend(int argc, char **argv)
{
    short res;

    (void)argc;
    g_cmn_info = read_cmn_file(SHC_CMN_FRT, argv[1]);
    g_cmn_info->label_count = 0;
    g_cmn_info->symbol_count = 0;
    g_cmn_info->file_tags = 0;
    g_debug_flags = g_cmn_info->extra_frt;

    if (ast_pool_init((short)sizeof(shcfrt_expr), SHCFRT_AST_POOL_NODES) ==
        -1) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    ast_set_oom_handler(ast_oom_handler);

    g_neg_sym_id = SHCFRT_SYM_NUMBER_LIMIT;
    g_cur_secno = SHCFRT_SECTION_DEFAULT;
    g_buf_ila = &g_iobuf_ila;
    g_buf_ila->fp = stock_fopen(g_cmn_info->ila_path, "wb");
    if (g_buf_ila->fp == 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }

    g_buf_sym = &g_iobuf_sym;
    g_buf_sym->fp = stock_fopen(g_cmn_info->sym_path, "wb");
    if (g_buf_sym->fp == 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }

    g_init_stream = &g_iobuf_init;
    g_init_stream->fp = stock_fopen(g_cmn_info->int_path, "wb");
    if (g_init_stream->fp == 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }

    g_buf_swi = &g_iobuf_swi;
    g_buf_swi->fp = stock_fopen(g_cmn_info->swi_path, "wb");
    if (g_buf_swi->fp == 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }

    g_buf_tmp = &g_iobuf_tmp;
    g_buf_tmp->fp = open_temp_file();
    if (g_buf_tmp->fp == 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }

    if (g_cmn_info->list_enabled != 0) {
        g_lst_stream = &g_iobuf_lst;
        if ((g_cmn_info->list_flags & SHC_LIST_OBJECT) != 0) {
            g_lst_stream->fp = stock_fopen(g_cmn_info->list_bin_path, "wb");
        } else {
            g_lst_stream->fp = stock_fopen(g_cmn_info->list_path, "a");
        }
        if (g_lst_stream->fp == 0) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }

    if (g_cmn_info->debug_enabled != 0) {
        g_db1_stream = &g_iobuf_dbg;
        g_db1_stream->fp = stock_fopen(g_cmn_info->db1_path, "wb");
        if (g_db1_stream->fp == 0) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }

#if SHC_RELEASE >= 5031
    if (g_cmn_info->dwi_enabled != 0) {
        g_disc_stream = &g_iobuf_disc;
        g_disc_stream->fp = stock_fopen(g_cmn_info->dwi_path, "wb");
        if (g_disc_stream->fp == 0) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        begin_disc_output();
    }
#endif

    if (g_cmn_info->code_mode == SHCFRT_ASSEMBLY_CODE) {
        g_asm_out_buf = &g_iobuf_asl;
        g_asm_out_buf->fp = stock_fopen(g_cmn_info->asl_path, "wb+");
        if (g_asm_out_buf->fp == 0) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }

    init_builtin_keywords();
    g_asmb_head = 0;
    g_asmb_tail = 0;
    g_asmb_active = 0;
    g_asmb_count = 0;
    g_pragma_func_inline_list = 0;
    g_inlasm_list = 0;
    g_cur_inlasm = 0;
    g_inlasm_capturing = 0;
    g_inlasm_end_ptr = 0;
    g_pragma_gbr_list = 0;
    g_pragma_attr_list = 0;
    g_pragma_abs16_list = 0;
    g_preinc_cur = g_cmn_info->preincludes;
    g_intr_func_type = 0;
    g_pragma_greg_list = 0;
    g_pragma_align8_list = 0;
#if SHC_RELEASE >= 5101
    g_pragma_align32_list = 0;
#endif
    g_switch_id_seq = 0;
#if SHC_RELEASE >= 5103
    g_section_allow_dollar = 0;
#endif

    init_predefined_macros();
    impSYM();
    res = init_source_file();
    if (res == 1) {
        report_cmn_message(g_cmn_info->src_file, 0,
                           SHCFRT_MSG_SOURCE_OPEN_FAILED, g_cmn_info->src_file);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    g_cur_tok = &g_tok_buf_0;
    g_peek_tok = &g_tok_buf_1;
    return res;
}

void SHC_CDECL ast_oom_handler(void)
{
    emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                         SHCFRT_MSG_AST_POOL_EXHAUSTED, 0);
    fatal_exit(SHC_STAGE_STATUS_FATAL);
}

void SHC_CDECL term_frontend(int argc, char **argv)
{
    (void)argc;
    if (g_phase_stage == SHCFRT_PHASE_SHUTDOWN) {
        emit_pending_global_syms();
        report_open_conditional(g_cur_file_ctx->file_rec->tag,
                                g_cur_file_ctx->line_no);
    }
    buf_flush(g_buf_ila);
    buf_flush(g_buf_sym);
    buf_flush(g_init_stream);
    buf_flush(g_buf_swi);
    buf_flush(g_buf_tmp);
    copy_str_temp_to_init();
    close_and_delete_temp_files();

    if (g_cmn_info->list_enabled != 0) {
        flush_listing_page();
        if (stock_fclose(g_lst_stream->fp) != 0) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }
    if (stock_fclose(g_buf_ila->fp) != 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    if (stock_fclose(g_buf_sym->fp) != 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    if (stock_fclose(g_init_stream->fp) != 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    if (stock_fclose(g_buf_swi->fp) != 0) {
        report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED, 0);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
    if (g_cmn_info->debug_enabled != 0) {
        emit_dbg_scope_record(SHCFRT_DB1_SCOPE_FILE_END);
        buf_flush(g_db1_stream);
        if (stock_fclose(g_db1_stream->fp) != 0) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }
#if SHC_RELEASE >= 5031
    if (g_cmn_info->dwi_enabled != 0) {
        finish_disc_output();
        buf_flush(g_disc_stream);
        if (stock_fclose(g_disc_stream->fp) != 0) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }
#endif
    if (g_cmn_info->code_mode == SHCFRT_ASSEMBLY_CODE) {
        buf_flush(g_asm_out_buf);
        if (stock_fclose(g_asm_out_buf->fp) != 0) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }
    g_switch_id_seq++;
    g_cmn_info->next_switch_table = g_switch_id_seq;
    g_cmn_info->max_symbols = g_neg_sym_id;
    write_cmn_file(SHC_CMN_FRT, argv[1]);
    ast_pool_term();
}

void SHC_CDECL copy_str_temp_to_init(void)
{
    char buf[STR_COPY_CHUNK];
    int n;

    stock_fseek(g_buf_tmp->fp, 0, SHCFRT_SEEK_SET);
    while ((n = read_cmn_bytes(g_buf_tmp->fp, buf, STR_COPY_CHUNK)) != 0) {
        if (n == -1) {
            emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                                 SHC_MSG_READ_FAILED, 0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        if (write_cmn_bytes(g_init_stream->fp, buf, n) == -1) {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }
}

void SHC_CDECL dump_cur_tok_debug(void)
{
    stock_printf(TRACE_WD_VARC, (signed char)g_cur_tok->kind);
    stock_printf(TRACE_WD_CLSC, g_cur_tok->storage_class);
    stock_printf(TRACE_WD_TYPC, g_cur_tok->type_spec);
    stock_printf(TRACE_WD_CTRC, (signed char)g_cur_tok->stmt_kw);
    stock_printf(TRACE_WD_ARTC_LINE, g_cur_tok->arith_op);
    stock_printf(TRACE_WD_CMPC, g_cur_tok->rel_op);
    stock_printf(TRACE_WD_SFTC, g_cur_tok->shift_op);
    stock_printf(TRACE_WD_LOGC, (signed char)g_cur_tok->logic_op);
    stock_printf(TRACE_WD_ASSC, (signed char)g_cur_tok->assign_op);
    stock_printf(TRACE_WD_OTHC_LINE, (signed char)g_cur_tok->punct_op);
    stock_printf(TRACE_WD_DELC, (signed char)g_cur_tok->delim_kind);
    stock_printf(TRACE_WD_STAC, (signed char)g_cur_tok->expr_flags);
    stock_printf(TRACE_WD_EXPC, (signed char)g_cur_tok->unary_flags);
    stock_printf(TRACE_WD_CONC, (signed char)g_cur_tok->lit_kind);
    stock_printf(TRACE_WD_CODC_HEX, (signed char)g_cur_tok->const_type);
    if (g_cur_tok->lit_kind == SHCFRT_FLOAT) {
        stock_printf(TRACE_FLOATING_VALUE);
        if (g_cur_tok->const_type == TB_FLOAT) {
            dump_buf_write_debug(g_cur_tok->fp.bytes, 4);
        } else if (g_cur_tok->const_type == TB_DOUBLE) {
            dump_buf_write_debug(g_cur_tok->fp.bytes, 8);
        } else if (g_cur_tok->const_type == TB_LDOUBLE) {
            dump_buf_write_debug(g_cur_tok->fp.bytes, 12);
        }
    }
    stock_printf(TRACE_WD_TOKF_LINE, (signed char)g_cur_tok->flags_34);
    stock_printf(TRACE_FILE_NO, g_cur_tok->file_no);
    stock_printf(TRACE_LINE_NO, g_cur_tok->line_no);
    stock_printf(TRACE_LIST_NO, g_cur_tok->list_no);
}
