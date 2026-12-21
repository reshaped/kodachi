// demangle_symbol, and the decoders it and format_type share: a symbol's class
// and qualifiers, and the names, arrays and references in its parameters.
#include "lnk_crt.h"
#include "lnk_demangle.h"

// Whether code, tag_class's for the byte at text after an F, begins no
// parameter. A parameter begins with a type code up to CODE_MEMBER, but not
// another F, or with a qualified name.
#define NO_PARAMETER(code, text)                                               \
    (((code) < CODE_MODIFIER || (code) > CODE_MEMBER || *(text) == 'F') &&     \
     (code) != CODE_QUALIFIED)

short SHC_CDECL demangle_symbol(const char *name, const char **result)
{
    char last_class[256];
    char class_raw[256];
    char qual_chars[256];
    char base_name[256];
    int suffix_len;
    short found;
    short kind;
    int pos;
    int i;
    int op_idx;

#if !defined(_MSC_VER)
    // kind is read only once found is set, which follows a store to kind.
    // The native compiler can't see that, and would warn of an unset value.
    kind = -1;
#endif
    found = 0;
    qual_chars[0] = '\0';
    g_symbol_qualifiers[0] = '\0';
    base_name[0] = '\0';
    class_raw[0] = '\0';
    g_symbol_scope[0] = '\0';
    last_class[0] = '\0';
    begin_demangle(DEMANGLE_RESULT);
    begin_demangle(DEMANGLE_FUNCTION);
    if (name[0] != '_' || name[1] != '_') {
        return -1;
    }
    // Find the __ before a suffix classify_suffix accepts, testing each pair
    // of bytes from name[1] on. A pair that fails moves the test on by one
    // byte, so the pairs overlap. base_name gets the bytes from name[1] up
    // to that __. It begins with _, or is empty when the __ is name[1] and
    // name[2].
    pos = 0;
    while (name[pos + 1] != '\0') {
#if !defined(_MSC_VER)
        if (pos >= (int)sizeof(base_name)) {
            return -1;
        }
#endif
        // Each of the three branches ends with the same step. The first also
        // tests for a NUL that its own '_' test rules out. Both originals have
        // all of it. With one step after the tests, VC4.1 and VC5.0 build it
        // once. The function is then 13 bytes shorter in R10 and 16 in R26.
        if (name[pos + 1] == '_') {
            if (name[pos + 2] == '_') {
                kind = classify_suffix(&name[pos + 3], class_raw, qual_chars,
                                       &suffix_len);
                if (kind == SUFFIX_FUNCTION) {
                    base_name[pos] = '\0';
                    pos += 3;
                    found = 1;
                    break;
                }
                if (kind == SUFFIX_QUALIFIED_METHOD ||
                    kind == SUFFIX_COUNTED_METHOD ||
                    kind == SUFFIX_COUNTED_MEMBER ||
                    kind == SUFFIX_QUALIFIED_MEMBER ||
                    kind == SUFFIX_CV_FUNCTION ||
                    kind == SUFFIX_CV_QUALIFIED_METHOD ||
                    kind == SUFFIX_CV_COUNTED_METHOD) {
                    base_name[pos] = '\0';
                    pos += suffix_len + 3;
                    found = 1;
                    break;
                }
                if (name[pos + 2] == '\0') {
                    break;
                }
                base_name[pos] = name[pos + 1];
                pos++;
            } else {
                if (name[pos + 2] == '\0') {
                    break;
                }
                base_name[pos] = name[pos + 1];
                pos++;
            }
        } else {
            base_name[pos] = name[pos + 1];
            pos++;
        }
    }
    if (found == 0) {
        return -1;
    }
    // The qualifiers come before the F, and the text puts them after the
    // parameters.
    if (HAS_QUALIFIERS(kind)) {
        for (i = 0; qual_chars[i] != '\0'; i++) {
#if !defined(_MSC_VER)
            if (strlen(g_symbol_qualifiers) + (qual_chars[i] == 'C' ? 5 : 8) +
                    (qual_chars[i + 1] != 0) >=
                sizeof(g_symbol_qualifiers)) {
                return -1;
            }
#endif
            if (qual_chars[i] == 'C') {
                strcat(g_symbol_qualifiers, g_str_const);
                if (qual_chars[i + 1] != '\0') {
                    strcat(g_symbol_qualifiers, g_demangle_space);
                }
            } else if (qual_chars[i] == 'V') {
                strcat(g_symbol_qualifiers, g_str_volatile);
                if (qual_chars[i + 1] != '\0') {
                    strcat(g_symbol_qualifiers, g_demangle_space);
                }
            }
        }
    }
    if (HAS_CLASS(kind)) {
        if (decode_class_scope(class_raw, g_symbol_scope, last_class) != 0) {
            return -1;
        }
    }
    // A class's constructor or destructor is named after the class, as in
    // Foo::Foo and Foo::~Foo.
    op_idx = special_index(base_name);
    if (op_idx != -1) {
        if (IS_METHOD(kind)) {
            append_demangle(g_symbol_scope, DEMANGLE_RESULT);
            append_demangle(g_specials[op_idx].encoding, DEMANGLE_RESULT);
            append_demangle(last_class, DEMANGLE_RESULT);
        } else if (kind == SUFFIX_FUNCTION || kind == SUFFIX_COUNTED_MEMBER ||
                   kind == SUFFIX_QUALIFIED_MEMBER ||
                   kind == SUFFIX_CV_FUNCTION) {
            if (base_name[0] == '_') {
                append_demangle(&base_name[1], DEMANGLE_RESULT);
            }
        }
    } else {
        op_idx = operator_index(base_name);
        if (op_idx != -1) {
            // Both originals repeat the shared calls in each branch of this
            // test and the two similar tests below. With the calls after the
            // test, VC4.1 and VC5.0 emit them only once.
            if (kind == SUFFIX_FUNCTION) {
                append_demangle(g_operators[op_idx].encoding, DEMANGLE_RESULT);
            } else {
                append_demangle(g_symbol_scope, DEMANGLE_RESULT);
                append_demangle(g_operators[op_idx].encoding, DEMANGLE_RESULT);
            }
        } else if (base_name[0] == '_' && base_name[1] == '_' &&
                   base_name[2] == 'o' && base_name[3] == 'p') {
            // A conversion operator: __op and its type, as __opi for
            // operator int.
            if (format_type(&base_name[4], DEMANGLE_FUNCTION) != 0) {
                return -1;
            }
            if (kind == SUFFIX_FUNCTION) {
                append_demangle(g_str_operator_sp, DEMANGLE_RESULT);
                append_demangle(g_demangle_function.text, DEMANGLE_RESULT);
            } else {
                append_demangle(g_symbol_scope, DEMANGLE_RESULT);
                append_demangle(g_str_operator_sp, DEMANGLE_RESULT);
                append_demangle(g_demangle_function.text, DEMANGLE_RESULT);
            }
        } else {
            if (kind == SUFFIX_FUNCTION) {
                if (base_name[0] == '_') {
                    append_demangle(&base_name[1], DEMANGLE_RESULT);
                }
            } else {
                append_demangle(g_symbol_scope, DEMANGLE_RESULT);
                if (base_name[0] == '_') {
                    append_demangle(&base_name[1], DEMANGLE_RESULT);
                }
            }
        }
    }
    if (HAS_PARAMETERS(kind)) {
        if (format_parameters(&name[pos + 1], DEMANGLE_FUNCTION) != 0) {
            return -1;
        }
        append_demangle(g_str_lparen, DEMANGLE_RESULT);
        append_demangle(g_demangle_function.text, DEMANGLE_RESULT);
        append_demangle(g_str_rparen, DEMANGLE_RESULT);
        if (HAS_QUALIFIERS(kind)) {
            append_demangle(g_symbol_qualifiers, DEMANGLE_RESULT);
        }
    }
    *result = g_demangle_result.text;
    return 0;
}

