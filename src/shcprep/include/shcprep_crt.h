// The C runtime as SHCPREP calls it: the stock_ functions, the two
// standard streams and the multibyte table. The original binds the stock_
// names to its own C runtime. standalone/shcprep_crt_bridge.c defines
// every one but stock_strncat for the Windows build and the native
// build.
#ifndef SHCPREP_CRT_H
#define SHCPREP_CRT_H

#include "shcprep_types.h"

// The Windows build enables these intrinsics.
#if defined(_MSC_VER)
int SHC_CDECL abs(int);
unsigned int SHC_CDECL strlen(const char *);
char *SHC_CDECL strcpy(char *, const char *);
char *SHC_CDECL strcat(char *, const char *);
int SHC_CDECL strcmp(const char *, const char *);
int SHC_CDECL memcmp(const void *, const void *, unsigned int);
void *SHC_CDECL memcpy(void *, const void *, unsigned int);
void *SHC_CDECL memset(void *, int, unsigned int);
#pragma intrinsic(abs, strlen, strcpy, strcat, strcmp, memcmp, memcpy, memset)
#else
#include <stdlib.h>
#include <string.h>
#endif

// A byte's multibyte classes are at byte + 1. Entry zero belongs to EOF.
// The native table has the C locale's values, all zero.
extern unsigned char g_mbctype_table[257];
#define SHCPREP_MBCTYPE_LEAD 0x04

// The bridge recognizes these streams by address. Closing either
// flushes it and leaves it open.
extern shc_file g_stdout_file;
extern shc_file g_stderr_file;

// Write ch as the Microsoft runtime's putchar does. The native build
// leaves cnt at zero so every call goes through stock_flsbuf.
#define SHCPREP_PUTCHAR(ch)                                                    \
    (--g_stdout_file.cnt >= 0                                                  \
         ? (int)(unsigned char)(*g_stdout_file.ptr++ = (char)(ch))             \
         : stock_flsbuf((int)(ch), &g_stdout_file))

#define SHCPREP_SEEK_SET 0
#define SHCPREP_SEEK_END 2

// The stock_ functions follow their C runtime namesakes. The native
// build takes a backslash in a path as a slash. There a path opened to
// read may differ in case from the file, and a directory doesn't open.
// The native stock_fopen returns null for a null path.
shc_file *SHC_CDECL stock_fopen(const char *path,
                                const char *mode);
int SHC_CDECL stock_remove(const char *path);

// The include stack can seek before testing a reopened stream. The
// bridge's stock_fseek and stock_fclose return -1 for a null stream,
// where the original's runtime faults.
int SHC_CDECL stock_fseek(shc_file *fp, long offset,
                          int origin);
int SHC_CDECL stock_fclose(shc_file *fp);
// Return the byte offset of a binary stream. A text stream returns what
// the Microsoft runtime's ftell does, which takes each newline in its
// buffer for CR LF. So a bare LF can shift the position saved for a
// reopened include file.
long SHC_CDECL stock_ftell(shc_file *fp);
void SHC_CDECL stock_rewind(shc_file *fp);

// On native text streams stock_fgets folds CR LF into LF and treats
// Ctrl-Z as EOF. stock_fwrite expands every LF to CR LF, even in the
// binary fields of a listing record. Both block calls count items.
int SHC_CDECL stock_fread(void *buf, int size, int count,
                          shc_file *fp);
int SHC_CDECL stock_fwrite(const void *buf, int size,
                           int count, shc_file *fp);
char *SHC_CDECL stock_fgets(char *buf, int max_len,
                            shc_file *fp);
int SHC_CDECL stock_fputs(const char *str, shc_file *fp);
int SHC_CDECL stock_fputc(int ch, shc_file *fp);
int SHC_CDECL stock_flsbuf(int ch, shc_file *fp);
int SHC_CDECL stock_fflush(shc_file *fp);
int SHC_CDECL stock_printf(const char *fmt, ...);
int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...);

void *SHC_CDECL stock_malloc(unsigned int size);
void *SHC_CDECL stock_calloc(unsigned int count, unsigned int size);
void SHC_CDECL stock_free(void *ptr);
char *SHC_CDECL stock_strncpy(char *dst, const char *src,
                              unsigned int n);
int SHC_CDECL stock_strncmp(const char *a, const char *b,
                            unsigned int n);
#if defined(_MSC_VER)
char *SHC_CDECL stock_strncat(char *dst, const char *src,
                              unsigned int n);
#endif

// A null buf borrows the runtime's buffer until the next such call.
// make_temp_name uses only the length of the name.
char *SHC_CDECL stock_tmpnam(char *buf);

// If SHC_*, SHCPP_* or SHCPU is unset, the native build also accepts a
// unique match in another case.
char *SHC_CDECL stock_getenv(const char *name);
int SHC_CDECL stock_getpid(void);
// Install fn for sig and return the handler it replaces, as signal does.
// sig is one of the Microsoft runtime's numbers, SHC_SIGINT and the rest.
// The native build maps them to the host's. It installs nothing for
// SHC_SIGBREAK, which POSIX lacks, and returns null for it.
typedef void(SHC_CDECL *shcprep_signal_handler)(int sig);
shcprep_signal_handler SHC_CDECL stock_signal(int sig,
                                              shcprep_signal_handler fn);
SHC_NORETURN void SHC_CDECL stock_exit(int code);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(SHC_OFFSETOF(shc_file, ptr) == 0x00 &&
                      SHC_OFFSETOF(shc_file, cnt) == 0x04,
                  shcprep_stdout_layout);
#endif

#endif // SHCPREP_CRT_H
