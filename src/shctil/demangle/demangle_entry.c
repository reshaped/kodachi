// Write a mangled symbol in C++, and read its class and its form.
#include "shctil_demangle.h"

// The length of "__op", which a conversion's type follows.
#define SHCTIL_DM_OP_PREFIX_LEN 4

short SHC_CDECL demangle_cpp_symbol(SHCTIL_DM_MANGLED *mangled, char **out_ptr)
{
    char last_class[SHCTIL_DM_NAME_SIZE];
    char class_raw[SHCTIL_DM_NAME_SIZE];
    char qual_chars[SHCTIL_DM_NAME_SIZE];
    char base_name[SHCTIL_DM_NAME_SIZE];
    int suffix_len;
    short found;
    short kind;
    int pos;
    int i;
    int op_idx;
    short rc;

    // VC4.2 builds R28's original.
    // VC4.1 builds each other VC4 release's. For R28, VC4.1 places the stores
    // of '\0' below differently among the pushes of ESI, EDI and EBP, and no
    // count of names moves them.
    found = 0;
    qual_chars[0] = '\0';
    g_dm_qual_str_buf[0] = '\0';
    base_name[0] = '\0';
    class_raw[0] = '\0';
    g_dm_scope_str_buf[0] = '\0';
    last_class[0] = '\0';
    SHCTIL_DM_TRY(ensure_demangle_buf(SHCTIL_DM_BUF_NAME));
    SHCTIL_DM_TRY(ensure_demangle_buf(SHCTIL_DM_BUF_TYPES));
    if (mangled[0] != '_' || mangled[1] != '_') {
        return -1;
    }
    pos = 0;
    while (mangled[pos + 1] != '\0') {
        if (mangled[pos + 1] == '_') {
            if (mangled[pos + 2] == '_') {
                kind = demangle_classify_suffix(&mangled[pos + 3], class_raw,
                                                qual_chars, &suffix_len);
                if (kind == SHCTIL_DM_FUNC) {
                    base_name[pos] = '\0';
                    found = 1;
                    pos += 3;
                    break;
                }
                if (kind == SHCTIL_DM_Q_METHOD || kind == SHCTIL_DM_METHOD ||
                    kind == SHCTIL_DM_DATA || kind == SHCTIL_DM_Q_DATA ||
                    kind == SHCTIL_DM_CV_FUNC ||
                    kind == SHCTIL_DM_Q_CV_METHOD ||
                    kind == SHCTIL_DM_CV_METHOD) {
                    base_name[pos] = '\0';
                    found = 1;
                    pos += suffix_len + 3;
                    break;
                }
                // The original tests this byte for the NUL, though it is '_'
                // here.
                if (mangled[pos + 2] == '\0') {
                    break;
                }
                // From R31 on, the scan steps one byte past a "__" that starts
                // no form. So "__a___Fv" reads as a_(void). Earlier releases
                // step past both underscores, and find no form in it.
                base_name[pos] = mangled[pos + 1];
#if SHC_RELEASE >= 5031
                pos++;
#else
                base_name[pos + 1] = mangled[pos + 2];
                pos += 2;
#endif
            } else {
                if (mangled[pos + 2] == '\0') {
                    break;
                }
                base_name[pos] = mangled[pos + 1];
                // Releases before R31 copy the next byte here too, and later
                // ones on the loop's next pass. That byte is neither '_' nor
                // NUL, so both build the same name.
#if SHC_RELEASE >= 5031
                pos++;
#else
                base_name[pos + 1] = mangled[pos + 2];
                pos += 2;
#endif
            }
        } else {
            base_name[pos] = mangled[pos + 1];
            pos++;
        }
    }
    if (found == 0) {
        return -1;
    }
    if (kind == SHCTIL_DM_CV_FUNC || kind == SHCTIL_DM_Q_CV_METHOD ||
        kind == SHCTIL_DM_CV_METHOD) {
        for (i = 0; qual_chars[i] != '\0'; i++) {
            if (qual_chars[i] == 'C') {
                strcat(g_dm_qual_str_buf, g_str_const);
                if (qual_chars[i + 1] != '\0') {
                    strcat(g_dm_qual_str_buf, g_str_space_dm);
                }
            } else if (qual_chars[i] == 'V') {
                strcat(g_dm_qual_str_buf, g_str_volatile);
                if (qual_chars[i + 1] != '\0') {
                    strcat(g_dm_qual_str_buf, g_str_space_dm);
                }
            }
        }
    }
    if (kind == SHCTIL_DM_Q_METHOD || kind == SHCTIL_DM_METHOD ||
        kind == SHCTIL_DM_DATA || kind == SHCTIL_DM_Q_DATA ||
        kind == SHCTIL_DM_Q_CV_METHOD || kind == SHCTIL_DM_CV_METHOD) {
        if (demangle_class_prefix((const unsigned char *)class_raw,
                                  g_dm_scope_str_buf, last_class) != 0) {
            return -1;
        }
    }
    // A member function named "__ct" or "__dt" is its class's constructor or
    // destructor, A::A or A::~A.
    op_idx = lookup_special_op_index(base_name);
    if (op_idx != -1) {
        if (kind == SHCTIL_DM_Q_METHOD || kind == SHCTIL_DM_METHOD ||
            kind == SHCTIL_DM_Q_CV_METHOD || kind == SHCTIL_DM_CV_METHOD) {
            SHCTIL_DM_TRY(
                append_demangle_buf(g_dm_scope_str_buf, SHCTIL_DM_BUF_NAME));
            SHCTIL_DM_TRY(append_demangle_buf(
                g_dm_special_op_table[op_idx].text, SHCTIL_DM_BUF_NAME));
            SHCTIL_DM_TRY(append_demangle_buf(last_class, SHCTIL_DM_BUF_NAME));
        } else if (kind == SHCTIL_DM_FUNC || kind == SHCTIL_DM_DATA ||
                   kind == SHCTIL_DM_Q_DATA || kind == SHCTIL_DM_CV_FUNC) {
            if (base_name[0] == '_') {
                SHCTIL_DM_TRY(
                    append_demangle_buf(&base_name[1], SHCTIL_DM_BUF_NAME));
            }
        }
    } else {
        op_idx = lookup_operator_index(base_name);
        if (op_idx != -1) {
            // The original repeats what follows the scope in each arm, here and
            // in the two cases below. With one copy after the scope, VC4.1
            // makes the function 159 bytes shorter in R26. VC4.2 does the same
            // in R28. VC4.1 makes it 43 bytes shorter from R31 to R03. VC6
            // makes it 69 bytes shorter from R04 to R13.
            if (kind == SHCTIL_DM_FUNC) {
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_op_table[op_idx].text,
                                                  SHCTIL_DM_BUF_NAME));
            } else {
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_scope_str_buf,
                                                  SHCTIL_DM_BUF_NAME));
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_op_table[op_idx].text,
                                                  SHCTIL_DM_BUF_NAME));
            }
        } else if (base_name[0] == '_' && base_name[1] == '_' &&
                   base_name[2] == 'o' && base_name[3] == 'p') {
            // "__op" and a type code spell a conversion, as operator int.
            if (demangle_type_list(&base_name[SHCTIL_DM_OP_PREFIX_LEN],
                                   SHCTIL_DM_BUF_TYPES) != 0) {
                return -1;
            }
            if (kind == SHCTIL_DM_FUNC) {
                SHCTIL_DM_TRY(
                    append_demangle_buf(g_str_operator_sp, SHCTIL_DM_BUF_NAME));
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_types_buf.data,
                                                  SHCTIL_DM_BUF_NAME));
            } else {
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_scope_str_buf,
                                                  SHCTIL_DM_BUF_NAME));
                SHCTIL_DM_TRY(
                    append_demangle_buf(g_str_operator_sp, SHCTIL_DM_BUF_NAME));
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_types_buf.data,
                                                  SHCTIL_DM_BUF_NAME));
            }
        } else {
            if (kind == SHCTIL_DM_FUNC) {
                if (base_name[0] == '_') {
                    SHCTIL_DM_TRY(
                        append_demangle_buf(&base_name[1], SHCTIL_DM_BUF_NAME));
                }
            } else {
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_scope_str_buf,
                                                  SHCTIL_DM_BUF_NAME));
                if (base_name[0] == '_') {
                    SHCTIL_DM_TRY(
                        append_demangle_buf(&base_name[1], SHCTIL_DM_BUF_NAME));
                }
            }
        }
    }
    if (kind == SHCTIL_DM_FUNC || kind == SHCTIL_DM_Q_METHOD ||
        kind == SHCTIL_DM_METHOD || kind == SHCTIL_DM_CV_FUNC ||
        kind == SHCTIL_DM_Q_CV_METHOD || kind == SHCTIL_DM_CV_METHOD) {
        rc = demangle_function_args(&mangled[pos + 1], SHCTIL_DM_BUF_TYPES);
        if (rc != 0) {
#if SHC_RELEASE >= 5031
            return -1;
#else
            return (short)((rc == SHCTIL_DM_NO_MEMORY) ? SHCTIL_DM_NO_MEMORY
                                                       : -1);
#endif
        }
        SHCTIL_DM_TRY(append_demangle_buf(g_str_lparen, SHCTIL_DM_BUF_NAME));
        SHCTIL_DM_TRY(
            append_demangle_buf(g_dm_types_buf.data, SHCTIL_DM_BUF_NAME));
        SHCTIL_DM_TRY(append_demangle_buf(g_str_rparen, SHCTIL_DM_BUF_NAME));
        if (kind == SHCTIL_DM_CV_FUNC || kind == SHCTIL_DM_Q_CV_METHOD ||
            kind == SHCTIL_DM_CV_METHOD) {
            SHCTIL_DM_TRY(
                append_demangle_buf(g_dm_qual_str_buf, SHCTIL_DM_BUF_NAME));
        }
    }
    *out_ptr = g_dm_name_buf.data;
    return 0;
}