short SHC_CDECL decode_class_scope(const char *text, char *out, char *leaf)
{
    char digits[20];
    short status;
    int prefix, n, count, i, size;

    out[0] = 0;
    if (*text == 'Q') {
        for (i = 0; text[i + 1] && (unsigned char)text[i + 1] >= '0' &&
                    (unsigned char)text[i + 1] <= '9';
             ++i) {
            if (i >= 19) {
                return -1;
            }
            digits[i] = text[i + 1];
        }
        digits[i] = 0;
        demangle_decimal(digits, &count, &prefix);
#if !defined(_MSC_VER)
        if (count < 0 || text[prefix + 1] != '_' || text[prefix + 2] != '_') {
            return -1;
        }
#endif
        if (!count) {
            return -1;
        }
        size = prefix + 3;
        for (i = 0; i < count; ++i) {
            status = decode_counted_name(text + size, g_scope_component, &n);
            if (status) {
                return status;
            }
            size += n;
#if !defined(_MSC_VER)
            if (strlen(out) + strlen(g_scope_component) + 2 > 255) {
                return -1;
            }
#endif
            strcat(out, g_scope_component);
            strcat(out, g_demangle_separator);
        }
        // This repeats the strcpy and return below. VC4.1 builds R10's copy
        // of them here only from this early return. Without it, VC4.1 jumps
        // to the ones below. VC5.0 merges the two either way, but builds R26's
        // code only with it: without it, one LEA uses EAX instead of ECX.
        strcpy(leaf, g_scope_component);
        return 0;
    } else {
        status = decode_counted_name(text, g_scope_component, &n);
        if (status) {
            return status;
        }
#if !defined(_MSC_VER)
        if (strlen(g_scope_component) + 2 > 255) {
            return -1;
        }
#endif
        strcpy(out, g_scope_component);
        strcat(out, g_demangle_separator);
    }
    strcpy(leaf, g_scope_component);
    return 0;
}

