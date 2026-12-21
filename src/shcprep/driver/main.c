// The run: open the request's files, preprocess its source and clean up.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_io.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_pragma.h"
#include "shcprep_request.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

void SHC_CDECL shcprep_main(int argc, char **argv)
{
    int status;

#if SHC_RELEASE < 5101
    print_banner(SHC_CMN_PREP);
#endif
    g_phase_state = SHCPREP_INITIALIZING;
    g_debug_flags = 0;
    g_reopen_depth = 0;
    install_signal_handlers(0);
    g_saved_argv = argv;
    g_started = 1;
    g_hide_marker_cnt = 0;

    status = init_preprocessor(argc, argv);
    g_phase_state = SHCPREP_SCANNING;
    if (status == 0) {
        run_preprocessor();
        g_phase_state = SHCPREP_FINISHING;
        cleanup_preprocessor(argc, argv);
        if (g_cmn_info->err_count != 0) {
            status = SHC_STAGE_STATUS_ERROR;
        } else if (g_cmn_info->warn_count != 0) {
            status = SHC_STAGE_STATUS_WARNING;
        }
    } else {
        // With no line to scan, the report of an open #if comes too
        // late to affect the status.
        if (g_asmb_head == 0) {
            emit_diag_by_file_id(g_cur_file_ctx->file_node->tag,
                                 g_cur_file_ctx->line_no,
                                 SHCPREP_MSG_EMPTY_SOURCE, 0);
            status = SHC_STAGE_STATUS_ERROR;
        } else if (g_cmn_info->err_count != 0) {
            status = SHC_STAGE_STATUS_ERROR;
        } else {
            status = g_cmn_info->warn_count != 0 ? SHC_STAGE_STATUS_WARNING : 0;
        }
        g_phase_state = SHCPREP_FINISHING;
        cleanup_preprocessor(argc, argv);
    }
    finish_and_exit(status);
}

void SHC_CDECL run_preprocessor(void)
{
    short id;
    shcprep_inline_asm *entry;

    advance_token_stream();
    if (g_cur_tok->eof_flag != 0 && g_asmb_head == 0) {
        emit_diag_by_file_id(g_cur_tok->file_no, g_cur_tok->line_no,
                             SHCPREP_MSG_EMPTY_SOURCE, 0);
    }
    while (g_cur_tok->eof_flag == 0) {
        if (g_cmn_info->cpp_info->preprocessor == 0) {
            sync_line_marker();
        }
        if (g_cur_tok->varc == SHCPREP_WORD_IDENT) {
            id = intern_pragma_sym_id(g_cur_tok->hash, g_cur_tok->text,
                                      g_cur_tok->len);
            if (g_cmn_info->cpp_info->preprocessor == 0) {
                emit_id_ref_token(id, g_cur_tok->attr);
            }
            if (g_brace_depth == 0) {
                entry = find_pragma_inlasm(g_cur_tok->text, g_cur_tok->len);
                if (entry != 0) {
                    entry->file_no = g_cur_tok->file_no;
                    entry->line_no = g_cur_tok->line_no;
                    advance_token_stream();
                    if (g_cur_tok->delc != SHCPREP_LPAREN) {
                        continue;
                    }
                    if (g_cmn_info->cpp_info->preprocessor == 0) {
                        sync_line_marker();
                        emit_token_record(g_cur_tok);
                    }
                    scan_inlasm_body_trigger(entry);
                }
            }
        } else {
            if (g_cur_tok->delc == SHCPREP_LBRACE) {
                ++g_brace_depth;
            } else if (g_cur_tok->delc == SHCPREP_RBRACE) {
                --g_brace_depth;
            }
            if (g_cmn_info->cpp_info->preprocessor == 0) {
                emit_token_record(g_cur_tok);
            }
        }
        advance_token_stream();
    }
}

// Pass fields of the token or tracker. Both arguments are read again
// after the write.
#define RECORD_LOCATION(line, file)                                            \
    do {                                                                       \
        emit_line_rec_token((line), (file));                                   \
        tracker->cur_line = (line);                                            \
        tracker->cur_file = (file);                                            \
    } while (0)

