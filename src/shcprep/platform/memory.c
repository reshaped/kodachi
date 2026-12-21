// Copies, fills, compares, a substring search and byte swaps.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_io.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_operators.h"
#include "shcprep_output.h"
#include "shcprep_source.h"

#include <stddef.h>
#include <string.h>

void *SHC_CDECL c_memmove(void *dst, const void *src, unsigned int n)
{
    char *to;
    const char *from;
    unsigned int i;

    // The buffers need not belong to the same array. Compare addresses
    // as integers so the direction is defined in that case too.
    if (dst != src) {
        if ((size_t)dst < (size_t)src) {
            to = dst;
            from = src;
            for (i = 0; i < n; ++i) {
                *to++ = *from++;
            }
        } else {
            to = (char *)dst + n;
            from = (const char *)src + n;
            for (i = 0; i < n; ++i) {
                *--to = *--from;
            }
        }
    }
    return dst;
}

void SHC_CDECL zero_dwords(void *dst, int count)
{
#if defined(_MSC_VER)
    int *word;

    word = dst;
    while (count > 0) {
        *word++ = 0;
        --count;
    }
#else
    // Some records hold pointers. Writing through int * would alias
    // those fields, and a caller can also pass an unaligned address.
    if (count > 0) {
        memset(dst, 0, (size_t)count * 4);
    }
#endif
}

void SHC_CDECL copy_dwords(const void *src, void *dst, int count)
{
    int bytes;

    bytes = 4 * count;
    while (bytes > 0) {
        *(char *)dst = *(const char *)src;
        dst = (char *)dst + 1;
        src = (const char *)src + 1;
        --bytes;
    }
}

char *SHC_CDECL alloc_aligned_copy(int len, char *src)
{
    char *copy;
    char *end;
    int i;

    end = stock_malloc(SHCPREP_WORD_BYTES(len));
    copy = end;
    if (end == 0) {
        fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
    } else {
        for (i = 1; i <= len; ++i) {
            *end = *src;
            ++end;
            ++src;
        }
        for (; i <= SHCPREP_WORD_BYTES(len); ++i) {
            *end++ = '\0';
        }
    }
    return copy;
}

int SHC_CDECL compare_sized_strings(int len1, int len2, const char *s1,
                                    const char *s2)
{
    int different;

    if (len1 != len2) {
        different = 1;
    } else {
        different = 0;
        while (len1 > 0) {
            if (*s1 != *s2) {
                different = 1;
                break;
            }
            ++s1;
            ++s2;
            --len1;
        }
    }
    return different;
}

const char *SHC_CDECL find_substring(const char *haystack, const char *needle)
{
    unsigned int needle_len;
    int positions;
    int i;

    needle_len = strlen(needle);
    positions = (int)strlen(haystack) - (int)needle_len + 1;
    if (positions > 0 && needle_len > 0) {
        for (i = 0; i < positions; ++i) {
            if (memcmp(haystack + i, needle, needle_len) == 0) {
                return haystack + i;
            }
        }
    }
    return 0;
}

// The native build needs an unaligned copy. VC4.1 builds R26 to R03 only
// without memcpy. With it, VC4.1 allocates a stack slot in each swap.
short SHC_CDECL bswap32_to_ptr(const void *src, void *dst)
{
#if defined(_MSC_VER)
    const int *word = (const int *)src;
#else
    int value;
    const int *word = &value;
#endif
    int reversed;

#if !defined(_MSC_VER)
    memcpy(&value, src, sizeof(value));
#endif
    reversed = (int)(((unsigned int)*word & 0xff) << 24);
    reversed |= (*word & 0xff00) << 8;
    reversed |= (*word & 0xff0000) >> 8;
    reversed |= (*word >> 24) & 0xff;
#if defined(_MSC_VER)
    *(int *)dst = reversed;
#else
    memcpy(dst, &reversed, sizeof(reversed));
#endif
    return 0;
}

short SHC_CDECL bswap16_to_ptr(const void *src, void *dst)
{
    short word;
    short reversed;

#if defined(_MSC_VER)
    word = *(const short *)src;
#else
    memcpy(&word, src, sizeof(word));
#endif
    reversed = (short)((word >> 8) & 0xff);
    reversed |= (short)((word & 0xff) << 8);
#if defined(_MSC_VER)
    *(short *)dst = reversed;
#else
    memcpy(dst, &reversed, sizeof(reversed));
#endif
    return 0;
}
