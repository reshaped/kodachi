// SHCFRT calls the Microsoft C runtime through the stock_ names and shares
// low-level byte, string, and endian helpers across its subsystems.
// standalone/shcfrt_crt_bridge.c supplies the stock_ wrappers for native
// builds.
#ifndef SHCFRT_CRT_H
#define SHCFRT_CRT_H

#include "shcfrt_types.h"

// The Windows build enables these compiler intrinsics directly.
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

// Multibyte character class table indexed by byte + 1 (entry 0 belongs to
// EOF). The native C-locale table holds zeros so no byte tests as a lead
// byte.
extern unsigned char g_mbctype_table[257];
#define SHCFRT_MBCTYPE_LEAD 0x04

// Stand-in stream descriptors recognized by address for stdout and stderr.
// Closing either flushes the underlying stream and leaves it open.
extern shc_file g_stdout_file;
extern shc_file g_stderr_file;

// Write ch as the Microsoft runtime's putchar macro does. Native builds keep
// cnt at zero so every character routes through stock_flsbuf.
#define SHCFRT_PUTCHAR(ch)                                                     \
    (--g_stdout_file.cnt >= 0                                                  \
         ? (int)(unsigned char)(*g_stdout_file.ptr++ = (char)(ch))             \
         : stock_flsbuf((int)(ch), &g_stdout_file))

#define SHCFRT_SEEK_SET 0
#define SHCFRT_SEEK_CUR 1
#define SHCFRT_SEEK_END 2

// Open or remove a host file. Native builds normalize backslashes to slashes,
// and mode "r" retries a missing path using a unique case-insensitive match.
// From R03 on, g_open_mode_r switches source opens to "rb".
shc_file *SHC_CDECL stock_fopen(const char *path,
                                const char *mode);
int SHC_CDECL stock_remove(const char *path);

// Position or close a stream. Popping a closed ancestor on the #include stack
// seeks before testing whether stock_fopen succeeded; native builds return -1
// on a null stream rather than faulting.
int SHC_CDECL stock_fseek(shc_file *fp, long offset,
                          int origin);
int SHC_CDECL stock_fclose(shc_file *fp);
long SHC_CDECL stock_ftell(shc_file *fp);
void SHC_CDECL stock_rewind(shc_file *fp);

// Block and text stream I/O. On native text streams stock_fgets folds CR LF
// into LF and stops at Ctrl-Z, while stock_fwrite expands LF to CR LF. Both
// block calls return item counts and synchronize SHC_IOEOF and SHC_IOERR on
// fp->flag.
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

// Heap allocation and bounded string primitives. Callers own blocks returned
// by stock_malloc and stock_calloc and release them via stock_free.
void *SHC_CDECL stock_malloc(unsigned int size);
void *SHC_CDECL stock_calloc(unsigned int count, unsigned int size);
void SHC_CDECL stock_free(void *ptr);
char *SHC_CDECL stock_strncpy(char *dst, const char *src,
                              unsigned int n);
int SHC_CDECL stock_strncmp(const char *a, const char *b,
                            unsigned int n);

// Temporary name, environment lookup, process ID, signals, and termination.
// A null buf to stock_tmpnam borrows the runtime's static buffer until the
// next such call. stock_getenv accepts a unique case-insensitive fallback on
// native hosts when SHC_* or SHCPP_* is unset in exact uppercase.
char *SHC_CDECL stock_tmpnam(char *buf);
char *SHC_CDECL stock_getenv(const char *name);
int SHC_CDECL stock_getpid(void);
typedef void(SHC_CDECL *shcfrt_signal_handler)(int sig);
shcfrt_signal_handler SHC_CDECL
stock_signal(int sig, shcfrt_signal_handler handler);
SHC_NORETURN void SHC_CDECL stock_exit(int code);

// Clear or copy count four-byte words (4 * count bytes), even when clearing or
// copying records that contain wider host pointers. copy_dwords takes src
// first and copies forward one byte at a time.
void SHC_CDECL zero_dwords(void *dst, int count);
void SHC_CDECL copy_dwords(const void *src, void *dst,
                           int count);

// Copy n bytes from src to dst across potentially overlapping ranges and
// return dst.
void *SHC_CDECL c_memmove(void *dst, const void *src,
                          unsigned int n);

// Return a new copy of len bytes from src, padded with NULs to a multiple of
// four. When len is already a multiple of four, no NUL follows. A failed
// allocation reports SHC_MSG_MEMORY_OVERFLOW through fatal_macro_error, and
// ends in fatal_exit(SHC_STAGE_STATUS_FATAL).
char *SHC_CDECL alloc_aligned_copy(int len, const char *src);

// Return 0 when the len1 bytes at s1 match the len2 bytes at s2 byte-for-byte,
// and 1 otherwise.
int SHC_CDECL compare_sized_strings(int len1, int len2,
                                    const char *s1,
                                    const char *s2);

// Return a pointer into haystack at the first occurrence of needle, or null
// when needle is absent or empty.
const char *SHC_CDECL find_substring(const char *haystack,
                                     const char *needle);

// Copy NUL-terminated src (including its trailing NUL) to dst using a signed
// 16-bit index, and return 0. src must be shorter than 32767 bytes.
int SHC_CDECL copy_path_string(char *dst, const char *src);

// Reverse the two or four bytes at src into dst and return 0. Either pointer
// may be unaligned, and dst may alias src.
short SHC_CDECL bswap16_to_ptr(const void *src, void *dst);
short SHC_CDECL bswap32_to_ptr(const void *src, void *dst);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shc_file) == 0x20 &&
                      SHC_OFFSETOF(shc_file, ptr) == 0x00 &&
                      SHC_OFFSETOF(shc_file, cnt) == 0x04 &&
                      SHC_OFFSETOF(shc_file, flag) == 0x0c &&
                      sizeof(shc_temp_slot) == 0x08,
                  shcfrt_crt_layout);
#endif

#endif // SHCFRT_CRT_H
