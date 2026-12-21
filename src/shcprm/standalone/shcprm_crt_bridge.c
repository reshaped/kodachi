// Give SHCPRM its C runtime: the stock_* functions, the ctype tables, the
// two standard streams and main. stock_isctype reads this file's g_pctype in
// both builds. In the Windows build, every other stock_* function calls the
// Microsoft C runtime. The native build uses libc and POSIX instead. It
// reads text files as DOS text and turns a path's backslashes into slashes.
#if !defined(_MSC_VER)
#define _XOPEN_SOURCE 600
#endif

#include "shc_dos_env.h"
#include "shcprm_crt.h"
#include "shcprm_driver.h"

#include <ctype.h>
#include <limits.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_MSC_VER)
#include <direct.h>
#include <io.h>
#include <process.h>
#else
#include <sys/stat.h>
#include <unistd.h>

#include "shc_dos_input.h"
#include "shc_dos_text.h"
#endif

// SHCPRM's code names stdout and stderr by these two. shcprm_unwrap_fp turns
// each into the host's stream.
shc_file g_stdout_file;
shc_file g_stderr_file;

// The C runtime's character classes, which g_pctype points into. R26 indexes
// _pctype with a signed char, so bytes 0x80 to 0xff read the 128 entries
// before it. This table holds those entries too, so the reads stay in
// bounds. In R26, the entries for bytes 0xfb to 0xfe lie on two pointers.
// Here they hold the classes R26 reads from those pointers. Each is a
// letter (0x100) of neither case, and 0xfb and 0xfd are hex digits (0x80)
// as well. Byte 0xf7 reads the count shcprm_count_stream_event keeps. The
// other bytes above 0x7f read 0.
//
// SHCPRM_PCTYPE_ORIGIN is the index of g_pctype[0] in this table, after
// one entry for each negative signed char.
#define SHCPRM_PCTYPE_ORIGIN 128

static unsigned short s_pctype_backing[384];

#define SHCPRM_CTYPE_PUNCT 0x10
#define SHCPRM_CTYPE_CONTROL 0x20
#define SHCPRM_CTYPE_BLANK 0x40
#define SHCPRM_CTYPE_CASELESS 0x100

// At process startup the locale is C. Map its ASCII classes to the bits
// the Microsoft CRT uses, then reproduce the four R26 pointer reads.
static void shcprm_init_pctype(void)
{
    unsigned short *classes = s_pctype_backing + SHCPRM_PCTYPE_ORIGIN;
    int c;

    for (c = 0; c < 128; c++) {
        classes[c] = (isupper(c) ? SHCPRM_CTYPE_UPPER : 0) |
                     (islower(c) ? SHCPRM_CTYPE_LOWER : 0) |
                     (isdigit(c) ? SHCPRM_CTYPE_DIGIT : 0) |
                     (isspace(c) ? SHCPRM_CTYPE_SPACE : 0) |
                     (ispunct(c) ? SHCPRM_CTYPE_PUNCT : 0) |
                     (iscntrl(c) ? SHCPRM_CTYPE_CONTROL : 0) |
                     (c == ' ' ? SHCPRM_CTYPE_BLANK : 0) |
                     (isxdigit(c) ? SHCPRM_CTYPE_HEX : 0);
    }
    classes[-5] = classes[-3] = SHCPRM_CTYPE_CASELESS | SHCPRM_CTYPE_HEX;
    classes[-4] = classes[-2] = SHCPRM_CTYPE_CASELESS;
#if CHAR_MIN == 0
    memcpy(classes + 128, s_pctype_backing, 128 * sizeof(*classes));
#endif
}

const unsigned short *g_pctype = &s_pctype_backing[SHCPRM_PCTYPE_ORIGIN];
int g_mb_cur_max = 1;
const unsigned char g_mbctype[257] = {0};

#if defined(_MSC_VER)

