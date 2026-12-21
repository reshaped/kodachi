// The request reader may need a temporary file before it has
// installed the request and its phase number.
#include "shcasm_crt.h"
#include "shcasm_platform.h"
#include "shcasm_request.h"

shc_file *SHC_CDECL open_temp_file(void)
{
    char *stem;
    shc_file *fp;

    if (g_temp_file_count >= SHC_TEMP_FILE_SLOTS) {
        return 0;
    }
    stem = make_temp_file_name(0);
    g_cur_temp_path = stock_malloc(strlen(stem) + sizeof(".tmp"));
    if (g_cur_temp_path == 0) {
        report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCASM_EXIT_FATAL);
    }
    strcpy(g_cur_temp_path, stem);
    stock_free(stem);
    strcat(g_cur_temp_path, g_ext_tmp);
    fp = stock_fopen(g_cur_temp_path, g_mode_wbp);
    if (fp == 0) {
        report_message_by_code(0, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCASM_EXIT_FATAL);
    }
    g_temp_files[g_temp_file_count].path = g_cur_temp_path;
    g_cur_temp_path = 0;
    g_temp_files[g_temp_file_count].fp = fp;
    g_temp_file_count++;
    return fp;
}

void SHC_CDECL close_and_delete_temp_files(void)
{
    int i;

    if (g_temp_file_count > 0) {
        for (i = 0; i < g_temp_file_count; i++) {
            if (stock_fclose(g_temp_files[i].fp) != 0) {
                report_message_by_code(0, 0, SHC_MSG_CLOSE_FAILED, 0);
                stock_exit(SHCASM_EXIT_FATAL);
            }
            if (stock_unlink(g_temp_files[i].path) != 0) {
                report_message_by_code(0, 0, SHC_MSG_DELETE_FAILED, 0);
                stock_exit(SHCASM_EXIT_FATAL);
            }
            if (g_temp_files[i].path != 0) {
                stock_free(g_temp_files[i].path);
            }
            g_temp_files[i].fp = 0;
        }
        g_temp_file_count = 0;
    }
}

#if SHC_RELEASE >= 5104
#define SHC_V51_TEMP_DECL                                                      \
    char *SHC_CDECL make_temp_file_name(const char *unused)
#define SHC_V51_TEMP_REPORT(code) report_message_by_code(0, 0, code, 0)
#define SHC_V51_TEMP_DIR(ok) get_env_directory(g_env_tmp_name, ok)
#define SHC_V51_TEMP_INFO g_common_info
#define SHC_V51_TEMP_PHASE g_common_info->phase_mode
#include "shc_v51_temp_path.h"
#else
#define SHCASM_PID_WIDTH 8
#define SHCASM_PID_BUFFER 16
// Space for a backslash, a dot, the decimal sequence and a NUL.
#define SHCASM_TEMP_SUFFIX_SIZE 10

