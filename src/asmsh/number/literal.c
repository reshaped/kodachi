// The digits of an integer literal in each radix, and a character
// constant.
#include "asmsh_number.h"

int SHC_CDECL parse_binary(const char *src, int length, unsigned int *out)
{
    int result;
    unsigned int sign_bit;

    *out = 0;
    result = 0;
    if (length <= 0) {
        return LITERAL_EMPTY;
    }
    while (*src == '0') {
        src++;
        length--;
    }
    if (length > 32) {
        result = LITERAL_RANGE;
        src += length - 32;
        length = 32;
    }
    sign_bit = 0;
    // Of 32 digits, a leading 1 becomes bit 31 apart from the rest.
    if (length == 32 && *src == '1') {
        sign_bit = 0x80000000U;
        src++;
        length--;
    }
    while (length-- > 0) {
        if (*src == '0' || *src == '1') {
            *out = (*out << 1) + (*src - '0');
        } else {
            *out = 0;
            return LITERAL_INVALID;
        }
        src++;
    }
    *out += sign_bit;
    return result;
}

int SHC_CDECL parse_octal(const char *src, int length, unsigned int *out)
{
    int result;
    unsigned int sign_bit;

    result = 0;
    *out = 0;
    if (length <= 0) {
        return LITERAL_EMPTY;
    }
    while (*src == '0') {
        src++;
        length--;
    }
    if (length > 11 || (length == 11 && *src > '3')) {
        result = LITERAL_RANGE;
    }
    sign_bit = 0;
    // Of 11 digits, a first digit's bit 1 becomes bit 31 apart from the
    // rest, and its bit 2 is lost.
    if (length == 11 && *src >= '0' && *src <= '7' && (*src & 2)) {
        sign_bit = 0x80000000U;
        *out = *src & 1;
        src++;
        length--;
    }
    while (length-- > 0) {
        if (*src >= '0' && *src <= '7') {
            *out = *out * 8 + (*src - '0');
        } else {
            *out = 0;
            return LITERAL_INVALID;
        }
        src++;
    }
    *out += sign_bit;
    return result;
}

int SHC_CDECL parse_decimal(const char *src, int length, unsigned int *out,
                            int after_minus)
{
    int code;
    const char *limit;
    int count, sign;

    code = 0;
    *out = 0;
    sign = -1;
    limit = g_decimal_limit;
    if (after_minus) {
        limit = g_alt_decimal_limit;
    }
    if (length <= 0) {
        return LITERAL_EMPTY;
    }
    while (*src == '0') {
        src++;
        length--;
    }
    count = (int)strlen(limit);
    if (count < length ||
        (count == length && strncmp(src, limit, length) > 0)) {
        code = LITERAL_RANGE;
    }
    // *out takes the digits' value negated, and sign turns it back.
    while (length-- > 0) {
        if (CTYPE_IS((int)*src, CTYPE_DIGIT)) {
            *out = *out * 10 - (*src - '0');
        } else {
            *out = 0;
            return LITERAL_INVALID;
        }
        src++;
    }
    *out *= sign;
    return code;
}

int SHC_CDECL parse_hex(const char *src, int length, unsigned int *out)
{
    int result;
    unsigned int sign_bit;

    result = 0;
    *out = 0;
    if (length <= 0) {
        return LITERAL_EMPTY;
    }
    while (*src == '0') {
        src++;
        length--;
    }
    if (length > 8) {
        result = LITERAL_RANGE;
    }
    sign_bit = 0;
    // Of eight digits, a first 8 or 9 becomes bit 31 apart from the rest. A
    // first letter is read whole.
    if (length == 8 && CTYPE_IS((int)*src, CTYPE_DIGIT) &&
        (HEX_VALUE(*src) & 8)) {
        sign_bit = 0x80000000U;
        *out = HEX_VALUE(*src) & 7;
        src++;
        length--;
    }
    while (length-- > 0) {
        if (CTYPE_IS((int)*src, CTYPE_HEX)) {
            *out = (*out << 4) + HEX_VALUE(*src);
        } else {
            *out = 0;
            return LITERAL_INVALID;
        }
        src++;
    }
    *out += sign_bit;
    return result;
}

int SHC_CDECL pack_quoted(const char *src, int length, unsigned int *out)
{
    int size;
    char c;
    int code;

    size = 0;
    *out = 0;
    c = *src;
    if (c != '"' || src[length - 1] != c) {
        return LITERAL_INVALID;
    }
    src++;
    length--;
    while (length > 1) {
        c = *src;
        if (c == '"') {
            if (src[1] == c && length > 2) {
                src++;
                length--;
            } else {
                *out = 0;
                return LITERAL_INVALID;
            }
        }
        if (size < 4) {
            code = c;
            code &= 0xff;
            *out = (*out << 8) | code;
        } else {
            return LITERAL_STRING_TOO_LONG;
        }
        size++;
        src++;
        length--;
    }
    return 0;
}
