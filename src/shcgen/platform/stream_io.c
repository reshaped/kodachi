// Reading and writing a file, as every .cmn reader and writer and the stage's
// own files do.
#include "shcgen_crt.h"
#include "shcgen_request.h"

int SHC_CDECL read_file_bytes(shcgen_file *fp, void *buf, unsigned int size)
{
    int received;

    if (buf != 0 && fp != 0) {
        if ((int)size > 0) {
            received = stock_fread(buf, 1, (int)size, fp);
            if (received != 0) {
                return received;
            }
            if ((fp->flag & SHC_IOEOF) != 0) {
                return (fp->flag & SHC_IOERR) ? -1 : 0;
            }
            // VC4.1 builds R10 to R03's original only with a return of -1 in
            // each branch: sharing one makes the function 72 bytes, not 86.
            // VC6 builds R04 to R13's either way.
            return -1;
        }
        return -1;
    }
    return -1;
}

int SHC_CDECL write_file_bytes(shcgen_file *fp, const void *buf, int size)
{
    if (buf == 0 || fp == 0) {
        return -1;
    }
    if (size > 0) {
        if (stock_fwrite(buf, size, 1, fp) == 0) {
            // VC6 builds R04 to R13's original only with the return here:
            // through size the function is 54 bytes, not 51. VC4.1 builds R10
            // to R03's only through size: 5 of 65 bytes differ otherwise.
#if SHC_VC6
            return -1;
#else
            size = -1;
#endif
        }
        return size;
    }
    return -1;
}
