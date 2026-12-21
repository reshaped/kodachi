// SHCTIL's C runtime: the stock_ functions, the two standard streams and
// main. In the Windows build, each stock_ function calls the Microsoft
// CRT. The native build maps them onto the host's C library: a path's
// backslashes become slashes, and a stream stock_fopen opens is a
// shctil_posix_file.
#if !defined(_MSC_VER)
// Expose the POSIX declarations when compiling in strict C mode.
#define _XOPEN_SOURCE 600
#endif

#include "shc_dos_env.h"
#include "shctil_driver.h"
#include "shctil_request.h"

#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#include <io.h>
#include <process.h>
#else
#include "shc_dos_fullpath.h"
#include "shc_dos_text.h"
#include <unistd.h>
#endif

// SHCTIL's code names stdout and stderr by these two. shctil_unwrap_fp turns
// each into the host's stream.
shc_file g_stdout_file;
shc_file g_stderr_file;

#if defined(_MSC_VER)

// Return stdout or stderr for the two sentinels, and fp itself for any
// other.
static FILE *shctil_unwrap_fp(shc_file *fp)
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

// A stream stock_fopen opened. pub comes first, so a pointer to it points at
// the whole record. real_fp is the host's stream. text_mode is 1 unless the
// mode held a 'b', and a text stream reads as DOS text: CR LF as LF, and
// Ctrl-Z as its end.
typedef struct shctil_posix_file {
    shc_file pub;
    FILE *real_fp;
    int text_mode;
} shctil_posix_file;

// Return stdout or stderr for the two sentinels, and null for a null fp.
// For any other fp, return its real_fp.
static FILE *shctil_unwrap_fp(shc_file *fp)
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
    return ((shctil_posix_file *)fp)->real_fp;
}

// Set fp's flag to SHC_IOEOF where real_fp is at its end and SHC_IOERR
// where it is in error, and clear its other bits.
static void shctil_sync_fp_flags(shc_file *fp, FILE *real_fp)
{
    if (fp == 0 || real_fp == 0) {
        return;
    }
    fp->flag = shc_dos_file_flags(real_fp);
}

// The bytes a path keeps once its backslashes are slashes, its NUL included.
// A longer path is cut short.
#define SHCTIL_HOST_PATH_SIZE 512

// Copy src to dst with each backslash as a slash, in at most cap bytes with
// the NUL. A null src gives an empty dst.
static void shctil_norm_path(const char *src, char *dst, size_t cap)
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

int SHC_CDECL stock_rename(const char *old_path, const char *new_path)
{
#if defined(_MSC_VER)
    return rename(old_path, new_path);
#else
    char old_norm[SHCTIL_HOST_PATH_SIZE];
    char new_norm[SHCTIL_HOST_PATH_SIZE];

    shctil_norm_path(old_path, old_norm, sizeof(old_norm));
    shctil_norm_path(new_path, new_norm, sizeof(new_norm));
    return rename(old_norm, new_norm);
#endif
}

void SHC_CDECL stock_free(void *ptr)
{
    free(ptr);
}

char *SHC_CDECL stock_strncpy(char *dst, const char *src, shc_size_t n)
{
    return strncpy(dst, src, (size_t)n);
}

void SHC_CDECL stock_exit(int status)
{
    exit(status);
}

shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
#if defined(_MSC_VER)
    return (shc_file *)fopen(path, mode);
#else
    char norm[SHCTIL_HOST_PATH_SIZE];
    FILE *real_fp;
    shctil_posix_file *pf;

    shctil_norm_path(path, norm, sizeof(norm));
    real_fp = fopen(norm, mode);
    if (real_fp == 0) {
        return 0;
    }
    pf = (shctil_posix_file *)calloc(1, sizeof(shctil_posix_file));
    if (pf == 0) {
        fclose(real_fp);
        return 0;
    }
    pf->real_fp = real_fp;
    pf->text_mode = strchr(mode, 'b') == 0;
    return &pf->pub;
#endif
}

// Close fp as fclose does. The native build returns -1 for a null fp, and
// flushes stdout and stderr in place of closing them.
int SHC_CDECL stock_fclose(shc_file *fp)
{
#if defined(_MSC_VER)
    return fclose(shctil_unwrap_fp(fp));
#else
    int rc;

    if (fp == 0) {
        return -1;
    }
    if (fp == &g_stdout_file || fp == &g_stderr_file) {
        return fflush(shctil_unwrap_fp(fp));
    }
    rc = fclose(((shctil_posix_file *)fp)->real_fp);
    free(fp);
    return rc;
#endif
}

int SHC_CDECL stock_strncmp(const char *a, const char *b, shc_size_t n)
{
    return strncmp(a, b, (size_t)n);
}

