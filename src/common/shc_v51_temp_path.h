// The function that names a temporary file in R04 and later. A program
// defines it by including this header once, after defining its hooks.
// SHC_V51_TEMP_DECL declares the function, with its parameter named unused.
// SHC_V51_TEMP_INFO is the request, or null. SHC_V51_TEMP_DIR(ok) looks up
// the directory. SHC_V51_TEMP_REPORT(code) reports a failure. R08 and later
// read the request's phase through SHC_V51_TEMP_PHASE. R04 reads
// SHC_V51_TEMP_ID instead, which is the request's temp_id unless the program
// defines it. The name is a new allocation. The caller adds the extension. The
// sequence counts the names this process has made, not its open streams.
#ifndef SHC_V51_TEMP_PATH_H
#define SHC_V51_TEMP_PATH_H

#include "shc_release.h"

// SHC_MSG_MEMORY_OVERFLOW, SHC_MSG_OPEN_FAILED and SHC_MSG_BAD_ENV_VAR, and
// the exit code of SHC_STAGE_STATUS_FATAL. Not every includer sees
// shc_cmn_wire.h, which names them.
#define SHC_V51_TEMP_NO_MEMORY 3021
#define SHC_V51_TEMP_OPEN_FAILED 3300
#define SHC_V51_TEMP_BAD_DIRECTORY 3321
#define SHC_V51_TEMP_EXIT_FATAL 9

#if SHC_RELEASE == 5104
// SHCPRM puts the stem of its output list filename in every request, as
// temp_id. A name made once the request is read has it after the process
// ID. The first name has sequence 0.
#ifndef SHC_V51_TEMP_ID
#define SHC_V51_TEMP_ID SHC_V51_TEMP_INFO->temp_id
#endif
#ifdef _MSC_VER
extern unsigned long __stdcall GetCurrentProcessId(void);
#endif

SHC_V51_TEMP_DECL
{
    int env_ok;
    char *directory;
    int remaining_pid;
    int directory_len;

    (void)unused;
    directory = SHC_V51_TEMP_DIR(&env_ok);
    if (directory == 0) {
        SHC_V51_TEMP_REPORT(SHC_V51_TEMP_BAD_DIRECTORY);
        stock_exit(SHC_V51_TEMP_EXIT_FATAL);
    }
    if (g_temp_pid == 0) {
#ifdef _MSC_VER
        g_temp_pid = abs((int)GetCurrentProcessId());
#else
        g_temp_pid = abs(stock_getpid());
#endif
        remaining_pid = g_temp_pid;
        if (g_temp_pid != 0) {
            do {
                ++g_temp_pid_digits;
                remaining_pid /= 10;
            } while (remaining_pid != 0);
        }
    }
    // A nonempty directory already ends in a backslash. Include it
    // in the ten extra bytes when sizing the buffer.
    directory_len = (int)strlen(directory);
    if (directory_len != 0) {
        --directory_len;
    }
    if (SHC_V51_TEMP_INFO == 0) {
        g_temp_name_buf =
            (char *)stock_malloc(g_temp_pid_digits + directory_len + 10);
        if (g_temp_name_buf == 0) {
            SHC_V51_TEMP_REPORT(SHC_V51_TEMP_NO_MEMORY);
            stock_exit(SHC_V51_TEMP_EXIT_FATAL);
        }
        stock_sprintf(g_temp_name_buf, "%s%d.%d", directory, g_temp_pid,
                      g_temp_seq++);
    } else {
        g_temp_name_buf = (char *)stock_malloc(
            directory_len + (g_temp_pid_digits + (int)strlen(SHC_V51_TEMP_ID)) +
            10);
        if (g_temp_name_buf == 0) {
            SHC_V51_TEMP_REPORT(SHC_V51_TEMP_NO_MEMORY);
            stock_exit(SHC_V51_TEMP_EXIT_FATAL);
        }
        stock_sprintf(g_temp_name_buf, "%s%d%s.%d", directory, g_temp_pid,
                      SHC_V51_TEMP_ID, g_temp_seq++);
    }
    return g_temp_name_buf;
}
#else
// R08 to R13, as shcptmp.c 1.4 has it. The request's reader can save a
// trailer before it installs the request. Installing the phase leaves the
// sequence alone, so SHCGEN can use 0001 for the trailer and 020002 for its
// next name.
SHC_V51_TEMP_DECL
{
    static unsigned short sequence;
    int env_ok;
    int path_len;
    char *directory;
    char *path;
    char suffix[24];

    (void)unused;
    // ffff is usable. Reject the next name before lookup or wrap.
    if (sequence == 0xffff) {
        SHC_V51_TEMP_REPORT(SHC_V51_TEMP_OPEN_FAILED);
        stock_exit(SHC_V51_TEMP_EXIT_FATAL);
    }
    ++sequence;
    directory = SHC_V51_TEMP_DIR(&env_ok);
    if (directory == 0) {
        SHC_V51_TEMP_REPORT(SHC_V51_TEMP_BAD_DIRECTORY);
        stock_exit(SHC_V51_TEMP_EXIT_FATAL);
    }
    if (SHC_V51_TEMP_INFO == 0) {
        stock_sprintf(suffix, "%04x", (unsigned)sequence);
    } else {
        // phase_mode is an int. Its low byte is sign-extended, so a byte of
        // 0x80 or more takes eight hex digits. Phase 0 prints 00.
        stock_sprintf(suffix, "%02x%04x",
                      (unsigned)(signed char)SHC_V51_TEMP_PHASE,
                      (unsigned)sequence);
    }
    path_len = (int)strlen(directory) + (int)strlen(suffix);
    path = (char *)stock_malloc(path_len + 1);
    if (path == 0) {
        SHC_V51_TEMP_REPORT(SHC_V51_TEMP_NO_MEMORY);
        stock_exit(SHC_V51_TEMP_EXIT_FATAL);
    }
    stock_sprintf(path, "%s%s", directory, suffix);
    return path;
}
#endif

#undef SHC_V51_TEMP_NO_MEMORY
#undef SHC_V51_TEMP_OPEN_FAILED
#undef SHC_V51_TEMP_BAD_DIRECTORY
#undef SHC_V51_TEMP_EXIT_FATAL
#undef SHC_V51_TEMP_ID
#undef SHC_V51_TEMP_DECL
#undef SHC_V51_TEMP_REPORT
#undef SHC_V51_TEMP_DIR
#undef SHC_V51_TEMP_INFO
#undef SHC_V51_TEMP_PHASE

#endif // SHC_V51_TEMP_PATH_H
