// SHCASM's calls to the Microsoft C runtime. The native build supplies the
// stock_ functions in standalone/shcasm_crt_bridge.c.
#ifndef SHCASM_CRT_H
#define SHCASM_CRT_H

#include "shcasm_types.h"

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

// The string and memory functions, for a function that R26 and R28 build
// unoptimized. Those two call the runtime there, and the other releases use the
// intrinsics.
#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
#define SHCASM_STRCPY stock_strcpy
#define SHCASM_STRCAT stock_strcat
#define SHCASM_STRLEN stock_strlen
#define SHCASM_STRCMP stock_strcmp
#define SHCASM_MEMCPY stock_memcpy
#else
#define SHCASM_STRCPY strcpy
#define SHCASM_STRCAT strcat
#define SHCASM_STRLEN strlen
#define SHCASM_STRCMP strcmp
#define SHCASM_MEMCPY memcpy
#endif

// Copy one instruction record, with the pointers to its operands.
#define SHCASM_COPY_RECORD(dst, src)                                           \
    SHCASM_MEMCPY((dst), (src), sizeof(shcasm_inst_record))

// The bridge recognizes the two standard streams by address.
extern shc_file g_stdout_file;
extern shc_file g_stderr_file;

// The stock_ functions follow their runtime namesakes. On macOS and Linux a
// backslash in a path separates directories.
shc_file *SHC_CDECL stock_fopen(const char *path,
                                const char *mode);

// The bridge returns -1 for a null stream. Windows closes stdout and stderr. On
// macOS and Linux a close only flushes those two, so later writes still reach
// them.
int SHC_CDECL stock_fclose(shc_file *fp);
int SHC_CDECL stock_fflush(shc_file *fp);

// The calls below that read, write or seek leave the stream's SHC_IOEOF and
// SHC_IOERR bits in fp->flag, which read_file_bytes tests. The native bridge
// sets them there. stock_fread and stock_fwrite return a count of items.
char *SHC_CDECL stock_fgets(char *buf, int max_count,
                            shc_file *fp);
int SHC_CDECL stock_fputc(int ch, shc_file *fp);
int SHC_CDECL stock_fputs(const char *s, shc_file *fp);
int SHC_CDECL stock_fread(void *buf, int size, int count,
                          shc_file *fp);
int SHC_CDECL stock_fwrite(const void *buf, int size,
                           int count, shc_file *fp);
int SHC_CDECL stock_fseek(shc_file *fp, int offset,
                          int origin);
void SHC_CDECL stock_rewind(shc_file *fp);
int SHC_CDECL stock_printf(const char *fmt, ...);
int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...);

void *SHC_CDECL stock_malloc(unsigned int size);
void *SHC_CDECL stock_calloc(unsigned int count, unsigned int size);
void SHC_CDECL stock_free(void *ptr);
void *SHC_CDECL stock_memcpy(void *dst, const void *src,
                             unsigned int n);
int SHC_CDECL stock_memcmp(const void *a, const void *b,
                           unsigned int n);
char *SHC_CDECL stock_strcpy(char *dst, const char *src);
char *SHC_CDECL stock_strncpy(char *dst, const char *src,
                              unsigned int n);
char *SHC_CDECL stock_strcat(char *dst, const char *src);
int SHC_CDECL stock_strcmp(const char *a, const char *b);
unsigned int SHC_CDECL stock_strlen(const char *s);

// Write rel_path's full path to abs_buf, which holds max_len bytes, and return
// abs_buf. Return null where the path doesn't fit. The native build writes a
// path on drive Z: with backslashes, for the .LINE directives and the debug
// records that name it.
char *SHC_CDECL stock_fullpath(char *abs_buf,
                               const char *rel_path,
                               unsigned int max_len);

// R26 and R28 use only the length of the result. A null buf borrows a static
// buffer until the next such call. The native name is /tmp/shcasm_PID_N, with N
// counting calls from 1.
char *SHC_CDECL stock_tmpnam(char *buf);
int SHC_CDECL stock_getpid(void);

// Borrow the value from the environment. If no exact name matches, the native
// build also accepts a unique match ignoring case for SHCPU and names starting
// with SHC_ or SHCPP_.
char *SHC_CDECL stock_getenv(const char *name);
int SHC_CDECL stock_unlink(const char *path);

// sig uses the Microsoft runtime's numbering. The native bridge maps SIGINT,
// SIGILL, SIGSEGV and SIGABRT to the host's signals and skips SIGBREAK, which
// has no POSIX counterpart.
typedef void(SHC_CDECL *shcasm_signal_handler)(int sig);
shcasm_signal_handler SHC_CDECL stock_signal(int sig,
                                             shcasm_signal_handler fn);

// VC6 builds the originals of r03/iop.c, R04 to R13, only where stock_exit may
// return: each has its epilogue after the call.
#ifdef SHCASM_NO_NORETURN_EXIT
void SHC_CDECL stock_exit(int code);
#else
SHC_NORETURN void SHC_CDECL stock_exit(int code);
#endif

#endif // SHCASM_CRT_H
