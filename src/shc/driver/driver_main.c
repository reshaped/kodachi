// Start and end the driver's run. This file expands wildcard arguments,
// sets up the environment and prints the banner or help. It also deletes
// intermediate files, times each stage and turns the worst status into
// the exit code.
#include "shc_driver.h"
#include "shc_io.h"
#include "shc_stage.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shc_v4_profile.h"
#endif

#define ARGV_SLOTS 128
// A temporary directory's name: "SHC", four hex digits and a backslash.
#define TEMP_DIR_NAME_LEN 8
// The names that four hex digits give, which create_temp_directory tries in
// turn.
#define TEMP_DIR_NAMES 0x10000
#define HELP_LINE_SIZE 128
// The size of g_str_dos4gpath, "DOS4GPATH=", with its NUL.
#define DOS4GPATH_PREFIX_SIZE 11
// The attribute bit that marks a search's result as a directory.
#define ATTRIB_SUBDIR 0x10

#if defined(SHC_SATURN) || defined(SHC_SF3)
static void apply_profile_args(int *argc_p, char **argv)
{
    static char s_profile_env[64];
    int in_idx;
    int out_idx = 1;

    for (in_idx = 1; in_idx < *argc_p && argv[in_idx] != 0; in_idx++) {
        const char *arg = argv[in_idx];
        if ((arg[0] == '-' || arg[0] == '/') &&
            (arg[1] == 'p' || arg[1] == 'P') &&
            (arg[2] == 'r' || arg[2] == 'R') &&
            (arg[3] == 'o' || arg[3] == 'O') &&
            (arg[4] == 'f' || arg[4] == 'F') &&
            (arg[5] == 'i' || arg[5] == 'I') &&
            (arg[6] == 'l' || arg[6] == 'L') &&
            (arg[7] == 'e' || arg[7] == 'E') && arg[8] == '=') {
            const char *val = arg + 9;
            if (shc_v4_parse_profile(val) < 0 || strlen(val) >= 48) {
                fprintf(stderr, "shc: unknown profile '%s'\n", val);
                stock_exit(3);
            }
            stock_sprintf(s_profile_env, "SHC_PROFILE=%s", val);
            if (stock_putenv(s_profile_env) != 0) {
                report_error_and_exit(SHC_MSG_BAD_ENV_VAR);
            }
            continue;
        }
        argv[out_idx++] = argv[in_idx];
    }
    argv[out_idx] = 0;
    *argc_p = out_idx;
}
#endif

void SHC_CDECL driver_main(int argc, char **argv)
{
    set_signal_handlers(SIGNALS_DRIVER);
    record_stage_time(TIME_START_RUN);
    g_argv = expand_wildcards(&argc, argv);
#if defined(SHC_SATURN) || defined(SHC_SF3)
    apply_profile_args(&argc, g_argv);
#endif
    g_argc = argc;
    init_driver();
    run_prm_stage();
    run_all_compile_units();
    // The last request decides whether to restore the default handlers
    // and whether to print the total time.
    set_signal_handlers(SIGNALS_DEFAULT);
    record_stage_time(TIME_TOTAL);
    exit_with_status();
}

char **SHC_CDECL expand_wildcards(int *argc_p, char **argv)
{
    int out_argc;
    char **out_argv;
    int i;
    char fname[260];
    char ext[260];
    char dir[260];
    shc_finddata fd;
    long find_handle;
    char drive[4];
    char *pat;
    char *path;

    i = 0;
    out_argc = 0;
    out_argv = (char **)stock_calloc(ARGV_SLOTS, sizeof(char *));
    if (out_argv == 0) {
        report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
    }
    while (i < *argc_p) {
        if (argv[i][0] == '/' || argv[i][0] == '-') {
            out_argv[out_argc++] = argv[i++];
        } else if (stock_strchr(argv[i], '*') == 0 &&
                   stock_strchr(argv[i], '?') == 0) {
            out_argv[out_argc++] = argv[i++];
        } else {
            stock_splitpath(argv[i], drive, dir, fname, ext);
            pat = (char *)stock_malloc((int)strlen(argv[i]) + 3);
            if (pat == 0) {
                report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
            }
            strcpy(pat, argv[i]);
            if (ext[0] == '\0') {
                strcat(pat, g_str_dot_star);
            }
            find_handle = stock_findfirst(pat, &fd);
            if (find_handle != -1) {
                path =
                    (char *)stock_malloc((int)strlen(drive) + (int)strlen(dir) +
                                         (int)strlen(fd.name) + 1);
                if (path == 0) {
                    report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
                }
                strcpy(path, drive);
                strcat(path, dir);
                strcat(path, fd.name);
                out_argv[out_argc++] = path;
                while (stock_findnext(find_handle, &fd) == 0) {
                    path = (char *)stock_malloc((int)strlen(drive) +
                                                (int)strlen(dir) +
                                                (int)strlen(fd.name) + 1);
                    if (path == 0) {
                        report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
                    }
                    strcpy(path, drive);
                    strcat(path, dir);
                    strcat(path, fd.name);
                    out_argv[out_argc++] = path;
                }
                i++;
            } else {
                out_argv[out_argc++] = argv[i++];
            }
        }
    }
    out_argv[out_argc] = 0;
    *argc_p = out_argc;
    return out_argv;
}