short SHC_CDECL classify_suffix(const char *src, char *class_out,
                                char *qual_out, int *len_out)
{
    char class_tmp[256];
    int qual_len;
    int class_len;
    short param_kind;
    short result = 0;
    short status;

    class_out[0] = '\0';
    *len_out = 0;
    switch (tag_class(src)) {
    case CODE_FUNCTION:
        param_kind = tag_class(src + 1);
        if (NO_PARAMETER(param_kind, src + 1)) {
            result = -1;
            break;
        }
        result = SUFFIX_FUNCTION;
        break;
    case CODE_QUALIFIED:
        if (copy_qualified_name(src, class_tmp, &class_len) != 0) {
            return -1;
        }
        if (src[class_len] == 'F') {
            param_kind = tag_class(&src[class_len + 1]);
            if (NO_PARAMETER(param_kind, &src[class_len + 1])) {
                result = -1;
                break;
            }
            strcpy(class_out, class_tmp);
            *len_out = class_len;
            result = SUFFIX_QUALIFIED_METHOD;
            break;
        }
        if (src[class_len] == 'C' || src[class_len] == 'V') {
            // read_function_qualifiers returns an int in R26, and R26's
            // original tests only AX, as match_command_field does for
            // mangle_name.
            if ((short)read_function_qualifiers(&src[class_len], qual_out,
                                                &qual_len) == 0) {
                class_len += qual_len;
                if (src[class_len] == 'F') {
                    param_kind = tag_class(&src[class_len + 1]);
                    if (NO_PARAMETER(param_kind, &src[class_len + 1])) {
                        result = -1;
                        break;
                    }
                    strcpy(class_out, class_tmp);
                    *len_out = class_len;
                    result = SUFFIX_CV_QUALIFIED_METHOD;
                    break;
                }
                result = -1;
                break;
            }
            result = -1;
            break;
        }
        if (src[class_len] == '\0') {
            strcpy(class_out, class_tmp);
            *len_out = class_len;
            result = SUFFIX_QUALIFIED_MEMBER;
            break;
        }
        result = -1;
        break;
    case CODE_DIGIT:
        if (copy_counted_name(src, class_tmp, &class_len) != 0) {
            return -1;
        }
        if (src[class_len] == 'F') {
            param_kind = tag_class(&src[class_len + 1]);
            if (NO_PARAMETER(param_kind, &src[class_len + 1])) {
                result = -1;
                break;
            }
            strcpy(class_out, class_tmp);
            *len_out = class_len;
            result = SUFFIX_COUNTED_METHOD;
            break;
        }
        if (src[class_len] == 'C' || src[class_len] == 'V') {
            // VC5.0 builds R26's code only with this result in status. With
            // the result tested directly, as the one above is, 465 of the
            // function's 1,019 bytes differ.
            status = (short)read_function_qualifiers(&src[class_len], qual_out,
                                                     &qual_len);
            if (status == 0) {
                class_len += qual_len;
                if (src[class_len] == 'F') {
                    param_kind = tag_class(&src[class_len + 1]);
                    if (NO_PARAMETER(param_kind, &src[class_len + 1])) {
                        result = -1;
                        break;
                    }
                    strcpy(class_out, class_tmp);
                    *len_out = class_len;
                    result = SUFFIX_CV_COUNTED_METHOD;
                    break;
                }
                result = -1;
                break;
            }
            result = -1;
            break;
        }
        if (src[class_len] == '\0') {
            strcpy(class_out, class_tmp);
            *len_out = class_len;
            result = SUFFIX_COUNTED_MEMBER;
            break;
        }
        result = -1;
        break;
    case CODE_MODIFIER: // Only C or V, with no class, reads here.
        if (src[0] == 'C' || src[0] == 'V') {
            if ((short)read_function_qualifiers(src, qual_out, &qual_len) ==
                0) {
                if (src[qual_len] == 'F') {
                    param_kind = tag_class(&src[qual_len + 1]);
                    if (NO_PARAMETER(param_kind, &src[qual_len + 1])) {
                        result = -1;
                        break;
                    }
                    *len_out = qual_len;
                    result = SUFFIX_CV_FUNCTION;
                    break;
                }
                result = -1;
                break;
            }
            result = -1;
            break;
        }
        result = -1;
        break;
    default:
        result = -1;
        break;
    }
    return result;
}

