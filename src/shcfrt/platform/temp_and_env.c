// Raw request byte transfers, physical text-line reading, temporary file
// creation, and SHC_TMP / SHCPP_TMP environment directory lookup.
#include "shcfrt_io.h"
#include "shcfrt_request.h"

#define DOS_EOF 0x1a
#define TEMP_EXT_ROOM 5
#define TEMP_SUFFIX_ROOM 10
// R10's name is TEMP_PID_DIGITS digits of the ID, in TEMP_NAME_ROOM bytes
// after the directory.
#define TEMP_PID_DIGITS 8
#define TEMP_NAME_ROOM 16

int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf, unsigned int size)
{
    int bytes_read;

    if (buf == 0 || fp == 0) {
        return -1;
    }
    if ((int)size > 0) {
        bytes_read = stock_fread(buf, 1, (int)size, fp);
        if (bytes_read != 0) {
            return bytes_read;
        }
        if ((fp->flag & SHC_IOEOF) != 0) {
            return (fp->flag & SHC_IOERR) ? -1 : 0;
        }
        // VC4.1 builds its originals only with this return of its own:
        // falling through to the last one, it has 79 bytes for 86. VC6
        // builds its originals from either.
        return -1;
    }
    return -1;
}

int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf, int size)
{
    if (buf == 0 || fp == 0) {
        return -1;
    }
    if (size > 0) {
        // VC4.1 builds its originals only with the failure stored in size,
        // MOV ESI,-1 before the one return. From a return in each branch it
        // has 60 bytes for the original's 65. VC6 builds the originals of R04
        // and later only from the two returns. From the store it puts
        // OR ESI,-1 before one return and has 54 bytes for 51.
#if SHC_VC4
        if (stock_fwrite(buf, size, 1, fp) == 0) {
            size = -1;
        }
        return size;
#else
        if (stock_fwrite(buf, size, 1, fp) != 0) {
            return size;
        }
#endif
    }
    return -1;
}

