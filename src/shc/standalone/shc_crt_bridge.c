// The driver calls the CRT through the stock_* functions defined here.
// Built by a Microsoft compiler, each calls the Microsoft CRT. The native
// build emulates that CRT on POSIX. It reads a backslash in a path as a
// slash. After each fgets, fread and fwrite it sets shc_file's end-of-file
// and error bits as the CRT does.
#if !defined(_MSC_VER)
#define _XOPEN_SOURCE 700
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif
#endif

#include "shc_dos_env.h"
#include "shc_driver.h"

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
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

#include "shc_dos_path.h"
#include "shc_dos_text.h"
#endif

shc_file g_stdout_file;
shc_file g_stderr_file;

#if defined(_MSC_VER)

// Return the CRT stream that fp stands for. Any shc_file but g_stdout_file
// and g_stderr_file is the CRT's own FILE.
static FILE *shc_unwrap_fp(shc_file *fp)
{
    if (fp == &g_stdout_file) {
        return stdout;
    }
    if (fp == &g_stderr_file) {
        return stderr;
    }
    return (FILE *)fp;
}

#else // the native build

// Resolve the driver itself, including when invoked through a symlink on
// PATH. Its sibling stages and message catalogs belong to the same release.
static int shc_stage_dir(char *dir)
{
    char *slash;
#ifdef __APPLE__
    char path[PATH_MAX];
    uint32_t size = sizeof(path);

    if (_NSGetExecutablePath(path, &size) != 0) {
        errno = ENAMETOOLONG;
        return -1;
    }
#else
    const char *path = "/proc/self/exe";
#endif

    if (realpath(path, dir) == 0) {
        return -1;
    }
    slash = strrchr(dir, '/');
    if (slash == dir) {
        slash++;
    }
    *slash = '\0';
    return 0;
}

// Early releases can use the same temporary names in concurrent builds.
// Give each invocation its own directory. A short link inside it also lets
// SHC's fixed-size DOS path buffers handle a long install path.
static char shc_tmp[] = "/tmp/kodachi.XXXXXX";

static void shc_cleanup(void)
{
    DIR *dir;
    struct dirent *entry;

    // SHCTIL normally removes the intermediate files. It may never run.
    dir = opendir(shc_tmp);
    if (dir != 0) {
        while ((entry = readdir(dir)) != 0) {
            if (strcmp(entry->d_name, ".") == 0 ||
                strcmp(entry->d_name, "..") == 0) {
                continue;
            }
            unlinkat(dirfd(dir), entry->d_name, 0);
        }
        closedir(dir);
    }
    rmdir(shc_tmp);
}

static int shc_native_env(void)
{
    char dir[PATH_MAX];
    char alias[sizeof(shc_tmp) + sizeof("/lib")];
    int need_tmp = shc_dos_getenv("SHC_TMP") == 0;
    int need_lib = shc_dos_getenv("SHC_LIB") == 0;
    int need_alias = 0;

    if (need_lib) {
        if (shc_stage_dir(dir) != 0) {
            return -1;
        }
        need_alias = strlen(dir) >= SHC_ENV_DIR_LIMIT || strchr(dir, '\\') != 0;
    }
    if (need_tmp || need_alias) {
        if (mkdtemp(shc_tmp) == 0) {
            return -1;
        }
        if (atexit(shc_cleanup) != 0) {
            rmdir(shc_tmp);
            errno = ENOMEM;
            return -1;
        }
    }
    if (need_tmp && setenv("SHC_TMP", shc_tmp, 1) != 0) {
        return -1;
    }
    if (need_alias) {
        sprintf(alias, "%s/lib", shc_tmp);
        if (symlink(dir, alias) != 0) {
            return -1;
        }
    }
    if (need_lib && setenv("SHC_LIB", need_alias ? alias : dir, 1) != 0) {
        return -1;
    }
    return 0;
}

// The native build passes a path to the host cut to NATIVE_PATH_SIZE - 1
// bytes.
#define NATIVE_PATH_SIZE 512
// The size of the vector stock_spawnv passes, its null included.
#define SPAWN_ARGV_SLOTS 128

// shc_dos_fgets writes the indicators directly into shc_file.flag.
SHC_STATIC_ASSERT(SHC_IOEOF == SHC_DOS_EOF && SHC_IOERR == SHC_DOS_ERROR,
                  driver_stream_flags);