short SHC_CDECL decode_counted_name(const char *text, char *out, int *used)
{
    char digits[20];
    int i, length, prefix;

    for (i = 0; text[i] && (unsigned char)text[i] >= '0' &&
                (unsigned char)text[i] <= '9';
         ++i) {
        if (i >= 19) {
            return -1;
        }
        digits[i] = text[i];
    }
    digits[i] = 0;
    demangle_decimal(digits, &length, &prefix);
    if (!length) {
        return -1;
    }
#if !defined(_MSC_VER)
    if (length < 0 || length > 255 ||
        strlen(text + prefix) < (unsigned int)length) {
        return -1;
    }
#endif
    for (i = 0; i < length; ++i) {
        out[i] = text[prefix + i];
    }
    out[i] = 0;
    *used = prefix + length;
    return 0;
}

short SHC_CDECL decode_qualified_name(const char *text, char *out, int *used)
{
    char digits[20];
    unsigned char c;
    int k;
    short status;
    int i, n, prefix, count, size;

    out[0] = 0;

#if !defined(_MSC_VER)
    if (!text[0]) {
        return -1;
    }
#endif
    for (i = 0; text[i + 1]; ++i) {
        c = text[i + 1];
        if (c < '0' || c > '9') {
            break;
        }
        if (i >= 19) {
            return -1;
        }
        digits[i] = (char)c;
    }
    digits[i] = 0;
    demangle_decimal(digits, &count, &prefix);
#if !defined(_MSC_VER)
    if (count < 0 || !text[prefix + 1] || !text[prefix + 2]) {
        return -1;
    }
#endif
    if (!count) {
        return -1;
    }
    size = prefix + 3;
    for (k = 0; k < count; ++k) {
        status = decode_counted_name(text + size, g_decoded_component, &n);
        if (status) {
            return status;
        }
        size += n;
#if !defined(_MSC_VER)
        if (strlen(out) + strlen(g_decoded_component) +
                (k != count - 1 ? 2 : 0) >
            255) {
            return -1;
        }
#endif
        strcat(out, g_decoded_component);
        if (k != count - 1) {
            strcat(out, g_demangle_separator);
        }
    }
    *used = size;
    return 0;
}