// Return stdout or stderr for the two sentinels, and fp itself for any
// other.
static FILE *shcprm_unwrap_fp(shc_file *fp)
{
    if (fp == &g_stdout_file) {
        return stdout;
    }
    if (fp == &g_stderr_file) {
        return stderr;
    }
    return (FILE *)fp;
}

#else // POSIX host

// The bytes a path keeps once its backslashes are slashes, its NUL included.
// A longer path is cut short.
#define SHCPRM_NORM_PATH_SIZE 512

// A stream stock_fopen opened. pub comes first, so a pointer to it points at
// the whole record. real_fp is the host's stream. text_mode is 1 unless the
// mode held a 'b', and a text stream reads as DOS text.
typedef struct shcprm_posix_file {
    shc_file pub;
    FILE *real_fp;
    int text_mode;
} shcprm_posix_file;

// Return stdout or stderr for the two sentinels, and null for a null fp.
// For any other fp, return its real_fp.
static FILE *shcprm_unwrap_fp(shc_file *fp)
{
    if (fp == &g_stdout_file) {
        return stdout;
    }
    if (fp == &g_stderr_file) {
        return stderr;
    }
    if (fp == 0) {
        return 0;
    }
    return ((shcprm_posix_file *)fp)->real_fp;
}

// Set fp's flag to real_fp's end-of-file and error indicators, and clear
// every other bit. After a successful seek or rewind, this clears the
// end-of-file bit that stock_filbuf or stock_fgets set at a Ctrl-Z.
// A null fp or real_fp changes nothing.
static void shcprm_sync_fp_flags(shc_file *fp, FILE *real_fp)
{
    if (fp == 0 || real_fp == 0) {
        return;
    }
    fp->flag = shc_dos_file_flags(real_fp);
}

// Copy src to dst with each backslash as a slash, in at most cap bytes with
// the NUL. A null src gives an empty dst.
static void shcprm_norm_path(const char *src, char *dst, size_t cap)
{
    size_t i;

    if (src == 0 || cap == 0) {
        if (cap > 0) {
            dst[0] = '\0';
        }
        return;
    }
    for (i = 0; src[i] != '\0' && i + 1 < cap; i++) {
        dst[i] = (src[i] == '\\') ? '/' : src[i];
    }
    dst[i] = '\0';
}

#endif // _MSC_VER

// Count a stream that opens or gets its buffer. R26's C runtime keeps this
// count in _cflush, whose low half lies 9 entries before _pctype. Byte 0xf7,
// -9 as a signed char, reads it as its class, so the count lives in
// g_pctype[-9]. A close takes nothing off it. Where plain char is unsigned,
// byte 0xf7 reads g_pctype[0xf7], which gets a copy.
static void shcprm_count_stream_event(void)
{
    s_pctype_backing[SHCPRM_PCTYPE_ORIGIN - 9]++;
#if CHAR_MIN == 0
    s_pctype_backing[SHCPRM_PCTYPE_ORIGIN + 0xf7] =
        s_pctype_backing[SHCPRM_PCTYPE_ORIGIN - 9];
#endif
}

// Call shcprm_count_stream_event if fp has no buffer yet. The read or write
// that follows gives it one.
static void shcprm_note_buffer(shc_file *fp)
{
#if defined(_MSC_VER)
    if (shcprm_unwrap_fp(fp)->_base != 0) {
        return;
    }
#else
    // The host's FILE is opaque, so a nonzero bufsiz in fp's own record
    // marks its buffer. The host stream is left alone.
    if (fp->bufsiz != 0) {
        return;
    }
    fp->bufsiz = 4096;
#endif
    shcprm_count_stream_event();
}

// Open path as fopen does, and count the open. The native build turns the
// path's backslashes into slashes. A path to read may differ in case from the
// file it names. Each part that doesn't exist matches the one entry in its
// directory differing only in case. A folder doesn't open.
shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
#if defined(_MSC_VER)
    FILE *fp;

    fp = fopen(path, mode);
    if (fp != 0) {
        shcprm_count_stream_event();
    }
    return (shc_file *)fp;
