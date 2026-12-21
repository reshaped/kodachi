// SHCMDL's C runtime: the stock_ functions, the two standard streams and main.
// Built by a Microsoft compiler, each stock_ function calls the Microsoft
// runtime, and an shc_file is its FILE. The native build calls the host's C
// library: a path's backslashes become slashes, and a stream stock_fopen opens
// is a shcmdl_host_file.
#if !defined(_MSC_VER)
#define _XOPEN_SOURCE 600
#endif

#include "shc_dos_env.h"
#include "shcmdl_driver.h"

#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#include <io.h>
#include <process.h>
#else
#include "shc_dos_input.h"
#include <unistd.h>
#endif

shc_file g_stdout_file;
shc_file g_stderr_file;

#if defined(_MSC_VER)

// Return stdout or stderr for g_stdout_file or g_stderr_file, and fp itself
// for any other.
static FILE *shcmdl_unwrap_fp(shc_file *fp)
{
    if (fp == &g_stdout_file) {
        return stdout;
    }
    if (fp == &g_stderr_file) {
        return stderr;
    }
    return (FILE *)fp;
}

#else

// A stream stock_fopen opened in the native build. pub stays zero but for its
// flag, which shcmdl_sync_fp_flags keeps, and real_fp is the host's stream.
typedef struct shcmdl_host_file {
    shc_file pub;
    FILE *real_fp;
} shcmdl_host_file;

// Return the host's stream for fp, or null for a null fp.
static FILE *shcmdl_unwrap_fp(shc_file *fp)
{
    if (fp == &g_stdout_file) {
        return stdout;
    }
    if (fp == &g_stderr_file) {
        return stderr;
    }
    if (fp == 0) {
        return 0;
    }
    return ((shcmdl_host_file *)fp)->real_fp;
}

// Set fp's flag to real_fp's end-of-file and error indicators, as SHC_IOEOF
// and SHC_IOERR, and clear its other bits. A null fp or real_fp changes
// nothing.
static void shcmdl_sync_fp_flags(shc_file *fp, FILE *real_fp)
{
    int flags;

    if (fp == 0 || real_fp == 0) {
        return;
    }
    flags = 0;
    if (feof(real_fp)) {
        flags |= SHC_IOEOF;
    }
    if (ferror(real_fp)) {
        flags |= SHC_IOERR;
    }
    fp->flag = flags;
}

// Return a new copy of path with each backslash made a slash, or null for a
// null path or a failed allocation. The caller frees it. The caller's own
// path, which messages name, stays as it was.
static char *shcmdl_host_path(const char *path)
{
    char *copy;
    char *p;

    if (path == 0) {
        return 0;
    }
    copy = (char *)malloc(strlen(path) + 1);
    if (copy == 0) {
        return 0;
    }
    strcpy(copy, path);
    for (p = copy; *p != '\0'; p++) {
        if (*p == '\\') {
            *p = '/';
        }
    }
    return copy;
}

#endif

shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
#if defined(_MSC_VER)
    return (shc_file *)fopen(path, mode);
#else
    char *name;
    FILE *real_fp;
    shcmdl_host_file *pf;

    name = shcmdl_host_path(path);
    if (name == 0) {
        return 0;
    }
    real_fp = shc_open_file(name, mode);
    free(name);
    if (real_fp == 0) {
        return 0;
    }
    pf = (shcmdl_host_file *)calloc(1, sizeof(shcmdl_host_file));
    if (pf == 0) {
        fclose(real_fp);
        return 0;
    }
    pf->real_fp = real_fp;
    return &pf->pub;
#endif
}

int SHC_CDECL stock_fclose(shc_file *fp)
{
#if defined(_MSC_VER)
    if (fp == 0) {
        return -1;
    }
    return fclose(shcmdl_unwrap_fp(fp));
#else
    int rc;

    if (fp == 0) {
        return -1;
    }
    if (fp == &g_stdout_file || fp == &g_stderr_file) {
        return fflush(shcmdl_unwrap_fp(fp));
    }
    rc = fclose(((shcmdl_host_file *)fp)->real_fp);
    free(fp);
    return rc;
#endif
}

int SHC_CDECL stock_fread(void *buf, int size, int count, shc_file *fp)
{
    FILE *real_fp;
    size_t n;

    real_fp = shcmdl_unwrap_fp(fp);
    if (real_fp == 0) {
        if (fp != 0) {
            fp->flag = SHC_IOERR;
        }
        return 0;
    }
    n = fread(buf, (size_t)size, (size_t)count, real_fp);
#if !defined(_MSC_VER)
    shcmdl_sync_fp_flags(fp, real_fp);
#endif
    return (int)n;
}

int SHC_CDECL stock_fwrite(const void *buf, int size, int count, shc_file *fp)
{
    FILE *real_fp;
    size_t n;

    real_fp = shcmdl_unwrap_fp(fp);
    if (real_fp == 0) {
        if (fp != 0) {
            fp->flag = SHC_IOERR;
        }
        return 0;
    }
    n = fwrite(buf, (size_t)size, (size_t)count, real_fp);
#if !defined(_MSC_VER)
    shcmdl_sync_fp_flags(fp, real_fp);
#endif
    return (int)n;
}

int SHC_CDECL stock_fputs(const char *s, shc_file *fp)
{
    FILE *real_fp;

    real_fp = shcmdl_unwrap_fp(fp);
    if (real_fp == 0) {
        return EOF;
    }
    return fputs(s, real_fp);
}