short SHC_CDECL decode_array_type(const char *text, char *out, int *used)
{
    char name[256];
    short status, i;
    int n;

    status = copy_array_type(text, name, &n);
    if (!status) {
        for (i = 0; name[i]; ++i) {
            if (name[i] == 'A') {
                out[i] = '[';
            } else if (name[i] == '_') {
                out[i] = ']';
            } else {
                out[i] = name[i];
            }
        }
        out[i] = 0;
        *used = n;
    }
    return status;
}

short SHC_CDECL decode_type_index(const char *text, char *out, int *used)
{
    char digits[10];
    short i;
    int index, n;

#if !defined(_MSC_VER)
    if (!text[0]) {
        return -1;
    }
#endif
#if SHC_RELEASE == 5010
    for (i = 0;
         i < 1 &&
#else
    for (i = 0;
         text[i + 1] &&
#endif
         (unsigned char)text[i + 1] >= '0' && (unsigned char)text[i + 1] <= '9';
         ++i) {
        if (i >= 9) {
            return -1;
        }
        digits[i] = text[i + 1];
    }
    digits[i] = 0;
    demangle_decimal(digits, &index, &n);
    if (!index) {
        return -1;
    }
    // In the originals, an index above DEMANGLE_STACK_ENTRIES reads past the
    // end of g_argument_types.
#if !defined(_MSC_VER)
    if (index < 0 || index > DEMANGLE_STACK_ENTRIES) {
        return -1;
    }
#endif
    if (!g_argument_types[index - 1].mark) {
        return -1;
    }
#if !defined(_MSC_VER)
    if (strlen(g_argument_types[index - 1].encoding) > 255) {
        return -1;
    }
#endif
    strcpy(out, g_argument_types[index - 1].encoding);
    *used = n + 1;
    return 0;
}

short SHC_CDECL decode_member_type(const char *text, char *out, int *used)
{
    short status;
    int n;

#if !defined(_MSC_VER)
    if (!text[0]) {
        return -1;
    }
#endif
    ++text;
    if (*text == 'Q') {
        status = decode_qualified_name(text, g_decoded_class, &n);
    } else {
        status = decode_counted_name(text, g_decoded_class, &n);
    }
    if (!status) {
#if !defined(_MSC_VER)
        if (strlen(g_decoded_class) + strlen(g_member_suffix) > 255) {
            return -1;
        }
#endif
        strcpy(out, g_decoded_class);
        strcat(out, g_member_suffix);
        *used = n + 1;
    }
    return status;
}

short SHC_CDECL decode_saved_name(const char *text, char *out, int *used)
{
    char digits[10];
    int i, index, n;

#if !defined(_MSC_VER)
    if (strlen(text) < DEMANGLE_REFERENCE_LENGTH) {
        return -1;
    }
#endif
    for (i = 0; i < 3; ++i) {
        digits[i] = text[i + 2];
    }
    digits[3] = 0;
#if !defined(_MSC_VER)
    if (!demangle_digits(digits)) {
        return -1;
    }
#endif
    demangle_decimal(digits, &index, &n);
#if !defined(_MSC_VER)
    if (index < 0 || index >= DEMANGLE_STACK_ENTRIES) {
        return -1;
    }
#endif
    if (!g_saved_names[index].mark) {
        return -1;
    }
#if !defined(_MSC_VER)
    if (strlen(g_saved_names[index].encoding) > 255) {
        return -1;
    }
#endif
    strcpy(out, g_saved_names[index].encoding);
    *used = DEMANGLE_REFERENCE_LENGTH;
    return 0;
}

LNK_MANGLE_RESULT SHC_CDECL read_function_qualifiers(const char *text,
                                                     char *out, int *used)
{
    short found;
    int i;
    LNK_MANGLE_RESULT status;

    i = found = status = 0;
    for (; text[i]; ++i) {
        if (text[i] == 'C' || text[i] == 'V') {
#if !defined(_MSC_VER)
            if (i >= 255) {
                return -1;
            }
#endif
            out[i] = text[i];
        } else {
            if (text[i] == 'F') {
                found = 1;
            }
            break;
        }
    }
    if (!found) {
        status = -1;
    }
    out[i] = 0;
    *used = i;
    return status;
}
