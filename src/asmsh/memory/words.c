// The small helpers: a text copy, the two clears of a block, and six copies,
// loads and stores that nothing calls.
#include "asmsh_memory.h"
#include "asmsh_types.h"

void SHC_CDECL copy_text(const char *source, char *out)
{
    while (*source) {
        *out++ = *source++;
    }
}

void SHC_CDECL clear_halves(unsigned short *out, int bytes)
{
    short count, position;

    count = (short)(bytes / 2);
    for (position = 0; position < count; position++) {
        *out++ = 0;
    }
}

void SHC_CDECL clear_words(unsigned int *out, int bytes)
{
    short count, position;

    count = (short)(bytes / 4);
    for (position = 0; position < count; position++) {
        *out++ = 0;
    }
}

void SHC_CDECL append_value_bytes(const unsigned char *value,
                                  unsigned char **cursor)
{
    unsigned char *p;
    short i;

    p = *cursor;
    for (i = 0; i < (short)sizeof(asmsh_value); i++) {
        *p++ = *value++;
    }
    *cursor = p;
}

void SHC_CDECL copy_word_pair(const unsigned int **src, unsigned int **out)
{
    **out++ = **src++;
    **out++ = **src++;
}

unsigned int SHC_CDECL load_word(const unsigned int *p)
{
    return *p;
}

unsigned short SHC_CDECL load_half(const unsigned short *p)
{
    return *p;
}

void SHC_CDECL store_half(unsigned short *p, unsigned int value)
{
    *p = (unsigned short)value;
}

void SHC_CDECL store_word(unsigned int *p, unsigned int value)
{
    *p = value;
}
