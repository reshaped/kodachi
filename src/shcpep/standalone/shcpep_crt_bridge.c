// SHCPEP uses binary streams. It tests the Microsoft FILE flags
// directly after a read that returned no bytes.
#if !defined(_MSC_VER)
#define _XOPEN_SOURCE 600
#endif

#include "shc_dos_env.h"
#include "shcpep_crt.h"
#include "shcpep_driver.h"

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

shc_file g_stdout_file;
shc_file g_stderr_file;

#if !defined(_MSC_VER)
// A caller holds the address of file, the first member. The two
// standard streams have no wrapper.
typedef struct shcpep_host_file {
    shc_file file;
    FILE *stream;
} shcpep_host_file;

// Return a new copy with host separators. Return null for a null path
// or a failed allocation. A fixed buffer could make fopen or remove
// act on a prefix of a long path. The request keeps the original
// spelling for the next stage.
static char *host_path(const char *path)
{
    char *name;
    char *p;

    if (path == 0) {
        return 0;
    }
    name = malloc(strlen(path) + 1);
    if (name != 0) {
        strcpy(name, path);
        for (p = name; *p != '\0'; p++) {
            if (*p == '\\') {
                *p = '/';
            }
        }
    }
    return name;
}

// Reflect both indicators, even if an error came after a partial read.
static int stream_flags(FILE *stream)
{
    return (feof(stream) ? SHC_IOEOF : 0) | (ferror(stream) ? SHC_IOERR : 0);
}
#endif

// Preserve a null stream for fflush.
static FILE *host_stream(shc_file *fp)
{
    if (fp == &g_stdout_file) {
        return stdout;
    }
    if (fp == &g_stderr_file) {
        return stderr;
    }
#if defined(_MSC_VER)
    return (FILE *)fp;
#else
    return fp == 0 ? 0 : ((shcpep_host_file *)fp)->stream;
#endif
}

shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
#if defined(_MSC_VER)
    return (shc_file *)fopen(path, mode);
#else
    char *name;
    FILE *stream;
    shcpep_host_file *fp;

    name = host_path(path);
    if (name == 0) {
        return 0;
    }
    stream = fopen(name, mode);
    free(name);
    if (stream == 0) {
        return 0;
    }
    fp = calloc(1, sizeof(*fp));
    if (fp == 0) {
        fclose(stream);
        return 0;
    }
    fp->stream = stream;
    return &fp->file;
#endif
}

int SHC_CDECL stock_unlink(const char *path)
{
#if defined(_MSC_VER)
    return _unlink(path);
#else
    char *name;
    int status;

    name = host_path(path);
    if (name == 0) {
        return -1;
    }
    status = remove(name);
    free(name);
    return status;
#endif
}

int SHC_CDECL stock_fclose(shc_file *fp)
{
    int status;

    if (fp == 0) {
        return -1;
    }
#if !defined(_MSC_VER)
    if (fp == &g_stdout_file || fp == &g_stderr_file) {
        return fflush(host_stream(fp));
    }
#endif
    status = fclose(host_stream(fp));
#if !defined(_MSC_VER)
    free(fp);
#endif
    return status;
}

int SHC_CDECL stock_fread(void *buf, int size, int count, shc_file *fp)
{
    FILE *stream;
    size_t items;

    stream = host_stream(fp);
    items = fread(buf, (size_t)size, (size_t)count, stream);
#if !defined(_MSC_VER)
    fp->flag = stream_flags(stream);
#endif
    return (int)items;
}

int SHC_CDECL stock_fwrite(const void *buf, int size, int count, shc_file *fp)
{
    FILE *stream;
    size_t items;

    stream = host_stream(fp);
    items = fwrite(buf, (size_t)size, (size_t)count, stream);
#if !defined(_MSC_VER)
    fp->flag = stream_flags(stream);
#endif
    return (int)items;
}

void SHC_CDECL stock_rewind(shc_file *fp)
{
    FILE *stream;

    stream = host_stream(fp);
    rewind(stream);
#if !defined(_MSC_VER)
    fp->flag = stream_flags(stream);
#endif
}

int SHC_CDECL stock_fflush(shc_file *fp)
{
    return fflush(host_stream(fp));
}

int SHC_CDECL stock_fputs(const char *s, shc_file *fp)
{
    return fputs(s, host_stream(fp));
}

int SHC_CDECL stock_fputc(int ch, shc_file *fp)
{
    return fputc(ch, host_stream(fp));
}

int SHC_CDECL stock_printf(const char *fmt, ...)
{
    va_list args;
    int written;

    va_start(args, fmt);
    written = vprintf(fmt, args);
    va_end(args);
    return written;
}

int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...)
{
    va_list args;
    int written;

    va_start(args, fmt);
    written = vsprintf(dst, fmt, args);
    va_end(args);
    return written;
}

void *SHC_CDECL stock_malloc(unsigned int size)
{
    return malloc(size);
}

void *SHC_CDECL stock_calloc(unsigned int count, unsigned int size)
{
    return calloc(count, size);
}

void SHC_CDECL stock_free(void *ptr)
{
    free(ptr);
}

char *SHC_CDECL stock_tmpnam(char *buf)
{
#if defined(_MSC_VER)
    return tmpnam(buf);
#else
    static char name[64];
    static int sequence;

    if (buf == 0) {
        buf = name;
    }
    sprintf(buf, "/tmp/shcpep_%ld_%d", (long)getpid(), ++sequence);
    return buf;
#endif
}

int SHC_CDECL stock_getpid(void)
{
#if defined(_MSC_VER)
    return _getpid();
#else
    return (int)getpid();
#endif
}

char *SHC_CDECL stock_getenv(const char *name)
{
    return shc_dos_getenv(name);
}

shcpep_signal_handler SHC_CDECL stock_signal(int sig, shcpep_signal_handler fn)
{
#if !defined(_MSC_VER)
    // Microsoft's 21 (SIGBREAK) and 22 (SIGABRT) are SIGTTIN and
    // SIGTTOU on macOS and Linux. Passing them through would catch
    // background terminal I/O and miss SIGABRT.
    switch (sig) {
    case SHC_SIGINT:
        sig = SIGINT;
        break;
    case SHC_SIGILL:
        sig = SIGILL;
        break;
    case SHC_SIGSEGV:
        sig = SIGSEGV;
        break;
    case SHC_SIGABRT:
        sig = SIGABRT;
        break;
    case SHC_SIGBREAK:
        return 0;
    }
#endif
    return signal(sig, fn);
}

void SHC_CDECL stock_exit(int code)
{
    exit(code);
}

#ifndef SHCPEP_TEST
int main(int argc, char **argv)
{
    shcpep_main(argc, argv);
    // shcpep_main exits even on success.
    return 0;
}
#endif
