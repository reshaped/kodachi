// SHCGEN's C runtime: the stock_ functions, the two standard streams and main.
// Built by a Microsoft compiler, each stock_ function calls the Microsoft
// runtime, and an shcgen_file is its FILE. The native build calls the host's C
// library: a path's backslashes become slashes, and a stream stock_fopen opens
// is a shcgen_posix_file. The release images link the CRT's own startup and
// streams instead.
#if !defined(_MSC_VER)
#define _XOPEN_SOURCE 600
#endif

#include "shc_cmn_wire.h"
#include "shc_dos_env.h"
#include "shcgen_crt.h"
#include "shcgen_driver.h"

#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#include <io.h>
#include <process.h>
#else
#include <unistd.h>
#endif

// Callers pass these stand-ins' addresses, and the bridge tells the standard
// streams apart by them.
shcgen_file g_stdout_file;
shcgen_file g_stderr_file;

#if !defined(_MSC_VER)
// A native stream. Callers hold the address of file, the first member,
// and read_file_bytes reads its flag.
typedef struct shcgen_posix_file {
    shcgen_file file;
    FILE *stream;
} shcgen_posix_file;
#endif

static FILE *shcgen_standard_stream(shcgen_file *fp)
{
    if (fp == &g_stdout_file) {
        return stdout;
    }
    if (fp == &g_stderr_file) {
        return stderr;
    }
    return 0;
}

// Return the FILE behind fp. A stand-in's address gives its standard
// stream, and a null fp gives null. Natively, any other fp gives the stream
// of its shcgen_posix_file. Under MSVC fp is the CRT's own FILE, of whose
// first fields shcgen_file is a view.
static FILE *shcgen_unwrap_fp(shcgen_file *fp)
{
    FILE *stream;

    stream = shcgen_standard_stream(fp);
    if (stream != 0 || fp == 0) {
        return stream;
    }
#if defined(_MSC_VER)
    return (FILE *)fp;
#else
    return ((shcgen_posix_file *)fp)->stream;
#endif
}

// Set fp->flag to stream's end-of-file and error state, as SHC_IOEOF and
// SHC_IOERR. read_file_bytes tests them when a read returns nothing.
// stock_fread, stock_fwrite, stock_fseek and stock_rewind each call this.
static void shcgen_sync_fp_flags(shcgen_file *fp, FILE *stream)
{
#if defined(_MSC_VER)
    // fp is the CRT's own FILE, whose flag the CRT keeps.
    (void)fp;
    (void)stream;
#else
    int flags;

    if (fp == 0 || stream == 0) {
        return;
    }
    flags = 0;
    if (feof(stream)) {
        flags |= SHC_IOEOF;
    }
    if (ferror(stream)) {
        flags |= SHC_IOERR;
    }
    fp->flag = flags;
#endif
}

#if !defined(_MSC_VER)
// The longest host path, NUL included, that stock_fopen and stock_unlink pass
// on. Their paths come in DOS form, with backslashes.
#define SHCGEN_HOST_PATH_BYTES 512

// Copy src into dst with each backslash made a slash. A path of cap bytes
// or more is cut to cap - 1. A null src leaves dst empty.
static void shcgen_norm_path(const char *src, char *dst, size_t cap)
{
    size_t i;

    if (cap == 0) {
        return;
    }
    if (src == 0) {
        src = "";
    }
    for (i = 0; src[i] != '\0' && i + 1 < cap; i++) {
        dst[i] = (src[i] == '\\') ? '/' : src[i];
    }
    dst[i] = '\0';
}
#endif

shcgen_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
#if defined(_MSC_VER)
    return (shcgen_file *)fopen(path, mode);
#else
    char host_path[SHCGEN_HOST_PATH_BYTES];
    FILE *stream;
    shcgen_posix_file *wrapper;

    shcgen_norm_path(path, host_path, sizeof(host_path));
    stream = fopen(host_path, mode);
    if (stream == 0) {
        return 0;
    }
    wrapper = (shcgen_posix_file *)calloc(1, sizeof(*wrapper));
    if (wrapper == 0) {
        fclose(stream);
        return 0;
    }
    wrapper->stream = stream;
    return &wrapper->file;
