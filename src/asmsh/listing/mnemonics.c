// The DSP mnemonics a message names, in the listing.
#include "asmsh_dsp.h"
#include "asmsh_listing.h"

// The originals search the mnemonics through a second name of
// g_dsp_mnemonics, to the row past its last. The native build stops at the
// last.
#if defined(_MSC_VER)
extern asmsh_dsp_mnemonic g_listing_opcodes[];
#define LISTING_MNEMONICS g_listing_opcodes
#define LAST_MNEMONIC DSP_MNEMONIC_ROWS
#else
#define LISTING_MNEMONICS g_dsp_mnemonics
#define LAST_MNEMONIC (DSP_MNEMONIC_ROWS - 1)
#endif

// Find the mnemonic whose id is wanted, by a binary search, and append its
// name, without the blanks, at out.
#define APPEND_MNEMONIC(wanted)                                                \
    do {                                                                       \
        lower = 0;                                                             \
        high = LAST_MNEMONIC;                                                  \
        while (lower <= high) {                                                \
            pos = (lower + high) / 2;                                          \
            if (LISTING_MNEMONICS[pos].id == (wanted)) {                       \
                break;                                                         \
            } else if (LISTING_MNEMONICS[pos].id > (wanted)) {                 \
                high = pos - 1;                                                \
            } else {                                                           \
                lower = pos + 1;                                               \
            }                                                                  \
        }                                                                      \
        word[0] = LISTING_MNEMONICS[pos].name[0];                              \
        word[1] = LISTING_MNEMONICS[pos].name[1];                              \
        word[2] = LISTING_MNEMONICS[pos].name[2];                              \
        unpack_mnemonic(word, name, 3);                                        \
        for (n = 0; name[n] != ' '; n++) {                                     \
            *out++ = name[n];                                                  \
        }                                                                      \
    } while (0)

void SHC_CDECL append_mnemonics(short first, short last, char *dest)
{
    int lower, high, pos, n;
    int word[3];
    char *out = dest;
    char name[DSP_NAME_BYTES];

    if (first) {
        out[-1] = ' ';
        *out++ = '(';
        APPEND_MNEMONIC(first);
        if (!last) {
            *out++ = ')';
            *out = 0;
        } else {
            *out++ = ',';
            APPEND_MNEMONIC(last);
            *out++ = ')';
            *out = 0;
        }
    }
}

void SHC_CDECL unpack_mnemonic(const int *words, char *out, int length)
{
    int i, j;

    for (i = 0; i < length; i++) {
        for (j = 0; j < 4; j++) {
            *out++ = (char)(*words >> (24 - j * 8));
        }
        words++;
    }
}
