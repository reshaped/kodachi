// Read the environment's directories and the response file of arguments.
// Choose the variables' names and the listing's extension, catch the
// signals and print the banner.
#include "shc_cmn_phase.h"
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_request.h"

// read_response_argv_file's buffer for one line of the response file, and
// what one read may put there: an argument, its newline and the NUL. From
// R08 on, an argument may be 4096 bytes.
#if SHC_RELEASE >= 5101
#define SHCPRM_LINE_SIZE 4100
#elif SHC_RELEASE == 5031 || SHC_RELEASE == 5032
#define SHCPRM_LINE_SIZE 260
#else
#define SHCPRM_LINE_SIZE 132
#endif
#if SHC_RELEASE >= 5108
#define SHCPRM_ARG_LIMIT 4098
#else
#define SHCPRM_ARG_LIMIT (SHCPRM_LINE_SIZE - 4)
#endif

// read_response_argv_file's buffer for the first line, the count of
// arguments, and what the read of that line may put there. Before R31, the
// count is read into the line buffer.
#if SHC_RELEASE >= 5101
#define SHCPRM_COUNT_SIZE 251
#define SHCPRM_COUNT_LIMIT 251
#else
#define SHCPRM_COUNT_SIZE 132
#define SHCPRM_COUNT_LIMIT 128
#endif

char *SHC_CDECL get_env_dir(const char *env_name, int *ok_out)
{
    char *result;
    char *value;
    int i;

    result = 0;
    *ok_out = 1;
    value = stock_getenv(env_name);
    if (value != 0) {
        if (value[0] == '\0') {
            // VC4.1 builds R10 to R03 only when the NUL comes from value[0].
            // VC4.1 then stores CL, which the test has loaded. With '\0',
            // VC4.1 stores BL and keeps result in EBX, where the originals
            // have EDI. VC6 builds either.
            g_env_dir_buf[0] = value[0];
            result = g_env_dir_buf;
        } else {
            for (i = 0; value[i] != '\0' && i < SHCPRM_ENV_LIMIT; i++) {
                g_env_dir_buf[i] = value[i];
            }
            if (i == SHCPRM_ENV_LIMIT) {
                if (value[SHCPRM_ENV_LIMIT] == '\0') {
                    if (g_env_dir_buf[SHCPRM_ENV_LIMIT - 1] == '\\') {
                        g_env_dir_buf[SHCPRM_ENV_LIMIT] = '\0';
                        result = g_env_dir_buf;
                    }
                } else {
                    *ok_out = 0;
                }
            } else {
                if (g_env_dir_buf[i - 1] == '\\') {
                    g_env_dir_buf[i] = '\0';
                } else {
                    g_env_dir_buf[i] = '\\';
                    g_env_dir_buf[i + 1] = '\0';
                }
                result = g_env_dir_buf;
            }
        }
    }
    return result;
}

void SHC_CDECL select_compiler_env_names(int is_cpp)
{
    if (is_cpp == 0) {
        g_env_inc_name = g_str_shc_inc;
        g_env_tmp_name = g_str_shc_tmp;
        g_env_lib_name_c = g_str_shc_lib;
        g_env_lib_name_d = g_str_shc_lib;
        g_env_lib_name_a = g_str_shc_lib;
        g_env_lib_name_b = g_str_shc_lib;
    } else {
        g_env_inc_name = g_str_shcpp_inc;
        g_env_tmp_name = g_str_shcpp_tmp;
        g_env_lib_name_c = g_str_shcpp_lib;
        g_env_lib_name_d = g_str_shcpp_lib;
        g_env_lib_name_a = g_str_shcpp_lib;
        g_env_lib_name_b = g_str_shcpp_lib;
    }
}

void SHC_CDECL select_listing_extension(int is_cpp)
{
    if (is_cpp == 0) {
        g_list_ext = g_str_dot_lst;
    } else {
        g_list_ext = g_str_dot_lpp;
    }
}

#if !defined(_MSC_VER)
// The native build keeps the vector read_response_argv_file allocates,
// for release_response_args to free at the end. Before R31, a C++ run's
// banners point into it until then.
static char **response_args;

void SHC_CDECL release_response_args(void)
{
    char **arg;

    if (response_args != 0) {
        for (arg = response_args; *arg != 0; ++arg) {
            stock_free(*arg);
        }
        stock_free(response_args);
        response_args = 0;
    }
}
#endif