// A native stream. The driver holds &pub, which a stock_* function casts
// back to reach real_fp. text_mode is set when fopen's mode has no 'b'.
typedef struct shc_posix_file {
    shc_file pub;
    FILE *real_fp;
    int text_mode;
} shc_posix_file;

// Return the host stream behind fp, or 0 for a null fp.
static FILE *shc_unwrap_fp(shc_file *fp)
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
    return ((shc_posix_file *)fp)->real_fp;
}

// Set fp's flag to real_fp's end-of-file and error indicators, and clear
// every other bit. A null fp or real_fp changes nothing.
static void shc_sync_fp_flags(shc_file *fp, FILE *real_fp)
{
    if (fp == 0 || real_fp == 0) {
        return;
    }
    fp->flag = shc_dos_file_flags(real_fp);
}

// Copy src to dst with each backslash made a slash, cut to cap - 1 bytes.
// A null src gives an empty dst, and a cap of 0 writes nothing.
static void shc_norm_path(const char *src, char *dst, size_t cap)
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

// Return 1 when str matches pat, without regard to case. '*' takes any run
// of characters and '?' takes one. expand_wildcards appends ".*" to a
// pattern without an extension. _findfirst accepts that suffix at the end
// of a name, so "foo*.*" also matches "foobar".
static int shc_wildcard_match(const char *pat, const char *str)
{
    while (*pat != '\0') {
        if (*pat == '*') {
            while (*pat == '*') {
                pat++;
            }
            if (*pat == '\0') {
                return 1;
            }
            for (;;) {
                if (shc_wildcard_match(pat, str)) {
                    return 1;
                }
                if (*str == '\0') {
                    return 0;
                }
                str++;
            }
        }
        if (*str == '\0') {
            return strcmp(pat, ".*") == 0;
        }
        if (*pat != '?' &&
            tolower((unsigned char)*pat) != tolower((unsigned char)*str)) {
            return 0;
        }
        pat++;
        str++;
    }
    return *str == '\0';
}

// At most SHC_MAX_FIND_HANDLES native searches are open at once. A
// search's handle is its index in s_find_handles.
#define SHC_MAX_FIND_HANDLES 16

// A native search: the open directory, the pattern its names match and
// whether the slot is used.
typedef struct shc_find_state {
    DIR *dir;
    char pattern[NATIVE_PATH_SIZE];
    int active;
} shc_find_state;

static shc_find_state s_find_handles[SHC_MAX_FIND_HANDLES];

// Fill out with the next name in st's directory that matches st's
// pattern, and return 0. "." and ".." never match. The name keeps the
// directory's spelling. Every other field of out is 0, so a directory
// reads as a file. With no name left, close the directory, free the slot
// and return -1.
static int shc_find_next_match(shc_find_state *st, shc_finddata *out)
{
    struct dirent *ent;

    while ((ent = readdir(st->dir)) != 0) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        if (shc_wildcard_match(st->pattern, ent->d_name)) {
            memset(out, 0, sizeof(*out));
            strncpy(out->name, ent->d_name, sizeof(out->name) - 1);
            out->name[sizeof(out->name) - 1] = '\0';
            return 0;
        }
    }
    closedir(st->dir);
    st->dir = 0;
    st->active = 0;
    return -1;
}

#endif // _MSC_VER

#if SHC_RELEASE < 5031
// Report message code through report_fatal_message, which ends the run.
// file, linno and extra are ignored. R31 and later define their own in
// r32/msg_report.c.
short SHC_CDECL report_cmn_message(const char *file, int linno, int code,
                                   const char *extra)
{
    (void)file;
    (void)linno;
    (void)extra;
    return report_fatal_message(0, 0, code);
}
#endif

char *SHC_CDECL stock_strncpy(char *dst, const char *src, unsigned int n)
{
    return strncpy(dst, src, (size_t)n);
}

