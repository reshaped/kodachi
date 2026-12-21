// The CRT as the driver calls it. standalone/shc_crt_bridge.c defines the
// stock_ functions and the two standard streams. From R08 the matching build
// also calls the CRT's _makepath and _unlink. The prototypes name no
// parameter, since VC4 would count each name in every source that includes
// this header.
#ifndef SHC_CRT_H
#define SHC_CRT_H

#include "shc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// The driver's stdout and stderr. A stock_* function given either address
// uses the CRT's stdout or stderr in its place.
extern shc_file g_stdout_file;
extern shc_file g_stderr_file;

char *SHC_CDECL stock_strncpy(char *, const char *, unsigned int);
long SHC_CDECL stock_time(long *);
void *SHC_CDECL stock_malloc(int);
void *SHC_CDECL stock_calloc(unsigned int, unsigned int);
void SHC_CDECL stock_free(void *);
int SHC_CDECL stock_sprintf(char *, const char *, ...);
int SHC_CDECL stock_printf(const char *, ...);
int SHC_CDECL stock_fprintf(shc_file *, const char *, ...);
int SHC_CDECL stock_scanf(const char *, ...);
int SHC_CDECL stock_spawnv(int, const char *, char **);
shc_file *SHC_CDECL stock_fopen(const char *, const char *);
int SHC_CDECL stock_fclose(shc_file *);
int SHC_CDECL stock_fflush(shc_file *);
char *SHC_CDECL stock_fgets(char *, int, shc_file *);
int SHC_CDECL stock_fputs(const char *, shc_file *);
int SHC_CDECL stock_fread(void *, int, int, shc_file *);
int SHC_CDECL stock_fwrite(const void *, int, int, shc_file *);
void *(SHC_CDECL *SHC_CDECL stock_signal(int, void(SHC_CDECL *)(int)))(int);
void SHC_CDECL stock_splitpath(const char *, char *, char *, char *, char *);
char *SHC_CDECL stock_strchr(const char *, int);
SHC_NORETURN void SHC_CDECL stock_exit(int);
int SHC_CDECL stock_system(const char *);
char *SHC_CDECL stock_tmpnam(char *);
int SHC_CDECL stock_rename(const char *, const char *);
char *SHC_CDECL stock_getenv(const char *);
int SHC_CDECL stock_access(const char *, int);
char *SHC_CDECL stock_itoa(int, char *, int);
int SHC_CDECL stock_getpid(void);
int SHC_CDECL stock_putenv(const char *);
int SHC_CDECL stock_remove(const char *);

#if SHC_RELEASE >= 5104
int SHC_CDECL stock_mkdir(const char *);
int SHC_CDECL stock_rmdir(const char *);
void SHC_CDECL stock_findclose(long);
#endif

#if defined(_MSC_VER) && SHC_RELEASE >= 5108
void SHC_CDECL _makepath(char *, const char *, const char *, const char *,
                         const char *);
int SHC_CDECL _unlink(const char *);
#endif

// stock_access's result for path, or -1 without the call if path is empty.
// VC4.1, which builds R10 to R03, loads that -1 into EAX, as the originals
// do. With path[0] != '\0' && stock_access(path, mode) == 0 at the callers,
// it loads no -1. Each caller is then 5 to 10 bytes short. VC6 builds R04 to
// R13 either way.
#define ACCESS_UNLESS_EMPTY(path, mode)                                        \
    ((path)[0] != '\0' ? stock_access(path, mode) : -1)

#ifdef __cplusplus
}
#endif

#endif // SHC_CRT_H