#else
    char norm[SHCPRM_NORM_PATH_SIZE];
    FILE *real_fp;
    shcprm_posix_file *pf;

    shcprm_norm_path(path, norm, sizeof(norm));
    real_fp = shc_open_file(norm, mode);
    if (real_fp == 0) {
        return 0;
    }
    pf = (shcprm_posix_file *)calloc(1, sizeof(shcprm_posix_file));
    if (pf == 0) {
        fclose(real_fp);
        return 0;
    }
    shcprm_count_stream_event();
    pf->real_fp = real_fp;
    pf->text_mode = strchr(mode, 'b') == 0;
    return &pf->pub;
#endif
}

void SHC_CDECL stock_exit(int code)
{
    exit(code);
}

void SHC_CDECL stock_free(void *ptr)
{
    free(ptr);
}

// Close fp as fclose does, and return -1 for a null fp. The native build
// flushes stdout and stderr in place of closing them.
int SHC_CDECL stock_fclose(shc_file *fp)
{
#if defined(_MSC_VER)
    if (fp == 0) {
        return -1;
    }
    return fclose(shcprm_unwrap_fp(fp));
#else
    int rc;

    if (fp == 0) {
        return -1;
    }
    if (fp == &g_stdout_file || fp == &g_stderr_file) {
        return fflush(shcprm_unwrap_fp(fp));
    }
    rc = fclose(((shcprm_posix_file *)fp)->real_fp);
    free(fp);
    return rc;
#endif
}

int SHC_CDECL stock_strncmp(const char *a, const char *b, unsigned int n)
{
    return strncmp(a, b, (size_t)n);
}

char *SHC_CDECL stock_strncpy(char *dst, const char *src, unsigned int n)
{
    return strncpy(dst, src, (size_t)n);
}

// An unset name is looked up again without regard to case, as DOS would.
// The native build does so only for SHCPU and the names that start SHC_ or
// SHCPP_. Two matches give null.
char *SHC_CDECL stock_getenv(const char *name)
{
    return shc_dos_getenv(name);
}

int SHC_CDECL stock_fputs(const char *s, shc_file *fp)
{
    shcprm_note_buffer(fp);
    return fputs(s, shcprm_unwrap_fp(fp));
}

int SHC_CDECL stock_fprintf(shc_file *fp, const char *fmt, ...)
{
    va_list ap;
    int rc;

    shcprm_note_buffer(fp);
    va_start(ap, fmt);
    rc = vfprintf(shcprm_unwrap_fp(fp), fmt, ap);
    va_end(ap);
    return rc;
}

char *SHC_CDECL stock_strncat(char *dst, const char *src, unsigned int n)
{
    return strncat(dst, src, (size_t)n);
}

long SHC_CDECL stock_time(long *out)
{
    time_t now;

    now = time(0);
    if (out != 0) {
        *out = (long)now;
    }
    return (long)now;
}

char *SHC_CDECL stock_ctime(const long *t)
{
    static char text[sizeof("Wed Dec 09 12:00:00 1998\n")];
    time_t tv;
    char *local;

    tv = (time_t)(*t);
    local = ctime(&tv);
    if (local == 0 || local[8] != ' ') {
        return local;
    }
    // The Microsoft C runtime pads a one-digit day with zero. Keep the
    // host's shared ctime buffer intact.
    memcpy(text, local, sizeof(text));
    text[8] = '0';
    return text;
}

// The original's allocator leaves its bytes as they were, and some of
// dup_string_n's copies have no NUL of their own. Zeroed bytes end them.
void *SHC_CDECL stock_malloc(int size)
{
    return calloc(1, (size_t)size);
}

int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...)
{
    va_list ap;
    int rc;

    va_start(ap, fmt);
    rc = vsprintf(dst, fmt, ap);
    va_end(ap);
    return rc;
}