long SHC_CDECL stock_time(long *timer)
{
    time_t now;

    now = time(0);
    if (timer != 0) {
        *timer = (long)now;
    }
    return (long)now;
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

// Run cmd with argv, wait for it and return its exit code.
// The driver passes SHC_SPAWN_WAIT, the CRT's _P_WAIT.
// The native build ignores mode. It strips the double quotes from an
// argument that begins and ends with one, as format_arg_pair_buffers
// writes them. It passes the first SPAWN_ARGV_SLOTS - 1 arguments and drops
// the rest. It returns -1 for a stage killed by a signal too.
int SHC_CDECL stock_spawnv(int mode, const char *cmd, char **argv)
{
#if defined(_MSC_VER)
    return _spawnv(mode, cmd, (const char *const *)argv);
#else
    char norm_cmd[NATIVE_PATH_SIZE];
    char *clean_argv[SPAWN_ARGV_SLOTS];
    char *suffix;
    int argc;
    int i;
    pid_t pid;
    int rc;
    int status;

    (void)mode;
    shc_norm_path(cmd, norm_cmd, sizeof(norm_cmd));
    argc = 0;
    while (argv != 0 && argv[argc] != 0 && argc < SPAWN_ARGV_SLOTS - 1) {
        const char *s;
        size_t len;
        char *copy;

        s = argv[argc];
        len = strlen(s);
        if (len >= 2 && s[0] == '"' && s[len - 1] == '"') {
            s++;
            len -= 2;
        }
        copy = (char *)malloc(len + 1);
        if (copy == 0) {
            for (i = 0; i < argc; i++) {
                free(clean_argv[i]);
            }
            return -1;
        }
        memcpy(copy, s, len);
        copy[len] = '\0';
        clean_argv[argc++] = copy;
    }
    clean_argv[argc] = 0;

    // Native stages omit .exe. Accept the original spelling in SHC_LIB.
    suffix = strrchr(norm_cmd, '.');
    if (suffix != 0 && strcmp(suffix, ".exe") == 0) {
        *suffix = '\0';
    } else {
        suffix = 0;
    }
    rc = posix_spawn(&pid, norm_cmd, 0, 0, clean_argv, environ);
    if (rc == ENOENT && suffix != 0) {
        *suffix = '.';
        rc = posix_spawn(&pid, norm_cmd, 0, 0, clean_argv, environ);
        if (rc == ENOENT) {
            *suffix = '\0';
        }
    }
    for (i = 0; i < argc; i++) {
        free(clean_argv[i]);
    }
    if (rc != 0) {
        // The driver interprets -1 as a memory shortage. Report the real
        // cause and let its stage failure path clean up the request.
        fprintf(stderr, "shc: cannot run %s: %s\n", norm_cmd, strerror(rc));
        return STAGE_EXIT_INTERNAL;
    }
    do {
        rc = waitpid(pid, &status, 0);
    } while (rc < 0 && errno == EINTR);
    if (rc < 0) {
        return -1;
    }
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    return -1;
#endif
}

// Close fp as fclose does. The native build frees fp's shc_posix_file
// too. It flushes the driver's stdout and stderr instead of closing them,
// and returns -1 for a null fp.
int SHC_CDECL stock_fclose(shc_file *fp)
{
#if defined(_MSC_VER)
    return fclose(shc_unwrap_fp(fp));
#else
    int rc;

    if (fp == 0) {
        return -1;
    }
    if (fp == &g_stdout_file || fp == &g_stderr_file) {
        return fflush(shc_unwrap_fp(fp));
    }
    rc = fclose(((shc_posix_file *)fp)->real_fp);
    free(fp);
    return rc;
#endif
}

// Read a line into buf as fgets does. The native build reads a stream
// opened without 'b' as the Microsoft CRT reads text. CR LF becomes LF,
// and a Ctrl-Z ends the file.
char *SHC_CDECL stock_fgets(char *buf, int max_len, shc_file *fp)
{
    FILE *real_fp;
    char *res;

    real_fp = shc_unwrap_fp(fp);
#if !defined(_MSC_VER)
    if (fp != &g_stdout_file && fp != &g_stderr_file &&
        ((shc_posix_file *)fp)->text_mode) {
        return shc_dos_fgets(buf, max_len, real_fp, &fp->flag);
    }
#endif
    res = fgets(buf, max_len, real_fp);
#if !defined(_MSC_VER)
    shc_sync_fp_flags(fp, real_fp);
#endif
    return res;
}

// Open path as fopen does. The native build wraps the host stream in a
// calloc'd shc_posix_file, which stock_fclose frees.
shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
#if defined(_MSC_VER)
    return (shc_file *)fopen(path, mode);
#else
    char norm[NATIVE_PATH_SIZE];
    FILE *real_fp;
    shc_posix_file *pf;

    shc_norm_path(path, norm, sizeof(norm));
    real_fp = fopen(norm, mode);
    if (real_fp == 0) {
        return 0;
    }
    pf = (shc_posix_file *)calloc(1, sizeof(shc_posix_file));
    if (pf == 0) {
        fclose(real_fp);
        return 0;
    }
    pf->real_fp = real_fp;
    pf->text_mode = strchr(mode, 'b') == 0;
    return &pf->pub;
#endif
}

