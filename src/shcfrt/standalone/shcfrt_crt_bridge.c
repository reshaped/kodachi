// Host C runtime bridge for SHCFRT, providing the stock_ wrappers, the
// stand-in stdout/stderr descriptors, DOS text-stream flag and offset
// emulation on native builds, and the process main entry point.
#if !defined(_MSC_VER)
#define _XOPEN_SOURCE 600
#endif

#include "shc_dos_env.h"
#include "shcfrt_crt.h"
#include "shcfrt_io.h"

#include <signal.h>
#include <stdarg.h>
#include <stdio.h>

#if defined(_MSC_VER)
#include <process.h>
#else
#include "shc_dos_input.h"
#include "shc_dos_text.h"
#include <unistd.h>
#endif

shc_file g_stdout_file;
shc_file g_stderr_file;
unsigned char g_mbctype_table[257];

#if !defined(_MSC_VER)
#define HOST_FILE_SLOTS 64
#define TEXT_BLOCK_BYTES 4096

// Static stream wrapper table analogous to the Microsoft C runtime's _iob
// array. Keeping closed slots in static storage avoids dangling pointers when
// term_frontend closes temporary files before write_cmn_file checks
// g_cmn_trailing_fp.
typedef struct shcfrt_host_file {
    shc_file file;
    FILE *stream;
    int text;
    int in_use;
    long read_origin;
} shcfrt_host_file;

static shcfrt_host_file s_host_files[HOST_FILE_SLOTS];

// Return a writable path copy with backslashes converted to slashes so path
// normalization never mutates diagnostic file tags.
static char *host_path(const char *path)
{
    char *copy;
    char *p;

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

static int text_stream(shc_file *fp)
{
    return fp != &g_stdout_file && fp != &g_stderr_file &&
           ((shcfrt_host_file *)fp)->text;
}
#endif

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
    return fp == 0 ? 0 : ((shcfrt_host_file *)fp)->stream;
#endif
}

shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
#if defined(_MSC_VER)
    return (shc_file *)fopen(path, mode);
#else
    shcfrt_host_file *fp;
    char *name;
    FILE *stream;
    int i;

    if (path == 0) {
        return 0;
    }
    name = host_path(path);
    if (name == 0) {
        return 0;
    }
    stream = shc_open_file(name, mode);
    free(name);
    if (stream == 0) {
        return 0;
    }
    fp = 0;
    for (i = 0; i < HOST_FILE_SLOTS; i++) {
        if (!s_host_files[i].in_use) {
            fp = &s_host_files[i];
            break;
        }
    }
    if (fp == 0) {
        fclose(stream);
        return 0;
    }
    memset(fp, 0, sizeof(*fp));
    fp->stream = stream;
    fp->text = strchr(mode, 'b') == 0;
    fp->in_use = 1;
    return &fp->file;
#endif
}

int SHC_CDECL stock_remove(const char *path)
{
#if defined(_MSC_VER)
    return remove(path);
#else
    char *name;
    int result;

    if (path == 0) {
        return -1;
    }
    name = host_path(path);
    if (name == 0) {
        return -1;
    }
    result = remove(name);
    free(name);
    return result;
#endif
}

int SHC_CDECL stock_fclose(shc_file *fp)
{
    FILE *stream;
    int result;

    if (fp == 0) {
        return -1;
    }
    if (fp == &g_stdout_file || fp == &g_stderr_file) {
        return fflush(host_stream(fp));
    }
    stream = host_stream(fp);
    if (stream == 0) {
        return EOF;
    }
    result = fclose(stream);
#if !defined(_MSC_VER)
    ((shcfrt_host_file *)fp)->stream = 0;
    ((shcfrt_host_file *)fp)->in_use = 0;
    fp->flag = 0;
#endif
    return result;
}

int SHC_CDECL stock_fseek(shc_file *fp, long offset, int origin)
{
    FILE *stream;
    int result;

    stream = host_stream(fp);
    if (stream == 0) {
        return -1;
    }
    result = fseek(stream, offset, origin);
#if !defined(_MSC_VER)
    fp->flag = shc_dos_file_flags(stream);
    if (result == 0 && text_stream(fp)) {
        ((shcfrt_host_file *)fp)->read_origin = ftell(stream);
    }
#endif
    return result;
}

#if !defined(_MSC_VER)
// Adjust ftell on a native text stream to match VC4's CR LF buffer accounting
// when saving an ancestor stream offset at #include depth 6 or deeper.
static long text_position(const shcfrt_host_file *fp, long position)
{
    unsigned char block[TEXT_BLOCK_BYTES + 1];
    long used;
    long start;
    long extra;
    long i;
    long end;
    ssize_t bytes;

    if (fp->read_origin < 0 || position <= fp->read_origin) {
        return position;
    }
    used = (position - fp->read_origin) % TEXT_BLOCK_BYTES;
    if (used == 0) {
        return position;
    }
    start = position - used;
    bytes = pread(fileno(fp->stream), block, sizeof(block), start);
    if (bytes <= used) {
        return position;
    }
    if (bytes > TEXT_BLOCK_BYTES) {
        i = 0;
        end = used;
    } else {
        i = used;
        end = bytes;
    }
    extra = 0;
    for (; i < end && block[i] != SHC_DOS_CTRL_Z; i++) {
        if (block[i] == '\n' && (i == 0 || block[i - 1] != '\r')) {
            ++extra;
        }
    }
    if (bytes > TEXT_BLOCK_BYTES) {
        return position + extra;
    }
    return position - extra > fp->read_origin ? position - extra : position;
}
#endif