int SHC_CDECL read_text_line(char *buf, int max_len, shc_file *fp)
{
    int len;
    // The originals of R04 and later keep the addresses of the line's last
    // two bytes in ECX and EDX and store through them. VC6 does so only with
    // the pointer last. From the indexes it indexes each store again, and
    // 127 of 198 bytes differ. VC4.1 builds R03's original only from the
    // indexes: with last it has 233 bytes for 232.
#if SHC_VC6
    char *last;
#endif

    if (buf == 0 || fp == 0) {
        return SHCFRT_LINE_ERROR;
    }
    if (max_len > 0) {
        if (stock_fgets(buf, max_len, fp) != 0) {
            for (len = 0; buf[len] != '\0'; len++) {
            }
#if !defined(_MSC_VER)
            // A leading NUL byte leaves the original reading buf[-1].
            if (len == 0) {
                return 0;
            }
#endif
#if SHC_VC6
            last = &buf[len - 1];
            if (*last == '\n') {
#else
            if (buf[len - 1] == '\n') {
#endif
#if SHC_RELEASE >= 5103
                if (len >= 2 && buf[len - 2] == '\r') {
                    buf[len - 2] = '\n';
                    buf[len - 1] = '\0';
                    len--;
                }
#endif
                return len;
            }
            if ((fp->flag & SHC_IOEOF) == 0) {
                return SHCFRT_LINE_TOO_LONG;
            }
            if (len > 0) {
#if SHC_RELEASE >= 5103
                // From R03 on, source files open in binary mode; a trailing
                // Ctrl-Z terminates a partial final line or stands for EOF.
#if SHC_VC6
                if (*last == DOS_EOF) {
                    if (len == 1) {
                        buf[0] = '\0';
                        return 0;
                    }
                    *last = '\n';
                    return len;
                }
#else
                if (buf[len - 1] == DOS_EOF) {
                    if (len == 1) {
                        buf[len - 1] = '\0';
                        len--;
                    } else {
                        buf[len - 1] = '\n';
                    }
                    return len;
                }
#endif
#endif
                if (len < max_len) {
                    buf[len] = '\n';
                    len++;
                    buf[len] = '\0';
                    return len;
                }
                return SHCFRT_LINE_TOO_LONG;
            }
            return 0;
        }
        return (fp->flag & SHC_IOEOF) ? 0 : SHCFRT_LINE_ERROR;
    }
    return SHCFRT_LINE_ERROR;
}

shc_file *SHC_CDECL open_temp_file(void)
{
    char *base;
    shc_file *fp;

    if (g_temp_file_count >= SHCFRT_TEMP_LIMIT) {
        return 0;
    }
    base = make_temp_name(0);
    g_cur_temp_path = (char *)stock_malloc((int)strlen(base) + TEMP_EXT_ROOM);
    if (g_cur_temp_path == 0) {
        report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
    strcpy(g_cur_temp_path, base);
    stock_free(base);
    strcat(g_cur_temp_path, g_ext_tmp);
    fp = stock_fopen(g_cur_temp_path, g_str_mode_wbp);
    if (fp == 0) {
        report_cmn_message(0, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
    g_temp_files[g_temp_file_count].path = g_cur_temp_path;
#if SHC_VC4 && SHC_RELEASE == 5010
    // VC4.1 in R10 stores fp before clearing g_cur_temp_path.
    g_temp_files[g_temp_file_count].fp = fp;
    g_cur_temp_path = 0;
#else
    g_cur_temp_path = 0;
    g_temp_files[g_temp_file_count].fp = fp;
#endif
    g_temp_file_count++;
    return fp;
}

#if SHC_RELEASE >= 5104
#define SHC_V51_TEMP_DECL char *SHC_CDECL make_temp_name(const char *unused)
#define SHC_V51_TEMP_REPORT(code) report_cmn_message(0, 0, code, 0)
#define SHC_V51_TEMP_DIR(ok) get_env_dir(g_str_shc_tmp, ok)
#define SHC_V51_TEMP_INFO g_installed_cmn_info
#define SHC_V51_TEMP_PHASE g_installed_cmn_info->phase_mode
#include "shc_v51_temp_path.h"
#else
char *SHC_CDECL make_temp_name(const char *unused)
{
    int env_ok;
    char *dir;
    int pid;
    int dir_len;
#if SHC_RELEASE == 5010
    int i;
#elif SHC_RELEASE < 5032
    char *tmp_name;
#endif

    (void)unused;
#if SHC_RELEASE >= 5031
    dir = get_env_dir(g_str_shc_tmp, &env_ok);
#else
    dir = get_env_dir(g_env_tmp_name, &env_ok);
#endif
    if (dir == 0) {
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
        report_cmn_message(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
#else
        if (env_ok == 0) {
            report_cmn_message(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        } else {
            dir = g_empty_str;
        }
#endif
    }
#if SHC_RELEASE == 5010
    dir_len = (int)strlen(dir);
    g_temp_name_buf = (char *)stock_malloc(dir_len + TEMP_NAME_ROOM);
    if (g_temp_name_buf == 0) {
        report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
    strcpy(g_temp_name_buf, dir);
    if (g_temp_pid == 0) {
        g_temp_pid = abs(stock_getpid());
    } else {
        g_temp_pid++;
    }
    pid = g_temp_pid;
    for (i = 0; i < TEMP_PID_DIGITS; i++) {
        g_temp_name_buf[dir_len++] = (char)('0' + pid % 10);
        pid /= 10;
    }
    g_temp_name_buf[dir_len] = '\0';
#else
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
    if (g_installed_cmn_info == 0) {
        g_temp_name_buf = (char *)stock_malloc(g_temp_pid_digits + dir_len +
                                               TEMP_SUFFIX_ROOM);
        if (g_temp_name_buf == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_tmp_name, dir, g_temp_pid,
                          g_temp_seq++);
        }
    } else {
        g_temp_name_buf = (char *)stock_malloc(
            g_temp_pid_digits + (int)strlen(g_installed_cmn_info->temp_id) +
            dir_len + TEMP_SUFFIX_ROOM);
        if (g_temp_name_buf == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_tmp_id, dir, g_temp_pid,
                          g_installed_cmn_info->temp_id, g_temp_seq++);
        }
    }
#else
    tmp_name = stock_tmpnam(0);
    if (tmp_name != 0) {
        dir_len += (int)strlen(tmp_name);
        tmp_name = (char *)stock_malloc(g_temp_pid_digits + dir_len + 1);
        g_temp_name_buf = tmp_name;
    }
    if (tmp_name == 0) {
        report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
    stock_sprintf(g_temp_name_buf, g_fmt_tmp_name, dir, g_temp_pid,
                  g_temp_seq++);
#endif
#endif
    return g_temp_name_buf;
}
#endif

char *SHC_CDECL get_env_dir(const char *env_name, int *out_ok)
{
    char *val;
    char *ret;
    int i;

    ret = 0;
    *out_ok = 1;
    val = stock_getenv(env_name);
    if (val != 0) {
        if (val[0] == '\0') {
            g_env_dir_buf[0] = val[0];
            ret = g_env_dir_buf;
        } else {
            for (i = 0; val[i] != '\0' && i < SHCFRT_TMP_DIR_LIMIT; i++) {
                g_env_dir_buf[i] = val[i];
            }
            if (i == SHCFRT_TMP_DIR_LIMIT) {
                if (val[SHCFRT_TMP_DIR_LIMIT] == '\0') {
                    if (g_env_dir_buf[SHCFRT_TMP_DIR_LIMIT - 1] == '\\') {
                        g_env_dir_buf[SHCFRT_TMP_DIR_LIMIT] = '\0';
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

#if SHC_RELEASE >= 5026 && (SHC_RELEASE < 5031 || !defined(_MSC_VER))
void SHC_CDECL select_compiler_env_names(int is_cpp)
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
