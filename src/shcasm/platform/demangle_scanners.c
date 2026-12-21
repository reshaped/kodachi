// Read a decimal number and a length-prefixed name.
#include "shcasm_demangle.h"

void SHC_CDECL parse_decimal_len(const unsigned char *str, int *val_out,
                                 int *digits_out)
{
    int i;
    int val;

    i = 0;
    val = 0;
    while (str[i] != '\0') {
        val *= 10;
        val += str[i] - '0';
        i++;
    }
    *val_out = val;
    *digits_out = i;
}

short SHC_CDECL scan_length_prefixed_ident(const unsigned char *src, char *dst,
                                           int *consumed_out)
{
    unsigned char digits[SHCASM_DM_MAX_DIGITS + 1];
    int ident_len;
    int digit_len;
    int i;
    int total;

    for (i = 0; src[i] != '\0'; i++) {
        if (src[i] < '0' || src[i] > '9') {
            break;
        }
        if (SHC_RELEASE >= 5031 && i >= SHCASM_DM_MAX_DIGITS) {
            return -1;
        }
        digits[i] = src[i];
    }
    digits[i] = '\0';
    parse_decimal_len(digits, &ident_len, &digit_len);
    if (ident_len == 0) {
        return -1;
    }
    i = 0;
    total = digit_len + ident_len;
    while (i < total) {
        if (src[i] == '\0') {
            return -1;
        }
        dst[i] = (char)src[i];
        i++;
    }
    dst[i] = '\0';
    *consumed_out = total;
    return 0;
}
