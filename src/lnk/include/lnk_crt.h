// The C runtime as the linker calls it. A stock_ name is a function of the
// original's own C runtime, which the native build defines in
// native/runtime.c. The string functions keep their C names.
#ifndef LNK_CRT_H
#define LNK_CRT_H

#include "lnk_abi.h"

// Both versions use these declarations so VC4 and VC5 can compile the
// same sources without their respective C runtime headers.
#if defined(_MSC_VER)
unsigned int SHC_CDECL strlen(const char *);
int SHC_CDECL strcmp(const char *, const char *);
int SHC_CDECL strncmp(const char *, const char *, unsigned int);
char *SHC_CDECL strcpy(char *, const char *);
char *SHC_CDECL strncpy(char *, const char *, unsigned int);
char *SHC_CDECL strcat(char *, const char *);
void *SHC_CDECL memset(void *, int, unsigned int);
void *SHC_CDECL memcpy(void *, const void *, unsigned int);
int SHC_CDECL memcmp(const void *, const void *, unsigned int);
#ifndef NULL
#define NULL 0
#endif
#else
#include <stdlib.h>
#include <string.h>
#endif

// The head of VC5.0's FILE, which the inline getc and putc read and write. The
// C library's FILE runs on past it. flags holds STREAM_EOF and STREAM_ERROR.
typedef struct lnk_stream {
    unsigned char *ptr;
    int count;
    unsigned char *base;
    int flags;
} lnk_stream;

// The first six fields of the C library's struct tm, which stock_localtime
// returns. The month counts from 0, and the year from 1900.
typedef struct lnk_time {
    int second, minute, hour;
    int day, month, year;
} lnk_time;

LNK_RECORD_SIZE(lnk_stream, 16);

// A stream's flags at end of file and after an error.
#define STREAM_EOF 0x10
#define STREAM_ERROR 0x20

// The C library's standard streams, and its stdout alone. Code only passes
// stdout's address, so its FILE is declared as bytes.
extern lnk_stream stock_iob[];
extern char g_stock_stdout[];

// stock_process_id is the C library's getpid.
void *SHC_CDECL stock_malloc(unsigned long);
void SHC_CDECL stock_free(void *);
#if defined(_MSC_VER)
void *SHC_CDECL stock_realloc(void *, unsigned long);
#endif
void SHC_CDECL stock_exit(int);
const char *SHC_CDECL stock_getenv(const char *);
int SHC_CDECL stock_process_id(void);
int SHC_CDECL stock_toupper(int);

// A stream passed as void * is the C library's FILE.
void *SHC_CDECL stock_fopen(const char *, const char *);
int SHC_CDECL stock_fclose(void *);
unsigned int SHC_CDECL stock_fread(void *, unsigned int, unsigned int, void *);
unsigned int SHC_CDECL stock_fwrite(const void *, unsigned int, unsigned int,
                                    void *);
// stock_fseek's origin for an offset from the file's start.
#define FILE_START 0
int SHC_CDECL stock_fseek(void *, int, int);
int SHC_CDECL stock_ftell(void *);
void SHC_CDECL stock_rewind(void *);
int SHC_CDECL stock_fgetc(lnk_stream *);
int SHC_CDECL stock_fputc(int, void *);
// What VC5.0's getc and putc call once a stream's buffer is spent.
int SHC_CDECL stock_filbuf(lnk_stream *);
int SHC_CDECL stock_flsbuf(int, lnk_stream *);
int SHC_CDECL stock_printf(const char *, ...);
int SHC_CDECL stock_fprintf(void *, const char *, ...);
int SHC_CDECL stock_sprintf(char *, const char *, ...);

// stock_access's modes: the file exists, or it may be written.
#define FILE_EXISTS 0
#define FILE_WRITABLE 2
int SHC_CDECL stock_access(const char *, int);
// The errno a failed stock_access leaves, which its callers read at once.
// In the originals it is the C library's errno, which a success leaves as
// it was. The native stock_access sets it to 0 after a success. FILE_MISSING
// is ENOENT, for a file that doesn't exist.
#define FILE_MISSING 2
extern int g_access_status;
int SHC_CDECL stock_remove(const char *);
int SHC_CDECL stock_unlink(const char *);
int SHC_CDECL stock_rename(const char *, const char *);
// stock_getdcwd is _getdcwd: the working directory of a drive, 1 for A.
char *SHC_CDECL stock_getcwd(char *, int);
char *SHC_CDECL stock_getdcwd(int, char *, int);

// time and localtime, with time_t as long.
long SHC_CDECL stock_time(long *);
lnk_time *SHC_CDECL stock_localtime(const long *);

#endif // LNK_CRT_H
