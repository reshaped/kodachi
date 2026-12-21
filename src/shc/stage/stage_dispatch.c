// Run each queued request through the compiler's stages and SHCTIL. Then
// save or delete its files, and free it. Each unit also writes a log.
#include "shc_cmn_phase.h"
#include "shc_driver.h"
#include "shc_io.h"
#include "shc_request.h"
#include "shc_stage.h"

// ".cmn\n" ends the saved request's line in a command file's copy.
// CMN_LINE_LEN is its length, and CMN_LINE_SIZE its size with the NUL.
#define CMN_LINE_LEN 5
#define CMN_LINE_SIZE 6

void SHC_CDECL run_all_compile_units(void)
{
    short status;

    while (g_request_queue != 0) {
        load_compile_unit();
        status = run_compiler_stages();
        if (g_unit_status <= status) {
            g_unit_status = status;
#if SHC_RELEASE >= 5031
            if (status >= SHC_STAGE_STATUS_ERROR) {
                // The original reads the C++ block without testing cpp_info,
                // here and in run_compiler_stages. The native build tests
                // it, for the reason SHC_USE_CPP_FRONTEND gives.
#if !defined(_MSC_VER)
                if (g_cur_cmn_info->cpp_info != 0 &&
                    g_cur_cmn_info->cpp_info->preprocessor == 1) {
#else
                if (g_cur_cmn_info->cpp_info->preprocessor == 1) {
#endif
                    delete_file_if_exists(
                        g_cur_cmn_info->cpp_info->preprocessor_path);
                }
                if (g_cur_stage == STAGE_SHCASM) {
                    delete_file_if_exists(g_cur_cmn_info->output_path);
                }
                // delete_intermediate_files reads dwi_enabled, which SHCPRM
                // sets for a debug build. This test reads debug_enabled
                // instead.
                if (g_cur_cmn_info->debug_enabled) {
                    if (SHC_USE_CPP_FRONTEND(g_cur_cmn_info)) {
                        delete_file_if_exists(
                            g_cur_cmn_info->cpp_info->dtb_path);
                    }
                    delete_file_if_exists(g_cur_cmn_info->dwi_path);
                }
                if (g_cur_cmn_info->iop_enabled) {
                    delete_file_if_exists(g_cur_cmn_info->iop_path);
                }
            }
#else
            if (status >= SHC_STAGE_STATUS_ERROR &&
                g_cur_stage == STAGE_SHCASM) {
                delete_file_if_exists(g_cur_cmn_info->output_path);
            }
#endif
            if (status == SHC_STAGE_STATUS_INTERRUPT ||
                status == SHC_STAGE_STATUS_FATAL_SIGNAL) {
                save_working_listing();
                handle_stage_status(status);
            }
        }
        status = run_til_stage();
        if (g_unit_status < status) {
            g_unit_status = status;
            if (status == SHC_STAGE_STATUS_INTERRUPT ||
                status == SHC_STAGE_STATUS_FATAL_SIGNAL) {
                save_working_listing();
                handle_stage_status(status);
            }
        }
        finish_compile_unit();
        free_compile_unit();
    }
}

short SHC_CDECL run_compiler_stages(void)
{
    int rc;
    short max_status;
    short status;
    short mode;
    int idx;
    char *exe;

    g_til_flags = 0;
    // VC6 builds R04 to R13 only with strcat taking strcpy's result, here
    // and in run_til_stage. VC6 then keeps the buffer's address in EDX for
    // the strcat. With two statements, it loads the address again as a
    // constant. VC4.1 builds R10 to R03 either way.
#if SHC_RELEASE >= 5031
    strcat(strcpy(g_path_shcprep, g_exec_dir), g_str_shcprep_exe);
    if (SHC_USE_CPP_FRONTEND(g_cur_cmn_info)) {
        strcat(strcpy(g_path_shcfrt, g_exec_dir), g_str_shcppfrt_exe);
    } else {
        strcat(strcpy(g_path_shcfrt, g_exec_dir), g_str_shcfrt_exe);
    }
#else
    strcat(strcpy(g_path_shcfrt, g_exec_dir), g_str_shcfrt_exe);
#endif
    strcat(strcpy(g_path_shcmdl, g_exec_dir), g_str_shcmdl_exe);
    strcat(strcpy(g_path_shcgen, g_exec_dir), g_str_shcgen_exe);
    strcat(strcpy(g_path_shcpep, g_exec_dir), g_str_shcpep_exe);
    strcat(strcpy(g_path_shcasm, g_exec_dir), g_str_shcasm_exe);

    max_status = 0;
    mode = g_compile_mode;
#if SHC_RELEASE >= 5031
    if (SHC_USE_CPP_FRONTEND(g_cur_cmn_info)) {
        idx = 0;
#if !defined(_MSC_VER)
    } else if (g_cur_cmn_info->cpp_info != 0 &&
               g_cur_cmn_info->cpp_info->preprocessor == 1) {
#else
    } else if (g_cur_cmn_info->cpp_info->preprocessor == 1) {
#endif
        idx = 0;
    } else {
        idx = 1;
    }
#else
    idx = 0;
#endif
    for (; g_stage_table[idx][mode] != 0; idx++) {
        exe = g_stage_table[idx][mode];
        g_spawn_argv[0] = exe;
        g_spawn_argv[1] = g_request_queue->cmn_path;
        if (exe == g_path_shcprep) {
            g_cur_stage = STAGE_SHCPREP;
        }
        if (exe == g_path_shcfrt) {
            g_cur_stage = STAGE_SHCFRT;
        }
        if (exe == g_path_shcmdl) {
            g_cur_stage = STAGE_SHCMDL;
        }
        if (exe == g_path_shcgen) {
            g_cur_stage = STAGE_SHCGEN;
        }
        if (exe == g_path_shcpep) {
            g_cur_stage = STAGE_SHCPEP;
        }
        if (exe == g_path_shcasm) {
            g_cur_stage = STAGE_SHCASM;
        }
        set_signal_handlers(SIGNALS_IGNORE);
        // From here the original reads the entry from the table again,
        // though exe holds it. Each load follows a call to
        // set_signal_handlers or format_arg_pair_buffers. Through exe, VC4.1
        // and VC6 keep the entry in a register for this test and the stage's
        // run. The function is then 2 bytes longer under VC4.1 and 7 under
        // VC6.
        if ((g_stage_table[idx][mode] == g_path_shcprep &&
             (g_driver_flags & DRIVER_DBX_SHCPREP)) ||
            (g_stage_table[idx][mode] == g_path_shcfrt &&
             (g_driver_flags & DRIVER_DBX_SHCFRT)) ||
            (g_stage_table[idx][mode] == g_path_shcmdl &&
             (g_driver_flags & DRIVER_DBX_SHCMDL)) ||
            (g_stage_table[idx][mode] == g_path_shcgen &&
             (g_driver_flags & DRIVER_DBX_SHCGEN)) ||
            (g_stage_table[idx][mode] == g_path_shcpep &&
             (g_driver_flags & DRIVER_DBX_SHCPEP)) ||
            (g_stage_table[idx][mode] == g_path_shcasm &&
             (g_driver_flags & DRIVER_DBX_SHCASM))) {
            rc = run_stage_in_dbx(g_stage_table[idx][mode], g_spawn_argv);
        } else {
            format_arg_pair_buffers(g_spawn_argv);
            rc = stock_spawnv(SHC_SPAWN_WAIT, g_stage_table[idx][mode],
                              g_spawn_argv);
            if (rc == -1) {
                report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
                // Not reached, as the report ends the run. The original
                // stores 4.
                rc = 4;
            }
        }
        set_signal_handlers(SIGNALS_DRIVER);
        // After SHCASM in column 0, step past the row that holds SHCASM in
        // column 1. Column 0 is null there and in the row after, so the loop
        // ends either way.
        if (mode == 0 && g_stage_table[idx][mode] == g_path_shcasm) {
            idx++;
        }
        record_stage_time(TIME_FOR_STAGE(g_cur_stage));
        status = (short)(rc >> 1);
        if (status >= SHC_STAGE_STATUS_ERROR) {
            if ((status & SHC_STAGE_MESSAGE_PRINTED) != 0) {
                g_stage_message_printed = 1;
                status &= SHC_STAGE_STATUS_MASK;
            } else {
                g_stage_message_printed = 0;
            }
            // R10's test has no second clause. No stage is SHCPREP before
            // R31, so either test holds there.
#if SHC_RELEASE == 5010
            if (g_cur_stage != STAGE_SHCPREP) {
#else
            if (g_cur_stage != STAGE_SHCPREP ||
                status >= SHC_STAGE_STATUS_INTERNAL) {
#endif
                return status;
            }
            if (max_status < status) {
                max_status = status;
            }
        } else {
            if (g_cur_stage == STAGE_SHCFRT && g_cur_cmn_info->cpp_info != 0 &&
                max_status >= SHC_STAGE_STATUS_ERROR) {
                return max_status;
            }
            if (max_status < status) {
                max_status = status;
            }
        }
        if (g_cur_stage == STAGE_SHCPREP && g_cur_cmn_info->cpp_info != 0 &&
            g_cur_cmn_info->cpp_info->preprocessor == 1) {
            return max_status;
        }
    }
    g_til_flags = SHC_TIL_ALL_STAGES_RAN;
    return max_status;
}

short SHC_CDECL run_til_stage(void)
{
    long til_flags;
    char **arg_vec;
    char **argv;
    int rc;

    // The original stores 0 here and ORs g_til_flags in below. VC4.1 and VC6
    // emit neither for til_flags = g_til_flags, and store the flags once.
    til_flags = 0;
    strcat(strcpy(g_path_shctil, g_exec_dir), g_str_shctil_exe);
    arg_vec = build_stage_arg_vec(ARG_VEC_BUILD, g_path_shctil);
    til_flags |= g_til_flags;
    format_long_decimal(&til_flags, g_til_flag_buf);
    arg_vec[2] = g_til_flag_buf;
    argv = prepare_spawn_args(arg_vec, CMD_FILE_TIL);
    g_cur_stage = STAGE_SHCTIL;
    set_signal_handlers(SIGNALS_IGNORE);
    close_log_file();
    if (g_driver_flags & DRIVER_DBX_SHCTIL) {
        rc = run_stage_in_dbx(g_path_shctil, argv);
    } else {
        format_arg_pair_buffers(argv);
        rc = stock_spawnv(SHC_SPAWN_WAIT, g_path_shctil, argv);
        if (rc == -1) {
            report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
            // Not reached, as the report ends the run. The original
            // stores 4.
            rc = 4;
        }
    }
    set_signal_handlers(SIGNALS_DRIVER);
    record_stage_time(TIME_FOR_STAGE(STAGE_SHCTIL));
    open_log_file('a');
    return (short)(rc >> 1);
}

void SHC_CDECL finish_compile_unit(void)
{
    const char *request_path;
#if !defined(_MSC_VER)
    // Set while the request is moved and the commands copied. A failure there
    // ends in this function again, which must not repeat it.
    static int keeping = 0;
#endif

    write_log_status(g_unit_status);
    close_log_file();
    if (g_request_queue != 0) {
        request_path = g_request_queue->cmn_path;
#if !defined(_MSC_VER)
        // The copies below take their names from the request's source,
        // which the original assumes it has.
        if (!keeping && (g_driver_flags & SHC_CMN_KEEP_INTERMEDIATES) &&
            g_cur_cmn_info != 0 && g_cur_cmn_info->src_file != 0) {
            keeping = 1;
#else
        if (g_driver_flags & SHC_CMN_KEEP_INTERMEDIATES) {
#endif
            if (g_cur_cmn_info != 0 && g_cur_cmn_info->src_file != 0) {
                rename_with_ext(request_path, g_cur_cmn_info->src_file,
                                g_ext_cmn);
            }
#if SHC_RELEASE >= 5031
            if (g_prm_cmd_pending) {
#endif
                copy_cmd_file(g_prm_cmd_path, g_cur_cmn_info->src_file,
                              g_ext_prm);
                copy_cmd_file(g_til_cmd_path, g_cur_cmn_info->src_file,
                              g_ext_til);
#if SHC_RELEASE >= 5031
            }
#endif
#if !defined(_MSC_VER)
            keeping = 0;
#endif
        }
        delete_file_if_exists(request_path);
    }
#if SHC_RELEASE >= 5031
    if (g_prm_cmd_pending) {
        delete_file_if_exists(g_prm_cmd_path);
        g_prm_cmd_pending = 0;
    }
#else
    delete_file_if_exists(g_prm_cmd_path);
#endif
    delete_file_if_exists(g_til_cmd_path);
    if (g_overall_status < g_unit_status) {
        g_overall_status = g_unit_status;
    }
}

void SHC_CDECL load_compile_unit(void)
{
    shc_cmn_info *info;

    info = read_cmn_file(SHC_CMN_CONTROL, g_request_queue->cmn_path);
    g_cur_cmn_info = info;
    g_unit_status = 0;
    if (info == 0) {
        report_error_and_exit(DRIVER_MSG_NO_REQUEST);
        return;
    }
    g_compile_mode = info->optimize;
    g_driver_flags = info->driver_flags;
    open_log_file('w');
    if (info->driver_flags & SHC_CMN_KEEP_INTERMEDIATES) {
        stock_fclose(stock_fopen(info->msg_path, g_mode_wb));
    }
}

#if !defined(_MSC_VER)
// Free each node of the inline list that entry begins.
static void free_inline_entries(shc_cmn_inline *entry)
{
    shc_cmn_inline *next;

    while (entry != 0) {
        next = entry->next;
        stock_free(entry);
        entry = next;
    }
}
#endif

void SHC_CDECL free_compile_unit(void)
{
    shc_cmn_info *info;
    shc_cmn_section *section;
    shc_cmn_section *next_section;
    shc_cmn_str_node *macro;
    shc_cmn_str_node *next_macro;
    shc_cmn_sized_str *item;
    shc_cmn_sized_str *next_item;
    shc_request_node *next_request;
#if !defined(_MSC_VER)
    shc_cmn_file_tag *file;
    shc_cmn_file_tag *next_file;
    shc_cmn_switch *table;
    shc_cmn_switch *next_table;
#endif

    info = g_cur_cmn_info;
    if (info == 0) {
        return;
    }
    if (info->src_file != 0) {
        stock_free(info->src_file);
    }
    if (info->list_path != 0) {
        stock_free(info->list_path);
    }
    if (info->output_path != 0) {
        stock_free(info->output_path);
    }
    if (info->sec_program != 0) {
        stock_free(info->sec_program);
    }
    if (info->sec_const != 0) {
        stock_free(info->sec_const);
    }
    if (info->sec_data != 0) {
        stock_free(info->sec_data);
    }
    if (info->sec_bss != 0) {
        stock_free(info->sec_bss);
    }
    if (info->msg_path != 0) {
        stock_free(info->msg_path);
    }
    if (info->ila_path != 0) {
        stock_free(info->ila_path);
    }
    if (info->ilb_path != 0) {
        stock_free(info->ilb_path);
    }
    if (info->sym_path != 0) {
        stock_free(info->sym_path);
    }
    if (info->swi_path != 0) {
        stock_free(info->swi_path);
    }
    if (info->int_path != 0) {
        stock_free(info->int_path);
    }
    if (info->db1_path != 0) {
        stock_free(info->db1_path);
    }
    if (info->db2_path != 0) {
        stock_free(info->db2_path);
    }
    if (info->reg_path != 0) {
        stock_free(info->reg_path);
    }
    if (info->sua_path != 0) {
        stock_free(info->sua_path);
    }
    if (info->sub_path != 0) {
        stock_free(info->sub_path);
    }
    if (info->sud_path != 0) {
        stock_free(info->sud_path);
    }
    if (info->ofa_path != 0) {
        stock_free(info->ofa_path);
    }
    if (info->ofb_path != 0) {
        stock_free(info->ofb_path);
    }
    if (info->asa_path != 0) {
        stock_free(info->asa_path);
    }
    if (info->asb_path != 0) {
        stock_free(info->asb_path);
    }
#if !defined(_MSC_VER)
    // The original leaks these strings, which read_cmn_body allocates.
    stock_free(info->asl_path);
    stock_free(info->lit_path);
    stock_free(info->log_path);
    stock_free(info->err_file);
    stock_free(info->banner_title);
    stock_free(info->banner_copyright);
#endif
    if (info->list_output_path != 0) {
        stock_free(info->list_output_path);
    }
    section = info->section_list;
    while (section != 0) {
        next_section = section->next;
        if (section->name != 0) {
            stock_free(section->name);
        }
        stock_free(section);
        section = next_section;
    }
    macro = info->macro_options;
    while (macro != 0) {
        next_macro = macro->next;
        stock_free(macro->str);
        stock_free(macro);
        macro = next_macro;
    }
    item = info->include_dirs;
    while (item != 0) {
        next_item = item->next;
        stock_free(item->str);
        stock_free(item);
        item = next_item;
    }
#if !defined(_MSC_VER)
    // The original leaks these lists.
    item = info->preincludes;
    while (item != 0) {
        next_item = item->next;
        stock_free(item->str);
        stock_free(item);
        item = next_item;
    }
    for (file = info->file_tags; file != 0; file = next_file) {
        next_file = file->next;
        stock_free(file->name);
        stock_free(file);
    }
    free_inline_entries(info->inline_list);
    free_inline_entries(info->inlasm_list);
    for (table = info->switch_positions; table != 0; table = next_table) {
        next_table = table->next;
        stock_free(table);
    }
#endif
    if (info->list_bin_path != 0) {
        stock_free(info->list_bin_path);
    }
#if !defined(_MSC_VER)
    // Free read_cmn_file's copy of the request's path, which R10 never
    // makes. Clear the pointers that still reach the request, so that
    // report_cmn_message and make_temp_name can't read it once freed.
    stock_free(g_cmn_path);
    g_cmn_path = 0;
    g_cmn_info = 0;
#if SHC_RELEASE >= 5031
    g_pending_cmn_info = 0;
#if SHC_RELEASE >= 5032
    stock_free(info->temp_id);
#endif
#else
    g_closed_cmn_info = 0;
#endif
#endif
#if SHC_RELEASE >= 5031
    if (info->iop_path != 0) {
        stock_free(info->iop_path);
    }
    if (info->dwi_path != 0) {
        stock_free(info->dwi_path);
    }
#endif
#if SHC_RELEASE >= 5031 || !defined(_MSC_VER)
    {
        struct shc_cmn_cpp_info *cpp = info->cpp_info;
        if (cpp != 0) {
            if (cpp->tkn_path != 0) {
                stock_free(cpp->tkn_path);
            }
            if (cpp->id_path != 0) {
                stock_free(cpp->id_path);
            }
            if (cpp->preprocessor_path != 0) {
                stock_free(cpp->preprocessor_path);
            }
            if (cpp->dtb_path != 0) {
                stock_free(cpp->dtb_path);
            }
            if (cpp->path_14 != 0) {
                stock_free(cpp->path_14);
            }
            stock_free(cpp);
        }
    }
#endif
    stock_free(info);
    g_cur_cmn_info = 0;
    next_request = g_request_queue->next;
    stock_free(g_request_queue->cmn_path);
    stock_free(g_request_queue);
    g_request_queue = next_request;
}

#if !defined(_MSC_VER)
// Write name to dst with ext in place of its extension, or after it when
// it has none. Return the length kept from name. A dot in a directory,
// or at the start of the file's name, begins no extension. With command
// set, the length check counts ext as at least as long as ".cmn\n", which
// copy_cmd_file writes in its place. Return -1 for a null name, an empty
// file name or a result past SHC_DRIVER_PATH_SIZE.
static short path_with_ext(char *dst, const char *name, const char *ext,
                           int command)
{
    const char *file;
    const char *dot;
    const char *p;
    size_t stem;
    size_t suffix;

    if (name == 0) {
        return -1;
    }
    file = name;
    dot = 0;
    for (p = name; *p != 0; p++) {
        if (*p == '/' || *p == '\\') {
            file = p + 1;
            dot = 0;
        } else if (*p == '.' && p != file) {
            dot = p;
        }
    }
    if (file == p) {
        return -1;
    }
    stem = (size_t)((dot != 0 ? dot : p) - name);
    suffix = strlen(ext);
    if (command && suffix < CMN_LINE_LEN) {
        suffix = CMN_LINE_LEN;
    }
    if (stem > SHC_DRIVER_PATH_SIZE || suffix > SHC_DRIVER_PATH_SIZE - stem) {
        return -1;
    }
    memcpy(dst, name, stem);
    strcpy(dst + stem, ext);
    return (short)stem;
}
#endif

void SHC_CDECL copy_cmd_file(const char *src_path, const char *base_name,
                             const char *new_ext)
{
    char dst_path[SHC_DRIVER_PATH_SIZE + 1];
    char line_buf[SHC_DRIVER_PATH_SIZE + 1];
    shc_file *in_fp;
    shc_file *out_fp;
    short stem_len;
    short line;

#if !defined(_MSC_VER)
    if (src_path == 0) {
        return;
    }
    stem_len = path_with_ext(dst_path, base_name, new_ext, 1);
    if (stem_len < 0) {
        report_error_and_exit(SHC_MSG_OPEN_FAILED);
        return;
    }
#else
    strcpy(dst_path, base_name);
    stem_len = (short)strlen(dst_path);
    while (dst_path[stem_len] != '.') {
        stem_len--;
    }
    strcpy(&dst_path[stem_len], new_ext);
#endif
#if SHC_RELEASE > 5010 || !defined(_MSC_VER)
    if (src_path != 0)
#endif
    {
        in_fp = stock_fopen(src_path, g_mode_r);
        if (in_fp == 0 || (out_fp = stock_fopen(dst_path, g_mode_w)) == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
        for (line = 0; line < 2; line++) {
            if (stock_fgets(line_buf, SHC_DRIVER_PATH_SIZE, in_fp) == 0) {
                report_error_and_exit(SHC_MSG_READ_FAILED);
            }
            if (stock_fputs(line_buf, out_fp) == -1) {
                report_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
        }
        memcpy(&dst_path[stem_len], g_str_ext_cmn_nl, CMN_LINE_SIZE);
        if (stock_fputs(dst_path, out_fp) == -1) {
            report_error_and_exit(SHC_MSG_WRITE_FAILED);
        }
        stock_fgets(line_buf, SHC_DRIVER_PATH_SIZE, in_fp);
        while (stock_fgets(line_buf, SHC_DRIVER_PATH_SIZE, in_fp) != 0) {
            if (stock_fputs(line_buf, out_fp) == -1) {
                report_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
        }
        if (stock_fclose(out_fp) != 0) {
            report_error_and_exit(SHC_MSG_CLOSE_FAILED);
        }
        if (stock_fclose(in_fp) != 0) {
            report_error_and_exit(SHC_MSG_CLOSE_FAILED);
        }
    }
}

void SHC_CDECL rename_with_ext(const char *src_path, const char *base_name,
                               const char *new_ext)
{
    char dst_path[SHC_DRIVER_PATH_SIZE + 1];
#if !defined(_MSC_VER)
    if (path_with_ext(dst_path, base_name, new_ext, 0) < 0) {
        report_error_and_exit(SHC_MSG_OPEN_FAILED);
        return;
    }
#else
    short stem_len;

    strcpy(dst_path, base_name);
    stem_len = (short)strlen(dst_path);
    while (dst_path[stem_len] != '.') {
        stem_len--;
    }
    strcpy(&dst_path[stem_len], new_ext);
#endif
    if (ACCESS_UNLESS_EMPTY(dst_path, SHC_ACCESS_EXISTS) == 0) {
        if (ACCESS_UNLESS_EMPTY(dst_path, SHC_ACCESS_WRITE) != 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
            return;
        }
    }
    stock_remove(dst_path);
    if (stock_rename(src_path, dst_path) != 0) {
        report_error_and_exit(SHC_MSG_OPEN_FAILED);
    }
}

void SHC_CDECL save_working_listing(void)
{
    shc_cmn_info *info;

    if (g_cur_cmn_info != 0) {
        info = g_cur_cmn_info;
        if (info->list_path != 0) {
            if (ACCESS_UNLESS_EMPTY(info->list_path, SHC_ACCESS_EXISTS) == 0) {
#if SHC_RELEASE == 5010
                // R10 removes list_path once the rename has moved the file,
                // and that removal finds nothing.
                if (stock_rename(info->list_path, info->list_output_path) ==
                        0 &&
                    stock_remove(info->list_path) != 0) {
#else
                if (stock_rename(info->list_path, info->list_output_path) !=
                    0) {
#endif
                    report_error_and_exit(SHC_MSG_DELETE_FAILED);
                }
            }
        }
    }
}

void SHC_CDECL open_log_file(char mode)
{
    shc_file *fp;
    int i;
    char **banner;
#if SHC_VC4 && SHC_RELEASE >= 5026 && SHC_RELEASE < 5031
    // VC4.1 builds R26 and R28 only with path declared first, and its other
    // releases only with file_mode first. It puts the first of the two in EAX
    // and the second in ECX. VC6 builds R04 to R13 either way.
    char *path;
    const char *file_mode;
#else
    const char *file_mode;
    char *path;
#endif

    if (g_cur_cmn_info != 0 && (path = g_cur_cmn_info->log_path) != 0) {
        if (mode == 'w') {
            file_mode = g_mode_w;
        } else {
            file_mode = g_mode_a;
        }
        fp = stock_fopen(path, file_mode);
        if (fp == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
        if (mode == 'w') {
#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5031
            banner = (g_cur_cmn_info->cpp_info != 0) ? g_cpp_banner_table
                                                     : g_c_banner_table;
#else
            banner = g_c_banner_table;
#endif
            for (i = 0; banner[i] != 0; i++) {
                stock_fputs(banner[i], fp);
            }
            stock_fputs(g_str_newline, fp);
        }
        g_log_fp = fp;
    }
}

void SHC_CDECL write_log_status(short status)
{
    if (g_log_fp != 0) {
        if (status <= SHC_STAGE_STATUS_WARNING) {
            stock_fputs(g_str_status_0, g_log_fp);
        } else {
            stock_fputs(g_str_status_1, g_log_fp);
        }
    }
}

void SHC_CDECL close_log_file(void)
{
    if (g_cur_cmn_info != 0 && g_cur_cmn_info->log_path != 0 && g_log_fp != 0) {
        if (stock_fclose(g_log_fp) != 0) {
            report_error_and_exit(SHC_MSG_CLOSE_FAILED);
        }
        g_log_fp = 0;
    }
}