short SHC_CDECL demangle_class_prefix(const unsigned char *src, char *scope_out,
                                      char *last_out)
{
    unsigned char digits[SHCTIL_DM_MAX_DIGITS + 1];
    int digit_len;
    int part_len;
    int count;
    int i;
    int pos;
    short rc;

    scope_out[0] = '\0';
    if (src[0] == 'Q') {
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
        i = 0;
        while (i < count) {
            rc = extract_length_prefixed_ident(&src[pos], g_dm_cls_part_buf,
                                               &part_len);
            if (rc != 0) {
                return rc;
            }
            pos += part_len;
            strcat(scope_out, g_dm_cls_part_buf);
            strcat(scope_out, g_str_scope_sep);
            i++;
        }
        strcpy(last_out, g_dm_cls_part_buf);
        return 0;
    }
    rc = extract_length_prefixed_ident(src, g_dm_cls_part_buf, &part_len);
    if (rc != 0) {
        return rc;
    }
    strcpy(scope_out, g_dm_cls_part_buf);
    strcat(scope_out, g_str_scope_sep);
    strcpy(last_out, g_dm_cls_part_buf);
    return 0;
}

// Whether code can't start an argument's type, where kind is code's kind.
// 'F' can't start one, even though its kind falls in the allowed range.
#define SHCTIL_DM_STARTS_NO_ARGUMENT(kind, code)                               \
    (((kind) < SHCTIL_DM_CODE_QUALIFIER ||                                     \
      (kind) > SHCTIL_DM_CODE_MEMBER_POINTER || (code) == 'F') &&              \
     (kind) != SHCTIL_DM_CODE_QUALIFIED_NAME)

