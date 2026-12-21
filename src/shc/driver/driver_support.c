// Run SHCPRM and act on a stage's result. Build the argument vector and
// command file that SHCPRM and SHCTIL read, and queue the requests that SHCPRM
// lists. End the run on a fatal message or signal.
#include "shc_driver.h"
#include "shc_io.h"
#include "shc_request.h"
#include "shc_stage.h"

#if defined(_MSC_VER)
#define SHC_SIG_DFL ((void(SHC_CDECL *)(int))0)
#define SHC_SIG_IGN ((void(SHC_CDECL *)(int))1)
#else
#include <signal.h>
#define SHC_SIG_DFL SIG_DFL
#define SHC_SIG_IGN SIG_IGN
#endif

// SHCPRM and SHCTIL start reading at SHC_FIRST_COMMAND_ARG, the last of the
// driver's FIXED_STAGE_ARGS entries. The vector holds " " there, followed by
// the driver's arguments after argv[0] and a null pointer.
#define FIXED_STAGE_ARGS (SHC_FIRST_COMMAND_ARG + 1)

void SHC_CDECL run_prm_stage(void)
{
    char **vec;
    char **argv;
    int rc;

    // VC6 builds R04 to R13 only with two statements here. The originals
    // load g_path_shcprm's address again for the strcat. With strcat taking
    // strcpy's result, as run_compiler_stages has it, VC6 keeps the address
    // in EDX. VC4.1 builds R10 to R03 either way.
    strcpy(g_path_shcprm, g_exec_dir);
    strcat(g_path_shcprm, g_str_shcprm_exe);
    vec = build_stage_arg_vec(ARG_VEC_BUILD, g_path_shcprm);
    argv = prepare_spawn_args(vec, CMD_FILE_PRM);
    rc = spawn_prm_stage(argv, g_path_shcprm);
    handle_stage_status(rc);
    build_stage_arg_vec(ARG_VEC_CLEAR, 0);
}

char **SHC_CDECL build_stage_arg_vec(int mode, char *exe_path)
{
    if (mode == ARG_VEC_CLEAR) {
        g_stage_arg_vec[0] = 0;
        return g_stage_arg_vec;
    }
    if (g_stage_arg_vec == 0) {
        g_stage_arg_vec = (char **)alloc_zeroed_or_fatal(
            (g_argc + FIXED_STAGE_ARGS) * (int)sizeof(char *));
        // alloc_zeroed_or_fatal never returns 0. The originals test it all
        // the same.
        if (g_stage_arg_vec == 0) {
            report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
        }
        g_stage_arg_vec[0] = exe_path;
        g_stage_arg_vec[1] = g_stk_path;
        fill_stage_args(g_stage_arg_vec);
        return g_stage_arg_vec;
    }
    fill_stage_args(g_stage_arg_vec);
    g_stage_arg_vec[0] = exe_path;
    g_stage_arg_vec[1] = g_request_queue->cmn_path;
    return g_stage_arg_vec;
}