int SHC_CDECL stock_fputs(const char *s, shc_file *fp)
{
    return fputs(s, shc_unwrap_fp(fp));
}

// Install fn for sig, a Microsoft CRT signal number, and return 0, never
// the previous handler. The native build maps SIGINT, SIGILL, SIGSEGV and
// SIGABRT to the host's numbers. It installs nothing for any other number,
// SIGBREAK's included.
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

// Begin a search for the names filespec matches, and fill fileinfo with
// the first. Return the search's handle, or -1 when nothing matches or the
// search fails. The native build matches as shc_wildcard_match does. A
// directory that doesn't exist as spelled is found under a spelling that
// differs only in case, if exactly one exists.
long SHC_CDECL stock_findfirst(const char *filespec, shc_finddata *fileinfo)
{
#if defined(_MSC_VER)
    return _findfirst(filespec, (struct _finddata_t *)fileinfo);
#else
    char norm[NATIVE_PATH_SIZE];
    char dir_path[NATIVE_PATH_SIZE];
    const char *slash;
    const char *pat;
    int slot;

    shc_norm_path(filespec, norm, sizeof(norm));
    slash = strrchr(norm, '/');
    if (slash != 0) {
        size_t dlen;

        dlen = (size_t)(slash - norm);
        if (dlen == 0) {
            strcpy(dir_path, "/");
        } else {
            if (dlen >= sizeof(dir_path)) {
                dlen = sizeof(dir_path) - 1;
            }
            memcpy(dir_path, norm, dlen);
            dir_path[dlen] = '\0';
        }
        pat = slash + 1;
    } else {
        strcpy(dir_path, ".");
        pat = norm;
    }

    for (slot = 0; slot < SHC_MAX_FIND_HANDLES; slot++) {
        if (!s_find_handles[slot].active) {
            break;
        }
    }
    if (slot == SHC_MAX_FIND_HANDLES) {
        return -1;
    }
    s_find_handles[slot].dir = opendir(dir_path);
    if (s_find_handles[slot].dir == 0 && errno == ENOENT &&
        shc_resolve_input_path(dir_path)) {
        s_find_handles[slot].dir = opendir(dir_path);
    }
    if (s_find_handles[slot].dir == 0) {
        return -1;
    }
    {
        size_t len = strlen(pat);
        if (len >= sizeof(s_find_handles[slot].pattern)) {
            len = sizeof(s_find_handles[slot].pattern) - 1;
        }
        memcpy(s_find_handles[slot].pattern, pat, len);
        s_find_handles[slot].pattern[len] = '\0';
    }
    s_find_handles[slot].active = 1;
    if (shc_find_next_match(&s_find_handles[slot], fileinfo) != 0) {
        return -1;
    }
    return (long)slot;
#endif
}

// Fill fileinfo with the search's next name and return 0, or return -1
// when none is left. The native build ends the search then. It also
// returns -1 for a handle that is not open.
int SHC_CDECL stock_findnext(long handle, shc_finddata *fileinfo)
{
#if defined(_MSC_VER)
    return _findnext(handle, (struct _finddata_t *)fileinfo);
#else
    if (handle < 0 || handle >= SHC_MAX_FIND_HANDLES ||
        !s_find_handles[handle].active) {
        return -1;
    }
    return shc_find_next_match(&s_find_handles[handle], fileinfo);
#endif
}

