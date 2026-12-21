// The digit fields that the listing and the reports write, and the decimal
// that an option such as LINES= or COLUMNS= reads.
#include "asmsh_number.h"

void SHC_CDECL decimal_field(unsigned int value, int width, char *out)
{
    char buffer[10], *p;
    int div, i, found;

    p = buffer;
    for (div = 1000000000; div > 0; div /= 10) {
        *p++ = (char)(value / div);
        value %= div;
    }
    if (width > 10) {
        width = 10;
    }
    p = &buffer[10 - width];
    found = 0;
    for (i = 0; width > i; i++) {
        if (*p == 0) {
            if (!found) {
                if (width - 1 != i) {
                    *out = ' ';
                } else {
                    *out = '0';
                }
            } else {
                *out = '0';
            }
        } else {
            *out = *p + '0';
            found = 1;
        }
        out++;
        p++;
    }
}

void SHC_CDECL hex_bytes(const char *src, int length, char *out)
{
    int i;
    char high, low;

    for (i = 0; i < length; i++) {
        high = (*src >> 4) & 15;
        low = *src & 15;
        if (high <= 9) {
            *out = high + '0';
        } else {
            *out = high + 'A' - 10;
        }
        out++;
        if (low <= 9) {
            *out = low + '0';
        } else {
            *out = low + 'A' - 10;
        }
        src++;
        out++;
    }
}

void SHC_CDECL hex_field(const int *words, int width, char *out)
{
    char digits[16], *p;
    int n;

    p = digits;
    for (n = 24; n >= 0; n -= 8) {
        *p++ = (*words >> (n + 4)) & 15;
        *p++ = (*words >> n) & 15;
    }
    words++;
    for (n = 24; n >= 0; n -= 8) {
        *p++ = (*words >> (n + 4)) & 15;
        *p++ = (*words >> n) & 15;
    }
    if (width > 16) {
        width = 16;
    }
    p = &digits[16 - width];
    for (n = 0; n < width; n++) {
        if (*p <= 9) {
            *out = *p + '0';
        } else {
            *out = *p + 'A' - 10;
        }
        out++;
        p++;
    }
}

int SHC_CDECL parse_decimal_field(const char *text, int length, int *out)
{
    int sum, i;

    if (length < 1 || length > 9) {
        return 1;
    }
    sum = 0;
    for (i = 0; length > i; i++) {
        if (*text >= '0' && *text <= '9') {
            sum = (*text & 15) + sum * 10;
        } else {
            return 1;
        }
        text++;
    }
    *out = sum;
    return 0;
}
