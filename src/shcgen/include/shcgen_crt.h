// C runtime surface for SHCGEN: the compiler's intrinsics, the part of the
// Win32 FILE that SHCGEN reads, and the stock_ calls. The original links the
// Microsoft CRT for those. standalone/shcgen_crt_bridge.c implements them for
// the native build, which translates DOS paths and wraps each host stream.
#ifndef SHCGEN_CRT_H
#define SHCGEN_CRT_H

#include "shc_abi.h"

// A zero in the Windows map's [names] section emits this declaration.
// Declare the tag here first so VC4 sees a familiar name each time and
// leaves its identifier count alone.
struct shc_no_names;

// Keep the intrinsic signatures visible to the Windows compilers. The
// native declarations use the host's size_t for lengths and byte counts.
#if defined(_MSC_VER)
int SHC_CDECL abs(int n);
unsigned int SHC_CDECL strlen(const char *str);
char *SHC_CDECL strcpy(char *dst, const char *src);
char *SHC_CDECL strcat(char *dst, const char *src);
int SHC_CDECL strncmp(const char *a, const char *b,
                      unsigned int count);
int SHC_CDECL strcmp(const char *a, const char *b);
void *SHC_CDECL memset(void *dst, int ch,
                       unsigned int count);
#pragma intrinsic(abs, strlen, strcpy, strcat, strcmp, memset)
#else
#include <stdlib.h>
#include <string.h>
#endif

// var gets val in the native build alone; the original leaves it unset.
#if !defined(_MSC_VER)
#define SHCGEN_HOST_INIT(var, val) ((var) = (val))
#else
#define SHCGEN_HOST_INIT(var, val) ((void)0)
#endif

// Stream flags in shcgen_file.
#define SHC_IOEOF 0x10 // The stream reached its end.
#define SHC_IOERR 0x20 // A read or write failed.

typedef struct shcgen_file shcgen_file;

// Only this prefix of the Win32 FILE is visible to the generator.
struct shcgen_file {
    char *ptr;
    int cnt;
    char *base;
    int flag; // The native bridge copies its stream's EOF and error here.
    int fd;
};

// Stand-ins for stdout and stderr, which the release images take from the
// CRT's _iob. The native bridge tells the streams apart by these addresses.
extern shcgen_file g_stdout_file;
extern shcgen_file g_stderr_file;

#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif

// Open path in mode. Return the stream, which the caller owns until
// stock_fclose, or null on failure.
shcgen_file *SHC_CDECL stock_fopen(const char *path,
                                   const char *mode);

// Close fp and return 0, or -1 on failure or for a null fp. The native build
// only flushes the standard streams, where MSVC closes them.
int SHC_CDECL stock_fclose(shcgen_file *fp);

// Read or write count items of size bytes, and return the items moved.
// read_file_bytes reads items of one byte, so it sees a short read.
// write_file_bytes writes one item, so a short write returns 0.
int SHC_CDECL stock_fread(void *buf, int size, int count,
                          shcgen_file *fp);
int SHC_CDECL stock_fwrite(const void *buf, int size,
                           int count, shcgen_file *fp);

// Write s without its NUL, or one character. Return EOF on failure.
int SHC_CDECL stock_fputs(const char *s, shcgen_file *fp);
int SHC_CDECL stock_fputc(int ch, shcgen_file *fp);

// Flush fp, or move it offset bytes from origin, a SEEK_ value, and return 0,
// or another value on failure. stock_rewind moves it to its start and clears
// its error flag.
int SHC_CDECL stock_fflush(shcgen_file *fp);
int SHC_CDECL stock_fseek(shcgen_file *fp, int offset,
                          int origin);
void SHC_CDECL stock_rewind(shcgen_file *fp);

// Write the formatted text and a trailing NUL to dst, which the caller makes
// large enough. Return the characters written before the NUL, or a negative
// error.
int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...);

// The C library's malloc, calloc and free. Byte counts are unsigned int, as
// in the original, and the native build widens them to size_t. stock_malloc
// and stock_calloc return null on failure. What they return is freed only by
// stock_free.
void *SHC_CDECL stock_malloc(unsigned int size);
void *SHC_CDECL stock_calloc(unsigned int count, unsigned int size);
void SHC_CDECL stock_free(void *ptr);

// Compare up to n bytes as unsigned characters, stopping at a NUL.
int SHC_CDECL stock_strncmp(const char *a, const char *b,
                            unsigned int n);

// Flush the CRT's streams and exit with code.
SHC_NORETURN void SHC_CDECL stock_exit(int code);

// Install handler for sig, an SHC_SIG* number. Return the old handler, or
// SIG_ERR on failure. The native build has no SHC_SIGBREAK: for that, or any
// other number it doesn't know, it changes nothing and returns SIG_DFL.
typedef void(SHC_CDECL *shcgen_signal_handler)(int sig);
shcgen_signal_handler SHC_CDECL
stock_signal(int sig, shcgen_signal_handler handler);

// The native name is /tmp/shcgen_PID_N, with N counting this process's
// calls from 1. A null buf returns a static buffer. Only R26's and R28's
// make_temp_file_name call it, for the name's length alone.
char *SHC_CDECL stock_tmpnam(char *buf);

// Return name's value, which the environment owns, or null when it is
// unset.
char *SHC_CDECL stock_getenv(const char *name);

// Return the process ID.
int SHC_CDECL stock_getpid(void);

// Delete the file at path. Return 0, or -1 on failure.
int SHC_CDECL stock_unlink(const char *path);

#endif // SHCGEN_CRT_H
