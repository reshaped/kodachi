// The number of an -ASSIGNA option, read in its radix and written back in
// decimal.
#include "asmsh_number.h"

void SHC_CDECL read_binary(const char *text, unsigned int *out)
{
    unsigned int value, place;
    short count, len;
    const char *digit;

    value = 0;
    place = 1;
    len = (short)strlen(text);
    digit = text + len;
    for (count = 0; len > count; count++) {
        digit--;
        value += (*digit & 15) * place;
        place *= 2;
    }
    *out = value;
}

void SHC_CDECL read_octal(const char *text, unsigned int *out)
{
    unsigned int value, place;
    short count, len;
    const char *digit;

    value = 0;
    place = 1;
    len = (short)strlen(text);
    digit = text + len;
    for (count = 0; len > count; count++) {
        digit--;
        value += (*digit & 15) * place;
        place *= 8;
    }
    *out = value;
}

void SHC_CDECL read_decimal(const char *text, unsigned int *out)
{
    unsigned int value, place;
    short count, len;
    const char *digit;

    value = 0;
    place = 1;
    len = (short)strlen(text);
    digit = text + len;
    for (count = 0; len > count; count++) {
        digit--;
        value += (*digit & 15) * place;
        place *= 10;
    }
    *out = value;
}

void SHC_CDECL read_hex(const char *text, unsigned int *out)
{
    unsigned int value, place;
    short count, len;
    const char *digit;

    value = 0;
    place = 1;
    len = (short)strlen(text);
    digit = text + len;
    for (count = 0; len > count; count++) {
        digit--;
        if (g_digit_flags[BYTE_INDEX(*digit)] & DIGIT_DECIMAL) {
            value += (*digit & 15) * place;
        } else {
            value += ((*digit & 15) + 9) * place;
        }
        place *= 16;
    }
    *out = value;
}

void SHC_CDECL write_decimal(unsigned int value, char *out)
{
    unsigned int input;
    char current;
    char started;
    char *ptr;
    unsigned int digit;
    unsigned int divisor;

    started = 0;
    ptr = out;
    input = value;
    if (value & 0x80000000U) {
        *ptr++ = '-';
        input = ~input + 1;
    }
    for (divisor = 1000000000; divisor > 0; divisor /= 10) {
        digit = input / divisor;
        input %= divisor;
        current = (char)digit;
        if (current) {
            started = 1;
        }
        if (started == 1) {
            *ptr++ = current + '0';
        }
    }
    if (!started) {
        *ptr++ = '0';
    }
    *ptr = 0;
}