short SHC_CDECL demangle_classify_suffix(const char *src, char *class_out,
                                         char *qual_out, int *len_out)
{
    char class_tmp[SHCTIL_DM_NAME_SIZE];
    int qual_len;
    int class_len;
    short kind;
    // VC6, R04 to R13, builds the original only with each case's answer in a
    // local and one return after the switch. Only a class that fails to scan
    // returns early. With a return in each case, VC6 sets AX alone, not EAX.
    // It also loads len_out again for each store through it, where the
    // original keeps it in EBX. VC4.1 takes either.
    short answer;

    class_out[0] = '\0';
    *len_out = 0;
    switch (lookup_type_code_kind(src)) {
    case SHCTIL_DM_CODE_FUNCTION:
        kind = lookup_type_code_kind(src + 1);
        if (SHCTIL_DM_STARTS_NO_ARGUMENT(kind, src[1])) {
            answer = -1;
            break;
        }
        answer = SHCTIL_DM_FUNC;
        break;
    // The original holds this case and the next apart, though only the scan
    // and the answers differ. From one body for both, VC4.1 makes the function
    // 380 bytes shorter in R26 to R03. VC6 makes it 295 bytes shorter in R04
    // to R13.
    case SHCTIL_DM_CODE_QUALIFIED_NAME:
        if (scan_qualified_name_raw((const unsigned char *)src, class_tmp,
                                    &class_len) != 0) {
            return -1;
        }
        if (src[class_len] == 'F') {
            kind = lookup_type_code_kind(&src[class_len + 1]);
            if (SHCTIL_DM_STARTS_NO_ARGUMENT(kind, src[class_len + 1])) {
                answer = -1;
                break;
            }
            strcpy(class_out, class_tmp);
            *len_out = class_len;
            answer = SHCTIL_DM_Q_METHOD;
            break;
        }
        if (src[class_len] == 'C' || src[class_len] == 'V') {
            if (scan_func_qualifiers(&src[class_len], qual_out, &qual_len) ==
                0) {
                class_len += qual_len;
                if (src[class_len] == 'F') {
                    kind = lookup_type_code_kind(&src[class_len + 1]);
                    if (SHCTIL_DM_STARTS_NO_ARGUMENT(kind,
                                                     src[class_len + 1])) {
                        answer = -1;
                        break;
                    }
                    strcpy(class_out, class_tmp);
                    *len_out = class_len;
                    answer = SHCTIL_DM_Q_CV_METHOD;
                    break;
                }
                answer = -1;
                break;
            }
            answer = -1;
            break;
        }
        if (src[class_len] == '\0') {
            strcpy(class_out, class_tmp);
            *len_out = class_len;
            answer = SHCTIL_DM_Q_DATA;
            break;
        }
        answer = -1;
        break;
    case SHCTIL_DM_CODE_NAME:
        if (scan_length_prefixed_ident((const unsigned char *)src, class_tmp,
                                       &class_len) != 0) {
            return -1;
        }
        if (src[class_len] == 'F') {
            kind = lookup_type_code_kind(&src[class_len + 1]);
            if (SHCTIL_DM_STARTS_NO_ARGUMENT(kind, src[class_len + 1])) {
                answer = -1;
                break;
            }
            strcpy(class_out, class_tmp);
            *len_out = class_len;
            answer = SHCTIL_DM_METHOD;
            break;
        }
        if (src[class_len] == 'C' || src[class_len] == 'V') {
            if (scan_func_qualifiers(&src[class_len], qual_out, &qual_len) ==
                0) {
                class_len += qual_len;
                if (src[class_len] == 'F') {
                    kind = lookup_type_code_kind(&src[class_len + 1]);
                    if (SHCTIL_DM_STARTS_NO_ARGUMENT(kind,
                                                     src[class_len + 1])) {
                        answer = -1;
                        break;
                    }
                    strcpy(class_out, class_tmp);
                    *len_out = class_len;
                    answer = SHCTIL_DM_CV_METHOD;
                    break;
                }
                answer = -1;
                break;
            }
            answer = -1;
            break;
        }
        if (src[class_len] == '\0') {
            strcpy(class_out, class_tmp);
            *len_out = class_len;
            answer = SHCTIL_DM_DATA;
            break;
        }
        answer = -1;
        break;
    case SHCTIL_DM_CODE_QUALIFIER:
        if (src[0] == 'C' || src[0] == 'V') {
            if (scan_func_qualifiers(src, qual_out, &qual_len) == 0) {
                if (src[qual_len] == 'F') {
                    kind = lookup_type_code_kind(&src[qual_len + 1]);
                    if (SHCTIL_DM_STARTS_NO_ARGUMENT(kind, src[qual_len + 1])) {
                        answer = -1;
                        break;
                    }
                    *len_out = qual_len;
                    answer = SHCTIL_DM_CV_FUNC;
                    break;
                }
                answer = -1;
                break;
            }
            answer = -1;
            break;
        }
        answer = -1;
        break;
    default:
        answer = -1;
        break;
    }
    return answer;
}

short SHC_CDECL scan_func_qualifiers(const char *src, char *dst,
                                     int *consumed_out)
{
    int i;
    short found;
    short rc;

    rc = 0;
    found = 0;
    for (i = 0; src[i] != '\0'; i++) {
        if (src[i] == 'C' || src[i] == 'V') {
            dst[i] = src[i];
        } else {
            if (src[i] == 'F') {
                found = 1;
            }
            break;
        }
    }
    if (found == 0) {
        rc = -1;
    }
    dst[i] = '\0';
    *consumed_out = i;
    return rc;
}