// Pass sscanf only the first pointer after fmt. fmt may convert one value
// at most.
int SHC_CDECL stock_sscanf(const char *src, const char *fmt, ...)
{
    va_list ap;
    void *arg;
    int rc;

    va_start(ap, fmt);
    arg = va_arg(ap, void *);
    rc = sscanf(src, fmt, arg);
    va_end(ap);
    return rc;
}

int SHC_CDECL stock_toupper(int c)
{
    return toupper((unsigned char)c);
}

// Return c's class bits that mask selects, or 0 for a c outside -128 to
// 255.
int SHC_CDECL stock_isctype(int c, int mask)
{
    if (c < -128 || c > 255) {
        return 0;
    }
    return (int)(g_pctype[c] & (unsigned short)mask);
}

// Refill fp's buffer and return its next byte, or EOF. The native build
// reads one byte at a time as DOS text unless the mode held a 'b'. It
// returns EOF for a null fp, stdout or stderr.
int SHC_CDECL stock_filbuf(shc_file *fp)
{
#if defined(_MSC_VER)
    shcprm_note_buffer(fp);
    return _filbuf(shcprm_unwrap_fp(fp));
#else
    FILE *real_fp;
    int ch;

    if (fp == 0 || fp == &g_stdout_file || fp == &g_stderr_file) {
        return EOF;
    }
    shcprm_note_buffer(fp);
    fp->cnt = 0;
    real_fp = shcprm_unwrap_fp(fp);
    if (((shcprm_posix_file *)fp)->text_mode) {
        return shc_dos_getc(real_fp, &fp->flag);
    }
    ch = fgetc(real_fp);
    shcprm_sync_fp_flags(fp, real_fp);
    return ch;
#endif
}

int SHC_CDECL stock_fseek(shc_file *fp, long offset, int origin)
{
    FILE *real_fp;
    int rc;

    real_fp = shcprm_unwrap_fp(fp);
    rc = fseek(real_fp, offset, origin);
#if !defined(_MSC_VER)
    shcprm_sync_fp_flags(fp, real_fp);
#endif
    return rc;
}

long SHC_CDECL stock_ftell(shc_file *fp)
{
    return ftell(shcprm_unwrap_fp(fp));
}

int SHC_CDECL stock_tolower(int c)
{
    return tolower((unsigned char)c);
}

int SHC_CDECL stock_fflush(shc_file *fp)
{
    return fflush(shcprm_unwrap_fp(fp));
}

int SHC_CDECL stock_fputc(int ch, shc_file *fp)
{
    shcprm_note_buffer(fp);
    return fputc(ch, shcprm_unwrap_fp(fp));
}

// The native build writes /tmp/shcprm_<pid>_<n> to buf, or to a static
// buffer when buf is null. n counts the calls from 0.
char *SHC_CDECL stock_tmpnam(char *buf)
{
#if defined(_MSC_VER)
    return tmpnam(buf);
#else
    static char tmp_buf[64];
    static unsigned int tmp_seq = 0;
    char *dst;

    dst = (buf != 0) ? buf : tmp_buf;
    sprintf(dst, "/tmp/shcprm_%u_%u", (unsigned int)getpid(), tmp_seq++);
    return dst;
#endif
}

// Read a line as fgets does. The native build reads a text stream as DOS
// text.
char *SHC_CDECL stock_fgets(char *buf, int max_len, shc_file *fp)
{
    FILE *real_fp;
    char *res;

    shcprm_note_buffer(fp);
    real_fp = shcprm_unwrap_fp(fp);
#if !defined(_MSC_VER)
    if (fp != &g_stdout_file && fp != &g_stderr_file &&
        ((shcprm_posix_file *)fp)->text_mode) {
        return shc_dos_fgets(buf, max_len, real_fp, &fp->flag);
    }
#endif
    res = fgets(buf, max_len, real_fp);
#if !defined(_MSC_VER)
    shcprm_sync_fp_flags(fp, real_fp);
#endif
    return res;
}