void SHC_CDECL sync_line_marker(void)
{
    shcprep_line_tracker *tracker;

    tracker = g_line_tracker;
    if (g_cur_tok->conc == SHCPREP_CONST_STRING) {
        if (tracker->cur_line != tracker->pending_line ||
            tracker->cur_file != tracker->pending_file) {
            RECORD_LOCATION(tracker->pending_line, tracker->pending_file);
        }
        if (g_in_macro_expansion != 1 && tracker->has_saved == 1) {
            tracker->has_saved = 0;
        }
    } else if (g_in_macro_expansion == 1 && tracker->has_saved == 1) {
        if (tracker->cur_line != tracker->saved_line ||
            tracker->cur_file != tracker->saved_file) {
            RECORD_LOCATION(tracker->saved_line, tracker->saved_file);
        }
        tracker->has_saved = 0;
    } else if (g_in_macro_expansion != 1) {
        if (g_cur_tok->line_no != tracker->cur_line ||
            g_cur_tok->file_no != tracker->cur_file) {
            RECORD_LOCATION(g_cur_tok->line_no, g_cur_tok->file_no);
        }
    }
}

// Report an output file's open or close failure at line zero of the main
// source and end the run. The original has these two calls at each failure.
static SHC_INLINE void output_error(int code)
{
#if !defined(_MSC_VER)
    // The token file may have failed to open or already be closed.
    // In either case only the message file can carry the diagnostic.
    if (code == SHC_MSG_CLOSE_FAILED ||
        (g_tkn_stream != 0 && g_tkn_stream->fp == 0)) {
        append_message(g_cmn_info->src_file, 0, code, 0);
        finish_and_exit(SHC_STAGE_STATUS_FATAL);
        return;
    }
#endif
    emit_diag_by_file_name(g_cmn_info->src_file, 0, code, 0);
    finish_and_exit(SHC_STAGE_STATUS_FATAL);
}

#define OPEN_OUTPUT(stream, path, mode)                                        \
    do {                                                                       \
        (stream)->fp = stock_fopen((path), (mode));                            \
        if ((stream)->fp == 0) {                                               \
            output_error(SHC_MSG_OPEN_FAILED);                                 \
        }                                                                      \
    } while (0)

short SHC_CDECL init_preprocessor(int argc, char **argv)
{
    short result;

    (void)argc;
    g_cmn_info = read_cmn_file(SHC_CMN_PREP, argv[1]);
    g_cmn_info->symbol_count = 0;
    g_cmn_info->file_tags = 0;
    g_debug_flags = g_cmn_info->extra_frt;
    g_brace_depth = 0;

    if (g_cmn_info->cpp_info->preprocessor == 0) {
        g_tkn_stream = &g_tkn_stream_obj;
        OPEN_OUTPUT(g_tkn_stream, g_cmn_info->cpp_info->tkn_path,
                    g_str_mode_wb);
        g_id_stream = &g_id_stream_obj;
        OPEN_OUTPUT(g_id_stream, g_cmn_info->cpp_info->id_path, g_str_mode_wb);
    }
    if (g_cmn_info->cpp_info->preprocessor == 1) {
        g_pp_stream = &g_pp_stream_obj;
        OPEN_OUTPUT(g_pp_stream, g_cmn_info->cpp_info->preprocessor_path,
                    g_str_mode_wb);
    }
    if (g_cmn_info->cpp_info->browser != 0 || g_cmn_info->debug_enabled != 0) {
        g_xref_stream = &g_xref_stream_obj;
        OPEN_OUTPUT(g_xref_stream, g_cmn_info->cpp_info->dtb_path,
                    g_str_mode_wb);
        write_xref_header();
    }
#if SHC_RELEASE >= 5031
    if (g_cmn_info->dwi_enabled != 0) {
        g_disp_stream = &g_disp_stream_obj;
        OPEN_OUTPUT(g_disp_stream, g_cmn_info->dwi_path, g_str_mode_wb);
        write_disp_header();
    }
#endif
    if (g_cmn_info->list_enabled != 0) {
        g_list_stream = &g_list_stream_obj;
        if ((g_cmn_info->list_flags & SHC_LIST_OBJECT) != 0) {
#if SHC_RELEASE >= 5104
            g_list_stream->fp =
                stock_fopen(g_cmn_info->list_bin_path, g_str_mode_wb);
#else
            g_list_stream->fp =
                stock_fopen(g_cmn_info->list_bin_path, g_str_mode_a);
#endif
        } else {
            g_list_stream->fp =
                stock_fopen(g_cmn_info->list_path, g_str_mode_a);
        }
        if (g_list_stream->fp == 0) {
            output_error(SHC_MSG_OPEN_FAILED);
        }
    }
    if (g_cmn_info->code_mode == SHCPREP_ASSEMBLY_CODE) {
        g_asm_stream = &g_asm_stream_obj;
        OPEN_OUTPUT(g_asm_stream, g_cmn_info->asl_path, g_str_mode_wb_plus);
    }

    // init_source_file, the last step, sets g_cur_file_ctx. Until then
    // fatal_macro_error faults on the current file's name and line.
    init_keywords();
    g_asmb_head = 0;
    g_asmb_tail = 0;
    g_asmb_active = 0;
    g_asmb_count = 0;
    g_pragma_inline_list = 0;
    g_inlasm_list = 0;
    g_cur_inlasm = 0;
    g_inlasm_capturing = 0;
    g_inlasm_end_ptr = 0;
    g_preinc_cur = g_cmn_info->preincludes;
    g_pragma_gbr_list = 0;
    g_pragma_attr_list = 0;
    g_pragma_abs16_list = 0;
    g_id_list_head = 0;
    g_macro_span = &g_macro_span_obj;
    g_line_tracker = &g_line_tracker_obj;
    g_pragma_aligndata8_list = 0;
#if SHC_RELEASE >= 5101
    g_pragma_aligndata32_list = 0;
#endif
    zero_dwords(&g_line_tracker_obj, sizeof(g_line_tracker_obj) / 4);

    init_predefined_macros();
    result = init_source_file();
    if (result == 1) {
        emit_diag_by_file_name(g_cmn_info->src_file, 0,
                               SHCPREP_MSG_SOURCE_OPEN_FAILED,
                               g_cmn_info->src_file);
        finish_and_exit(SHC_STAGE_STATUS_FATAL);
    }
    g_cur_tok = &g_tok_buf_a;
    g_prev_tok = &g_tok_buf_b;
    return result;
}

