// SHCPEP's calls to the Microsoft C runtime. The native build supplies
// the stock_ functions in standalone/shcpep_crt_bridge.c.
#ifndef SHCPEP_CRT_H
#define SHCPEP_CRT_H

#include "shcpep_types.h"

// The Windows build enables these intrinsics.
#if defined(_MSC_VER)
int SHC_CDECL abs(int);
unsigned int SHC_CDECL strlen(const char *);
char *SHC_CDECL strcpy(char *, const char *);
char *SHC_CDECL strcat(char *, const char *);
int SHC_CDECL strcmp(const char *, const char *);
void *SHC_CDECL memcpy(void *, const void *, unsigned int);
void *SHC_CDECL memset(void *, int, unsigned int);
#pragma intrinsic(abs, strlen, strcpy, strcat, strcmp, memcpy, memset)
#else
#include <stdlib.h>
#include <string.h>
#endif

// The bridge recognizes the two standard streams by address.
extern shc_file g_stdout_file;
extern shc_file g_stderr_file;

// The stock_ functions follow their runtime namesakes. On macOS and
// Linux a backslash in a path separates directories.
shc_file *SHC_CDECL stock_fopen(const char *path,
                                const char *mode);
int SHC_CDECL stock_unlink(const char *path);

// The bridge returns -1 for a null stream. Windows closes stdout and
// stderr. On macOS and Linux a close only flushes those streams, so
// later writes can still reach them.
int SHC_CDECL stock_fclose(shc_file *fp);

// Both block calls return item counts. The native bridge also updates
// the SHC_IOEOF and SHC_IOERR bits that read_file_bytes tests.
int SHC_CDECL stock_fread(void *buf, int size, int count,
                          shc_file *fp);
int SHC_CDECL stock_fwrite(const void *buf, int size,
                           int count, shc_file *fp);
void SHC_CDECL stock_rewind(shc_file *fp);
int SHC_CDECL stock_fflush(shc_file *fp);
int SHC_CDECL stock_fputs(const char *s, shc_file *fp);
int SHC_CDECL stock_fputc(int ch, shc_file *fp);
int SHC_CDECL stock_printf(const char *fmt, ...);
int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...);

void *SHC_CDECL stock_malloc(unsigned int size);
void *SHC_CDECL stock_calloc(unsigned int count, unsigned int size);
void SHC_CDECL stock_free(void *ptr);

// R26 and R28 use only the length of the result. A null buf borrows
// a static buffer until the next such call. The POSIX name has the
// form /tmp/shcpep_PID_N, with N counting calls from 1.
char *SHC_CDECL stock_tmpnam(char *buf);
int SHC_CDECL stock_getpid(void);

// Borrow the value from the environment. If no exact name matches,
// the native build also accepts a unique match ignoring case for SHCPU
// and names starting with SHC_ or SHCPP_.
char *SHC_CDECL stock_getenv(const char *name);

// sig uses the Microsoft runtime's numbering. The native bridge maps
// SIGINT, SIGILL, SIGSEGV and SIGABRT to the host's signals and skips
// SIGBREAK, which has no POSIX counterpart.
typedef void(SHC_CDECL *shcpep_signal_handler)(int sig);
shcpep_signal_handler SHC_CDECL stock_signal(int sig,
                                             shcpep_signal_handler fn);
SHC_NORETURN void SHC_CDECL stock_exit(int code);

#endif // SHCPEP_CRT_H
