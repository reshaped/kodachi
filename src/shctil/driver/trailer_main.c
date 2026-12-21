// Run SHCTIL. Read the request, write its diagnostics and the listing's
// trailer, and move the finished files into place. Then delete the
// intermediate files and write the object status line. Open and close the
// error log, and write a line to a stream and the log at once. Report an
// error that ends the run.
#include "shctil_demangle.h"
#include "shctil_driver.h"
#include "shctil_listing.h"
#include "shctil_msg.h"
#include "shctil_request.h"

// Whether the run has a demangler to start and stop. R10 has none. The
// native build can reach its use in report_error_and_exit without a
// request.
#if !defined(_MSC_VER)
#define SHCTIL_DEMANGLES                                                       \
    (SHC_RELEASE >= 5026 && g_til_info != 0 && SHC_CMN_IS_CPP(g_til_info))
#else
#define SHCTIL_DEMANGLES (SHC_RELEASE >= 5026 && SHC_CMN_IS_CPP(g_til_info))
#endif

// Delete path if it is set and names a file. VC6, R04 to R13, builds
// delete_intermediate_files only without a do { } while (0) around the test.
// With it, VC6 saves ESI after the function tests SHC_CMN_IS_CPP, where the
// original saves it before. VC4.1 takes either.
#define SHCTIL_DELETE_IF_EXISTS(path)                                          \
    {                                                                          \
        if ((path) != 0 && SHCTIL_ACCESS((path), SHC_ACCESS_EXISTS) == 0 &&    \
            stock_remove(path) != 0) {                                         \
            report_error_and_exit(SHC_MSG_DELETE_FAILED);                      \
        }                                                                      \
    }

