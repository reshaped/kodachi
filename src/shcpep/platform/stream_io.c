// Byte-counted reads and single-item writes on SHCPEP's streams.
#include "shcpep_io.h"

int SHC_CDECL read_file_bytes(shc_file *fp, void *buf, unsigned int size)
{
    int bytes;

    if (buf == 0 || fp == 0) {
        return -1;
    }
    if ((int)size > 0) {
        bytes = stock_fread(buf, 1, (int)size, fp);
        if (bytes != 0) {
            return bytes;
        }
        if ((fp->flag & SHC_IOEOF) != 0) {
            return (fp->flag & SHC_IOERR) ? -1 : 0;
        }
        return -1;
    }
    return -1;
}

int SHC_CDECL write_file_bytes(shc_file *fp, const void *buf, int size)
{
    if (buf == 0 || fp == 0) {
        return -1;
    }
    if (size > 0) {
        if (stock_fwrite(buf, size, 1, fp) == 0) {
#if SHC_VC4
            // VC4.1 in R10 to R03 sets ESI to -1 on failure. An early return
            // sets EAX. VC6 jumps to the error return.
            size = -1;
#else
            return -1;
#endif
        }
        return size;
    }
    return -1;
}