int SHC_CDECL stock_fseek(shc_file *fp, long offset, int origin)
{
    FILE *real_fp;
    int rc;

    real_fp = shctil_unwrap_fp(fp);
    rc = fseek(real_fp, offset, origin);
#if !defined(_MSC_VER)
    shctil_sync_fp_flags(fp, real_fp);
#endif
    return rc;
}

int SHC_CDECL stock_fputs(const char *s, shc_file *fp)
{
    return fputs(s, shctil_unwrap_fp(fp));
}

long SHC_CDECL stock_ftell(shc_file *fp)
{
    return ftell(shctil_unwrap_fp(fp));
}

void SHC_CDECL stock_rewind(shc_file *fp)
{
    FILE *real_fp;

    real_fp = shctil_unwrap_fp(fp);
    rewind(real_fp);
#if !defined(_MSC_VER)
    shctil_sync_fp_flags(fp, real_fp);
#endif
}

void *SHC_CDECL stock_malloc(int size)
{
    return malloc((size_t)size);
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

// Pass sscanf only the first pointer after fmt, so fmt may convert one
// value.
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

// Return a temporary file's name, in buf or, for a null buf, in a static
// buffer. The native build's is /tmp/shctil_<pid>_<n>, n counting from 0.
// Only make_temp_name in R26 to R31 calls it, for the name's length.
char *SHC_CDECL stock_tmpnam(char *buf)
{
#if defined(_MSC_VER)
    return tmpnam(buf);
#else
    static char tmp_buf[64];
    static unsigned int tmp_seq = 0;
    char *dst;

    dst = (buf != 0) ? buf : tmp_buf;
    sprintf(dst, "/tmp/shctil_%u_%u", (unsigned int)getpid(), tmp_seq++);
    return dst;
#endif
}

char *SHC_CDECL stock_fgets(char *buf, int max_len, shc_file *fp)
{
    FILE *real_fp;
    char *res;

    real_fp = shctil_unwrap_fp(fp);
#if !defined(_MSC_VER)
    if (fp != &g_stdout_file && fp != &g_stderr_file &&
        ((shctil_posix_file *)fp)->text_mode) {
        return shc_dos_fgets(buf, max_len, real_fp, &fp->flag);
    }
#endif
    res = fgets(buf, max_len, real_fp);
#if !defined(_MSC_VER)
    shctil_sync_fp_flags(fp, real_fp);
#endif
    return res;
}

int SHC_CDECL stock_atoi(const char *str)
{
    return atoi(str);
}

// Install fn for sig, a signal by the Microsoft CRT's number, and return
// null. The native build installs it for SHC_SIGINT, SHC_SIGILL,
// SHC_SIGSEGV and SHC_SIGABRT alone.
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

int SHC_CDECL stock_fflush(shc_file *fp)
{
    return fflush(shctil_unwrap_fp(fp));
}

int SHC_CDECL stock_fputc(int ch, shc_file *fp)
{
    return fputc(ch, shctil_unwrap_fp(fp));
}

char *SHC_CDECL stock_getenv(const char *name)
{
    return shc_dos_getenv(name);
}

int SHC_CDECL stock_fread(void *buf, int size, int count, shc_file *fp)
{
    FILE *real_fp;
    int rc;

    real_fp = shctil_unwrap_fp(fp);
    rc = (int)fread(buf, (size_t)size, (size_t)count, real_fp);
#if !defined(_MSC_VER)
    shctil_sync_fp_flags(fp, real_fp);
#endif
    return rc;
}

int SHC_CDECL stock_fwrite(const void *buf, int size, int count, shc_file *fp)
{
    FILE *real_fp;
    int rc;

    real_fp = shctil_unwrap_fp(fp);
    rc = (int)fwrite(buf, (size_t)size, (size_t)count, real_fp);
#if !defined(_MSC_VER)
    shctil_sync_fp_flags(fp, real_fp);
#endif
    return rc;
}

char *SHC_CDECL stock_fullpath(char *abs_buf, const char *rel_path,
                               unsigned int max_len)
{
#if defined(_MSC_VER)
    return _fullpath(abs_buf, rel_path, (size_t)max_len);
#else
    return shc_dos_fullpath(abs_buf, rel_path, max_len);
#endif
}

// Return 0 where path exists and allows mode, and -1 where not.
int SHC_CDECL stock_access(const char *path, int mode)
{
#if defined(_MSC_VER)
    return _access(path, mode);
#else
    char norm[SHCTIL_HOST_PATH_SIZE];
    int pmode;

    shctil_norm_path(path, norm, sizeof(norm));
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
    char norm[SHCTIL_HOST_PATH_SIZE];

    shctil_norm_path(path, norm, sizeof(norm));
    return remove(norm);
#endif
}

// shctil_main exits through stock_exit, so the return is never reached.
int SHC_CDECL main(int argc, char **argv)
{
    shctil_main(argc, argv);
    return 0;
}