// Split path into its drive, directory, file name and extension, as
// _splitpath does. A null buffer skips its part. The directory keeps its
// last separator, and the extension its dot. The native build takes the
// first two characters as the drive when the second is a colon. It writes
// each part whole, so each buffer must hold its part.
void SHC_CDECL stock_splitpath(const char *path, char *drive, char *dir,
                               char *fname, char *ext)
{
#if defined(_MSC_VER)
    _splitpath(path, drive, dir, fname, ext);
#else
    const char *p;
    const char *last_sep;
    const char *last_dot;
    const char *name_start;
    size_t len;

    p = path;
    if (drive != 0) {
        drive[0] = '\0';
    }
    if (p[0] != '\0' && p[1] == ':') {
        if (drive != 0) {
            drive[0] = p[0];
            drive[1] = ':';
            drive[2] = '\0';
        }
        p += 2;
    }

    last_sep = 0;
    for (name_start = p; *name_start != '\0'; name_start++) {
        if (*name_start == '/' || *name_start == '\\') {
            last_sep = name_start;
        }
    }
    if (last_sep != 0) {
        len = (size_t)(last_sep - p + 1);
        if (dir != 0) {
            memcpy(dir, p, len);
            dir[len] = '\0';
        }
        name_start = last_sep + 1;
    } else {
        if (dir != 0) {
            dir[0] = '\0';
        }
        name_start = p;
    }

    last_dot = strrchr(name_start, '.');
    if (last_dot != 0) {
        len = (size_t)(last_dot - name_start);
        if (fname != 0) {
            memcpy(fname, name_start, len);
            fname[len] = '\0';
        }
        if (ext != 0) {
            strcpy(ext, last_dot);
        }
    } else {
        if (fname != 0) {
            strcpy(fname, name_start);
        }
        if (ext != 0) {
            ext[0] = '\0';
        }
    }
#endif
}

char *SHC_CDECL stock_strchr(const char *s, int ch)
{
    return strchr(s, ch);
}

void *SHC_CDECL stock_calloc(unsigned int num, unsigned int size)
{
    return calloc((size_t)num, (size_t)size);
}

SHC_NORETURN void SHC_CDECL stock_exit(int status)
{
    exit(status);
}

int SHC_CDECL stock_fflush(shc_file *fp)
{
    return fflush(shc_unwrap_fp(fp));
}

void SHC_CDECL stock_free(void *ptr)
{
    free(ptr);
}

int SHC_CDECL stock_printf(const char *fmt, ...)
{
    va_list ap;
    int rc;

    va_start(ap, fmt);
    rc = vprintf(fmt, ap);
    va_end(ap);
    return rc;
}

// Forward only the first pointer after fmt, so fmt may hold one
// conversion.
int SHC_CDECL stock_scanf(const char *fmt, ...)
{
    va_list ap;
    void *arg;
    int rc;

    va_start(ap, fmt);
    arg = va_arg(ap, void *);
    rc = scanf(fmt, arg);
    va_end(ap);
    return rc;
}

int SHC_CDECL stock_fprintf(shc_file *fp, const char *fmt, ...)
{
    va_list ap;
    int rc;

    va_start(ap, fmt);
    rc = vfprintf(shc_unwrap_fp(fp), fmt, ap);
    va_end(ap);
    return rc;
}

int SHC_CDECL stock_system(const char *cmd)
{
    return system(cmd);
}

// Return a name for a temporary file, written to buf. A buf of 0 takes a
// static buffer instead, which the next call overwrites. The native name
// is /tmp/shc_<pid>_<n>, where n counts up from 0 in each process.
char *SHC_CDECL stock_tmpnam(char *buf)
{
#if defined(_MSC_VER)
    return tmpnam(buf);
#else
    static char tmp_buf[64];
    static unsigned int tmp_seq = 0;
    char *dst;

    dst = (buf != 0) ? buf : tmp_buf;
    sprintf(dst, "/tmp/shc_%u_%u", (unsigned int)getpid(), tmp_seq++);
    return dst;
#endif
}

int SHC_CDECL stock_rename(const char *old_path, const char *new_path)
{
#if defined(_MSC_VER)
    return rename(old_path, new_path);
#else
    char old_norm[NATIVE_PATH_SIZE];
    char new_norm[NATIVE_PATH_SIZE];

    shc_norm_path(old_path, old_norm, sizeof(old_norm));
    shc_norm_path(new_path, new_norm, sizeof(new_norm));
    return rename(old_norm, new_norm);
#endif
}

char *SHC_CDECL stock_getenv(const char *name)
{
    return shc_dos_getenv(name);
}