int SHC_CDECL read_response_argv_file(char ***argv_inout, int *argc_out)
{
    shc_file *fp;
    char **argv;
    short count;
    short argc;
    short len;
    char line_buf[SHCPRM_LINE_SIZE];
#if SHC_RELEASE >= 5031
    char count_buf[SHCPRM_COUNT_SIZE];
#endif

    fp = stock_fopen((*argv_inout)[1], g_str_mode_r);
    if (fp == 0) {
        return SHC_MSG_OPEN_FAILED;
    }
#if SHC_RELEASE >= 5031
    if (stock_fgets(count_buf, SHCPRM_COUNT_LIMIT, fp) == 0) {
#else
    if (stock_fgets(line_buf, SHCPRM_COUNT_LIMIT, fp) == 0) {
#endif
#if !defined(_MSC_VER)
        stock_fclose(fp);
#endif
        return SHC_MSG_READ_FAILED;
    }
#if SHC_RELEASE >= 5031
    count = (short)stock_atoi(count_buf);
#else
    count = (short)stock_atoi(line_buf);
#endif
    argv = (char **)stock_malloc(
        (int)((unsigned int)(count + 1) * sizeof(char *)));
    if (argv == 0) {
#if !defined(_MSC_VER)
        stock_fclose(fp);
#endif
        return SHC_MSG_MEMORY_OVERFLOW;
    }
#if !defined(_MSC_VER)
    response_args = argv;
#endif
    argc = 0;
    while (stock_fgets(line_buf, SHCPRM_ARG_LIMIT, fp) != 0) {
        len = (short)strlen(line_buf);
        argv[argc] = (char *)stock_malloc((int)(len + 1));
        if (argv[argc] == 0) {
#if !defined(_MSC_VER)
            stock_fclose(fp);
            release_response_args();
#endif
            return SHC_MSG_MEMORY_OVERFLOW;
        }
        line_buf[len - 1] = '\0';
        strcpy(argv[argc], line_buf);
        argc++;
    }
    argv[argc] = 0;
#if !defined(_MSC_VER)
    stock_fclose(fp);
#endif
    *argv_inout = argv;
#if defined(_MSC_VER)
    *(short *)argc_out = argc;
#else
    *argc_out = argc;
#endif
    return 0;
}

void SHC_CDECL install_signal_handlers(int skip)
{
    if (skip == 1) {
        return;
    }
    stock_signal(SHC_SIGINT, handle_interrupt_signal);
    stock_signal(SHC_SIGBREAK, handle_fatal_signal);
    stock_signal(SHC_SIGILL, handle_fatal_signal);
    stock_signal(SHC_SIGABRT, handle_fatal_signal);
    stock_signal(SHC_SIGSEGV, handle_fatal_signal);
}

void SHC_CDECL handle_interrupt_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
    stock_exit(SHCPRM_EXIT_INTERRUPT);
}

void SHC_CDECL handle_fatal_signal(int sig)
{
    (void)sig;
    close_and_delete_temp_files();
#if SHC_RELEASE >= 5026
    if (g_prm.cmn_info != 0 &&
#if SHC_RELEASE >= 5031
        g_prm.cmn_info->cpp_mode == 1 &&
#else
        g_prm.cmn_info->cpp_info != 0 &&
#endif
        g_prm.cmn_info->phase_mode == SHC_CMN_FRT &&
        g_prm.cmn_info->err_count > 0 &&
        (g_prm.cmn_info->driver_flags & SHC_CMN_STAGE_TIMES) == 0) {
        write_cmn_file(SHC_CMN_FRT, g_cmn_output_path);
        stock_exit(SHCPRM_EXIT_ERROR);
    }
#endif
    stock_exit(SHCPRM_EXIT_FATAL_SIGNAL);
}

#if SHC_RELEASE >= 5101
void SHC_CDECL print_banner(void)
{
    int i;

    for (i = 0; g_c_banner_table[i] != 0; i++) {
        stock_fputs(g_c_banner_table[i], &g_stderr_file);
    }
    stock_fputs(g_str_newline, &g_stderr_file);
    stock_fflush(&g_stderr_file);
}
#else
void SHC_CDECL print_banner(short phase)
{
    stock_fputs(g_phase_banners[phase], &g_stderr_file);
    // The original tests for SHCTIL's line and prints the same newline
    // either way.
    if (phase == SHC_CMN_TIL) {
        stock_fputc('\n', &g_stderr_file);
    } else {
        stock_fputc('\n', &g_stderr_file);
    }
    stock_fflush(&g_stderr_file);
}
#endif