char *SHC_CDECL make_temp_file_name(const char *unused)
{
    int ok;
    char *dir;
    int pid;
    int len;
#if SHC_RELEASE == 5010
    int digit;
#elif SHC_RELEASE < 5032
    char *name;
#endif

    (void)unused;
    dir = get_env_directory(g_env_tmp_name, &ok);
    if (dir == 0) {
#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
        if (ok == 0) {
            report_message_by_code(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
            stock_exit(SHCASM_EXIT_FATAL);
        } else {
            dir = g_empty_str;
        }
#else
        report_message_by_code(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
        stock_exit(SHCASM_EXIT_FATAL);
#endif
    }
#if SHC_RELEASE == 5010
    len = (int)strlen(dir);
    g_temp_name_buf = stock_malloc(len + SHCASM_PID_BUFFER);
    if (g_temp_name_buf == 0) {
        report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCASM_EXIT_FATAL);
    }
    strcpy(g_temp_name_buf, dir);
    if (g_temp_pid == 0) {
        g_temp_pid = abs(stock_getpid());
    } else {
        g_temp_pid++;
    }
    pid = g_temp_pid;
    for (digit = 0; digit < SHCASM_PID_WIDTH; digit++) {
        g_temp_name_buf[len++] = (char)('0' + pid % 10);
        pid /= 10;
    }
    g_temp_name_buf[len] = '\0';
#else
    if (g_temp_pid == 0) {
        pid = abs(stock_getpid());
        g_temp_pid = pid;
        while (pid != 0) {
            g_temp_pid_digits++;
            pid /= 10;
        }
    }
    len = (int)strlen(dir);
    if (len != 0) {
        len--;
    }
#if SHC_RELEASE >= 5032
    if (g_common_info == 0) {
        g_temp_name_buf =
            stock_malloc(g_temp_pid_digits + len + SHCASM_TEMP_SUFFIX_SIZE);
        if (g_temp_name_buf == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCASM_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_tmp_name, dir, g_temp_pid,
                          g_temp_seq++);
        }
    } else {
        len += g_temp_pid_digits + (int)strlen(g_common_info->temp_id);
        g_temp_name_buf = stock_malloc(len + SHCASM_TEMP_SUFFIX_SIZE);
        if (g_temp_name_buf == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCASM_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_tmp_id, dir, g_temp_pid,
                          g_common_info->temp_id, g_temp_seq++);
        }
    }
#else
    name = stock_tmpnam(0);
    if (name != 0) {
        len += (int)strlen(name);
        name = stock_malloc(g_temp_pid_digits + len + 1);
        g_temp_name_buf = name;
    }
    if (name == 0) {
        report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCASM_EXIT_FATAL);
    }
    stock_sprintf(g_temp_name_buf, g_fmt_tmp_name, dir, g_temp_pid,
                  g_temp_seq++);
#endif
#endif
    return g_temp_name_buf;
}
#endif

char *SHC_CDECL get_env_directory(const char *env_name, int *out_ok)
{
    char *dir;
    char *value;
    int len;

    dir = 0;
    *out_ok = 1;
    value = stock_getenv(env_name);
    if (value != 0) {
        if (*value == '\0') {
            g_env_dir_buf[0] = *value;
            dir = g_env_dir_buf;
        } else {
            for (len = 0; value[len] != '\0' && len < SHCASM_ENV_PATH_LIMIT;
                 len++) {
                g_env_dir_buf[len] = value[len];
            }
            if (len == SHCASM_ENV_PATH_LIMIT) {
                if (value[SHCASM_ENV_PATH_LIMIT] == '\0') {
                    if (g_env_dir_buf[SHCASM_ENV_PATH_LIMIT - 1] == '\\') {
                        g_env_dir_buf[SHCASM_ENV_PATH_LIMIT] = '\0';
                        dir = g_env_dir_buf;
                    }
                } else {
                    *out_ok = 0;
                }
            } else {
                if (g_env_dir_buf[len - 1] == '\\') {
                    g_env_dir_buf[len] = '\0';
                } else {
                    g_env_dir_buf[len] = '\\';
                    g_env_dir_buf[len + 1] = '\0';
                }
                dir = g_env_dir_buf;
            }
        }
    }
    return dir;
}

#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
void SHC_CDECL select_env_variable_names(int is_cpp)
{
    if (is_cpp == 0) {
        g_env_inc_name = g_str_shc_inc;
        g_env_tmp_name = g_str_shc_tmp;
        g_env_lib_name = g_str_shc_lib;
        g_env_lib_name2 = g_str_shc_lib;
        g_env_lib_name3 = g_str_shc_lib;
        g_env_lib_name4 = g_str_shc_lib;
    } else {
        g_env_inc_name = g_str_shcpp_inc;
        g_env_tmp_name = g_str_shcpp_tmp;
        g_env_lib_name = g_str_shcpp_lib;
        g_env_lib_name2 = g_str_shcpp_lib;
        g_env_lib_name3 = g_str_shcpp_lib;
        g_env_lib_name4 = g_str_shcpp_lib;
    }
}
#endif
