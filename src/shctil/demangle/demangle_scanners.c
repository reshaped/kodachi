// Read a decimal number, and copy a mangled token as the name spells it, for
// demangle_function_args.
#include "shctil_demangle.h"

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
    unsigned char digits[SHCTIL_DM_MAX_DIGITS + 1];
    int ident_len;
    int digit_len;
    int i;
    int total;

    for (i = 0; src[i] != '\0'; i++) {
        if (src[i] < '0' || src[i] > '9') {
            break;
        }
        if (SHC_RELEASE >= 5031 && i >= SHCTIL_DM_MAX_DIGITS) {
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

short SHC_CDECL scan_qualified_name_raw(const unsigned char *src, char *dst,
                                        int *consumed_out)
{
    char part_buf[SHCTIL_DM_NAME_SIZE];
    unsigned char digits[SHCTIL_DM_MAX_DIGITS + 1];
    int part_len;
    int digit_len;
    int i;
    int count;
    int pos;

    for (i = 0; src[i + 1] != '\0'; i++) {
        if (src[i + 1] < '0' || src[i + 1] > '9') {
            break;
        }
        if (SHC_RELEASE >= 5031 && i >= SHCTIL_DM_MAX_DIGITS) {
            return -1;
        }
        digits[i] = src[i + 1];
    }
    digits[i] = '\0';
    parse_decimal_len(digits, &count, &digit_len);
    if (count == 0) {
        return -1;
    }
    if (src[digit_len + 1] == '_' && src[digit_len + 2] == '_') {
        pos = digit_len + 3;
        for (i = 0; i < count; i++) {
            if (scan_length_prefixed_ident(src + pos, part_buf, &part_len) !=
                0) {
                return -1;
            }
            pos += part_len;
        }
        stock_strncpy(dst, (const char *)src, (shc_size_t)pos);
        dst[pos] = '\0';
        *consumed_out = pos;
        return 0;
    }
    return -1;
}

short SHC_CDECL scan_array_dim_raw(const char *src, char *dst,
                                   int *consumed_out)
{
    int i;
    short found;

    found = 0;
    for (i = 0; src[i] != '\0'; i++) {
        // VC4.1 and VC6, R26 to R13, build the original only with the copy in
        // each branch. With one copy before the test, VC4.1 compares src[i] in
        // memory, where the original compares BL. VC6 counts i in EDX, where
        // the original has ESI.
        if (src[i] == '_') {
            dst[i] = src[i];
            if (src[i + 1] == '\0') {
                break;
            }
            if (src[i + 1] != 'A') {
                found = 1;
                break;
            }
        } else {
            dst[i] = src[i];
        }
    }
    if (found == 1) {
        dst[i + 1] = '\0';
        *consumed_out = i + 1;
        return 0;
    }
    return -1;
}

short SHC_CDECL scan_backref_token(const unsigned char *src, char *dst,
                                   int *consumed_out)
{
    short i;

    dst[0] = (char)src[0];
    if (src[1] == '\0') {
        return -1;
    }
#if SHC_RELEASE >= 5031
    // From R31 on, a back-reference has one digit, and a digit after it
    // starts the next argument. The original tests the bound of nine,
    // though the loop runs once.
    for (i = 1; i < 2; i++) {
        if (src[i] < '0' || src[i] > '9') {
            break;
        }
        if (i >= 9) {
            return -1;
        }
        dst[i] = (char)src[i];
    }
#else
    // Earlier releases read every digit.
    for (i = 1; src[i] != '\0'; i++) {
        if (src[i] < '0' || src[i] > '9') {
            break;
        }
        dst[i] = (char)src[i];
    }
#endif
    dst[i] = '\0';
    *consumed_out = i;
    return 0;
}

short SHC_CDECL scan_member_ptr_raw(const unsigned char *src, char *dst,
                                    int *consumed_out)
{
    char class_raw[SHCTIL_DM_NAME_SIZE];
    int class_len;
    short rc;

    if (src[1] == 'Q') {
        rc = scan_qualified_name_raw(src + 1, class_raw, &class_len);
    } else {
        rc = scan_length_prefixed_ident(src + 1, class_raw, &class_len);
    }
    if (rc == 0) {
        strcpy(dst + 1, class_raw);
        dst[0] = (char)src[0];
        *consumed_out = class_len + 1;
        return 0;
    }
    return -1;
}
