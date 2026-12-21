// Overlapping byte moves, 4-byte NUL-padded heap copies, and 1024-byte
// buffered intermediate stream output.
#include "shcfrt_crt.h"
#include "shcfrt_io.h"
#include "shcfrt_macro.h"

void *SHC_CDECL c_memmove(void *dst, const void *src, unsigned int n)
{
    // Under VC4.1 the order of s and d decides the backward copy's
    // registers. R10's and R26's originals need d first: with s first, d is
    // in EDX and s in ECX, where they have ECX and EDX. The other VC4.1
    // builds need s first, and have 67 bytes for 68 with d first. VC6
    // builds from either.
#if SHC_RELEASE >= 5031
    const char *s;
    char *d;
#else
    char *d;
    const char *s;
#endif

    // VC6 builds the originals of R04 and later only from the counted
    // loops: from the loops on n, 58 of 70 bytes differ. VC4.1 builds its
    // originals only from the loops on n: counted, it has 64 bytes for 68.
#if SHC_VC6
    unsigned int i;

    d = (char *)dst;
    s = (const char *)src;
    if (dst != src) {
        if (d < s) {
            for (i = 0; i < n; ++i) {
                *d++ = *s++;
            }
        } else {
            s += n;
            d += n;
            for (i = 0; i < n; ++i) {
                *--d = *--s;
            }
        }
    }
#else
    if (src != dst) {
        if ((const char *)src > (const char *)dst) {
            d = (char *)dst;
            s = (const char *)src;
            while (n != 0) {
                *d++ = *s++;
                --n;
            }
        } else {
            d = (char *)dst + (int)n;
            s = (const char *)src + (int)n;
            while (n != 0) {
                *--d = *--s;
                --n;
            }
        }
    }
#endif
    return dst;
}

char *SHC_CDECL alloc_aligned_copy(int len, const char *src)
{
    int i;
    char *dst;
    char *base;

    dst = (char *)stock_malloc((unsigned int)((len + 3) & ~3));
    base = dst;
    if (dst == 0) {
        fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
    } else {
        for (i = 1; i <= len; ++i) {
            *dst = *src;
            ++dst;
            ++src;
        }
        for (; i <= ((len + 3) & ~3); ++i) {
            *dst++ = '\0';
        }
    }
    return base;
}

void SHC_CDECL buf_write(shcfrt_stream *bs, const void *data, int len)
{
    int i;

    if ((g_debug_flags & SHCFRT_DBG_BUF_IO) != 0) {
        // When SHCFRT_DBG_BUF_IO is active, the trace prints instead of
        // writing to disk and passes bs->fp (a shc_file *) to %s.
        stock_printf(g_fmt_buf_write, bs->fp);
        stock_printf(g_fmt_buf_pdb_ntb, data, len);
        dump_buf_write_debug(data, len);
        return;
    }
    for (i = 0; i < len; ++i) {
        if (bs->pos == SHCFRT_BUFFER_SIZE) {
            buf_flush(bs);
        }
        bs->buf[bs->pos] = ((const char *)data)[i];
        ++bs->pos;
    }
}

void SHC_CDECL buf_flush(shcfrt_stream *bs)
{
    if ((g_debug_flags & SHCFRT_DBG_BUF_IO) != 0) {
        stock_printf(g_fmt_buflsh);
        return;
    }
    if (bs->pos > 0) {
        if (write_cmn_bytes(bs->fp, bs->buf, bs->pos) != -1) {
            bs->pos = 0;
        } else {
            report_cmn_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED,
                               0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
    }
}
