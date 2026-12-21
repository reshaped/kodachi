// The C runtime as SHCPRM calls it: the stock_ functions, the two standard
// streams and the character tests. The original binds the stock_ names to
// its own C runtime. standalone/shcprm_crt_bridge.c defines them for the
// Windows and native builds.
#ifndef SHCPRM_CRT_H
#define SHCPRM_CRT_H

#include "shcprm_types.h"

// The string functions the original's compilers expand in place.
#if defined(_MSC_VER)
unsigned int SHC_CDECL strlen(const char *);
char *SHC_CDECL strcpy(char *, const char *);
char *SHC_CDECL strcat(char *, const char *);
int SHC_CDECL strcmp(const char *, const char *);
int SHC_CDECL memcmp(const void *, const void *, unsigned int);
void *SHC_CDECL memset(void *, int, unsigned int);
#pragma intrinsic(strlen, strcpy, strcat, strcmp, memcmp, memset)
#else
#include <string.h>
#endif

// SHCPRM_IS_TEXT(s, text, size) is nonzero when the string s is text, whose
// size counts its NUL. Before R04, the original compares with memcmp, which
// VC4.1 expands to REPE CMPSB. REPE CMPSB reads no byte past s's NUL, since
// it stops at the first byte that differs. C's memcmp may read all size
// bytes. The native build compares with strcmp, as R04 and later do.
#if SHC_RELEASE < 5104 && defined(_MSC_VER)
#define SHCPRM_IS_TEXT(s, text, size) (memcmp((s), (text), (size)) == 0)
#else
#define SHCPRM_IS_TEXT(s, text, size) (strcmp((s), (text)) == 0)
#endif

// SHCPRM's stdout and stderr. A stock_ function given the address of
// either uses the C runtime's own stream in its place.
extern shc_file g_stdout_file;
extern shc_file g_stderr_file;

// The Microsoft C runtime's locale state, which its character tests read.
// The longest character, in bytes.
extern int g_mb_cur_max;
// Each character's classes, SHCPRM_CTYPE_ bits.
extern const unsigned short *g_pctype;
// Each byte's double-byte classes. The first entry is EOF's, so a byte
// indexes the table at byte + 1.
extern const unsigned char g_mbctype[];

// The bit of g_mbctype that marks a double-byte character's lead byte.
#define SHCPRM_MBCS_LEAD 4

// The classes of g_pctype, as the C runtime's ctype.h numbers them.
#define SHCPRM_CTYPE_UPPER 0x01
#define SHCPRM_CTYPE_LOWER 0x02
#define SHCPRM_CTYPE_DIGIT 0x04
#define SHCPRM_CTYPE_SPACE 0x08
#define SHCPRM_CTYPE_HEX 0x80
#define SHCPRM_CTYPE_ALPHA (0x100 | SHCPRM_CTYPE_UPPER | SHCPRM_CTYPE_LOWER)

// The C runtime's character tests, as its ctype.h expands them. A multibyte
// locale asks stock_isctype, and any other reads g_pctype.
#define SHCPRM_IS_CLASS(c, classes)                                            \
    (g_mb_cur_max > 1 ? stock_isctype((int)(c), (classes))                     \
                      : (int)(g_pctype[(int)(c)] & (classes)))
#define SHCPRM_ISUPPER(c) SHCPRM_IS_CLASS(c, SHCPRM_CTYPE_UPPER)
#define SHCPRM_ISLOWER(c) SHCPRM_IS_CLASS(c, SHCPRM_CTYPE_LOWER)
#define SHCPRM_ISDIGIT(c) SHCPRM_IS_CLASS(c, SHCPRM_CTYPE_DIGIT)
#define SHCPRM_ISSPACE(c) SHCPRM_IS_CLASS(c, SHCPRM_CTYPE_SPACE)
#define SHCPRM_ISXDIGIT(c) SHCPRM_IS_CLASS(c, SHCPRM_CTYPE_HEX)
#define SHCPRM_ISALPHA(c) SHCPRM_IS_CLASS(c, SHCPRM_CTYPE_ALPHA)
#define SHCPRM_ISALNUM(c)                                                      \
    SHCPRM_IS_CLASS(c, SHCPRM_CTYPE_ALPHA | SHCPRM_CTYPE_DIGIT)

