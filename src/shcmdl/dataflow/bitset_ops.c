// The dataflow sets' AND, OR and comparison, and their debug dump.
#include "shcmdl/trace.h"
#include "shcmdl_crt.h"
#include "shcmdl_dataflow.h"

// The Windows caller promotes remaining to int. VC6 sign-extends its low
// byte after the first decrement, limiting R04 to R13 to 128 words.
void SHC_CDECL bitset_and(unsigned int *dst, unsigned int *left,
                          unsigned int *right, char remaining)
{
    while (remaining-- != 0) {
        *dst++ = *left++ & *right++;
    }
}

void SHC_CDECL bitset_or(unsigned int *dst, unsigned int *left,
                         unsigned int *right, char remaining)
{
    while (remaining-- != 0) {
        *dst++ = *left++ | *right++;
    }
}

void SHC_CDECL dump_bitset(unsigned int *bits, int words, const char *title)
{
    int word;
    int bit;

    stock_fprintf(&g_stdout_file, TRACE_BITSET_TITLE, title);
    for (word = 0; word < words; word++) {
        // Each compiler needs its loop of dump_loop_table's two.
#if SHC_VC6
        for (bit = SHCMDL_WORD_BITS - 1; bit > -1; bit--) {
            stock_fprintf(&g_stdout_file, "%1d",
                          bits[word] & (1U << bit) ? 1 : 0);
#else
        for (bit = 0; bit < SHCMDL_WORD_BITS; bit++) {
            stock_fprintf(
                &g_stdout_file, "%1d",
                bits[word] & (1U << (SHCMDL_WORD_BITS - 1 - bit)) ? 1 : 0);
#endif
        }
        stock_fprintf(&g_stdout_file, "\n");
    }
}

int SHC_CDECL bitsets_differ(unsigned int *a, unsigned int *b, int words)
{
    int different = 0;

    while (words-- != 0) {
        if (*a++ != *b++) {
            different = 1;
        }
    }
    return different;
}
