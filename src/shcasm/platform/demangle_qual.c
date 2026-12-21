// Read a qualified name, an array's dimensions and a back-reference.
#include "shcasm_demangle.h"

short SHC_CDECL scan_qualified_name_raw(const unsigned char *src, char *dst,
                                        int *consumed_out)
{
    char part_buf[SHCASM_DM_NAME_SIZE];
    unsigned char digits[SHCASM_DM_MAX_DIGITS + 1];
    int part_len;
    int digit_len;
    int i;
    int count;
    int pos;

    for (i = 0; src[i + 1] != '\0'; i++) {
        if (src[i + 1] < '0' || src[i + 1] > '9') {
            break;
        }
        if (SHC_RELEASE >= 5031 && i >= SHCASM_DM_MAX_DIGITS) {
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
        stock_strncpy(dst, (const char *)src, (unsigned int)pos);
        dst[pos] = '\0';
        *consumed_out = pos;
        return 0;
    }
    return -1;
}

short SHC_CDECL format_qualified_name(const unsigned char *src, char *dst,
                                      int *consumed_out)
{
    unsigned char digits[SHCASM_DM_MAX_DIGITS + 1];
    int part_len;
    int digit_len;
    // VC4.1 builds R28's original only with count declared first, and each
    // other VC4.1 release's only with i first. R28's loop compares i with
    // count, and the others' count with i. VC6 takes either.
#if SHC_VC4 && SHC_RELEASE == 5028
    int count;
    int i;
#else
    int i;
    int count;
#endif
    int pos;
    short rc;

    dst[0] = '\0';
    for (i = 0; src[i + 1] != '\0'; i++) {
        if (src[i + 1] < '0' || src[i + 1] > '9') {
            break;
        }
        if (SHC_RELEASE >= 5031 && i >= SHCASM_DM_MAX_DIGITS) {
            return -1;
        }
        digits[i] = src[i + 1];
    }
    digits[i] = '\0';
    parse_decimal_len(digits, &count, &digit_len);
    if (count == 0) {
        return -1;
    }
    pos = digit_len + 3;
    for (i = 0; i < count; i++) {
        rc = extract_length_prefixed_ident(&src[pos], g_dm_qual_part_buf,
                                           &part_len);
        if (rc != 0) {
            return rc;
        }
        pos += part_len;
        strcat(dst, g_dm_qual_part_buf);
        if (i != count - 1) {
            strcat(dst, g_str_scope_sep);
        }
    }
    *consumed_out = pos;
    return 0;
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
    // starts the next argument. The original keeps its bound of nine,
    // dead since the loop runs once.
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