void SHC_CDECL finalize_listing_file(void)
{
    strcpy(g_lst_dst_path, g_til_info->list_output_path);
    strcpy(g_lst_src_path, g_til_info->list_path);
    if (SHCTIL_ACCESS(g_lst_src_path, SHC_ACCESS_EXISTS) == 0) {
        if (SHCTIL_ACCESS(g_lst_dst_path, SHC_ACCESS_EXISTS) == 0 &&
            SHCTIL_ACCESS(g_lst_dst_path, SHC_ACCESS_WRITE) != 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
        stock_remove(g_lst_dst_path);
        if (stock_rename(g_lst_src_path, g_lst_dst_path) != 0 &&
            g_fatal_reported == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
        stock_remove(g_lst_src_path);
    }
}

#if SHC_RELEASE >= 5108
#define SHC_V51_SIDECAR_INFO shc_cmn_info
#define SHC_V51_SOURCE_MEMBER src_file
#define SHC_V51_OBJECT_MEMBER output_path
#define SHC_V51_SIDECAR_FATAL report_fatal_error
#include "shc_v51_sidecar.h"
#endif

#define SHCTIL_FINALIZER finalize_dtb_file
#define SHCTIL_STEM_FILE g_til_info->src_file
#define SHCTIL_TEMP_PATH g_til_info->cpp_info->dtb_path
#define SHCTIL_FILE_EXTENSION g_str_dot_dtb
#define SHCTIL_OUTPUT_KIND SHC_SIDECAR_DTB
#include "finalize.inc"

void SHC_CDECL shctil_main(int argc, char **argv)
{
    long flag_val;
    int i;
    char *arg;
    int err;

#if SHC_RELEASE < 5101
    print_banner(SHC_CMN_TIL);
#endif
    install_signal_handlers(0);
    err = read_response_argv_file(&argv, &argc);
    if (err != 0) {
        report_error_and_exit(err);
    }
    i = 0;
    arg = argv[3];
    while (arg[i] != '\0') {
        if (arg[i] == '_') {
            arg[i] = ' ';
        }
        i++;
    }
    i = 0;
    arg = argv[4];
    while (arg[i] != '\0') {
        if (arg[i] == '_') {
            arg[i] = ' ';
        }
        i++;
    }
    parse_long_decimal(argv[2], &flag_val);
    // VC4.1, R10 to R03, builds the original only with the two assignments.
    // With the comparison's value assigned, it computes the flag with AND and
    // SHR. The original stores 1, then stores 0 over it if the flag's bit is
    // clear. VC6 takes either.
    if ((flag_val & SHC_TIL_ALL_STAGES_RAN) != 0) {
        g_all_stages_ran = 1;
    } else {
        g_all_stages_ran = 0;
    }
    g_saved_argv = argv;
    g_saved_argc = argc;
    if (SHC_RELEASE >= 5026 && SHCTIL_ACCESS(argv[1], SHC_ACCESS_EXISTS) != 0) {
        stock_exit(SHCTIL_EXIT_OK);
    }
    g_til_info = read_cmn_file(SHC_CMN_CONTROL, argv[1]);
    // The original tests g_til_info, though read_cmn_file never returns
    // null.
    if (g_til_info != 0 && g_til_info->file_tags == 0) {
        g_all_stages_ran = 0;
    }
    if (SHCTIL_DEMANGLES) {
        init_demangler();
    }
    open_error_log();
    run_diagnostic_pass();
    if (g_til_info->list_enabled == 1) {
        emit_listing_trailer();
    }
#if SHC_RELEASE >= 5031
    if (g_til_info->debug_enabled == 1) {
        if (SHC_CMN_IS_CPP(g_til_info)) {
            finalize_dtb_file();
        }
        finalize_dwi_file();
    }
    if (g_til_info->iop_enabled != 0) {
        finalize_iop_file();
    }
#else
    if (SHC_CMN_IS_CPP(g_til_info) && g_til_info->debug_enabled == 1) {
        finalize_dtb_file();
    }
#endif
    delete_intermediate_files();
    emit_object_status_line();
    close_error_log();
    if (SHCTIL_DEMANGLES) {
        cleanup_demangler();
    }
    stock_exit(SHCTIL_EXIT_OK);
}

void SHC_CDECL open_error_log(void)
{
    if (g_til_info->log_path != 0) {
        g_error_log_fp = stock_fopen(g_til_info->log_path, g_str_mode_a);
        if (g_error_log_fp == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
    } else {
        g_error_log_fp = 0;
    }
}

void SHC_CDECL close_error_log(void)
{
    if (g_error_log_fp != 0) {
        if (stock_fclose(g_error_log_fp) != 0) {
#if !defined(_MSC_VER)
            // The native build has freed the stream, so the report must
            // not write to it.
            g_error_log_fp = 0;
#endif
            report_error_and_exit(SHC_MSG_CLOSE_FAILED);
        }
        g_error_log_fp = 0;
    }
}

void SHC_CDECL write_diag_string(const char *str, shc_file *fp)
{
    stock_fputs(str, fp);
    if (g_error_log_fp != 0) {
        stock_fputs(str, g_error_log_fp);
    }
}

void SHC_CDECL delete_intermediate_files(void)
{
    struct shc_cmn_cpp_info *cpp_info;

#if !defined(_MSC_VER)
    // The original reads through a null g_til_info here when a report
    // comes before the request. The native build has nothing to delete
    // then.
    if (g_til_info == 0) {
        return;
    }
#endif
    if ((g_til_info->driver_flags & SHC_CMN_KEEP_INTERMEDIATES) != 0) {
        return;
    }
    SHCTIL_DELETE_IF_EXISTS(g_til_info->msg_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->ila_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->ilb_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->sym_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->swi_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->int_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->reg_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->sua_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->sub_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->sud_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->db1_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->db2_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->asa_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->asb_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->ofa_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->ofb_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->asl_path);
    SHCTIL_DELETE_IF_EXISTS(g_til_info->lit_path);
    if (SHC_CMN_IS_CPP(g_til_info)) {
        cpp_info = g_til_info->cpp_info;
        SHCTIL_DELETE_IF_EXISTS(cpp_info->tkn_path);
        SHCTIL_DELETE_IF_EXISTS(cpp_info->id_path);
        SHCTIL_DELETE_IF_EXISTS(cpp_info->path_14);
    }
    SHCTIL_DELETE_IF_EXISTS(g_til_info->list_bin_path);
}

// Write line to the error log if one is open. Before R01, also write
// it to fp. From R01 on, write it to fp only if the request has -logo.
//
// VC4.1 and VC6 build the originals of g_str_obj_not_created's three writers
// only with line read in each branch. An inline function reads the string
// once, before the -logo test. VC4.1 then makes each writer 5 bytes shorter
// in R01 and R03. VC6 makes report_error_and_exit 6 bytes shorter in R04 to
// R13. It makes print_fatal_error_entry and print_internal_error 4 bytes
// shorter.
#if SHC_RELEASE >= 5101
#define SHCTIL_WRITE_STATUS_LINE(line, fp)                                     \
    do {                                                                       \
        if (g_til_info != 0 && g_til_info->logo == 1) {                        \
            write_diag_string((line), (fp));                                   \
        } else if (g_error_log_fp != 0) {                                      \
            stock_fputs((line), g_error_log_fp);                               \
        }                                                                      \
    } while (0)
#else
#define SHCTIL_WRITE_STATUS_LINE(line, fp) write_diag_string((line), (fp))
#endif

void SHC_CDECL emit_object_status_line(void)
{
    shc_file *out_fp;
    int pp_only;

    if (g_til_info != 0 && g_til_info->err_file != 0) {
        out_fp = stock_fopen(g_til_info->err_file, g_str_mode_a);
        if (out_fp == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
    } else {
        out_fp = &g_stdout_file;
    }
    if (g_til_info != 0 && g_til_info->cpp_info != 0 &&
        g_til_info->cpp_info->preprocessor == 1) {
        pp_only = 1;
    } else {
        pp_only = 0;
    }
    if (g_all_stages_ran != 0 && g_error_reported == 0 && pp_only == 0) {
        SHCTIL_WRITE_STATUS_LINE(g_str_status_created, out_fp);
    } else {
        SHCTIL_WRITE_STATUS_LINE(g_str_status_not_created, out_fp);
    }
    if (g_til_info != 0 && g_til_info->err_file != 0) {
        if (stock_fclose(out_fp) != 0) {
            report_error_and_exit(SHC_MSG_CLOSE_FAILED);
        }
    }
}

void SHC_CDECL report_error_and_exit(int code)
{
    shc_file *fp;
    shc_file *err_fp;
    int msg_class;
    int status;
    int i;

    if (code != SHC_MSG_DELETE_FAILED) {
        delete_intermediate_files();
    }
    fp = &g_stdout_file;
    if (g_til_info != 0 && g_til_info->err_file != 0) {
        err_fp = stock_fopen(g_til_info->err_file, g_str_mode_a);
        if (err_fp == 0) {
            print_fatal_error_entry(SHC_MSG_OPEN_FAILED,
                                    SHCTIL_OPEN_FAILED_RECORD, fp);
            status = SHC_STAGE_STATUS_FATAL;
            goto exit_now;
        }
        fp = err_fp;
    }
    msg_class = code / SHCTIL_MSG_CLASS_SPAN;
    if (msg_class == SHCTIL_C_FATAL_CLASS ||
        msg_class == SHCTIL_CPP_FATAL_CLASS) {
        for (i = 0; i < SHCTIL_FATAL_MSG_COUNT; i++) {
            if (code == g_fatal_msg_table[i].code) {
                break;
            }
        }
        print_fatal_error_entry(code, i, fp);
        status = SHC_STAGE_STATUS_FATAL;
    } else if (msg_class == SHCTIL_C_INTERNAL_CLASS ||
               msg_class == SHCTIL_CPP_INTERNAL_CLASS) {
        print_internal_error(code, fp);
        status = SHC_STAGE_STATUS_INTERNAL;
    } else if (code == -1) {
        SHCTIL_WRITE_STATUS_LINE(g_str_obj_not_created, fp);
        status = SHC_STAGE_STATUS_FATAL;
    } else {
        status = SHC_STAGE_STATUS_INTERNAL;
    }
    if (g_til_info != 0 && g_til_info->err_file != 0) {
        if (stock_fclose(fp) != 0) {
            // The original writes this to fp, the stream it just failed
            // to close. The native build has freed fp by then, and writes
            // to stdout.
#if !defined(_MSC_VER)
            fp = &g_stdout_file;
#endif
            print_fatal_error_entry(SHC_MSG_CLOSE_FAILED,
                                    SHCTIL_CLOSE_FAILED_RECORD, fp);
            status = SHC_STAGE_STATUS_FATAL;
        }
    }
    // status is SHC_STAGE_STATUS_FATAL or more on every path here.
#if SHC_RELEASE >= 5031
    if (g_til_info != 0 && g_til_info->iop_enabled != 0 &&
        status >= SHC_STAGE_STATUS_FATAL) {
        stock_remove(g_til_info->iop_path);
    }
    if (g_til_info != 0 && g_til_info->dwi_enabled != 0 &&
        status >= SHC_STAGE_STATUS_FATAL) {
        stock_remove(g_til_info->dwi_path);
    }
#endif
exit_now:
    if (SHCTIL_DEMANGLES) {
        cleanup_demangler();
    }
    stock_exit(SHC_STAGE_EXIT_CODE(status));
}

void SHC_CDECL print_fatal_error_entry(int code, int index, shc_file *fp)
{
    char num_buf[8];
    long code_val;

    if (code == g_fatal_msg_table[index].code) {
        write_diag_string(g_fatal_msg_table[index].prefix, fp);
        if (g_til_info != 0) {
            write_diag_string(g_til_info->src_file, fp);
        }
        write_diag_string(g_fatal_msg_table[index].sep, fp);
        write_diag_string(g_fatal_msg_table[index].line, fp);
        code_val = g_fatal_msg_table[index].code;
        format_long_decimal(&code_val, num_buf);
        write_diag_string(num_buf, fp);
        write_diag_string(g_fatal_msg_table[index].message, fp);
        if (g_fatal_msg_table[index].has_path == 1) {
            write_diag_string(g_str_quote, fp);
            write_diag_string(g_fatal_file_path, fp);
            write_diag_string(g_str_quote_nl, fp);
        }
    }
    SHCTIL_WRITE_STATUS_LINE(g_str_obj_not_created, fp);
}

void SHC_CDECL print_internal_error(int code, shc_file *fp)
{
    char num_buf[8];
    long code_val;

    code_val = code;
    format_long_decimal(&code_val, num_buf);
    write_diag_string(g_internal_error_desc.prefix, fp);
    if (g_til_info != 0) {
        write_diag_string(g_til_info->src_file, fp);
    }
    write_diag_string(g_internal_error_desc.sep, fp);
    write_diag_string(g_internal_error_desc.line, fp);
    write_diag_string(num_buf, fp);
    write_diag_string(g_internal_error_desc.message, fp);
    SHCTIL_WRITE_STATUS_LINE(g_str_obj_not_created, fp);
}

void SHC_CDECL run_diagnostic_pass(void)
{
    // Nothing reads what get_env_dir stores here.
    int env_ok;

    g_lib_dir_path = get_env_dir(g_env_lib_name_a, &env_ok);
    if (g_lib_dir_path == 0) {
        report_error_and_exit(SHC_MSG_BAD_ENV_VAR);
    }
    if (SHC_CMN_BUILDS_INDEXES(g_til_info)) {
        build_catalog_indexes();
        return;
    }
    if (load_diagnostics() != 0) {
        load_catalog_indexes();
        if (g_keyed_diags != 0) {
            emit_diagnostics(g_keyed_diags);
        } else {
            emit_diagnostics(g_unkeyed_diags);
        }
    }
}