long SHC_CDECL stock_ftell(shc_file *fp)
{
    FILE *stream;
    long position;

    stream = host_stream(fp);
    if (stream == 0) {
        return -1L;
    }
    position = ftell(stream);
#if !defined(_MSC_VER)
    if (text_stream(fp)) {
        return text_position((shcfrt_host_file *)fp, position);
    }
#endif
    return position;
}

void SHC_CDECL stock_rewind(shc_file *fp)
{
    FILE *stream;

    stream = host_stream(fp);
    if (stream == 0) {
        return;
    }
    rewind(stream);
#if !defined(_MSC_VER)
    fp->flag = shc_dos_file_flags(stream);
    if (text_stream(fp)) {
        ((shcfrt_host_file *)fp)->read_origin = 0;
    }
#endif
}

char *SHC_CDECL stock_fgets(char *buf, int max_len, shc_file *fp)
{
    FILE *stream;
    char *result;

    stream = host_stream(fp);
    if (stream == 0) {
        if (fp != 0) {
            fp->flag = SHC_IOERR;
        }
        return 0;
    }
#if !defined(_MSC_VER)
    if (text_stream(fp)) {
        return shc_dos_fgets(buf, max_len, stream, &fp->flag);
    }
#endif
    result = fgets(buf, max_len, stream);
#if !defined(_MSC_VER)
    fp->flag = shc_dos_file_flags(stream);
#endif
    return result;
}

int SHC_CDECL stock_fread(void *buf, int size, int count, shc_file *fp)
{
    FILE *stream;
    int items;

    stream = host_stream(fp);
    if (stream == 0) {
        if (fp != 0) {
            fp->flag = SHC_IOERR;
        }
        return 0;
    }
    items = (int)fread(buf, (size_t)size, (size_t)count, stream);
#if !defined(_MSC_VER)
    fp->flag = shc_dos_file_flags(stream);
#endif
    return items;
}

#if !defined(_MSC_VER)
static int write_dos_text(FILE *stream, const unsigned char *p, int size,
                          int count)
{
    int item;
    int i;

    if (size <= 0) {
        return 0;
    }
    for (item = 0; item < count; item++) {
        for (i = 0; i < size; i++, p++) {
            if (*p == '\n' && fputc('\r', stream) == EOF) {
                return item;
            }
            if (fputc(*p, stream) == EOF) {
                return item;
            }
        }
    }
    return item;
}
#endif

int SHC_CDECL stock_fwrite(const void *buf, int size, int count, shc_file *fp)
{
    FILE *stream;
    int items;

    stream = host_stream(fp);
    if (stream == 0) {
        if (fp != 0) {
            fp->flag = SHC_IOERR;
        }
        return 0;
    }
#if defined(_MSC_VER)
    items = (int)fwrite(buf, size, count, stream);
#else
    if (text_stream(fp)) {
        items = write_dos_text(stream, (const unsigned char *)buf, size, count);
    } else {
        items = (int)fwrite(buf, (size_t)size, (size_t)count, stream);
    }
    fp->flag = shc_dos_file_flags(stream);
#endif
    return items;
}

int SHC_CDECL stock_fputs(const char *str, shc_file *fp)
{
    FILE *stream;

    stream = host_stream(fp);
    if (stream == 0) {
        return EOF;
    }
    return fputs(str, stream);
}

int SHC_CDECL stock_fputc(int ch, shc_file *fp)
{
    FILE *stream;

    stream = host_stream(fp);
    if (stream == 0) {
        return EOF;
    }
    return fputc(ch, stream);
}

int SHC_CDECL stock_flsbuf(int ch, shc_file *fp)
{
    FILE *stream;

    if (fp != 0) {
        fp->cnt = 0;
    }
    stream = host_stream(fp);
    if (stream == 0) {
        return EOF;
    }
    return fputc(ch, stream);
}

int SHC_CDECL stock_fflush(shc_file *fp)
{
    FILE *stream;

    if (fp == 0) {
        return fflush(0);
    }
    stream = host_stream(fp);
    if (stream == 0) {
        return EOF;
    }
    return fflush(stream);
}

int SHC_CDECL stock_printf(const char *fmt, ...)
{
    va_list args;
    int result;

    va_start(args, fmt);
    result = vprintf(fmt, args);
    va_end(args);
    return result;
}

int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...)
{
    va_list args;
    int result;

    va_start(args, fmt);
    result = vsprintf(dst, fmt, args);
    va_end(args);
    return result;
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

char *SHC_CDECL stock_strncpy(char *dst, const char *src, unsigned int n)
{
    return strncpy(dst, src, (size_t)n);
}

int SHC_CDECL stock_strncmp(const char *a, const char *b, unsigned int n)
{
    return strncmp(a, b, (size_t)n);
}

char *SHC_CDECL stock_tmpnam(char *buf)
{
#if defined(_MSC_VER)
    return tmpnam(buf);
#else
    static char name[64];
    static unsigned int sequence;

    if (buf == 0) {
        buf = name;
    }
    sprintf(buf, "/tmp/shcfrt_%u_%u", (unsigned int)getpid(), ++sequence);
    return buf;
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

shcfrt_signal_handler SHC_CDECL stock_signal(int sig,
                                             shcfrt_signal_handler handler)
{
#if !defined(_MSC_VER)
    // Windows SIGBREAK (21) has no POSIX counterpart and collides with
    // terminal job-control signals on Unix hosts.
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
    default:
        return 0;
    }
#endif
    return signal(sig, handler);
}

SHC_NORETURN void SHC_CDECL stock_exit(int code)
{
    exit(code);
}

#ifndef SHCFRT_TEST
int SHC_CDECL main(int argc, char **argv)
{
    shcfrt_main(argc, argv);
    return 0;
}
#endif