void SHC_CDECL cleanup_preprocessor(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (g_phase_state == SHCPREP_FINISHING) {
        report_open_conditional(g_cur_file_ctx->file_node->tag,
                                g_cur_file_ctx->line_no);
    }
    if (g_cmn_info->list_enabled != 0) {
        flush_listing_page();
        if (stock_fclose(g_list_stream->fp) != 0) {
            output_error(SHC_MSG_CLOSE_FAILED);
        }
    }
    if (g_cmn_info->cpp_info->preprocessor == 0) {
        buf_flush(g_tkn_stream);
        if (stock_fclose(g_tkn_stream->fp) != 0) {
            output_error(SHC_MSG_CLOSE_FAILED);
        }
        write_id_table();
        if (stock_fclose(g_id_stream->fp) != 0) {
            output_error(SHC_MSG_CLOSE_FAILED);
        }
    } else {
        buf_flush(g_pp_stream);
        if (stock_fclose(g_pp_stream->fp) != 0) {
            output_error(SHC_MSG_CLOSE_FAILED);
        }
    }
    if (g_cmn_info->cpp_info->browser != 0 || g_cmn_info->debug_enabled != 0) {
        buf_flush(g_xref_stream);
        finish_xref();
        if (stock_fclose(g_xref_stream->fp) != 0) {
            output_error(SHC_MSG_CLOSE_FAILED);
        }
    }
#if SHC_RELEASE >= 5031
    if (g_cmn_info->dwi_enabled != 0) {
        buf_flush(g_disp_stream);
        finish_disp();
        if (stock_fclose(g_disp_stream->fp) != 0) {
            output_error(SHC_MSG_CLOSE_FAILED);
        }
    }
#endif
    if (g_cmn_info->code_mode == SHCPREP_ASSEMBLY_CODE) {
        buf_flush(g_asm_stream);
        if (stock_fclose(g_asm_stream->fp) != 0) {
            output_error(SHC_MSG_CLOSE_FAILED);
        }
    }
}

// An earlier open can fail before initialization reaches this output.
// The original assumes the stream pointer is already set.
#if defined(_MSC_VER)
#define IS_OPEN(stream) ((stream)->fp != 0)
#else
#define IS_OPEN(stream) ((stream) != 0 && (stream)->fp != 0)
#endif

