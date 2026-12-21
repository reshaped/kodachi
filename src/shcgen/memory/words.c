// The copy and the clear of a run of four-byte words.
#include "shcgen_crt.h"
#include "shcgen_memory.h"

void SHC_CDECL copy_words(void *dst, const void *src, int count)
{
    for (; count > 0; count--) {
        // The callers copy whole records, which C doesn't let a program read
        // as unsigned ints. The native build copies their bytes.
#if !defined(_MSC_VER)
        memmove(dst, src, sizeof(unsigned int));
#else
        *(unsigned int *)dst = *(const unsigned int *)src;
#endif
        dst = (unsigned char *)dst + sizeof(unsigned int);
        src = (const unsigned char *)src + sizeof(unsigned int);
    }
}

void SHC_CDECL zero_words(void *dst, int count)
{
    // As in copy_words, the native build clears bytes.
#if !defined(_MSC_VER)
    if (count > 0) {
        memset(dst, 0, (size_t)count * sizeof(unsigned int));
    }
#else
    unsigned int *words = dst;
    int i;

    for (i = 0; i < count; i++) {
        words[i] = 0;
    }
#endif
}
