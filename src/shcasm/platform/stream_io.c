// Read and write files by the byte, find a path's full spelling, and store
// numbers big-endian.
#include "shcasm_crt.h"
#include "shcasm_platform.h"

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

char *SHC_CDECL get_full_path(const char *rel_path, char *abs_buf)
{
    return stock_fullpath(abs_buf, rel_path, SHCASM_FULL_PATH_SIZE);
}

short SHC_CDECL store_u32_big_endian(const void *src, void *dst)
{
#if defined(_MSC_VER)
    const int *value = (const int *)src;
    int swapped;

    // VC6 builds the originals of R04 to R13 only with src read at each term.
    // VC4.1 builds the earlier releases' from either.
    swapped = 0;
    swapped |= ((unsigned int)*value << 24) & 0xff000000U;
    swapped |= ((unsigned int)*value << 8) & 0x00ff0000;
    swapped |= (*value >> 8) & 0x0000ff00;
    swapped |= (*value >> 24) & 0x000000ff;
    *(int *)dst = swapped;
#else
    // The debug records' fields lie at odd offsets, which only memcpy may read
    // and write on every host.
    unsigned int value;
    unsigned char bytes[4];

    memcpy(&value, src, sizeof(value));
    bytes[0] = (unsigned char)(value >> 24);
    bytes[1] = (unsigned char)(value >> 16);
    bytes[2] = (unsigned char)(value >> 8);
    bytes[3] = (unsigned char)value;
    memcpy(dst, bytes, sizeof(bytes));
#endif
    return 0;
}

short SHC_CDECL store_u16_big_endian(const void *src, void *dst)
{
#if defined(_MSC_VER)
    short value;
    short swapped;

    value = *(const short *)src;
    swapped = 0;
    swapped |= (short)((value >> 8) & 0x00ff);
    swapped |= (short)(((unsigned int)value << 8) & 0xff00);
    *(short *)dst = swapped;
#else
    unsigned short value;
    unsigned char bytes[2];

    memcpy(&value, src, sizeof(value));
    bytes[0] = (unsigned char)(value >> 8);
    bytes[1] = (unsigned char)value;
    memcpy(dst, bytes, sizeof(bytes));
#endif
    return 0;
}