int SHC_CDECL stock_fputc(int ch, shc_file *fp)
{
    FILE *real_fp;

    real_fp = shcmdl_unwrap_fp(fp);
    if (real_fp == 0) {
        return EOF;
    }
    return fputc(ch, real_fp);
}

int SHC_CDECL stock_flsbuf(int ch, shc_file *fp)
{
    FILE *real_fp;

    if (fp != 0) {
        fp->cnt = 0;
    }
    real_fp = shcmdl_unwrap_fp(fp);
    if (real_fp == 0) {
        return EOF;
    }
    return fputc(ch, real_fp);
}

int SHC_CDECL stock_fflush(shc_file *fp)
{
    FILE *real_fp;

    if (fp == 0) {
        return fflush(0);
    }
    real_fp = shcmdl_unwrap_fp(fp);
    if (real_fp == 0) {
        return EOF;
    }
    return fflush(real_fp);
}

int SHC_CDECL stock_fseek(shc_file *fp, int offset, int origin)
{
    FILE *real_fp;
    int rc;

    real_fp = shcmdl_unwrap_fp(fp);
    if (real_fp == 0) {
        return -1;
    }
    rc = fseek(real_fp, (long)offset, origin);
#if !defined(_MSC_VER)
    shcmdl_sync_fp_flags(fp, real_fp);
#endif
    return rc;
}

long SHC_CDECL stock_ftell(shc_file *fp)
{
    FILE *real_fp;

    real_fp = shcmdl_unwrap_fp(fp);
    if (real_fp == 0) {
        return -1L;
    }
    return ftell(real_fp);
}

void SHC_CDECL stock_rewind(shc_file *fp)
{
    FILE *real_fp;

    real_fp = shcmdl_unwrap_fp(fp);
    if (real_fp == 0) {
        return;
    }
    rewind(real_fp);
#if !defined(_MSC_VER)
    shcmdl_sync_fp_flags(fp, real_fp);
#endif
}

int SHC_CDECL stock_printf(const char *fmt, ...)
{
    va_list ap;
    int rc;

    va_start(ap, fmt);
    rc = vprintf(fmt, ap);
    va_end(ap);
    return rc;
}

int SHC_CDECL stock_fprintf(shc_file *fp, const char *fmt, ...)
{
    FILE *real_fp;
    va_list ap;
    int rc;

    real_fp = shcmdl_unwrap_fp(fp);
    if (real_fp == 0) {
        return EOF;
    }
    va_start(ap, fmt);
    rc = vfprintf(real_fp, fmt, ap);
    va_end(ap);
    return rc;
}

int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...)
{
    va_list ap;
    int rc;

    va_start(ap, fmt);
    rc = vsprintf(dst, fmt, ap);
    va_end(ap);
    return rc;
}

void *SHC_CDECL stock_malloc(unsigned int size)
{
    return malloc((size_t)size);
}

void *SHC_CDECL stock_calloc(unsigned int count, unsigned int size)
{
    return calloc((size_t)count, (size_t)size);
}

void *SHC_CDECL stock_realloc(void *ptr, unsigned int size)
{
    return realloc(ptr, (size_t)size);
}

void SHC_CDECL stock_free(void *ptr)
{
    free(ptr);
}

SHC_NORETURN int SHC_CDECL stock_exit(int code)
{
    exit(code);
}

shcmdl_signal_handler SHC_CDECL stock_signal(int sig, shcmdl_signal_handler fn)
{
#if !defined(_MSC_VER)
    // Windows SIGBREAK (21) has no POSIX counterpart and collides with
    // terminal job-control signals on Unix hosts.
    switch (sig) {
    case SHC_SIGINT:
        return signal(SIGINT, fn);
    case SHC_SIGILL:
        return signal(SIGILL, fn);
    case SHC_SIGSEGV:
        return signal(SIGSEGV, fn);
    case SHC_SIGABRT:
        return signal(SIGABRT, fn);
    default:
        return SIG_DFL;
    }
#else
    return signal(sig, fn);
#endif
}

char *SHC_CDECL stock_tmpnam(char *buf)
{
#if defined(_MSC_VER)
    return tmpnam(buf);
#else
    static char s_tmp_buf[64];
    static unsigned int s_tmp_seq;
    char *out;

    out = (buf != 0) ? buf : s_tmp_buf;
    s_tmp_seq++;
    sprintf(out, "/tmp/shcmdl_%u_%u", (unsigned int)getpid(), s_tmp_seq);
    return out;
#endif
}

char *SHC_CDECL stock_getenv(const char *name)
{
    return shc_dos_getenv(name);
}

int SHC_CDECL stock_getpid(void)
{
#if defined(_MSC_VER)
    return _getpid();
#else
    return (int)getpid();
#endif
}

int SHC_CDECL stock_unlink(const char *path)
{
#if defined(_MSC_VER)
    return _unlink(path);
#else
    char *name;
    int rc;

    name = shcmdl_host_path(path);
    if (name == 0) {
        return -1;
    }
    rc = unlink(name);
    free(name);
    return rc;
#endif
}

#ifndef SHCMDL_TEST
int SHC_CDECL main(int argc, char **argv)
{
    optimizer_main(argc, argv);
    return 0;
}
#endif
