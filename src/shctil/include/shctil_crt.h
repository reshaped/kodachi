// The C runtime as SHCTIL calls it: the stock_ functions and the two
// standard streams. The original binds the stock_ names to its own C
// runtime. The native build defines them in
// standalone/shctil_crt_bridge.c.
#ifndef SHCTIL_CRT_H
#define SHCTIL_CRT_H

#include "shctil_types.h"

// The string functions the original calls by their own names. The Windows
// build declares them here, not through <stdlib.h> and <string.h>. With
// those headers, VC4.1 builds 39 functions differently from R10 to R03.
// VC4.2 and VC6 build demangle_cpp_symbol differently in R28 and from R04
// on.
#if defined(_MSC_VER)
shc_size_t SHC_CDECL strlen(const char *);
char *SHC_CDECL strcpy(char *, const char *);
char *SHC_CDECL strcat(char *, const char *);
int SHC_CDECL strcmp(const char *, const char *);
void *SHC_CDECL memcpy(void *, const void *, shc_size_t);
int SHC_CDECL abs(int);
#else
#include <stdlib.h>
#include <string.h>
#endif

// SHCTIL's stdout and stderr. A stock_ function given the address of
// either uses the C runtime's own stream in its place.
extern shc_file g_stdout_file;
extern shc_file g_stderr_file;

void *SHC_CDECL stock_malloc(int);
void SHC_CDECL stock_free(void *);
SHC_NORETURN void SHC_CDECL stock_exit(int);
int SHC_CDECL stock_atoi(const char *);
char *SHC_CDECL stock_getenv(const char *);
int SHC_CDECL stock_getpid(void);
void *(SHC_CDECL *SHC_CDECL stock_signal(int, void(SHC_CDECL *)(int)))(int);

shc_file *SHC_CDECL stock_fopen(const char *, const char *);
int SHC_CDECL stock_fclose(shc_file *);
int SHC_CDECL stock_fflush(shc_file *);
int SHC_CDECL stock_fputc(int, shc_file *);
int SHC_CDECL stock_fputs(const char *, shc_file *);
char *SHC_CDECL stock_fgets(char *, int, shc_file *);
int SHC_CDECL stock_fread(void *, int, int, shc_file *);
int SHC_CDECL stock_fwrite(const void *, int, int, shc_file *);
// stock_fseek's origin for an offset from the file's start, as the C
// runtime's stdio.h numbers it.
#define SHCTIL_SEEK_SET 0
int SHC_CDECL stock_fseek(shc_file *, long, int);
long SHC_CDECL stock_ftell(shc_file *);
void SHC_CDECL stock_rewind(shc_file *);
char *SHC_CDECL stock_tmpnam(char *);

int SHC_CDECL stock_access(const char *, int);
int SHC_CDECL stock_remove(const char *);
int SHC_CDECL stock_rename(const char *, const char *);
char *SHC_CDECL stock_fullpath(char *, const char *, unsigned int);

char *SHC_CDECL stock_strncpy(char *, const char *, shc_size_t);
int SHC_CDECL stock_strncmp(const char *, const char *, shc_size_t);
int SHC_CDECL stock_sprintf(char *, const char *, ...);
int SHC_CDECL stock_sscanf(const char *, const char *, ...);

#endif // SHCTIL_CRT_H