void SHC_CDECL init_driver(void)
{
#if SHC_RELEASE < 5101
    print_banner();
#endif
    init_env_and_state();
    validate_args();
}

void SHC_CDECL print_banner(void)
{
    int i;

    for (i = 0; g_c_banner_table[i] != 0; i++) {
        stock_fputs(g_c_banner_table[i], &g_stderr_file);
    }
    stock_fputs(g_str_newline, &g_stderr_file);
    stock_fflush(&g_stderr_file);
}

#if SHC_RELEASE >= 5108
#include <errno.h>

// Make a directory for this run's temporary files inside SHC_TMP. Point
// SHC_TMP at it, so the stages the driver starts use it too. Return
// its malloc'd path, which ends in a backslash. The name is SHC and four
// hex digits, from the time and counted up past names in use. With its
// backslash the path must fit in SHC_ENV_DIR_LIMIT bytes. A missing or
// unusable SHC_TMP, a path too long or a failed putenv reports
// SHC_MSG_BAD_ENV_VAR. A failed mkdir reports SHC_MSG_OPEN_FAILED, and a
// failed allocation SHC_MSG_MEMORY_OVERFLOW.
static char *SHC_CDECL create_temp_directory(void)
{
#if !defined(_MSC_VER)
    // POSIX putenv retains this string.
    static char assignment[sizeof("SHC_TMP=") + SHC_ENV_DIR_LIMIT];
#else
    char *assignment;
#endif
    int ok;
    int attempt;
    unsigned seed;
    char *root;
    char *dir;
    int len;

    seed = (unsigned)stock_time(0);
    root = get_env_dir(g_env_tmp_name, &ok);
    if (root == 0) {
        report_error_and_exit(SHC_MSG_BAD_ENV_VAR);
    }
    if (*root == '\0' || stock_access(root, SHC_ACCESS_EXISTS) != 0) {
        report_error_and_exit(SHC_MSG_BAD_ENV_VAR);
    }
    len = (int)strlen(root) + TEMP_DIR_NAME_LEN;
    if (len > SHC_ENV_DIR_LIMIT) {
        report_error_and_exit(SHC_MSG_BAD_ENV_VAR);
    }
    dir = (char *)stock_malloc(len + 1);
    if (dir == 0) {
        report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
    }
    for (attempt = 0; attempt < TEMP_DIR_NAMES; attempt++, seed++) {
        stock_sprintf(dir, "%s%s%04x\\", root, "SHC",
                      seed & (TEMP_DIR_NAMES - 1));
        if (stock_mkdir(dir) == 0) {
#if !defined(_MSC_VER)
            // The native build records the directory before putenv, so a
            // failure there still removes it.
            g_tmp_dir = dir;
#else
            assignment = (char *)stock_malloc(len + (int)sizeof("SHC_TMP="));
            if (assignment == 0) {
                report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
            }
#endif
            stock_sprintf(assignment, "%s=%s", g_env_tmp_name, dir);
            if (stock_putenv(assignment) == -1) {
                report_error_and_exit(SHC_MSG_BAD_ENV_VAR);
            }
            return dir;
        }
        if (errno != EEXIST) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
    }
    report_error_and_exit(SHC_MSG_OPEN_FAILED);
    return 0;
}

