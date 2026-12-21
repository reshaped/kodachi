// Name and open temporary files and read directories from the
// environment. Read and write the CRT's streams with checked results.
#include "shc_io.h"

// The character that ends a DOS text file.
#define CTRL_Z 0x1a
// The size of g_ext_tmp, ".tmp", with its NUL.
#define TEMP_EXT_SIZE 5
// The bytes R32 to R03 allocate for a temporary name beyond its process ID,
// its temp_id if it has one, and its directory without the backslash.
#define TEMP_NAME_EXTRA 10
// How many of the process ID's low digits end R10's temporary name.
#define R10_PID_DIGITS 8
// The bytes R10 allocates for a temporary name beyond its directory. Its
// R10_PID_DIGITS digits and its NUL take 9 of them.
#define R10_TEMP_NAME_EXTRA 16

shc_file *SHC_CDECL open_temp_file(void)
{
    char *base;
    shc_file *fp;

    if (g_temp_file_count >= SHC_TEMP_FILE_SLOTS) {
        return 0;
    }
    base = make_temp_name(0);
    g_cur_temp_path = (char *)stock_malloc((int)strlen(base) + TEMP_EXT_SIZE);
    if (g_cur_temp_path == 0) {
        report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(STAGE_EXIT_FATAL);
    }
    strcpy(g_cur_temp_path, base);
    stock_free(base);
    strcat(g_cur_temp_path, g_ext_tmp);
    fp = stock_fopen(g_cur_temp_path, g_mode_wbp);
    if (fp == 0) {
        report_cmn_message(0, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(STAGE_EXIT_FATAL);
    }
    g_temp_files[g_temp_file_count].path = g_cur_temp_path;
    g_cur_temp_path = 0;
    g_temp_files[g_temp_file_count].fp = fp;
    g_temp_file_count++;
    return fp;
}

#if SHC_RELEASE >= 5104
// R04 names the file as R03 does. R08, R11 and R13 name it by the
// directory and a 16-bit sequence in four hex digits, with no process ID. Once
// g_cmn_info holds a request, those releases put its phase_mode's low byte in
// hex before the sequence. A byte below 0x80 takes two digits. A larger byte is
// sign-extended to 32 bits, so it takes eight.
#define SHC_V51_TEMP_DECL char *SHC_CDECL make_temp_name(const char *unused)
#define SHC_V51_TEMP_REPORT(code) report_cmn_message(0, 0, code, 0)
#define SHC_V51_TEMP_DIR(ok) get_env_dir(g_env_tmp_name, ok)
#define SHC_V51_TEMP_INFO g_cmn_info
#define SHC_V51_TEMP_PHASE g_cmn_info->phase_mode
#include "shc_v51_temp_path.h"
#elif SHC_RELEASE == 5010
char *SHC_CDECL make_temp_name(const char *unused)
{
    int env_ok;
    char *dir;
    int pid;
    int dir_len;
    int i;

    (void)unused;
    dir = get_env_dir(g_env_tmp_name, &env_ok);
    if (dir == 0) {
        report_cmn_message(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
        stock_exit(STAGE_EXIT_FATAL);
    }
    dir_len = (int)strlen(dir);
    g_temp_name_buf = (char *)stock_malloc(dir_len + R10_TEMP_NAME_EXTRA);
    if (g_temp_name_buf == 0) {
        report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(STAGE_EXIT_FATAL);
    }
    strcpy(g_temp_name_buf, dir);
    // R10's name ends in the process ID's low digits, least significant
    // first. Each later call takes the next ID.
    if (g_temp_pid == 0) {
        g_temp_pid = abs(stock_getpid());
    } else {
        g_temp_pid++;
    }
    pid = g_temp_pid;
    for (i = 0; i < R10_PID_DIGITS; i++) {
        g_temp_name_buf[dir_len++] = (char)('0' + pid % 10);
        pid /= 10;
    }
    g_temp_name_buf[dir_len] = 0;
    return g_temp_name_buf;
}
#else
char *SHC_CDECL make_temp_name(const char *unused)
{
    int env_ok;
    char *dir;
    int pid;
    int dir_len;
#if SHC_RELEASE < 5032
    char *tmp_name;
#endif

    (void)unused;
    dir = get_env_dir(g_env_tmp_name, &env_ok);
    if (dir == 0) {
#if SHC_RELEASE >= 5031
        report_cmn_message(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
        stock_exit(STAGE_EXIT_FATAL);
#else
        if (env_ok == 0) {
            report_cmn_message(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
            stock_exit(STAGE_EXIT_FATAL);
        } else {
            dir = g_empty_str;
        }
#endif
    }
    if (g_temp_pid == 0) {
        pid = abs(stock_getpid());
        g_temp_pid = pid;
        while (pid != 0) {
            g_temp_pid_digits++;
            pid /= 10;
        }
    }
    // A nonempty directory ends in a backslash, which R32 to R03 count among
    // the TEMP_NAME_EXTRA bytes below.
    dir_len = (int)strlen(dir);
    if (dir_len != 0) {
        dir_len--;
    }
    // R26 to R03 end the name in the process ID, a dot and a sequence
    // number. Once g_cmn_info holds a request, R32, R01 and R03 put its
    // temp_id before the dot.
#if SHC_RELEASE >= 5032
    if (g_cmn_info == 0) {
        g_temp_name_buf =
            (char *)stock_malloc(g_temp_pid_digits + dir_len + TEMP_NAME_EXTRA);
        if (g_temp_name_buf == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_tmp_name, dir, g_temp_pid,
                          g_temp_seq++);
        }
    } else {
        dir_len += g_temp_pid_digits + (int)strlen(g_cmn_info->temp_id);
        g_temp_name_buf = (char *)stock_malloc(dir_len + TEMP_NAME_EXTRA);
        if (g_temp_name_buf == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_tmp_id, dir, g_temp_pid,
                          g_cmn_info->temp_id, g_temp_seq++);
        }
    }
#else
    // Only the length of tmpnam's name is used, to size the buffer. A null
    // name exits through the failed allocation's report below. Written out
    // here in place of the goto, the report and exit appear twice under
    // VC4.1, which builds R26 and R28. The function is then 314 bytes, not
    // the original's 285. tmp_name also holds the new buffer for the test.
    // With g_temp_name_buf assigned and tested in its place, as in R32's
    // arm, the function is 290 bytes.
    if ((tmp_name = stock_tmpnam(0)) == 0) {
        goto oom;
    }
    dir_len += (int)strlen(tmp_name);
    tmp_name = (char *)stock_malloc(g_temp_pid_digits + dir_len + 1);
    g_temp_name_buf = tmp_name;
    if (tmp_name == 0) {
    oom:
        report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(STAGE_EXIT_FATAL);
    }
    stock_sprintf(g_temp_name_buf, g_fmt_tmp_name, dir, g_temp_pid,
                  g_temp_seq++);
#endif
    return g_temp_name_buf;
}
#endif

char *SHC_CDECL make_temp_path_with_ext(const char *ext)
{
#if !defined(_MSC_VER)
    char *base;
#endif

    memset(g_tmp_path_buf, 0, SHC_DRIVER_TEMP_SIZE);
#if !defined(_MSC_VER)
    // make_temp_name returns a malloc'd name, which the original leaks.
    base = make_temp_name(0);
    strcat(g_tmp_path_buf, base);
    stock_free(base);
#else
    strcat(g_tmp_path_buf, make_temp_name(0));
#endif
    strcat(g_tmp_path_buf, ext);
    return g_tmp_path_buf;
}

#if SHC_RELEASE > 5010 && SHC_RELEASE < 5031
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
            // VC4.1 builds R10 to R03 only with the NUL read from val[0]. It
            // then stores CL, which the test has loaded. With '\0' it stores
            // BL and keeps ret in EBX, where the originals have EDI. VC6
            // builds either.
            g_env_dir_buf[0] = val[0];
            ret = g_env_dir_buf;
        } else {
            for (i = 0; val[i] != '\0' && i < SHC_ENV_DIR_LIMIT; i++) {
                g_env_dir_buf[i] = val[i];
            }
            if (i == SHC_ENV_DIR_LIMIT) {
                if (val[SHC_ENV_DIR_LIMIT] == '\0') {
                    if (g_env_dir_buf[SHC_ENV_DIR_LIMIT - 1] == '\\') {
                        g_env_dir_buf[SHC_ENV_DIR_LIMIT] = '\0';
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

int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf, int size)
{
    if (buf == 0 || fp == 0) {
        return -1;
    }
    if (size > 0) {
        return stock_fwrite(buf, size, 1, fp) != 0 ? size : -1;
    }
    return -1;
}

int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf, unsigned int size)
{
    int ret;

    if (buf == 0 || fp == 0) {
        return -1;
    }
    if ((int)size > 0) {
        ret = stock_fread(buf, 1, (int)size, fp);
#if SHC_RELEASE >= 5031 && !defined(_MSC_VER)
        if (ret > 0 && ret != (int)size) {
            return -1;
        }
#endif
        if (ret != 0) {
            return ret;
        }
        if ((fp->flag & SHC_IOEOF) != 0) {
            return (fp->flag & SHC_IOERR) ? -1 : 0;
        }
        // VC4.1 builds R10 to R03 only with a return of its own here. With
        // the final return shared, the function is 7 bytes short. VC6 builds
        // either.
        return -1;
    }
    return -1;
}

int SHC_CDECL read_text_line(char *buf, int max_len, shc_file *fp)
{
    int len;
    char *last;

    if (buf == 0 || fp == 0) {
        return -1;
    }
    if (max_len > 0) {
        if (stock_fgets(buf, max_len, fp) != 0) {
            for (len = 0; buf[len] != '\0'; len++) {
            }
#if !defined(_MSC_VER)
            // The original goes on to read buf[-1].
            if (len == 0) {
                return 0;
            }
#endif
            // VC6 builds R04 to R13 only with last, which it keeps in ECX.
            // The store of '\0' where len is 1 is the exception. The
            // originals make it through ESI, which holds buf, and VC6 does so
            // only for buf[len - 1]. VC4.1 builds R10 to R03 with or without
            // last.
            last = &buf[len - 1];
            if (*last == '\n') {
                // R01 has R26's function, without this.
                if (SHC_RELEASE >= 5103 && len >= 2 && buf[len - 2] == '\r') {
                    buf[len - 2] = '\n';
                    *last = '\0';
                    len--;
                }
                return len;
            }
            if ((fp->flag & SHC_IOEOF) == 0) {
                return -2;
            }
            if (len > 0) {
                if (SHC_RELEASE >= 5103 && *last == CTRL_Z) {
                    if (len == 1) {
                        buf[len - 1] = '\0';
                        len--;
                    } else {
                        *last = '\n';
                    }
                    return len;
                }
                if (len < max_len) {
                    buf[len] = '\n';
                    len++;
                    buf[len] = '\0';
                    return len;
                }
                return -2;
            }
            return 0;
        }
        return (fp->flag & SHC_IOEOF) ? 0 : -1;
    }
    return -1;
}
