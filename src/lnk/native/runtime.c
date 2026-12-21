// The native build's C runtime: the stock_ calls of the originals' runtimes,
// made of the host's stdio and POSIX calls.
#define _POSIX_C_SOURCE 200809L
#include "lnk_crt.h"
#include "lnk_debug.h"
#include "shc_dos_drive.h"
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

// The stream head comes first, where the inline getc, putc, feof and ferror
// look for it. update_flags holds its count at 0, so each getc and putc
// calls stock_filbuf or stock_flsbuf. stdio keeps the buffers.
typedef struct {
    lnk_stream stream;
    FILE *file;
    int binary;
} host_file;

lnk_stream stock_iob[1];

static FILE *handle(void *stream)
{
    if (stream == stock_iob) {
        return stdin;
    }
    if (stream == g_stock_stdout) {
        return stdout;
    }
    return ((host_file *)stream)->file;
}

static void update_flags(void *stream)
{
    FILE *file = handle(stream);
    lnk_stream *prefix = stream;

    if (stream == g_stock_stdout) {
        return;
    }
    prefix->count = 0;
    prefix->flags =
        (feof(file) ? STREAM_EOF : 0) | (ferror(file) ? STREAM_ERROR : 0);
}

static int upper(unsigned char c)
{
    return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
}

// Respell each missing component of path as the directory entry that
// matches it but for ASCII case. Return 0, or -1 with errno set: ENOENT
// where no entry or several match. The linker appends .OBJ to a bare input
// name, where a POSIX host may hold x.obj.
static int match_input(char *path)
{
    char *part, *end, sep, first;
    DIR *dir;
    struct dirent *item;
    size_t i;
    int matches;

    for (part = path; *part; part = end) {
        while (*part == '/') {
            ++part;
        }
        if (!*part) {
            break;
        }
        end = part + strcspn(part, "/");
        sep = *end;
        *end = 0;
        if (access(path, F_OK)) {
            if (errno != ENOENT) {
                return -1;
            }
            first = *part;
            *part = 0;
            dir = opendir(*path ? path : ".");
            *part = first;
            if (!dir) {
                return -1;
            }
            matches = 0;
            errno = 0;
            while ((item = readdir(dir)) != NULL) {
                for (i = 0; part[i] && upper(part[i]) == upper(item->d_name[i]);
                     ++i)
                    ;
                if (part[i] || item->d_name[i]) {
                    continue;
                }
                if (++matches > 1) {
                    break;
                }
                memcpy(part, item->d_name, i);
            }
            if (errno) {
                matches = 0;
            }
            closedir(dir);
            if (matches != 1) {
                errno = ENOENT;
                return -1;
            }
        }
        *end = sep;
    }
    return 0;
}

void *SHC_CDECL stock_fopen(const char *name, const char *mode)
{
    char path[PATH_MAX];
    host_file *host;

    if (shc_host_path(name, path)) {
        return NULL;
    }
    host = calloc(1, sizeof(*host));
    if (!host) {
        return NULL;
    }
    host->file = fopen(path, mode);
    if (!host->file && errno == ENOENT && mode[0] == 'r' &&
        !strchr(mode, '+') && !match_input(path)) {
        host->file = fopen(path, mode);
    }
    if (!host->file) {
        free(host);
        return NULL;
    }
    host->binary = strchr(mode, 'b') != NULL;
    return host;
}

int SHC_CDECL stock_fclose(void *stream)
{
    int result = fclose(handle(stream));

    if (stream != stock_iob && stream != g_stock_stdout) {
        free(stream);
    }
    return result;
}

// A text stream, stdin among them, reads CR LF as LF, as the originals'
// runtimes do.
int SHC_CDECL stock_filbuf(lnk_stream *stream)
{
    int c, next;
    FILE *file = handle(stream);

    c = fgetc(file);
    if (c == '\r' && (stream == stock_iob || !((host_file *)stream)->binary)) {
        next = fgetc(file);
        if (next == '\n') {
            c = next;
        } else if (next != EOF) {
            ungetc(next, file);
        }
    }
    update_flags(stream);
    return c;
}

int SHC_CDECL stock_fgetc(lnk_stream *stream)
{
    return stock_filbuf(stream);
}

// A text file writes LF as CR LF, as the originals' runtimes do. Bytes to
// stdout go as they are.
int SHC_CDECL stock_fputc(int byte, void *stream)
{
    FILE *file = handle(stream);
    int result;

    if (byte == '\n' && stream != g_stock_stdout &&
        !((host_file *)stream)->binary && fputc('\r', file) == EOF) {
        result = EOF;
    } else {
        result = fputc(byte, file);
    }
    update_flags(stream);
    return result;
}

int SHC_CDECL stock_flsbuf(int ch, lnk_stream *stream)
{
    return stock_fputc(ch, stream);
}

unsigned int SHC_CDECL stock_fread(void *dest, unsigned int size,
                                   unsigned int n, void *stream)
{
    unsigned int result = (unsigned int)fread(dest, size, n, handle(stream));

    update_flags(stream);
    return result;
}

