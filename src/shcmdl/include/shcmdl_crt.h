// C runtime surface for SHCMDL: compiler intrinsics, direct standard library
// calls, stand-in stdout/stderr descriptors, and the stock_* runtime wrappers
// implemented by standalone/shcmdl_crt_bridge.c on native builds.
#ifndef SHCMDL_CRT_H
#define SHCMDL_CRT_H

#include <stddef.h>

#include "shcmdl_types.h"

#if defined(_MSC_VER)
int SHC_CDECL abs(int n);
size_t SHC_CDECL strlen(const char *str);
char *SHC_CDECL strcpy(char *dst, const char *src);
char *SHC_CDECL strcat(char *dst, const char *src);
int SHC_CDECL strcmp(const char *a, const char *b);
void *SHC_CDECL memcpy(void *dst, const void *src,
                       size_t count);
#pragma intrinsic(abs, strlen, strcpy, strcat, strcmp, memcpy)

int SHC_CDECL printf(const char *fmt, ...);
int SHC_CDECL sprintf(char *dst, const char *fmt, ...);
char *SHC_CDECL strncpy(char *dst, const char *src,
                        size_t count);
void *SHC_CDECL calloc(size_t count, size_t size);
void SHC_CDECL free(void *ptr);
#else
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif

// Stand-in stream descriptors recognized by address for stdout and stderr.
// Closing either flushes the underlying stream and leaves it open.
extern shc_file g_stdout_file;
extern shc_file g_stderr_file;

#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif

// Open or close a host stream. Native builds normalize backslashes in path to
// forward slashes before calling the host C library.
shc_file *SHC_CDECL stock_fopen(const char *path,
                                const char *mode);
int SHC_CDECL stock_fclose(shc_file *fp);

// Block and character stream I/O. Block calls return item counts and update
// SHC_IOEOF and SHC_IOERR on fp->flag.
int SHC_CDECL stock_fread(void *buf, int size, int count,
                          shc_file *fp);
int SHC_CDECL stock_fwrite(const void *buf, int size,
                           int count, shc_file *fp);
int SHC_CDECL stock_fputs(const char *str, shc_file *fp);
int SHC_CDECL stock_fputc(int ch, shc_file *fp);
int SHC_CDECL stock_flsbuf(int ch, shc_file *fp);
int SHC_CDECL stock_fflush(shc_file *fp);

// Seek (32-bit int offset widened to long on native hosts), query, or rewind a
// stream.
int SHC_CDECL stock_fseek(shc_file *fp, int offset,
                          int origin);
long SHC_CDECL stock_ftell(shc_file *fp);
void SHC_CDECL stock_rewind(shc_file *fp);

// Formatted output to stdout, an shc_file stream, or a character buffer.
int SHC_CDECL stock_printf(const char *fmt, ...);
int SHC_CDECL stock_fprintf(shc_file *fp, const char *fmt, ...);
int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...);

// Heap allocation wrappers. Callers release blocks through stock_free.
void *SHC_CDECL stock_malloc(unsigned int size);
void *SHC_CDECL stock_calloc(unsigned int count, unsigned int size);
void *SHC_CDECL stock_realloc(void *ptr, unsigned int size);
void SHC_CDECL stock_free(void *ptr);

// Terminate the process with status code. The int return type matches
// fatal_error, which returns stock_exit's result expression directly.
SHC_NORETURN int SHC_CDECL stock_exit(int code);

// Signal installation, temporary name generation (borrowing an internal static
// buffer until the next null-argument call when buf is null), environment
// lookup, process ID query, and file deletion. stock_signal accepts the
// Microsoft runtime's SHC_SIG* numbers and translates them on native hosts.
typedef void(SHC_CDECL *shcmdl_signal_handler)(int sig);
shcmdl_signal_handler SHC_CDECL stock_signal(int sig,
                                             shcmdl_signal_handler fn);
char *SHC_CDECL stock_tmpnam(char *buf);
char *SHC_CDECL stock_getenv(const char *name);
int SHC_CDECL stock_getpid(void);
int SHC_CDECL stock_unlink(const char *path);

#endif // SHCMDL_CRT_H
