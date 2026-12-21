// The C runtime as the assembler calls it. A stream is the C library's FILE,
// and the standard functions keep their C names in every build. A stock_
// name is a function or an object of the original's own C runtime that the
// standard gives no name, or that the native build must stand in for.
// native/runtime.c defines those.
#ifndef ASMSH_CRT_H
#define ASMSH_CRT_H

#include "asmsh_abi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The exit that ends every run. The native build's first closes the text
// files still open for writing.
void SHC_CDECL stock_exit(int status);

#if !defined(_MSC_VER)
// The original's runtime keeps a text file's line ends as CR LF, gives the
// program LF, and ends a text file it reads at a Ctrl-Z. The native build
// opens, closes and removes its files through these three, which do the same.
// A text file is read through a copy made as it opens, and one that was
// written takes its CR LF line ends as it closes. A mode with a 'b' is the C
// library's own.
FILE *SHC_CDECL stock_fopen(const char *path, const char *mode);
int SHC_CDECL stock_fclose(FILE *stream);
int SHC_CDECL stock_remove(const char *path);
#define fopen stock_fopen
#define fclose stock_fclose
#define remove stock_remove

// In a path given to the native build's stock_ functions, a backslash is the
// host's '/', and a Z: before one is dropped. So no file's own name can have
// a backslash.
#endif

// The character classes of the original's C runtime, as VC4.0's <ctype.h>
// reads them. stock_pctype points at a class word for each character from
// -128 to 255, and stock_mb_cur_max is the most bytes a character takes, 1
// in the C locale. stock_isctype returns the bits of mask in ch's class.
// The native table gives no class to a byte from 0x80 up, read as signed or
// unsigned.
extern const unsigned short *stock_pctype;
extern int stock_mb_cur_max;
int SHC_CDECL stock_isctype(int ch, int mask);

// A class word's bits.
#define CTYPE_UPPER 1
#define CTYPE_LOWER 2
#define CTYPE_DIGIT 4
#define CTYPE_SPACE 8
#define CTYPE_PUNCT 0x10
#define CTYPE_CONTROL 0x20
#define CTYPE_BLANK 0x40
#define CTYPE_HEX 0x80

// Nonzero if c's class has a bit of mask. This is the test VC4.0's isdigit,
// isspace and their like expand to, which the originals hold inline. c
// indexes the table as it is. A char from 0x80 up is negative and reads
// before the entry for 0, where the original's table has no entries.
#define CTYPE_IS(c, mask)                                                      \
    (stock_mb_cur_max > 1 ? stock_isctype((c), (mask))                         \
                          : stock_pctype[(c)] & (mask))

// The C library's tolower: ch in lower case if it is A to Z, else ch.
int SHC_CDECL stock_tolower(int ch);

// The working directory, and that of a drive, 1 for A: the C runtime's
// _getcwd and _getdcwd. Each writes at most capacity bytes to out and
// returns out, or NULL on failure. The native build has one drive, Z, whose
// directory is the host's with each '/' made a backslash.
char *SHC_CDECL stock_getcwd(char *out, int capacity);
char *SHC_CDECL stock_getdcwd(int drive, char *out,
                              int capacity);

// The C runtime's _access and _mkdir. Each returns 0, or -1 on failure.
// FILE_EXISTS is the mode that tests only whether a path exists.
#define FILE_EXISTS 0
int SHC_CDECL stock_access(const char *path, int mode);
int SHC_CDECL stock_mkdir(const char *path);

// The process's ID, which names the temporary files: Win32's
// GetCurrentProcessId.
unsigned long SHC_CDECL stock_process_id(void);

#endif // ASMSH_CRT_H
