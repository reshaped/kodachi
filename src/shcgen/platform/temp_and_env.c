// The temporary files, in the directory an environment variable names, and
// the choice of which variables name the directories.
#include "shcgen_crt.h"
#include "shcgen_request.h"

#include "shc_cmn_wire.h"

// The bytes of ".tmp" and its NUL.
#define TEMP_EXT_ROOM 5
// What R26 to R03 add to a name's allocation for its dot, its count and its
// NUL.
#define TEMP_SUFFIX_ROOM 10
// R10's name has room for these after its directory: eight decimal digits of
// its ID, and its NUL with room to spare.
#define TEMP_ID_DIGITS 8
#define TEMP_ID_ROOM 16

shcgen_file *SHC_CDECL open_temp_file(void)
{
    char *base;
    shcgen_file *fp;

    if (g_temp_file_count >= SHC_TEMP_FILE_SLOTS) {
        return 0;
    }
    base = make_temp_file_name(0);
    g_cur_temp_path = (char *)stock_malloc((int)strlen(base) + TEMP_EXT_ROOM);
    if (g_cur_temp_path == 0) {
        report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
    strcpy(g_cur_temp_path, base);
    stock_free(base);
    strcat(g_cur_temp_path, g_ext_tmp);
    fp = stock_fopen(g_cur_temp_path, g_mode_wbp);
    if (fp == 0) {
        report_message_by_code(0, 0, SHCGEN_MSG_OPEN_FAILED, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
    g_temp_files[g_temp_file_count].path = g_cur_temp_path;
    g_cur_temp_path = 0;
    g_temp_files[g_temp_file_count].fp = fp;
    g_temp_file_count++;
    return fp;
}

#if SHC_RELEASE >= 5104
// From R04 on the stages share make_temp_file_name's body. Once a request is
// installed, R04's names hold its temp_id, and R08's, R11's and R13's its
// phase.
#define SHC_V51_TEMP_DECL                                                      \
    char *SHC_CDECL make_temp_file_name(const char *unused)
#define SHC_V51_TEMP_REPORT(code) report_message_by_code(0, 0, code, 0)
#define SHC_V51_TEMP_DIR(ok) get_env_directory(g_str_shc_tmp, ok)
#define SHC_V51_TEMP_INFO g_installed_cmn_info
#define SHC_V51_TEMP_PHASE g_installed_cmn_info->phase_mode
#include "shc_v51_temp_path.h"
#else
char *SHC_CDECL make_temp_file_name(const char *unused)
{
    int env_ok;
    char *dir;
#if SHC_RELEASE == 5010
    int dir_len;
    int i;
    int pid;
#else
    int pid;
    int dir_len;
#if SHC_RELEASE < 5032
    char *tmp_name;
#endif
#endif

    (void)unused;
#if SHC_RELEASE == 5010
    // R10's name is SHC_TMP's directory and eight decimal digits, least
    // significant first. The ID starts as the process ID and grows by one for
    // each name.
    dir = get_env_directory("SHC_TMP", &env_ok);
    if (dir == 0) {
        report_message_by_code(0, 0, SHCGEN_MSG_BAD_ENVIRONMENT, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
    dir_len = (int)strlen(dir);
    g_temp_name_buf = (char *)stock_malloc(dir_len + TEMP_ID_ROOM);
    if (g_temp_name_buf == 0) {
        report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
    strcpy(g_temp_name_buf, dir);
    if (g_temp_pid == 0) {
        g_temp_pid = abs(stock_getpid());
    } else {
        g_temp_pid++;
    }
    pid = g_temp_pid;
    for (i = 0; i < TEMP_ID_DIGITS; i++) {
        g_temp_name_buf[dir_len++] = (char)('0' + (pid % 10));
        pid /= 10;
    }
    g_temp_name_buf[dir_len] = '\0';
#else
#if SHC_RELEASE >= 5031
    dir = get_env_directory(g_str_shc_tmp, &env_ok);
    if (dir == 0) {
        report_message_by_code(0, 0, SHCGEN_MSG_BAD_ENVIRONMENT, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
#else
    // R26 and R28 use the current directory when the variable is unset. They
    // fail only for a value longer than SHCGEN_ENV_LIMIT.
    dir = get_env_directory(g_env_tmp_name, &env_ok);
    if (dir == 0) {
        if (env_ok == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_BAD_ENVIRONMENT, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
        } else {
            dir = g_empty_str;
        }
    }
#endif
    if (g_temp_pid == 0) {
        pid = abs(stock_getpid());
        g_temp_pid = pid;
        while (pid != 0) {
            g_temp_pid_digits++;
            pid /= 10;
        }
    }
    dir_len = (int)strlen(dir);
    if (dir_len != 0) {
        dir_len--;
    }
#if SHC_RELEASE >= 5032
    // Once a request is installed, R32, R01 and R03 put its temp_id after the
    // process ID.
    if (g_installed_cmn_info == 0) {
        g_temp_name_buf = (char *)stock_malloc(g_temp_pid_digits + dir_len +
                                               TEMP_SUFFIX_ROOM);
        if (g_temp_name_buf == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_tmp_name, dir, g_temp_pid,
                          g_temp_seq++);
        }
    } else {
        dir_len +=
            g_temp_pid_digits + (int)strlen(g_installed_cmn_info->temp_id);
        g_temp_name_buf = (char *)stock_malloc(dir_len + TEMP_SUFFIX_ROOM);
        if (g_temp_name_buf == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_tmp_name_suffix, dir,
                          g_temp_pid, g_installed_cmn_info->temp_id,
                          g_temp_seq++);
        }
    }
#else
    // Only the length of tmpnam's name is used, to size the buffer.
    if ((tmp_name = stock_tmpnam(0)) == 0) {
        goto oom;
    }
    dir_len += (int)strlen(tmp_name);
    tmp_name = (char *)stock_malloc(g_temp_pid_digits + dir_len + 1);
    g_temp_name_buf = tmp_name;
    if (tmp_name == 0) {
    oom:
        report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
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
    char *val;
    char *ret;
    int i;

    ret = 0;
    *out_ok = 1;
    val = stock_getenv(env_name);
    if (val != 0) {
        if (val[0] == '\0') {
            // VC4.1 builds the originals only with val[0] copied. With a NUL
            // stored, 56 of R26's 182 bytes differ.
            g_env_dir_buf[0] = val[0];
            ret = g_env_dir_buf;
        } else {
            for (i = 0; val[i] != '\0' && i < SHCGEN_ENV_LIMIT; i++) {
                g_env_dir_buf[i] = val[i];
            }
            if (i == SHCGEN_ENV_LIMIT) {
                if (val[SHCGEN_ENV_LIMIT] == '\0') {
                    if (g_env_dir_buf[SHCGEN_ENV_LIMIT - 1] == '\\') {
                        g_env_dir_buf[SHCGEN_ENV_LIMIT] = '\0';
                        ret = g_env_dir_buf;
                    }
                } else {
                    *out_ok = 0;
                }
            } else {
                if (g_env_dir_buf[i - 1] == '\\') {
                    g_env_dir_buf[i] = '\0';
                } else {
                    g_env_dir_buf[i] = '\\';
                    g_env_dir_buf[i + 1] = '\0';
                }
                ret = g_env_dir_buf;
            }
        }
    }
    return ret;
}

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

void SHC_CDECL close_and_delete_temp_files(void)
{
    int i;

    // The loop's first test repeats this one, as in the originals. Without
    // this one, VC4.1's function has 157 bytes, not 158. In VC6's, 136 of its
    // 153 differ.
    if (g_temp_file_count > 0) {
        for (i = 0; i < g_temp_file_count; i++) {
            if (stock_fclose(g_temp_files[i].fp) != 0) {
                report_message_by_code(0, 0, SHCGEN_MSG_CLOSE_FAILED, 0);
                stock_exit(SHCGEN_EXIT_FATAL);
            }
            if (stock_unlink(g_temp_files[i].path) != 0) {
                report_message_by_code(0, 0, SHCGEN_MSG_DELETE_FAILED, 0);
                stock_exit(SHCGEN_EXIT_FATAL);
            }
            if (g_temp_files[i].path != 0) {
                stock_free(g_temp_files[i].path);
            }
            g_temp_files[i].fp = 0;
        }
        g_temp_file_count = 0;
    }
}