// Delete every file in the run's temporary directory, then the directory,
// and free its path. A failure to delete any of them reports
// SHC_MSG_DELETE_FAILED once the rest is done. g_tmp_dir is 0 afterwards, so a
// second call does nothing.
static void SHC_CDECL remove_temp_directory(void)
{
    char *dir;
    // In the original, path overflows when dir and a file's name together
    // pass 251 bytes. The native build makes room for any name.
#if !defined(_MSC_VER)
    char path[SHC_DRIVER_PATH_SIZE + 260];
#else
    char path[SHC_DRIVER_PATH_SIZE + 1];
#endif
    // The longest directory, "*.*" with its NUL, and the spare byte the
    // original has.
    char pattern[SHC_ENV_DIR_LIMIT + sizeof("*.*") + 1];
    shc_finddata file;
    long handle;
    int failed;

    dir = g_tmp_dir;
    if (dir == 0) {
        return;
    }
    // Clear g_tmp_dir first: report_error_and_exit ends in exit_with_status,
    // which calls this function again.
    g_tmp_dir = 0;
    failed = 0;
    stock_sprintf(pattern, "%s*.*", dir);
    handle = stock_findfirst(pattern, &file);
    if (handle != -1) {
        do {
            if ((file.attrib & ATTRIB_SUBDIR) == 0) {
                // The bridge has no _makepath or _unlink. The native build
                // joins the path itself and deletes through stock_remove.
#if !defined(_MSC_VER)
                stock_sprintf(path, "%s%s", dir, file.name);
                if (stock_remove(path) != 0) {
#else
                _makepath(path, g_empty_str, dir, file.name, g_empty_str);
                if (_unlink(path) != 0) {
#endif
                    failed = 1;
                }
            }
        } while (stock_findnext(handle, &file) == 0);
        stock_findclose(handle);
    }
    if (stock_rmdir(dir) != 0) {
        failed = 1;
    }
    stock_free(dir);
    if (failed == 1) {
        report_error_and_exit(SHC_MSG_DELETE_FAILED);
    }
}
#endif

void SHC_CDECL init_env_and_state(void)
{
    int env_ok;
    char *dir;

#if SHC_RELEASE > 5010 && SHC_RELEASE < 5031
    select_compiler_env_names(0);
#endif
    dir = get_env_dir(g_env_lib_name, &env_ok);
    if (dir == 0) {
        report_error_and_exit(SHC_MSG_BAD_ENV_VAR);
    }
    g_exec_dir = dup_string_n(dir, 0);
    g_dos4gpath_buf =
        (char *)stock_malloc((int)strlen(g_exec_dir) + DOS4GPATH_PREFIX_SIZE);
    if (g_dos4gpath_buf == 0) {
        report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
    }
    memcpy(g_dos4gpath_buf, g_str_dos4gpath, DOS4GPATH_PREFIX_SIZE);
    strcat(g_dos4gpath_buf, g_exec_dir);
    if (stock_putenv(g_dos4gpath_buf) != 0) {
        report_error_and_exit(SHC_MSG_BAD_ENV_VAR);
    }
#if SHC_RELEASE > 5010 && SHC_RELEASE < 5031
    dir = get_env_dir(g_env_lib_name4, &env_ok);
#else
    dir = get_env_dir(g_env_lib_name, &env_ok);
#endif
    if (dir == 0) {
        report_error_and_exit(SHC_MSG_BAD_ENV_VAR);
    }
    g_help_dir = dup_string_n(dir, 0);
#if SHC_RELEASE >= 5108
    // g_drv starts zeroed, so this store changes nothing. The originals of R08
    // to R13 make it. Without it, VC6 drops its 6-byte MOV.
    g_tmp_dir = 0;
    g_tmp_dir = create_temp_directory();
#else
#if SHC_RELEASE >= 5031
    {
        // The originals of R31 to R04 have a flag for this call alone. Reusing
        // env_ok makes VC4.1 and VC6 reserve 4 bytes of stack, not 8.
        int tmp_ok;

        if (get_env_dir(g_env_tmp_name, &tmp_ok) == 0) {
            report_error_and_exit(SHC_MSG_BAD_ENV_VAR);
        }
    }
#endif
    g_tmp_dir = dup_string_n(g_str_usr_tmp, 0);
#endif
    g_stk_path = dup_string_n(make_temp_path_with_ext(g_ext_stk), 0);
    g_unit_status = 0;
    g_cur_cmn_info = 0;
    g_log_fp = 0;
    g_compile_mode = 0;
    g_request_queue = 0;
    g_overall_status = 0;
    g_driver_flags = 0;
    g_other_status_a = 0;
    g_other_status_b = 0;
    g_cur_stage = STAGE_SHCPRM;
}

void SHC_CDECL print_help_file(void)
{
    char path[SHC_DRIVER_PATH_SIZE];
    char line[HELP_LINE_SIZE];
    shc_file *fp;
    int len;

    strcpy(path, g_help_dir);
    strcat(path, g_str_shchlp_msg);
    fp = stock_fopen(path, g_mode_r);
    if (fp == 0) {
        report_error_and_exit(SHC_MSG_OPEN_FAILED);
    }
    len = read_text_line(line, HELP_LINE_SIZE, fp);
    if (len == -1) {
        report_error_and_exit(SHC_MSG_READ_FAILED);
    }
    while (len != 0) {
        if (stock_fputs(line, &g_stdout_file) == -1) {
            report_error_and_exit(SHC_MSG_WRITE_FAILED);
        }
        len = read_text_line(line, HELP_LINE_SIZE, fp);
        if (len == -1) {
            report_error_and_exit(SHC_MSG_READ_FAILED);
        }
    }
    if (stock_fclose(fp) != 0) {
        report_error_and_exit(SHC_MSG_CLOSE_FAILED);
    }
}

void SHC_CDECL delete_intermediate_files(void)
{
    const shc_cmn_info *info;

    if (g_cur_cmn_info != 0) {
        info = g_cur_cmn_info;
        delete_file_if_exists(info->msg_path);
        delete_file_if_exists(info->ila_path);
        delete_file_if_exists(info->ilb_path);
        delete_file_if_exists(info->sym_path);
        delete_file_if_exists(info->swi_path);
        delete_file_if_exists(info->int_path);
        delete_file_if_exists(info->db1_path);
        delete_file_if_exists(info->db2_path);
        delete_file_if_exists(info->reg_path);
        delete_file_if_exists(info->sua_path);
        delete_file_if_exists(info->sub_path);
        delete_file_if_exists(info->sud_path);
        delete_file_if_exists(info->ofa_path);
        delete_file_if_exists(info->ofb_path);
        delete_file_if_exists(info->asa_path);
        delete_file_if_exists(info->asb_path);
        delete_file_if_exists(info->asl_path);
        delete_file_if_exists(info->lit_path);
        delete_file_if_exists(info->list_path);
#if SHC_RELEASE >= 5031
        if (SHC_USE_CPP_FRONTEND(info)) {
            delete_file_if_exists(info->cpp_info->tkn_path);
            delete_file_if_exists(info->cpp_info->id_path);
            delete_file_if_exists(info->cpp_info->dtb_path);
            delete_file_if_exists(info->cpp_info->path_14);
        }
#endif
        delete_file_if_exists(info->list_bin_path);
        delete_file_if_exists(g_prm_cmd_path);
        delete_file_if_exists(g_til_cmd_path);
#if SHC_RELEASE >= 5031
        if (info->iop_enabled != 0) {
            delete_file_if_exists(info->iop_path);
        }
        if (info->dwi_enabled != 0) {
            delete_file_if_exists(info->dwi_path);
        }
#endif
    }
}

void SHC_CDECL delete_queued_requests(void)
{
    shc_request_node *next;

    while (g_request_queue != 0) {
        next = g_request_queue->next;
        delete_file_if_exists(g_request_queue->cmn_path);
        stock_free(g_request_queue->cmn_path);
        stock_free(g_request_queue);
        g_request_queue = next;
    }
    g_cur_cmn_info = 0;
}

void SHC_CDECL validate_args(void)
{
    int i;
    int total;

    if (g_argc == 1) {
        g_unit_status = SHC_STAGE_STATUS_FATAL;
#if SHC_RELEASE >= 5101
        print_banner();
#endif
        print_help_file();
        finish_compile_unit();
        exit_with_status();
        return;
    }
    for (i = 1, total = 0; i < g_argc && g_argv[i] != 0; i++) {
        total += (int)strlen(g_argv[i]);
    }
    if (total > SHC_DRIVER_ARG_LIMIT) {
        report_error_and_exit(SHC_MSG_ARGUMENTS_TOO_LONG);
    }
}

void SHC_CDECL delete_file_if_exists(const char *path)
{
    if (path != 0) {
        if (ACCESS_UNLESS_EMPTY(path, SHC_ACCESS_EXISTS) == 0) {
            if (stock_remove(path) != 0) {
                report_error_and_exit(SHC_MSG_DELETE_FAILED);
            }
        }
    }
}

void SHC_CDECL exit_with_status(void)
{
    int status;

#if SHC_RELEASE >= 5108
    remove_temp_directory();
#endif
    status = g_overall_status;
    if (g_other_status_a > status) {
        status = g_other_status_a;
    }
    if (g_other_status_b > status) {
        status = g_other_status_b;
    }
    switch (status) {
    case 0:
        break;
    case 1:
        status = 0;
        break;
    case SHC_STAGE_STATUS_WARNING:
        status = 1;
        break;
    case SHC_STAGE_STATUS_ERROR:
        status = 2;
        break;
    case SHC_STAGE_STATUS_FATAL:
        status = 3;
        break;
    case SHC_STAGE_STATUS_INTERNAL:
        status = 4;
        break;
    // The preceding case and default do the same thing. Merging them makes
    // VC4.1 and VC6 omit the preceding case's jump table entry and compare
    // status with 4 instead of 5.
    default:
        status = 4;
        break;
    }
    stock_exit(g_exit_code_table[status]);
}

void SHC_CDECL record_stage_time(short phase)
{
    long elapsed;
    long now;

    switch (phase) {
    case TIME_START_RUN:
        g_stage_timer.start_time = 0;
        g_stage_timer.elapsed_sum = 0;
        g_stage_timer.total_start = stock_time(0);
        break;
    case TIME_START_STAGE:
        g_stage_timer.start_time = stock_time(0);
        break;
    case TIME_FOR_STAGE(STAGE_SHCPRM):
        if (g_driver_flags & SHC_CMN_STAGE_TIMES) {
            g_stage_timer.elapsed_sum =
                stock_time(0) - g_stage_timer.start_time;
            elapsed = g_stage_timer.elapsed_sum;
            stock_printf(g_str_hdr_prm_time);
            stock_printf(g_fmt_stage_use_time, (int)elapsed);
            stock_printf(g_str_time_rule);
            g_stage_timer.start_time = stock_time(0);
        }
        break;
    case TIME_FOR_STAGE(STAGE_SHCFRT):
    case TIME_FOR_STAGE(STAGE_SHCMDL):
    case TIME_FOR_STAGE(STAGE_SHCGEN):
    case TIME_FOR_STAGE(STAGE_SHCPEP):
    case TIME_FOR_STAGE(STAGE_SHCASM):
    case TIME_FOR_STAGE(STAGE_SHCTIL):
    case TIME_FOR_STAGE(STAGE_SHCPREP):
        if (g_driver_flags & SHC_CMN_STAGE_TIMES) {
            now = stock_time(0);
            elapsed = now - g_stage_timer.start_time;
            g_stage_timer.elapsed_sum += elapsed;
            switch (phase) {
            case TIME_FOR_STAGE(STAGE_SHCFRT):
                g_frt_time_flag = 0;
                stock_printf(g_str_hdr_frt_time);
                break;
            case TIME_FOR_STAGE(STAGE_SHCMDL):
                stock_printf(g_str_hdr_mdl_time);
                break;
            case TIME_FOR_STAGE(STAGE_SHCGEN):
                stock_printf(g_str_hdr_gen_time);
                break;
            case TIME_FOR_STAGE(STAGE_SHCPEP):
                stock_printf(g_str_hdr_pep_time);
                break;
            case TIME_FOR_STAGE(STAGE_SHCASM):
                stock_printf(g_str_hdr_asm_time);
                break;
            case TIME_FOR_STAGE(STAGE_SHCTIL):
                stock_printf(g_str_hdr_til_time);
                break;
            case TIME_FOR_STAGE(STAGE_SHCPREP):
                stock_printf(g_str_hdr_prep_time);
                break;
            }
            stock_printf(g_fmt_stage_use_time, (int)elapsed);
            stock_printf(g_str_time_rule);
            g_stage_timer.start_time = stock_time(0);
        }
        break;
    case TIME_TOTAL:
        if (g_driver_flags & SHC_CMN_STAGE_TIMES) {
            now = stock_time(0);
            elapsed = now - g_stage_timer.total_start;
            stock_printf(g_str_hdr_compiler_time);
            stock_printf(g_fmt_compiler_use_time, (int)elapsed);
            stock_printf(g_str_time_rule);
        }
        break;
    }
}