#endif
}

int SHC_CDECL stock_fclose(shcgen_file *fp)
{
#if !defined(_MSC_VER)
    FILE *stream;
    shcgen_posix_file *wrapper;
    int rc;
#endif

    if (fp == 0) {
        return -1;
    }
#if defined(_MSC_VER)
    return fclose(shcgen_unwrap_fp(fp));
#else
    stream = shcgen_standard_stream(fp);
    if (stream != 0) {
        return fflush(stream);
    }
    wrapper = (shcgen_posix_file *)fp;
    rc = fclose(wrapper->stream);
    free(wrapper);
    return rc;
#endif
}

int SHC_CDECL stock_fread(void *buf, int size, int count, shcgen_file *fp)
{
    FILE *stream;
    size_t items;

    stream = shcgen_unwrap_fp(fp);
    items = fread(buf, (size_t)size, (size_t)count, stream);
    shcgen_sync_fp_flags(fp, stream);
    return (int)items;
}

int SHC_CDECL stock_fwrite(const void *buf, int size, int count,
                           shcgen_file *fp)
{
    FILE *stream;
    size_t items;

    stream = shcgen_unwrap_fp(fp);
    items = fwrite(buf, (size_t)size, (size_t)count, stream);
    shcgen_sync_fp_flags(fp, stream);
    return (int)items;
}

int SHC_CDECL stock_fputs(const char *s, shcgen_file *fp)
{
    return fputs(s, shcgen_unwrap_fp(fp));
}

int SHC_CDECL stock_fputc(int ch, shcgen_file *fp)
{
    return fputc(ch, shcgen_unwrap_fp(fp));
}

int SHC_CDECL stock_fflush(shcgen_file *fp)
{
    return fflush(shcgen_unwrap_fp(fp));
}

int SHC_CDECL stock_fseek(shcgen_file *fp, int offset, int origin)
{
    FILE *stream;
    int rc;

    stream = shcgen_unwrap_fp(fp);
    rc = fseek(stream, (long)offset, origin);
    shcgen_sync_fp_flags(fp, stream);
    return rc;
}

void SHC_CDECL stock_rewind(shcgen_file *fp)
{
    FILE *stream;

    stream = shcgen_unwrap_fp(fp);
    rewind(stream);
    shcgen_sync_fp_flags(fp, stream);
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

void SHC_CDECL stock_free(void *ptr)
{
    free(ptr);
}

int SHC_CDECL stock_strncmp(const char *a, const char *b, unsigned int n)
{
    return strncmp(a, b, (size_t)n);
}

SHC_NORETURN void SHC_CDECL stock_exit(int code)
{
    exit(code);
}

shcgen_signal_handler SHC_CDECL stock_signal(int sig,
                                             shcgen_signal_handler handler)
{
#if defined(_MSC_VER)
    return signal(sig, handler);
#else
    switch (sig) {
    case SHC_SIGINT:
        return signal(SIGINT, handler);
    case SHC_SIGILL:
        return signal(SIGILL, handler);
    case SHC_SIGSEGV:
        return signal(SIGSEGV, handler);
    case SHC_SIGABRT:
        return signal(SIGABRT, handler);
    default:
        return SIG_DFL;
    }
#endif
}

char *SHC_CDECL stock_tmpnam(char *buf)
{
#if defined(_MSC_VER)
    return tmpnam(buf);
#else
    static char s_tmp_buf[64];
    static int s_tmp_seq = 0;
    char *out;

    out = (buf != 0) ? buf : s_tmp_buf;
    s_tmp_seq++;
    sprintf(out, "/tmp/shcgen_%ld_%d", (long)getpid(), s_tmp_seq);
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
    char host_path[SHCGEN_HOST_PATH_BYTES];

    shcgen_norm_path(path, host_path, sizeof(host_path));
    return unlink(host_path);
#endif
}

#ifndef SHCGEN_TEST
// shcgen_main takes the request's path from argv[1] and always exits, so
// main never returns.
int main(int argc, char **argv)
{
    shcgen_main(argc, argv);
    return 0;
}
#endif
