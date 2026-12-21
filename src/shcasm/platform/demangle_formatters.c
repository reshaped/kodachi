// Write an array's dimensions, a back-reference's argument and a name in
// C++, for demangle_type_list.
#include "shcasm_demangle.h"

short SHC_CDECL format_array_dims(const char *src, char *dst, int *consumed_out)
{
    char raw[SHCASM_DM_NAME_SIZE];
    int raw_len;
    short i;
    short rc;

    rc = scan_array_dim_raw(src, raw, &raw_len);
    if (rc == 0) {
        for (i = 0; raw[i] != '\0'; i++) {
            if (raw[i] == 'A') {
                dst[i] = '[';
            } else if (raw[i] == '_') {
                dst[i] = ']';
            } else {
                dst[i] = raw[i];
            }
        }
        dst[i] = '\0';
        *consumed_out = raw_len;
    }
    return rc;
}

short SHC_CDECL resolve_arg_backref(const unsigned char *src, char *dst,
                                    int *consumed_out)
{
    unsigned char digits[SHCASM_DM_INDEX_SIZE];
    int digit_len;
    int idx;
    short i;

#if SHC_RELEASE >= 5031
    // From R31 on, a back-reference has one digit, and a digit after it
    // starts the next argument. The original keeps its bound of nine,
    // dead since the loop runs once.
    for (i = 0; i < 1; i++) {
        if (src[i + 1] < '0' || src[i + 1] > '9') {
            break;
        }
        if (i >= 9) {
            return -1;
        }
        digits[i] = src[i + 1];
    }
#else
    // Earlier releases read every digit, so an index of
    // SHCASM_DM_INDEX_SIZE digits or more is written past digits.
    for (i = 0; src[i + 1] != '\0'; i++) {
        if (src[i + 1] < '0' || src[i + 1] > '9') {
            break;
        }
        digits[i] = src[i + 1];
    }
#endif
    digits[i] = '\0';
    parse_decimal_len(digits, &idx, &digit_len);
    if (idx == 0) {
        return -1;
    }
    if (g_arg_types[idx - 1].kind == 0) {
        return -1;
    }
    strcpy(dst, g_arg_types[idx - 1].text);
    *consumed_out = digit_len + 1;
    return 0;
}

short SHC_CDECL extract_length_prefixed_ident(const unsigned char *src,
                                              char *dst, int *consumed_out)
{
    unsigned char digits[SHCASM_DM_MAX_DIGITS + 1];
    int i;
    int ident_len;
    int digit_len;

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
    for (i = 0; i < ident_len; i++) {
        dst[i] = (char)src[digit_len + i];
    }
    dst[i] = '\0';
    *consumed_out = digit_len + ident_len;
    return 0;
}