void SHC_CDECL finish_and_exit(int status)
{
    switch (g_phase_state) {
    case SHCPREP_INITIALIZING:
        g_phase_state = SHCPREP_EXITING;
        if (g_cmn_info != 0) {
#if defined(_MSC_VER)
            // The original closes the request's saved tail here. In the
            // native build write_cmn_trailing_file closes it after copying
            // its bytes.
            close_and_delete_temp_files();
#endif
            if (g_cmn_info->list_enabled != 0 && IS_OPEN(g_list_stream)) {
                flush_listing_page();
                stock_fclose(g_list_stream->fp);
            }
            if ((g_cmn_info->cpp_info->browser != 0 ||
                 g_cmn_info->debug_enabled != 0) &&
                IS_OPEN(g_xref_stream)) {
                finish_xref();
                stock_fclose(g_xref_stream->fp);
            }
#if SHC_RELEASE >= 5031
            if (g_cmn_info->dwi_enabled != 0 && IS_OPEN(g_disp_stream)) {
                finish_disp();
                stock_fclose(g_disp_stream->fp);
            }
#endif
            if (g_cmn_info->cpp_info->preprocessor == 0 &&
                IS_OPEN(g_id_stream)) {
                write_id_table();
                stock_fclose(g_id_stream->fp);
            }
            ++g_saved_argv;
            write_cmn_file(SHC_CMN_PREP, *g_saved_argv);
        }
        stock_exit(SHC_STAGE_EXIT_CODE(status));
        break;

    case SHCPREP_SCANNING:
        g_phase_state = SHCPREP_EXITING;
        g_cmn_info->source_lines = g_cur_file_ctx->line_no;
        if ((g_cmn_info->list_flags & SHC_LIST_EXPANSION) != 0 &&
            g_cur_file_ctx->line_no <= SHCPREP_LINE_NO_MAX) {
            emit_source_listing_line(
                g_cur_line_buf, (int)strlen(g_cur_line_buf),
                get_src_line_num(g_cur_line_buf), SHCPREP_LIST_KEEP_MARK,
                get_list_line_num(g_cur_line_buf));
        }
        g_cur_line_buf += strlen(g_cur_line_buf);
        cleanup_preprocessor(0, g_saved_argv);
        ++g_saved_argv;
        write_cmn_file(SHC_CMN_PREP, *g_saved_argv);
        stock_exit(SHC_STAGE_EXIT_CODE(status));
        break;

    case SHCPREP_FINISHING:
        ++g_saved_argv;
        g_phase_state = SHCPREP_EXITING;
        write_cmn_file(SHC_CMN_PREP, *g_saved_argv);
        close_and_delete_temp_files();
        stock_exit(SHC_STAGE_EXIT_CODE(status));
        break;

    default:
        stock_exit(SHC_STAGE_EXIT_CODE(status));
    }
}

void SHC_CDECL install_signal_handlers(int disable)
{
    if (disable != 1) {
        stock_signal(SHC_SIGINT, handle_interrupt_signal);
        stock_signal(SHC_SIGBREAK, handle_fatal_signal);
        stock_signal(SHC_SIGILL, handle_fatal_signal);
        stock_signal(SHC_SIGABRT, handle_fatal_signal);
        stock_signal(SHC_SIGSEGV, handle_fatal_signal);
    }
}

void SHC_CDECL handle_interrupt_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
    stock_exit(SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERRUPT));
}

void SHC_CDECL handle_fatal_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
    if (g_installed_cmn_info != 0 && SHC_CMN_IS_CPP(g_installed_cmn_info) &&
        g_installed_cmn_info->phase_mode == SHC_CMN_FRT &&
        g_installed_cmn_info->err_count > 0 &&
        (g_installed_cmn_info->driver_flags & SHC_CMN_STAGE_TIMES) == 0) {
        write_cmn_file(SHC_CMN_FRT, g_cmn_output_path);
        stock_exit(SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_ERROR));
    }
    stock_exit(SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL_SIGNAL));
}

#if SHC_RELEASE < 5101
void SHC_CDECL print_banner(short phase)
{
    stock_fputs(g_phase_banners[phase], &g_stderr_file);
    // Both arms end the line in the same way. VC4.1 builds R26 to R32 only
    // with the test. Without it, VC4.1 is 9 bytes short.
    if (phase == SHC_CMN_TIL) {
        stock_fputc('\n', &g_stderr_file);
    } else {
        stock_fputc('\n', &g_stderr_file);
    }
    stock_fflush(&g_stderr_file);
}
#endif
