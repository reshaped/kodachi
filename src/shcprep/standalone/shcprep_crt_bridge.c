// SHCPREP's C runtime: main, the two standard streams, the multibyte
// table and every stock_ function but stock_strncat. In the Windows build
// each stock_ function calls the Microsoft runtime. The native build maps
// them onto the host's C library. It keeps the Microsoft stream flags,
// which SHCPREP reads itself, and gives a text stream's position as the
// Microsoft runtime's ftell does.
#if !defined(_MSC_VER)
#define _XOPEN_SOURCE 600
#endif

#include "shc_dos_env.h"
#include "shcprep_crt.h"
#include "shcprep_driver.h"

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
// The public record comes first so its address identifies the wrapper.
// A file opened in text mode keeps its own EOF bit. A Ctrl-Z can set it
// with bytes still to read in the host stream.
typedef struct shcprep_host_file {
    shc_file file;
    FILE *stream;
    int text;
    long read_origin;
} shcprep_host_file;

// Return a writable copy for the DOS input search. Spelling changes
// must never reach the file tags used in diagnostics.
static char *host_path(const char *path)
{
    char *copy;
    char *p;

    copy = malloc(strlen(path) + 1);
    if (copy == 0) {
        return 0;
    }
    strcpy(copy, path);
    for (p = copy; *p != '\0'; ++p) {
        if (*p == '\\') {
            *p = '/';
        }
    }
    return copy;
}

// Only files opened here have a wrapper. The two standard streams use
// their host's newline convention.
static int text_stream(shc_file *fp)
{
    return fp != &g_stdout_file && fp != &g_stderr_file &&
           ((shcprep_host_file *)fp)->text;
}
#endif

// Return the stream behind fp, or null for a null fp. pop_and_close_file
// seeks before it tests the stream it reopened, so stock_fseek can pass
// null.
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
    return fp == 0 ? 0 : ((shcprep_host_file *)fp)->stream;
#endif
}

shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
#if defined(_MSC_VER)
    return (shc_file *)fopen(path, mode);
#else
    shcprep_host_file *fp;
    char *name;
    FILE *stream;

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
    fp = calloc(1, sizeof(*fp));
    if (fp == 0) {
        fclose(stream);
        return 0;
    }
    fp->stream = stream;
    fp->text = strchr(mode, 'b') == 0;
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
    int result;

    if (fp == 0) {
        return -1;
    }
    if (fp == &g_stdout_file || fp == &g_stderr_file) {
        return fflush(host_stream(fp));
    }
    result = fclose(host_stream(fp));
#if !defined(_MSC_VER)
    free(fp);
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
        ((shcprep_host_file *)fp)->read_origin = ftell(stream);
    }
#endif
    return result;
}

#if !defined(_MSC_VER)
// The Microsoft runtime fills a stream's buffer this many bytes at a
// time.
#define TEXT_BLOCK_BYTES 4096

// Return the position the Microsoft runtime's ftell gives, which the
// include stack saves for a later reopen. That ftell allows two bytes
// per newline. In the last block it counts back from EOF, so each unread
// bare LF moves the position back one byte. In an earlier block each
// bare LF already read moves it forward one byte.
//
// Read one byte beyond the block to distinguish the two cases. pread
// leaves the scanner's stream, including its EOF indicator, alone.
static long text_position(const shcprep_host_file *fp, long position)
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
    for (; i < end && block[i] != SHC_DOS_CTRL_Z; ++i) {
        if (block[i] == '\n' && (i == 0 || block[i - 1] != '\r')) {
            ++extra;
        }
    }
    if (bytes > TEXT_BLOCK_BYTES) {
        return position + extra;
    }
    // Keep a file from resuming at or before the point where this
    // read began. That could put the same #include back on the stack.
    return position - extra > fp->read_origin ? position - extra : position;
}
#endif

long SHC_CDECL stock_ftell(shc_file *fp)
{
    long position;

    position = ftell(host_stream(fp));
#if !defined(_MSC_VER)
    if (text_stream(fp)) {
        return text_position((shcprep_host_file *)fp, position);
    }
#endif
    return position;
}

void SHC_CDECL stock_rewind(shc_file *fp)
{
    FILE *stream;

    stream = host_stream(fp);
    rewind(stream);
#if !defined(_MSC_VER)
    fp->flag = shc_dos_file_flags(stream);
    if (text_stream(fp)) {
        ((shcprep_host_file *)fp)->read_origin = 0;
    }
#endif
}

char *SHC_CDECL stock_fgets(char *buf, int max_len, shc_file *fp)
{
    FILE *stream;
    char *result;

    stream = host_stream(fp);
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
    items = (int)fread(buf, (size_t)size, (size_t)count, stream);
#if !defined(_MSC_VER)
    fp->flag = shc_dos_file_flags(stream);
#endif
    return items;
}

#if !defined(_MSC_VER)
// Return the number of whole items written. Before R04 the intermediate
// listing opens in text mode. Even an LF in the file tag or line number
// takes two bytes on disk.
static int write_dos_text(FILE *stream, const unsigned char *p, int size,
                          int count)
{
    int item;
    int i;

    if (size <= 0) {
        return 0;
    }
    for (item = 0; item < count; ++item) {
        for (i = 0; i < size; ++i, ++p) {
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
#if defined(_MSC_VER)
    items = (int)fwrite(buf, size, count, stream);
#else
    if (text_stream(fp)) {
        items = write_dos_text(stream, buf, size, count);
    } else {
        items = (int)fwrite(buf, (size_t)size, (size_t)count, stream);
    }
    fp->flag = shc_dos_file_flags(stream);
#endif
    return items;
}

int SHC_CDECL stock_fputs(const char *str, shc_file *fp)
{
    return fputs(str, host_stream(fp));
}

int SHC_CDECL stock_fputc(int ch, shc_file *fp)
{
    return fputc(ch, host_stream(fp));
}

int SHC_CDECL stock_flsbuf(int ch, shc_file *fp)
{
    fp->cnt = 0;
    return fputc(ch, host_stream(fp));
}

int SHC_CDECL stock_fflush(shc_file *fp)
{
    return fflush(host_stream(fp));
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

char *SHC_CDECL stock_strncpy(char *dst, const char *src, unsigned int n)
{
    return strncpy(dst, src, n);
}

int SHC_CDECL stock_strncmp(const char *a, const char *b, unsigned int n)
{
    return strncmp(a, b, n);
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
    sprintf(buf, "/tmp/shcprep_%u_%u", (unsigned int)getpid(), ++sequence);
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

shcprep_signal_handler SHC_CDECL stock_signal(int sig,
                                              shcprep_signal_handler fn)
{
#if !defined(_MSC_VER)
    // SIGBREAK has no POSIX counterpart. Its Windows number would
    // install handle_fatal_signal for a terminal job-control signal.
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
    return signal(sig, fn);
}

SHC_NORETURN void SHC_CDECL stock_exit(int code)
{
    exit(code);
}

int SHC_CDECL main(int argc, char **argv)
{
    shcprep_main(argc, argv);
    return 0;
}
