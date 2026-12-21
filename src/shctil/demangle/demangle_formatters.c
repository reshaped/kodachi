// Write a mangled token in C++, for demangle_type_list.
#include "shctil_demangle.h"

short SHC_CDECL extract_length_prefixed_ident(const unsigned char *src,
                                              char *dst, int *consumed_out)
{
    unsigned char digits[SHCTIL_DM_MAX_DIGITS + 1];
    int i;
    int ident_len;
    int digit_len;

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
    for (i = 0; i < ident_len; i++) {
        dst[i] = (char)src[digit_len + i];
    }
    dst[i] = '\0';
    *consumed_out = digit_len + ident_len;
    return 0;
}

short SHC_CDECL format_qualified_name(const unsigned char *src, char *dst,
                                      int *consumed_out)
{
    unsigned char digits[SHCTIL_DM_MAX_DIGITS + 1];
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

short SHC_CDECL format_array_dims(const char *src, char *dst, int *consumed_out)
{
    char raw[SHCTIL_DM_NAME_SIZE];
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
    unsigned char digits[SHCTIL_DM_INDEX_SIZE];
    int digit_len;
    int idx;
    short i;

#if SHC_RELEASE >= 5031
    // From R31 on, a back-reference has one digit, and a digit after it
    // starts the next argument. The original tests the bound of nine,
    // though the loop runs once.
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
    // SHCTIL_DM_INDEX_SIZE digits or more is written past digits.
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

// The bytes of a tag's "$$", and of its index.
#define SHCTIL_DM_SAVED_MARK_LEN 2
#define SHCTIL_DM_SAVED_DIGITS 3

short SHC_CDECL resolve_saved_type(const char *src, char *dst,
                                   int *consumed_out)
{
    unsigned char digits[SHCTIL_DM_INDEX_SIZE];
    int digit_len;
    int idx;
    shc_size_t width;

    // The original bounds the memcpy and tests width against sizeof(digits),
    // though width is always the smaller. VC6, R04 to R13, builds the original
    // only with the bound and with src stepped. With either dropped, it stores
    // the first two digits before it reads the third. VC4.1, R26 to R03, builds
    // the original only with the test. Without it, VC4.1 pushes
    // parse_decimal_len's arguments from ECX, EDX and EAX, not EAX, ECX and
    // EDX.
    src += SHCTIL_DM_SAVED_MARK_LEN;
    width = SHCTIL_DM_SAVED_DIGITS;
    memcpy(digits, src, width < sizeof(digits) ? width : sizeof(digits));
    if (width >= sizeof(digits)) {
        return -1;
    }
    digits[width] = '\0';
    parse_decimal_len(digits, &idx, &digit_len);
    if (g_saved_types[idx].kind == 0) {
        return -1;
    }
    strcpy(dst, g_saved_types[idx].text);
    *consumed_out = (int)width + SHCTIL_DM_SAVED_MARK_LEN;
    return 0;
}

short SHC_CDECL format_member_ptr_scope(const unsigned char *src, char *dst,
                                        int *consumed_out)
{
    int class_len;
    short rc;

    if (src[1] == 'Q') {
        rc = format_qualified_name(src + 1, g_dm_memptr_buf, &class_len);
    } else {
        rc =
            extract_length_prefixed_ident(src + 1, g_dm_memptr_buf, &class_len);
    }
    if (rc == 0) {
        strcpy(dst, g_dm_memptr_buf);
        strcat(dst, g_str_memptr_sep);
        *consumed_out = class_len + 1;
    }
    return rc;
}
