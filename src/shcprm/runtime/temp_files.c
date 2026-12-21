// Name each temporary file, with or without an extension, and close and
// delete those still open.
#include "shcprm_driver.h"
#include "shcprm_io.h"

// The original's compilers expand abs in place, as they do shcprm_crt.h's
// string functions. Only make_temp_name calls it.
#if defined(_MSC_VER)
int SHC_CDECL abs(int);
#pragma intrinsic(abs)
#else
#include <stdlib.h>
#endif

void SHC_CDECL close_and_delete_temp_files(void)
{
    int i;

    if (g_temp_file_count > 0) {
        for (i = 0; i < g_temp_file_count; i++) {
            if (stock_fclose(g_temp_files[i].fp) != 0) {
                report_fatal_message(0, 0, SHC_MSG_CLOSE_FAILED, 0);
                stock_exit(SHCPRM_EXIT_FATAL);
            }
            if (stock_remove(g_temp_files[i].path) != 0) {
                report_fatal_message(0, 0, SHC_MSG_DELETE_FAILED, 0);
                stock_exit(SHCPRM_EXIT_FATAL);
            }
            if (g_temp_files[i].path != 0) {
                stock_free(g_temp_files[i].path);
            }
            g_temp_files[i].fp = 0;
        }
        g_temp_file_count = 0;
    }
}

// R04 and later build the name in shc_v51_temp_path.h through these hooks.
#if SHC_RELEASE >= 5104
#define SHC_V51_TEMP_DECL char *SHC_CDECL make_temp_name(int unused)
#define SHC_V51_TEMP_REPORT(code) report_fatal_message(0, 0, code, 0)
#define SHC_V51_TEMP_DIR(ok) get_env_dir("SHC_TMP", ok)
#define SHC_V51_TEMP_INFO g_prm.cmn_info
#define SHC_V51_TEMP_ID g_prm.cmn_info->temp_id
#define SHC_V51_TEMP_PHASE g_prm.cmn_info->phase_mode
#include "shc_v51_temp_path.h"
#else
#if SHC_RELEASE == 5010
// R10's name is the directory and SHCPRM_TEMP_DIGITS digits of the ID. Its
// buffer has SHCPRM_TEMP_ROOM bytes after the directory, seven more than the
// digits and the NUL take.
#define SHCPRM_TEMP_DIGITS 8
#define SHCPRM_TEMP_ROOM 16
#elif SHC_RELEASE >= 5032
// The buffer's bytes for the directory's last byte, the dot, the count and
// the NUL.
#define SHCPRM_TEMP_ROOM 10
#endif

char *SHC_CDECL make_temp_name(int unused)
{
    int ok;
    char *dir;
    int rest;
    int dir_len;
#if SHC_RELEASE == 5010
    int i;
#elif SHC_RELEASE < 5032
    char *name;
#endif

    (void)unused;
    // R26 and R28 read the variable select_compiler_env_names chose, and
    // the other releases SHC_TMP.
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
    dir = get_env_dir("SHC_TMP", &ok);
    if (dir == 0) {
        report_fatal_message(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
        stock_exit(SHCPRM_EXIT_FATAL);
    }
#else
    dir = get_env_dir(g_env_tmp_name, &ok);
    if (dir == 0) {
        if (ok == 0) {
            report_fatal_message(0, 0, SHC_MSG_BAD_ENV_VAR, 0);
            stock_exit(SHCPRM_EXIT_FATAL);
        } else {
            dir = g_str_empty;
        }
    }
#endif
#if SHC_RELEASE == 5010
    dir_len = (int)strlen(dir);
    g_temp_name_buf = (char *)stock_malloc(dir_len + SHCPRM_TEMP_ROOM);
    if (g_temp_name_buf == 0) {
        report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCPRM_EXIT_FATAL);
    }
    strcpy(g_temp_name_buf, dir);
    if (g_temp_pid == 0) {
        g_temp_pid = abs(stock_getpid());
    } else {
        g_temp_pid++;
    }
    // R10 writes the ID's digits least significant first.
    rest = g_temp_pid;
    for (i = 0; i < SHCPRM_TEMP_DIGITS; i++) {
        g_temp_name_buf[dir_len++] = (char)('0' + rest % 10);
        rest /= 10;
    }
    g_temp_name_buf[dir_len] = '\0';
#else
    if (g_temp_pid == 0) {
        g_temp_pid = abs(stock_getpid());
        for (rest = g_temp_pid; rest != 0; rest /= 10) {
            g_temp_pid_digits++;
        }
    }
    dir_len = (int)strlen(dir);
    if (dir_len != 0) {
        dir_len--;
    }
#if SHC_RELEASE >= 5032
    if (g_prm.cmn_info == 0) {
        g_temp_name_buf = (char *)stock_malloc(g_temp_pid_digits + dir_len +
                                               SHCPRM_TEMP_ROOM);
        if (g_temp_name_buf == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPRM_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_temp_name, dir, g_temp_pid,
                          g_temp_seq++);
        }
    } else {
        g_temp_name_buf = (char *)stock_malloc(
            (int)strlen(g_prm.cmn_info->temp_id) + g_temp_pid_digits + dir_len +
            SHCPRM_TEMP_ROOM);
        if (g_temp_name_buf == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPRM_EXIT_FATAL);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_temp_stem, dir, g_temp_pid,
                          g_prm.cmn_info->temp_id, g_temp_seq++);
        }
    }
#else
    // R26 through R31 size the buffer by a name from tmpnam, which they then
    // drop.
    name = stock_tmpnam(0);
    if (name == 0) {
        report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCPRM_EXIT_FATAL);
    } else {
        dir_len += (int)strlen(name);
        g_temp_name_buf = (char *)stock_malloc(g_temp_pid_digits + dir_len + 1);
        if (g_temp_name_buf == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPRM_EXIT_FATAL);
        }
    }
    stock_sprintf(g_temp_name_buf, g_fmt_temp_name, dir, g_temp_pid,
                  g_temp_seq++);
#endif
#endif
    return g_temp_name_buf;
}
#endif

char *SHC_CDECL make_temp_path_with_ext(const char *ext)
{
#if SHC_RELEASE >= 5104 && !defined(_MSC_VER)
    char *base;
#endif
    memset(g_temp_path_buf, 0, SHCPRM_TEMP_PATH_CLEARED);
    // The original leaves make_temp_name's name allocated. The native build
    // frees it, since g_temp_path_buf holds its own copy.
#if SHC_RELEASE >= 5104 && !defined(_MSC_VER)
    base = make_temp_name(0);
    strcat(g_temp_path_buf, base);
    stock_free(base);
#else
    strcat(g_temp_path_buf, make_temp_name(0));
#if !defined(_MSC_VER)
    stock_free(g_temp_name_buf);
    g_temp_name_buf = 0;
#endif
#endif
    strcat(g_temp_path_buf, ext);
    return g_temp_path_buf;
}