int SHC_CDECL stock_atoi(const char *str)
{
    return atoi(str);
}

// Install fn for the C runtime's signal sig. The native build ignores
// requests for signals other than SIGINT, SIGILL, SIGSEGV and SIGABRT.
// Return null, never the old handler.
void *(SHC_CDECL *SHC_CDECL stock_signal(int sig,
                                         void(SHC_CDECL *fn)(int)))(int)
{
#if defined(_MSC_VER)
    (void)signal(sig, fn);
    return 0;
#else
    int posix_sig;

    switch (sig) {
    case SHC_SIGINT:
        posix_sig = SIGINT;
        break;
    case SHC_SIGILL:
        posix_sig = SIGILL;
        break;
    case SHC_SIGSEGV:
        posix_sig = SIGSEGV;
        break;
    case SHC_SIGABRT:
        posix_sig = SIGABRT;
        break;
    default:
        return 0;
    }
    (void)signal(posix_sig, fn);
    return 0;
#endif
}

void SHC_CDECL stock_rewind(shc_file *fp)
{
    FILE *real_fp;

    real_fp = shcprm_unwrap_fp(fp);
    rewind(real_fp);
#if !defined(_MSC_VER)
    shcprm_sync_fp_flags(fp, real_fp);
#endif
}

int SHC_CDECL stock_fread(void *buf, int size, int count, shc_file *fp)
{
    FILE *real_fp;
    int rc;

    shcprm_note_buffer(fp);
    real_fp = shcprm_unwrap_fp(fp);
    rc = (int)fread(buf, (size_t)size, (size_t)count, real_fp);
#if !defined(_MSC_VER)
    shcprm_sync_fp_flags(fp, real_fp);
#endif
    return rc;
}

unsigned int SHC_CDECL stock_fwrite(const void *buf, unsigned int size,
                                    unsigned int count, shc_file *fp)
{
    FILE *real_fp;
    unsigned int rc;

    shcprm_note_buffer(fp);
    real_fp = shcprm_unwrap_fp(fp);
    rc = (unsigned int)fwrite(buf, (size_t)size, (size_t)count, real_fp);
#if !defined(_MSC_VER)
    shcprm_sync_fp_flags(fp, real_fp);
#endif
    return rc;
}

int SHC_CDECL stock_getpid(void)
{
#if defined(_MSC_VER)
    return _getpid();
#else
    return (int)getpid();
#endif
}

int SHC_CDECL stock_remove(const char *path)
{
#if defined(_MSC_VER)
    return remove(path);
#else
    char norm[SHCPRM_NORM_PATH_SIZE];

    shcprm_norm_path(path, norm, sizeof(norm));
    return remove(norm);
#endif
}

// Return 0 when path exists and grants what mode asks, as _access does, and
// -1 when not.
int SHC_CDECL stock_access(const char *path, int mode)
{
#if defined(_MSC_VER)
    return _access(path, mode);
#else
    char norm[SHCPRM_NORM_PATH_SIZE];
    int pmode;

    shcprm_norm_path(path, norm, sizeof(norm));
    pmode = F_OK;
    if (mode & SHC_ACCESS_WRITE) {
        pmode |= W_OK;
    }
    if (mode & SHC_ACCESS_READ) {
        pmode |= R_OK;
    }
    return access(norm, pmode);
#endif
}

int SHC_CDECL stock_mkdir(const char *path)
{
#if defined(_MSC_VER)
    return _mkdir(path);
#else
    char norm[SHCPRM_NORM_PATH_SIZE];

    shcprm_norm_path(path, norm, sizeof(norm));
    return mkdir(norm, 0777);
#endif
}

// shcprm_main ends every run through stock_exit, so main never returns.
int SHC_CDECL main(int argc, char **argv)
{
    shcprm_init_pctype();
    shcprm_main(argc, argv);
    return 0;
}