int SHC_CDECL stock_fread(void *buf, int size, int count, shc_file *fp)
{
    FILE *real_fp;
    int rc;

    real_fp = shc_unwrap_fp(fp);
    rc = (int)fread(buf, (size_t)size, (size_t)count, real_fp);
#if !defined(_MSC_VER)
    shc_sync_fp_flags(fp, real_fp);
#endif
    return rc;
}

int SHC_CDECL stock_fwrite(const void *buf, int size, int count, shc_file *fp)
{
    FILE *real_fp;
    int rc;

    real_fp = shc_unwrap_fp(fp);
    rc = (int)fwrite(buf, (size_t)size, (size_t)count, real_fp);
#if !defined(_MSC_VER)
    shc_sync_fp_flags(fp, real_fp);
#endif
    return rc;
}

int SHC_CDECL stock_access(const char *path, int mode)
{
#if defined(_MSC_VER)
    return _access(path, mode);
#else
    char norm[NATIVE_PATH_SIZE];
    int pmode;

    shc_norm_path(path, norm, sizeof(norm));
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

// Write val to buf in radix, as _itoa does, and return buf. Only radix 10
// writes a minus sign. Any other radix writes a negative val's bits as
// unsigned. The native build writes "" for a radix outside 2 to 36.
char *SHC_CDECL stock_itoa(int val, char *buf, int radix)
{
#if defined(_MSC_VER)
    return _itoa(val, buf, radix);
#else
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    char tmp[36];
    unsigned int uval;
    int neg;
    int pos;
    int i;

    if (radix < 2 || radix > 36) {
        buf[0] = '\0';
        return buf;
    }
    neg = 0;
    if (radix == 10 && val < 0) {
        neg = 1;
        uval = (unsigned int)(-(val + 1)) + 1U;
    } else {
        uval = (unsigned int)val;
    }
    pos = 0;
    do {
        tmp[pos++] = digits[uval % (unsigned int)radix];
        uval /= (unsigned int)radix;
    } while (uval != 0);
    i = 0;
    if (neg) {
        buf[i++] = '-';
    }
    while (pos > 0) {
        buf[i++] = tmp[--pos];
    }
    buf[i] = '\0';
    return buf;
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

// Add envstring, "NAME=value", to the environment, and return 0 or -1.
// POSIX putenv keeps envstring itself, so natively the string must
// outlive the variable.
int SHC_CDECL stock_putenv(const char *envstring)
{
#if defined(_MSC_VER)
    return _putenv(envstring);
#else
    return putenv((char *)envstring);
#endif
}

// R08 and later keep each run's temporary files in a directory of their
// own. These three make it, end the search that empties it and remove it.
// R04 builds them but never calls them.
#if SHC_RELEASE >= 5104
int SHC_CDECL stock_mkdir(const char *path)
{
#if defined(_MSC_VER)
    return _mkdir(path);
#else
    char norm[NATIVE_PATH_SIZE];

    shc_norm_path(path, norm, sizeof(norm));
    return mkdir(norm, 0700);
#endif
}

int SHC_CDECL stock_rmdir(const char *path)
{
#if defined(_MSC_VER)
    return _rmdir(path);
#else
    char norm[NATIVE_PATH_SIZE];

    shc_norm_path(path, norm, sizeof(norm));
    return rmdir(norm);
#endif
}

void SHC_CDECL stock_findclose(long handle)
{
#if defined(_MSC_VER)
    _findclose(handle);
#else
    // The driver ends a search only after stock_findnext returns -1. By
    // then the native search has closed its directory.
    (void)handle;
#endif
}
#endif

int SHC_CDECL stock_remove(const char *path)
{
#if defined(_MSC_VER)
    return remove(path);
#else
    char norm[NATIVE_PATH_SIZE];

    shc_norm_path(path, norm, sizeof(norm));
    // The native search reports no attributes, so R08 and later pass
    // remove_temp_directory's subdirectories here too. unlink refuses a
    // directory, which then stays, as on Windows.
#if SHC_RELEASE >= 5108
    return unlink(norm);
#else
    return remove(norm);
#endif
#endif
}

// driver_main never returns. It ends the run through exit_with_status. In
// R31 to R04, report_cmn_message returns, and its caller ends the run
// through stock_exit.
int SHC_CDECL main(int argc, char **argv)
{
#if !defined(_MSC_VER)
    if (shc_native_env() != 0) {
        perror("shc");
        return 1;
    }
#endif
    driver_main(argc, argv);
    return 0;
}