void SHC_CDECL read_stk_file(void)
{
#if SHC_RELEASE >= 5108
    char line[SHC_DRIVER_PATH_SIZE + 1];
#else
    char line[SHC_DRIVER_PATH_SIZE];
#endif
    shc_file *fp;
    shc_request_node *node;
    shc_request_node *tail;

#if !defined(_MSC_VER)
    // The native build starts tail at the queue's last request, where the
    // original leaves it unset.
    tail = g_request_queue;
    while (tail != 0 && tail->next != 0) {
        tail = tail->next;
    }
#endif
    fp = stock_fopen(g_stk_path, g_mode_r);
    if (fp == 0) {
        report_error_and_exit(SHC_MSG_OPEN_FAILED);
    }
    while (stock_fgets(line, sizeof(line), fp) != 0) {
        node =
            (shc_request_node *)alloc_zeroed_or_fatal(sizeof(shc_request_node));
        line[strlen(line) - 1] = '\0';
        node->cmn_path = dup_string_n(line, 0);
        node->next = 0;
#if !defined(_MSC_VER)
        if (tail != 0) {
#else
        if (g_request_queue != 0) {
#endif
            tail->next = node;
        } else {
            g_request_queue = node;
        }
        tail = node;
    }
    if (stock_fclose(fp) != 0) {
        report_error_and_exit(SHC_MSG_CLOSE_FAILED);
    }
    delete_file_if_exists(g_stk_path);
}

void SHC_CDECL fill_stage_args(char **vec)
{
    int j;
    int i;
    int arg;
    char *p;

    vec[2] = g_str_empty_quotes;
    vec[3] = dup_string_n(g_shc_version_str, 0);
    vec[4] = dup_string_n(g_shc_copyright_str, 0);
    for (i = 0, p = vec[3]; p[i] != '\0'; i++) {
        if (p[i] == ' ') {
            p[i] = '_';
        }
    }
    for (i = 0, p = vec[4]; p[i] != '\0'; i++) {
        if (p[i] == ' ') {
            p[i] = '_';
        }
    }
    vec[5] = g_str_space;
    j = FIXED_STAGE_ARGS;
    for (arg = 1; g_argv[arg] != 0; arg++) {
        vec[j] = g_argv[arg];
        j++;
    }
    vec[j] = 0;
}

char **SHC_CDECL prepare_spawn_args(char **vec, short kind)
{
    char count_buf[12];
    char *cmd_path;
    shc_file *fp;
    short i;

    if (kind == CMD_FILE_PRM) {
        strcpy(g_prm_cmd_buf, make_temp_path_with_ext(g_ext_prm));
        cmd_path = g_prm_cmd_buf;
        g_prm_cmd_path = cmd_path;
    } else {
        strcpy(g_til_cmd_buf, make_temp_path_with_ext(g_ext_til));
        cmd_path = g_til_cmd_buf;
        g_til_cmd_path = cmd_path;
    }
    fp = stock_fopen(cmd_path, g_mode_w);
    if (fp == 0) {
        report_fatal_error(SHC_MSG_OPEN_FAILED);
    }
    for (i = 0; vec[i] != 0; i++) {
    }
    stock_itoa(i, count_buf, 10);
    if (stock_fputs(count_buf, fp) == -1) {
        report_fatal_error(SHC_MSG_WRITE_FAILED);
    }
    if (stock_fputs(g_str_newline, fp) == -1) {
        report_fatal_error(SHC_MSG_WRITE_FAILED);
    }
    for (i = 0; vec[i] != 0; i++) {
        if (stock_fputs(vec[i], fp) == -1) {
            report_fatal_error(SHC_MSG_WRITE_FAILED);
        }
        if (stock_fputs(g_str_newline, fp) == -1) {
            report_fatal_error(SHC_MSG_WRITE_FAILED);
        }
    }
    if (stock_fclose(fp) != 0) {
        report_error_and_exit(SHC_MSG_CLOSE_FAILED);
    }
#if !defined(_MSC_VER)
    // The file holds fill_stage_args' banner copies now, and the vector
    // returned ends before them. The original leaks them.
    stock_free(vec[3]);
    stock_free(vec[4]);
    vec[3] = 0;
    vec[4] = 0;
#endif
    vec[1] = cmd_path;
    vec[2] = 0;
    return vec;
}

void SHC_CDECL format_arg_pair_buffers(char **pair)
{
    stock_sprintf(g_arg_buf_a, g_fmt_str, pair[0]);
    stock_sprintf(g_arg_buf_b, g_fmt_str, pair[1]);
    pair[0] = g_arg_buf_a;
    pair[1] = g_arg_buf_b;
}

#if !defined(_MSC_VER)
// Adapt handle_fatal_signal, which takes no argument, to a signal
// handler's type. The original installs it through a cast instead.
static void SHC_CDECL fatal_signal_handler(int sig)
{
    (void)sig;
    handle_fatal_signal();
}
#endif

void SHC_CDECL set_signal_handlers(int mode)
{
    if (g_driver_flags & DRIVER_KEEP_HANDLERS) {
        return;
    }
    switch (mode) {
    case SIGNALS_DRIVER:
        stock_signal(SHC_SIGINT, handle_sigint);
#if !defined(_MSC_VER)
        stock_signal(SHC_SIGILL, fatal_signal_handler);
        stock_signal(SHC_SIGSEGV, fatal_signal_handler);
        stock_signal(SHC_SIGBREAK, fatal_signal_handler);
        stock_signal(SHC_SIGABRT, fatal_signal_handler);
#else
        stock_signal(SHC_SIGILL, (void(SHC_CDECL *)(int))handle_fatal_signal);
        stock_signal(SHC_SIGSEGV, (void(SHC_CDECL *)(int))handle_fatal_signal);
        stock_signal(SHC_SIGBREAK, (void(SHC_CDECL *)(int))handle_fatal_signal);
        stock_signal(SHC_SIGABRT, (void(SHC_CDECL *)(int))handle_fatal_signal);
#endif
        break;
    case SIGNALS_DEFAULT:
        stock_signal(SHC_SIGINT, SHC_SIG_DFL);
        stock_signal(SHC_SIGILL, SHC_SIG_DFL);
        stock_signal(SHC_SIGSEGV, SHC_SIG_DFL);
        stock_signal(SHC_SIGBREAK, SHC_SIG_DFL);
        stock_signal(SHC_SIGABRT, SHC_SIG_DFL);
        break;
    case SIGNALS_IGNORE:
        stock_signal(SHC_SIGINT, SHC_SIG_IGN);
        stock_signal(SHC_SIGILL, SHC_SIG_IGN);
        stock_signal(SHC_SIGSEGV, SHC_SIG_IGN);
        stock_signal(SHC_SIGBREAK, SHC_SIG_IGN);
        stock_signal(SHC_SIGABRT, SHC_SIG_IGN);
        break;
    default:
        break;
    }
}

void SHC_CDECL handle_sigint(int sig)
{
    (void)sig;
    stock_signal(SHC_SIGINT, handle_sigint);
    report_error_and_exit(SHC_MSG_INTERRUPT);
}

void SHC_CDECL report_error_and_exit(int code)
{
    int i;
    long num_val;
    char num_buf[8];
    shc_file *err_fp;
    int need_nl;
    int sev;

    if (g_stage_message_printed == 0 && g_first_error_flag != 0) {
        need_nl = 1;
    } else {
        need_nl = 0;
    }
    g_first_error_flag = 0;
    if (g_cur_cmn_info != 0 && g_cur_cmn_info->err_file != 0) {
        err_fp = stock_fopen(g_cur_cmn_info->err_file, g_mode_a);
    } else {
        err_fp = &g_stdout_file;
    }
    sev = code / 1000;
    if (sev == 3) {
        if (g_unit_status > SHC_STAGE_STATUS_FATAL) {
            g_unit_status = SHC_STAGE_STATUS_FATAL;
        }
    }
    // VC6 builds R04 to R13 only with code / 1000 repeated here and in the
    // 4xxx test. Each repeat reuses the quotient in EDX. Without the repeat
    // here, VC6 merges this test with the one above, 20 bytes short. Without
    // the 4xxx one, VC6 copies EDX to ESI before the first test. It also keeps
    // the constant 4 in EAX, where the original has ECX. VC4.1 builds R10 only
    // with at least one of the repeats. With neither, need_nl takes ESI and sev
    // EDI, where the original has the reverse. VC4.1 builds R26 to R03 with
    // either repeat, both or neither.
    if ((sev = code / 1000) == 3 && g_unit_status <= SHC_STAGE_STATUS_FATAL) {
        for (i = 0; i < ERROR_TABLE_ENTRIES; i++) {
            if (code == g_error_table[i].code) {
                break;
            }
        }
        if (code == g_error_table[i].code) {
            if (need_nl) {
                write_diag_str(g_str_newline, err_fp);
            }
            if (g_cur_cmn_info != 0) {
                write_diag_str(g_cur_cmn_info->src_file, err_fp);
            }
            write_diag_str(g_error_table[i].sep, err_fp);
            write_diag_str(g_error_table[i].line, err_fp);
            num_val = g_error_table[i].code;
            format_long_decimal(&num_val, num_buf);
            write_diag_str(num_buf, err_fp);
            write_diag_str(g_error_table[i].message, err_fp);
        }
    } else if ((sev = code / 1000) == 4) {
        num_val = code;
        format_long_decimal(&num_val, num_buf);
        if (need_nl) {
            write_diag_str(g_str_newline, err_fp);
        }
        if (g_cur_cmn_info != 0) {
            write_diag_str(g_cur_cmn_info->src_file, err_fp);
        }
        write_diag_str(g_internal_err.sep, err_fp);
        write_diag_str(g_internal_err.line, err_fp);
        write_diag_str(num_buf, err_fp);
        write_diag_str(g_internal_err.message, err_fp);
    }
#if SHC_RELEASE < 5101
    if (g_cur_stage != STAGE_SHCTIL || g_unit_status < SHC_STAGE_STATUS_ERROR) {
        write_diag_str(g_str_obj_not_created_ptr, err_fp);
    }
#endif
    if (g_cur_cmn_info != 0 && g_cur_cmn_info->err_file != 0) {
        stock_fclose(err_fp);
    }
    if (g_unit_status < sev) {
        g_unit_status = (short)sev;
    }
    finish_compile_unit();
    if (!(g_driver_flags & SHC_CMN_KEEP_INTERMEDIATES)) {
        delete_intermediate_files();
    }
    if (g_request_queue == 0 && g_stk_path != 0 &&
        ACCESS_UNLESS_EMPTY(g_stk_path, SHC_ACCESS_EXISTS) == 0) {
        read_stk_file();
    }
    delete_queued_requests();
    exit_with_status();
}

void SHC_CDECL report_fatal_error(int code)
{
    report_error_and_exit(code);
}

#if SHC_RELEASE < 5031
short SHC_CDECL report_fatal_message(int filno, int linno, int code)
{
    (void)filno;
    (void)linno;
    report_error_and_exit(code);
    return 0;
}
#endif

void SHC_CDECL handle_fatal_signal(void)
{
    report_error_and_exit(SHC_MSG_FATAL_SIGNAL);
}

int SHC_CDECL spawn_prm_stage(char **argv, const char *exe_path)
{
    int rc;

    record_stage_time(TIME_START_STAGE);
    set_signal_handlers(SIGNALS_IGNORE);
    format_arg_pair_buffers(argv);
    rc = stock_spawnv(SHC_SPAWN_WAIT, exe_path, argv);
    if (rc == -1) {
        report_error_and_exit(SHC_MSG_MEMORY_OVERFLOW);
        // Not reached, as the report ends the run. The original stores 4.
        rc = 4;
    }
    set_signal_handlers(SIGNALS_DRIVER);
    // No request has set SHC_CMN_STAGE_TIMES yet, so this call prints
    // nothing. The stage clock keeps running through SHCPRM until the first
    // timed stage finishes.
    record_stage_time(TIME_FOR_STAGE(STAGE_SHCPRM));
    // VC6 builds R04 to R13 only with the mask written at both uses. With
    // rc = (rc >> 1) & 0x7fffffff stored once, VC6 masks ESI before it
    // copies ESI to EAX, 1 byte longer. The originals copy first and mask
    // EAX. VC4.1 builds R10 to R03 either way.
    rc >>= 1;
    if ((rc & 0x7fffffff) >= SHC_STAGE_STATUS_WARNING) {
        g_stage_message_printed = 1;
    }
    return rc & 0x7fffffff;
}

void SHC_CDECL handle_stage_status(int status)
{
    short stage_status;
    short driver_action;

    stage_status = (short)(status & SHC_STAGE_STATUS_MASK);
    g_unit_status = stage_status;
    if (stage_status >= 0 && stage_status <= SHC_STAGE_STATUS_WARNING) {
        read_stk_file();
#if SHC_VC4 && SHC_RELEASE < 5031
        // VC4.1 keeps status in ESI and stage_status in EDI only through this
        // volatile read, as R10 and R26 have them. A plain read swaps the two
        // registers, as R31 to R03 have them. R28 has R32's build of this
        // function. The test is the same.
        if (*(volatile short *)&g_cur_stage == STAGE_SHCPRM) {
#else
        if (g_cur_stage == STAGE_SHCPRM) {
#endif
            driver_action = (short)(status & SHCPRM_REQUEST_MASK);
            if (driver_action & SHCPRM_STATUS_HELP) {
#if SHC_RELEASE >= 5101
                print_banner();
#endif
                print_help_file();
                g_unit_status = SHC_STAGE_STATUS_FATAL;
                finish_compile_unit();
                exit_with_status();
            }
            if (driver_action & SHCPRM_STATUS_TRAILER) {
                run_til_stage();
                g_unit_status = SHC_STAGE_STATUS_FATAL;
                finish_compile_unit();
                exit_with_status();
            }
        }
    }
    if (stage_status == SHC_STAGE_STATUS_INTERRUPT) {
        report_error_and_exit(SHC_MSG_INTERRUPT);
    }
    if (stage_status == SHC_STAGE_STATUS_FATAL_SIGNAL) {
        handle_fatal_signal();
    }
    if (stage_status >= SHC_STAGE_STATUS_ERROR) {
        g_cur_cmn_info = 0;
        report_error_and_exit(-1);
    }
}

void SHC_CDECL write_diag_str(const char *s, shc_file *fp)
{
    stock_fputs(s, fp);
#if SHC_VC4
    // VC4.1, which builds R10 to R03, compares g_log_fp in memory and loads
    // it again for the call only through this volatile read. A plain read
    // loads it into EAX once and tests EAX, 5 bytes shorter. VC6 builds R04
    // to R13 only with the plain read. The volatile one makes VC6 load
    // g_log_fp twice, into EAX for the test and ECX for the call. The test
    // is the same.
    if (*(shc_file *volatile *)&g_log_fp != 0) {
#else
    if (g_log_fp != 0) {
#endif
        stock_fputs(s, g_log_fp);
    }
}