// Whether byte lies below 0x80. A character test given any other byte reads
// g_pctype below its start, since plain char is signed.
#define SHCPRM_IS_ASCII(byte) ((unsigned int)(int)(byte) < 0x80U)

// stock_fseek's origins, as the C runtime's stdio.h numbers them.
#define SHCPRM_SEEK_SET 0
#define SHCPRM_SEEK_END 2

// The Microsoft C runtime's getc, as its stdio.h expands it.
#define SHCPRM_GETC(fp)                                                        \
    (((fp)->cnt = (fp)->cnt - 1) >= 0 ? (int)(unsigned char)(*(fp)->ptr++)     \
                                      : stock_filbuf(fp))

// SHCPRM_ACCESS_UNLESS_EMPTY(path, mode) is stock_access(path, mode), or -1
// when path is empty. VC4.1 builds R10 to R03 only with this conditional
// expression, and VC6 builds R08, R11 and R13 only with it. With the test
// spelled path[0] == '\0' || stock_access(path, mode) != 0, VC4.1 drops the
// MOV EAX,-1 that the original puts between its CMP of path[0] and the JE.
// VC6 then tests the result with TEST EAX,EAX, where the original compares
// it with EBX, which holds 0. R04 builds either.
#define SHCPRM_ACCESS_UNLESS_EMPTY(path, mode)                                 \
    ((path)[0] != '\0' ? stock_access((path), (mode)) : -1)

// The stock_ functions, each the C runtime's function of that name.
shc_file *SHC_CDECL stock_fopen(const char *, const char *);
int SHC_CDECL stock_fclose(shc_file *);
SHC_NORETURN void SHC_CDECL stock_exit(int);
void SHC_CDECL stock_free(void *);
void *SHC_CDECL stock_malloc(int);
int SHC_CDECL stock_strncmp(const char *, const char *, unsigned int);
char *SHC_CDECL stock_strncpy(char *, const char *, unsigned int);
char *SHC_CDECL stock_strncat(char *, const char *, unsigned int);
char *SHC_CDECL stock_getenv(const char *);
int SHC_CDECL stock_fputs(const char *, shc_file *);
int SHC_CDECL stock_fprintf(shc_file *, const char *, ...);
int SHC_CDECL stock_fputc(int, shc_file *);
int SHC_CDECL stock_fflush(shc_file *);
long SHC_CDECL stock_time(long *);
char *SHC_CDECL stock_ctime(const long *);
int SHC_CDECL stock_sprintf(char *, const char *, ...);
int SHC_CDECL stock_sscanf(const char *, const char *, ...);
int SHC_CDECL stock_toupper(int);
int SHC_CDECL stock_tolower(int);
int SHC_CDECL stock_isctype(int, int);
int SHC_CDECL stock_filbuf(shc_file *);
int SHC_CDECL stock_fseek(shc_file *, long, int);
long SHC_CDECL stock_ftell(shc_file *);
void SHC_CDECL stock_rewind(shc_file *);
char *SHC_CDECL stock_fgets(char *, int, shc_file *);
int SHC_CDECL stock_atoi(const char *);
int SHC_CDECL stock_fread(void *, int, int, shc_file *);
unsigned int SHC_CDECL stock_fwrite(const void *, unsigned int, unsigned int,
                                    shc_file *);
int SHC_CDECL stock_getpid(void);
int SHC_CDECL stock_remove(const char *);
int SHC_CDECL stock_access(const char *, int);
int SHC_CDECL stock_mkdir(const char *);
int SHC_CDECL stock_system(const char *);
char *SHC_CDECL stock_tmpnam(char *);
void *(SHC_CDECL *SHC_CDECL stock_signal(int, void(SHC_CDECL *)(int)))(int);

#endif // SHCPRM_CRT_H
