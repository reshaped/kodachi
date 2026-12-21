// The C runtime and the entry point of SHCASM's native build. Windows passes
// the runtime's FILE as an shc_file. macOS and Linux wrap theirs, so that
// read_file_bytes finds SHC_IOEOF and SHC_IOERR in fp->flag.
#if !defined(_MSC_VER)
#define _XOPEN_SOURCE 600
#endif

#include "shc_dos_env.h"
#include "shcasm_crt.h"
#include "shcasm_driver.h"

#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#include <io.h>
#include <process.h>
#else
#include "shc_dos_fullpath.h"
#include <unistd.h>
#endif

shc_file g_stdout_file;
shc_file g_stderr_file;

#if !defined(_MSC_VER)
// A caller holds the address of file, the first member. The two standard
// streams have no wrapper.
typedef struct shcasm_host_file {
    shc_file file;
    FILE *stream;
} shcasm_host_file;

// Return a new copy of path with the host's separators. Return null for a null
// path or a failed allocation. A fixed buffer could make fopen or remove act on
// a prefix of a long path.
static char *host_path(const char *path)
{
    char *name;
    char *at;

    if (path == 0) {
        return 0;
    }
    name = malloc(strlen(path) + 1);
    if (name != 0) {
        strcpy(name, path);
        for (at = name; *at != '\0'; at++) {
            if (*at == '\\') {
                *at = '/';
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

// Keep a null stream null, which fflush takes as every stream.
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
    return fp == 0 ? 0 : ((shcasm_host_file *)fp)->stream;
#endif
}

shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
#if defined(_MSC_VER)
    return (shc_file *)fopen(path, mode);
#else
    char *name;
    FILE *stream;
    shcasm_host_file *fp;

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

int SHC_CDECL stock_fflush(shc_file *fp)
{
    return fflush(host_stream(fp));
}

char *SHC_CDECL stock_fgets(char *buf, int max_count, shc_file *fp)
{
    FILE *stream;
    char *line;

    stream = host_stream(fp);
    line = fgets(buf, max_count, stream);
#if !defined(_MSC_VER)
    fp->flag = stream_flags(stream);
#endif
    return line;
}

int SHC_CDECL stock_fputc(int ch, shc_file *fp)
{
    return fputc(ch, host_stream(fp));
}

int SHC_CDECL stock_fputs(const char *s, shc_file *fp)
{
    return fputs(s, host_stream(fp));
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

int SHC_CDECL stock_fseek(shc_file *fp, int offset, int origin)
{
    FILE *stream;
    int status;

    stream = host_stream(fp);
    status = fseek(stream, (long)offset, origin);
#if !defined(_MSC_VER)
    fp->flag = stream_flags(stream);
#endif
    return status;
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

void *SHC_CDECL stock_memcpy(void *dst, const void *src, unsigned int n)
{
    return memcpy(dst, src, (size_t)n);
}

int SHC_CDECL stock_memcmp(const void *a, const void *b, unsigned int n)
{
    return memcmp(a, b, (size_t)n);
}

char *SHC_CDECL stock_strcpy(char *dst, const char *src)
{
    return strcpy(dst, src);
}

char *SHC_CDECL stock_strncpy(char *dst, const char *src, unsigned int n)
{
    return strncpy(dst, src, (size_t)n);
}

char *SHC_CDECL stock_strcat(char *dst, const char *src)
{
    return strcat(dst, src);
}

int SHC_CDECL stock_strcmp(const char *a, const char *b)
{
    return strcmp(a, b);
}

unsigned int SHC_CDECL stock_strlen(const char *s)
{
    return (unsigned int)strlen(s);
}

char *SHC_CDECL stock_fullpath(char *abs_buf, const char *rel_path,
                               unsigned int max_len)
{
#if defined(_MSC_VER)
    return _fullpath(abs_buf, rel_path, (size_t)max_len);
#else
    char *at;

    if (abs_buf == 0 || max_len == 0) {
        return 0;
    }
    if (max_len < 4 || !shc_dos_fullpath(abs_buf + 2, rel_path, max_len - 2)) {
        abs_buf[0] = '\0';
        return 0;
    }
    abs_buf[0] = 'Z';
    abs_buf[1] = ':';
    for (at = abs_buf + 2; *at != '\0'; at++) {
        if (*at == '/') {
            *at = '\\';
        }
    }
    return abs_buf;
#endif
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
    sprintf(buf, "/tmp/shcasm_%ld_%d", (long)getpid(), ++sequence);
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

shcasm_signal_handler SHC_CDECL stock_signal(int sig, shcasm_signal_handler fn)
{
#if !defined(_MSC_VER)
    // Microsoft's 21 (SIGBREAK) and 22 (SIGABRT) are SIGTTIN and SIGTTOU on
    // macOS and Linux; passing them raw would hook background terminal I/O and
    // miss SIGABRT.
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

int main(int argc, char **argv)
{
    shcasm_main(argc, argv);
    // shcasm_main exits directly with the stage status.
    return 0;
}