unsigned int SHC_CDECL stock_fwrite(const void *src, unsigned int size,
                                    unsigned int n, void *stream)
{
    unsigned int result = (unsigned int)fwrite(src, size, n, handle(stream));

    update_flags(stream);
    return result;
}

int SHC_CDECL stock_fseek(void *stream, int offset, int origin)
{
    int result = fseek(handle(stream), offset, origin);

    update_flags(stream);
    return result;
}

int SHC_CDECL stock_ftell(void *stream)
{
    return (int)ftell(handle(stream));
}

void SHC_CDECL stock_rewind(void *stream)
{
    rewind(handle(stream));
    update_flags(stream);
}

int SHC_CDECL stock_printf(const char *format, ...)
{
    int n;
    va_list args;

    va_start(args, format);
    n = vprintf(format, args);
    va_end(args);
    return n;
}

int SHC_CDECL stock_fprintf(void *stream, const char *format, ...)
{
    int n, i, length;
    char *text;
    va_list args;

    if (!format) {
        return -1;
    }
    // stdout and binary files take vfprintf's text as it is. A text file
    // takes it a byte at a time through stock_fputc. Each LF becomes CR LF,
    // those of a %s argument included.
    if (stream == g_stock_stdout || ((host_file *)stream)->binary) {
        va_start(args, format);
        n = vfprintf(handle(stream), format, args);
        va_end(args);
        update_flags(stream);
        return n;
    }
    va_start(args, format);
    n = vsnprintf(NULL, 0, format, args);
    va_end(args);
    if (n < 0) {
        return n;
    }
    length = n;
    text = malloc((size_t)length + 1);
    if (!text) {
        return -1;
    }
    va_start(args, format);
    n = vsnprintf(text, (size_t)length + 1, format, args);
    va_end(args);
    if (n > length) {
        n = -1;
    }
    for (i = 0; i < n; ++i) {
        if (stock_fputc((unsigned char)text[i], stream) == EOF) {
            n = -1;
            break;
        }
    }
    free(text);
    return n;
}

int SHC_CDECL stock_sprintf(char *out, const char *format, ...)
{
    int n;
    va_list args;

    if (!format) {
        return -1;
    }
    va_start(args, format);
    n = vsnprintf(NULL, 0, format, args);
    va_end(args);
    if (n >= 0) {
        va_start(args, format);
        n = vsnprintf(out, (size_t)n + 1, format, args);
        va_end(args);
    }
    return n;
}

void *SHC_CDECL stock_malloc(unsigned long bytes)
{
    return malloc(bytes);
}

void SHC_CDECL stock_free(void *ptr)
{
    free(ptr);
}

void SHC_CDECL stock_exit(int code)
{
    exit(code);
}

int SHC_CDECL stock_access(const char *path, int mode)
{
    char native[PATH_MAX];
    int result = shc_host_path(path, native);

    if (!result) {
        result = access(native, mode);
        if (result && errno == ENOENT && mode == F_OK && !match_input(native)) {
            result = access(native, mode);
        }
    }
    g_access_status = result ? errno : 0;
    return result;
}

const char *SHC_CDECL stock_getenv(const char *name)
{
    return getenv(name);
}

int SHC_CDECL stock_unlink(const char *name)
{
    char path[PATH_MAX];

    if (shc_host_path(name, path)) {
        return -1;
    }
    return unlink(path);
}

int SHC_CDECL stock_remove(const char *name)
{
    char path[PATH_MAX];

    if (shc_host_path(name, path)) {
        return -1;
    }
    return remove(path);
}

int SHC_CDECL stock_rename(const char *old_name, const char *new_name)
{
    char from[PATH_MAX], to[PATH_MAX];

    if (shc_host_path(old_name, from) || shc_host_path(new_name, to)) {
        return -1;
    }
    return rename(from, to);
}

int SHC_CDECL stock_process_id(void)
{
    return (int)getpid();
}

char *SHC_CDECL stock_getcwd(char *buf, int size)
{
    return shc_dos_getcwd(buf, size);
}

char *SHC_CDECL stock_getdcwd(int drive, char *buf, int size)
{
    return shc_dos_getdcwd(drive, buf, size);
}

int SHC_CDECL stock_toupper(int c)
{
    return c >= 'a' && c <= 'z' ? c + 'A' - 'a' : c;
}

long SHC_CDECL stock_time(long *now)
{
    long t = (long)time(NULL);

    if (now) {
        *now = t;
    }
    return t;
}

lnk_time *SHC_CDECL stock_localtime(const long *now)
{
    static lnk_time result;
    time_t t = (time_t)*now;
    struct tm *fields = localtime(&t);

    if (!fields) {
        return NULL;
    }
    result.second = fields->tm_sec;
    result.minute = fields->tm_min;
    result.hour = fields->tm_hour;
    result.day = fields->tm_mday;
    result.month = fields->tm_mon;
    result.year = fields->tm_year;
    return &result;
}
