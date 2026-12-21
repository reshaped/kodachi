// Name, open, close and delete the temporary files.
#include "shctil_request.h"

shc_file *SHC_CDECL open_temp_file(void)
{
    shc_file *fp;
    char *tmp_name;

    if (g_temp_file_count >= SHC_TEMP_FILE_SLOTS) {
        return 0;
    }
    tmp_name = make_temp_name(0);
    g_temp_path_scratch =
        (char *)stock_malloc((int)(strlen(tmp_name) + SHCTIL_TEMP_EXT_SIZE));
    if (g_temp_path_scratch == 0) {
        report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
    strcpy(g_temp_path_scratch, tmp_name);
    stock_free(tmp_name);
    strcat(g_temp_path_scratch, g_str_dot_tmp);
    fp = stock_fopen(g_temp_path_scratch, g_str_mode_wb_plus);
    if (fp == 0) {
        report_fatal_message(0, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
    g_temp_files[g_temp_file_count].path = g_temp_path_scratch;
    g_temp_path_scratch = 0;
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
                report_fatal_message(0, 0, SHC_MSG_CLOSE_FAILED, 0);
                stock_exit(SHCTIL_EXIT_FATAL);
            }
            if (stock_remove(g_temp_files[i].path) != 0) {
                report_fatal_message(0, 0, SHC_MSG_DELETE_FAILED, 0);
                stock_exit(SHCTIL_EXIT_FATAL);
            }
            if (g_temp_files[i].path != 0) {
                stock_free(g_temp_files[i].path);
            }
            g_temp_files[i].fp = 0;
        }
        g_temp_file_count = 0;
    }
}

// The digits of the ID in one of R10's temporary names.
#define SHCTIL_R10_ID_DIGITS 8
#if SHC_RELEASE == 5010
// The bytes of a temporary name's buffer past the directory, seven more than
// the ID's digits and the NUL take.
#define SHCTIL_TEMP_ROOM 16
#elif SHC_RELEASE >= 5032
// Extra bytes for a temporary name, beyond the directory name, the ID and
// any temp_id: one for a nonempty directory's trailing backslash, one for
// the dot, up to seven for the count's digits and one for the NUL.
#define SHCTIL_TEMP_ROOM 10
#endif

#if SHC_RELEASE >= 5104
#define SHC_V51_TEMP_DECL char *SHC_CDECL make_temp_name(int unused)
#define SHC_V51_TEMP_REPORT(code) report_fatal_message(0, 0, code, 0)
#define SHC_V51_TEMP_DIR(ok) get_env_dir(g_env_tmp_name, ok)
#define SHC_V51_TEMP_INFO g_cmn_info
#define SHC_V51_TEMP_PHASE g_cmn_info->phase_mode
#include "shc_v51_temp_path.h"
#else
char *SHC_CDECL make_temp_name(int unused)
{
    int env_ok;
    char *dir;
    int pid;
    int len;
#if SHC_RELEASE == 5010
    int i;
#elif SHC_RELEASE < 5032
    char *p;
#endif

    (void)unused;
    dir = get_env_dir(g_env_tmp_name, &env_ok);
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
    if (dir == 0) {
        report_fatal_message(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
#endif
#if SHC_RELEASE == 5010
    // The first name takes the process ID, and each later name the next
    // number. Its digits go in least significant first.
    len = (int)strlen(dir);
    g_temp_name_buf = (char *)stock_malloc(len + SHCTIL_TEMP_ROOM);
    if (g_temp_name_buf == 0) {
        report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
    strcpy(g_temp_name_buf, dir);
    if (g_temp_pid == 0) {
        g_temp_pid = abs(stock_getpid());
    } else {
        g_temp_pid++;
    }
    pid = g_temp_pid;
    for (i = 0; i < SHCTIL_R10_ID_DIGITS; i++) {
        g_temp_name_buf[len++] = (char)(pid % 10 + '0');
        pid /= 10;
    }
    g_temp_name_buf[len] = '\0';
#else
#if SHC_RELEASE < 5031
    if (dir == 0) {
        if (env_ok == 0) {
            report_fatal_message(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        } else {
            // g_str_none is "", which names the current directory.
            dir = g_str_none;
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
    // len leaves out the backslash that ends a nonempty directory.
    len = (int)strlen(dir);
    if (len != 0) {
        len--;
    }
#if SHC_RELEASE >= 5032
    // Until the request is read, no temp_id follows the process ID.
    if (g_cmn_info == 0) {
        g_temp_name_buf =
            (char *)stock_malloc(g_temp_pid_digits + len + SHCTIL_TEMP_ROOM);
        if (g_temp_name_buf == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_temp_name, dir, g_temp_pid,
                          g_temp_seq++);
        }
    } else {
        g_temp_name_buf =
            (char *)stock_malloc((int)strlen(g_cmn_info->temp_id) +
                                 g_temp_pid_digits + len + SHCTIL_TEMP_ROOM);
        if (g_temp_name_buf == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_temp_stem, dir, g_temp_pid,
                          g_cmn_info->temp_id, g_temp_seq++);
        }
    }
#else
    // R26 to R31 use tmpnam only for the length of the name it returns.
    // Beyond len and the ID, the buffer reserves that length plus one byte.
    // Those bytes hold the backslash, the dot, the count and the NUL.
    //
    // VC4.1 builds the original only with p taking the buffer too. With
    // g_temp_name_buf tested in its place, VC4.1 copies tmpnam's return value
    // to EDI before testing it for null. The original copies it after.
    if ((p = stock_tmpnam(0)) == 0) {
        report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    } else {
        len += (int)strlen(p);
        p = (char *)stock_malloc(g_temp_pid_digits + len + 1);
        g_temp_name_buf = p;
        if (p == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
    }
    stock_sprintf(g_temp_name_buf, g_fmt_temp_name, dir, g_temp_pid,
                  g_temp_seq++);
#endif
#endif
    return g_temp_name_buf;
}
#endif
