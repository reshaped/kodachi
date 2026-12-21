// The C runtime calls that CNVS makes by a stock_ name. The original
// binds them to its own C runtime. The native build defines them in
// standalone/state.c and native/main.c. Every other call, such as malloc
// and fopen, goes straight to the C library in both builds.
#ifndef CNVS_CRT_H
#define CNVS_CRT_H

#include "cnvs_types.h"

// stock_access's mode that tests only whether a path exists.
#define CNVS_ACCESS_EXISTS 0
// stock_open's mode for a read-only binary open, the C runtime's
// _O_RDONLY | _O_BINARY. The native stock_open accepts no other.
#define CNVS_READ_BINARY 0x8000

int SHC_CDECL stock_access(const char *, int);
int SHC_CDECL stock_open(const char *, int, ...);
int SHC_CDECL stock_close(int);
// The calls on a descriptor each return -1 on failure. stock_seek returns
// the new offset, and stock_read the bytes it read, which may fall short
// of the count asked for.
int SHC_CDECL stock_seek(int, int, int);
int SHC_CDECL stock_read(int, unsigned char *, unsigned int);
int SHC_CDECL stock_printf(const char *, ...);
int SHC_CDECL stock_fprintf(FILE *, const char *, ...);
void SHC_CDECL stock_exit(int);

#endif // CNVS_CRT_H
