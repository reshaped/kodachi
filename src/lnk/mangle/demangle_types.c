// demangle_sidecar, which demangles a name for the sidecar and keeps its
// qualifiers and scope apart. format_parameters and format_type, which write a
// parameter list's types, and the lookups in the code tables.
//
// demangle_sidecar stands before format_parameters for VC5.0. Two cases of
// format_parameters share a call in R26's original. Without demangle_sidecar
// before it, VC5.0 duplicates the call. That makes format_parameters 28 bytes
// longer, regardless of how many names precede it.
#include "lnk_crt.h"
#include "lnk_demangle.h"
#include "lnk_driver.h"
#include "lnk_io.h"

short SHC_CDECL demangle_sidecar(const char *name, const char **result,
                                 short *special)
{
    int pos;
    char last_class[256];
    char class_raw[256];
    char qual_chars[256];
    char base_name[256];
    int suffix_len;
    short found;
    short kind;
    int i;
    int op_idx;
    short rc;

#if !defined(_MSC_VER)
    // kind is read only once found is set, which follows a store to kind.
    // The native compiler can't see that, and would warn of an unset value.
    kind = -1;
#endif
    found = 0;
    g_side_qualifiers[0] = '\0';
    qual_chars[0] = '\0';
    base_name[0] = '\0';
    class_raw[0] = '\0';
    g_side_scope[0] = '\0';
    last_class[0] = '\0';
#if SHC_VC4
    // R10's code clears found here, after the buffers, and R26's before them.
    // VC4.1 drops the store above as dead, and keeps this one.
    found = 0;
#endif
    *special = 0;
    begin_demangle(DEMANGLE_RESULT);
    begin_demangle(DEMANGLE_FUNCTION);
    if (name[0] != '_' || name[1] != '_') {
        return -1;
    }
    pos = 0;
    while (name[pos + 1] != '\0') {
#if !defined(_MSC_VER)
        if (pos >= (int)sizeof(base_name)) {
            return -1;
        }
#endif
        // The branches from here on repeat each other as demangle_symbol's do,
        // and for the same reason.
        if (name[pos + 1] == '_') {
            if (name[pos + 2] == '_') {
                kind = classify_suffix(&name[pos + 3], class_raw, qual_chars,
                                       &suffix_len);
                if (kind == SUFFIX_COUNTED_MEMBER ||
                    kind == SUFFIX_QUALIFIED_MEMBER) {
                    *special = 1;
                } else {
                    *special = 0;
                }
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
                    found = 1;
                    pos += suffix_len + 3;
                    break;
                }
                if (name[pos + 2] == '\0') {
                    break;
                }
                base_name[pos] = name[pos + 1];
#if !defined(_MSC_VER)
                if (pos == (int)sizeof(base_name) - 1) {
                    return -1;
                }
#endif
                base_name[pos + 1] = name[pos + 2];
                pos += 2;
            } else {
                if (name[pos + 2] == '\0') {
                    break;
                }
                base_name[pos] = name[pos + 1];
#if !defined(_MSC_VER)
                if (pos == (int)sizeof(base_name) - 1) {
                    return -1;
                }
#endif
                base_name[pos + 1] = name[pos + 2];
                pos += 2;
            }
        } else {
            base_name[pos] = name[pos + 1];
            pos++;
        }
    }
    if (found == 0) {
        return -1;
    }
    if (HAS_QUALIFIERS(kind)) {
        for (i = 0; qual_chars[i] != '\0'; i++) {
#if !defined(_MSC_VER)
            if (strlen(g_side_qualifiers) + (qual_chars[i] == 'C' ? 5 : 8) +
                    (qual_chars[i + 1] != 0) >=
                sizeof(g_side_qualifiers)) {
                return -1;
            }
#endif
            if (qual_chars[i] == 'C') {
                strcat(g_side_qualifiers, g_str_const);
                if (qual_chars[i + 1] != '\0') {
                    strcat(g_side_qualifiers, g_demangle_space);
                }
            } else if (qual_chars[i] == 'V') {
                strcat(g_side_qualifiers, g_str_volatile);
                if (qual_chars[i + 1] != '\0') {
                    strcat(g_side_qualifiers, g_demangle_space);
                }
            }
        }
    }
    if (HAS_CLASS(kind)) {
        if (decode_class_scope(class_raw, g_side_scope, last_class) != 0) {
            return -1;
        }
    }
    op_idx = special_index(base_name);
    if (op_idx != -1) {
        if (IS_METHOD(kind)) {
            append_demangle(g_side_scope, DEMANGLE_RESULT);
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
            if (kind == SUFFIX_FUNCTION) {
                append_demangle(g_operators[op_idx].encoding, DEMANGLE_RESULT);
            } else {
                append_demangle(g_side_scope, DEMANGLE_RESULT);
                append_demangle(g_operators[op_idx].encoding, DEMANGLE_RESULT);
            }
        } else if (base_name[0] == '_' && base_name[1] == '_' &&
                   base_name[2] == 'o' && base_name[3] == 'p') {
            if (format_type(&base_name[4], DEMANGLE_FUNCTION) != 0) {
                return -1;
            }
            if (kind == SUFFIX_FUNCTION) {
                append_demangle(g_str_operator_sp, DEMANGLE_RESULT);
                append_demangle(g_demangle_function.text, DEMANGLE_RESULT);
            } else {
                append_demangle(g_side_scope, DEMANGLE_RESULT);
                append_demangle(g_str_operator_sp, DEMANGLE_RESULT);
                append_demangle(g_demangle_function.text, DEMANGLE_RESULT);
            }
        } else {
            if (kind == SUFFIX_FUNCTION) {
                if (base_name[0] == '_') {
                    append_demangle(&base_name[1], DEMANGLE_RESULT);
                }
            } else {
                append_demangle(g_side_scope, DEMANGLE_RESULT);
                if (base_name[0] == '_') {
                    append_demangle(&base_name[1], DEMANGLE_RESULT);
                }
            }
        }
    }
    if (HAS_PARAMETERS(kind)) {
        rc = format_parameters(&name[pos + 1], DEMANGLE_FUNCTION);
        if (rc != 0) {
            return -1;
        }
        append_demangle(g_str_lparen, DEMANGLE_RESULT);
        append_demangle(g_demangle_function.text, DEMANGLE_RESULT);
        append_demangle(g_str_rparen, DEMANGLE_RESULT);
        if (HAS_QUALIFIERS(kind)) {
            append_demangle(g_side_qualifiers, DEMANGLE_RESULT);
        }
    }
    *result = g_demangle_result.text;
    return 0;
}

// format_type builds a declarator in g_type_token and writes a type out in
// g_type_text. g_array_text puts the declarators before an array in
// parentheses.
#if defined(_MSC_VER)
extern char g_type_token[DEMANGLE_TEXT_BYTES], g_type_text[DEMANGLE_TEXT_BYTES],
    g_array_text[DEMANGLE_TEXT_BYTES];
#else
static char g_type_token[DEMANGLE_TEXT_BYTES], g_type_text[DEMANGLE_TEXT_BYTES],
    g_array_text[DEMANGLE_TEXT_BYTES];
#endif

#if !defined(_MSC_VER)
// The native build keeps an entry of g_declarators_stack free for the space
// write_declarators may add.
#define TYPE_ENTRIES (DEMANGLE_STACK_ENTRIES - 1)

// JOIN_TYPE appends text to out. FLUSH_TYPE appends the declarator stack to
// text and empties the stack. SAVE_TYPE saves an argument's type for a later T
// to repeat. The native build checks the room each needs and jumps to done on
// a failure. done frees the blocks and clears the argument types. The originals
// check none, and TYPE_FAILURE returns its status at once, leaving the blocks
// allocated.
#define TYPE_FAILURE(status) goto done
#define JOIN_TYPE(out, text)                                                   \
    do {                                                                       \
        if (strlen(out) + strlen(text) >= sizeof(out))                         \
            goto done;                                                         \
        strcat(out, text);                                                     \
    } while (0)
#define FLUSH_TYPE(depth, text)                                                \
    do {                                                                       \
        if (flush_type(depth, text))                                           \
            goto done;                                                         \
    } while (0)
#define SAVE_TYPE(text)                                                        \
    do {                                                                       \
        if (g_argument_type_count >= DEMANGLE_STACK_ENTRIES)                   \
            goto done;                                                         \
        push_argument_type(text);                                              \
    } while (0)
#else
#define TYPE_FAILURE(status) return (status)
#define JOIN_TYPE strcat
#define FLUSH_TYPE write_declarators
#define SAVE_TYPE push_argument_type
#endif
// WRITE_TYPE and NEXT_ARGUMENT end an argument's type in format_type.
// WRITE_TYPE writes the declarator stack's text to g_type_text and to which.
// NEXT_ARGUMENT writes the separator if text goes on. Both originals repeat
// them in each case.
#define WRITE_TYPE()                                                           \
    {                                                                          \
        g_type_text[0] = '\0';                                                 \
        FLUSH_TYPE(&top, g_type_text);                                         \
        append_demangle(g_type_text, which);                                   \
    }
#define NEXT_ARGUMENT()                                                        \
    {                                                                          \
        g_type_text[0] = '\0';                                                 \
        if (text[pos] != '\0') {                                               \
            append_demangle(g_arg_sep, which);                                 \
        }                                                                      \
    }

// The native build takes format_parameters from standalone/demangle_types.c.
#if defined(_MSC_VER)
// g_name_head heads the blocks the saved names' text goes into, and
// g_name_count counts the names. g_parameter_token holds a token or a fold's
// text, and g_parameter_expr the codes format_type formats next.
extern lnk_demangle_names *g_name_head;
extern int g_name_count;
extern char g_parameter_token[DEMANGLE_TEXT_BYTES],
    g_parameter_expr[DEMANGLE_TEXT_BYTES];

short SHC_CDECL format_parameters(const char *text, int which)
{
    int pos;
    char reference[12];
    int tok_len;
    int i;
    short top;
    short saved_top;
    short fold_pending;
    short j;
    short kind;
    short rc;
    short result;
    lnk_demangle_names *cur;
    lnk_demangle_names *next;

    // g_parameters is a stack of text's tokens. A type ends at a builtin, a
    // named type, a T or a fold's $$nnn name, and its last token is marked
    // MARK_TYPE_END. fold_pending is 1 from a function's _ to its fold, which
    // takes the next saved name.
    top = 0;
    fold_pending = 0;
    g_parameter_pos = 0;
    g_component_pos = 0;
    g_name_count = 0;
    g_name_head = 0;
    g_demangle_names = 0;
    g_demangle_name_pos = 0;
    begin_demangle(DEMANGLE_TYPE);
    g_parameter_token[0] = '\0';
    for (i = 0; i < DEMANGLE_STACK_ENTRIES; i++) {
        g_parameters[i].mark = 0;
    }
    for (i = 0; i < DEMANGLE_STACK_ENTRIES; i++) {
        g_saved_names[i].mark = 0;
    }
    pos = 0;
    while (text[pos] != '\0') {
        kind = tag_class(&text[pos]);
        switch (kind) {
        case CODE_MODIFIER:
            g_parameter_token[0] = text[pos];
            g_parameter_token[1] = '\0';
            push_parameter_text(g_parameter_token, &top);
            g_parameter_token[0] = '\0';
            pos++;
            break;
        case CODE_BUILTIN:
            // Both originals push the token in each branch. With one push after
            // the branches, the function is 32 bytes shorter in R10 and 24 in
            // R26.
            if (text[pos] == 'm') {
                rc = copy_counted_name(&text[pos + 1], &g_parameter_token[1],
                                       &tok_len);
                if (rc != 0) {
                    return -1;
                }
                g_parameter_token[0] = 'm';
                g_parameters[top].mark = MARK_TYPE_END;
                push_parameter_text(g_parameter_token, &top);
                pos += tok_len + 1;
            } else {
                g_parameter_token[0] = text[pos];
                g_parameter_token[1] = '\0';
                g_parameters[top].mark = MARK_TYPE_END;
                push_parameter_text(g_parameter_token, &top);
                pos++;
            }
            g_parameter_token[0] = '\0';
            // With fold_pending set, this type folds the function into a
            // saved name. top steps back past its F, then to the entry above
            // the type or the F before it. That entry is the function's
            // first, such as the P of a pointer to it. j steps back to the
            // function's _, and its result starts after it. The fold formats
            // the result, and then the entries from top up to the _. Their
            // text becomes the next $$nnn name, which replaces the
            // function's entries.
            if (fold_pending == 1) {
                if (g_name_head == 0) {
                    g_name_head = (lnk_demangle_names *)stock_malloc(
                        (int)sizeof(lnk_demangle_names));
                    if (g_name_head == 0) {
                        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                        fatal_exit();
                    }
                    g_demangle_names = g_name_head;
                    g_name_head->next = 0;
                }
                fold_pending = 0;
                saved_top = top;
                for (; top != 0; top--) {
                    if (g_parameters[top].mark == MARK_FUNCTION) {
                        top--;
                        break;
                    }
                }
                for (; top; --top) {
                    // VC5.0 builds R26's code only with a branch for each mark,
                    // here and in the similar loop below. With one test of both
                    // marks in each loop, the function is 8 bytes longer.
                    if (g_parameters[top].mark == MARK_TYPE_END) {
                        ++top;
                        break;
                    } else if (g_parameters[top].mark == MARK_FUNCTION) {
                        ++top;
                        break;
                    }
                }
                if (top == 0) {
                    if (g_parameters[top].mark == MARK_FUNCTION ||
                        g_parameters[top].mark == MARK_TYPE_END) {
                        ++top;
                    }
                }
                for (j = saved_top; g_parameters[j].mark != MARK_RESULT; j--) {
                }
                j++;
                g_parameter_expr[0] = '\0';
                for (; j < saved_top; j++) {
                    strcat(g_parameter_expr, g_parameters[j].encoding);
                    g_parameters[j].mark = 0;
                }
                rc = format_type(g_parameter_expr, DEMANGLE_TYPE);
                if (rc != 0) {
                    return -1;
                }
                // This check passes a text of exactly DEMANGLE_TEXT_BYTES,
                // whose NUL lands past g_parameter_token. Nothing checks the
                // strcats below against the array, or g_name_count against
                // DEMANGLE_STACK_ENTRIES.
                if (g_demangle_type.length > DEMANGLE_TEXT_BYTES) {
                    return -1;
                }
                strcpy(g_parameter_token, g_demangle_type.text);
                g_parameter_expr[0] = '\0';
                for (i = 0; g_parameters[top + i].mark != MARK_RESULT; i++) {
                    strcat(g_parameter_expr, g_parameters[top + i].encoding);
                    g_parameters[top + i].mark = 0;
                }
                g_parameters[top + i].mark = 0;
                rc = format_type(g_parameter_expr, DEMANGLE_TYPE);
                if (rc != 0) {
                    return -1;
                }
                if (g_demangle_type.length > DEMANGLE_TEXT_BYTES) {
                    return -1;
                }
                strcat(g_parameter_token, g_demangle_type.text);
                strcat(g_parameter_token, g_str_rparen);
                g_saved_names[g_name_count].encoding =
                    save_demangle_name(g_parameter_token);
                g_saved_names[g_name_count].mark = MARK_IN_USE;
                stock_sprintf(reference, g_saved_fmt, g_name_count);
                reference[DEMANGLE_REFERENCE_LENGTH] = '\0';
                i = save_component_text(reference);
                g_name_count++;
                g_parameters[top].encoding = g_component_text + i;
                g_parameters[top].mark = MARK_TYPE_END;
                top++;
            }
            break;
        case CODE_POINTER:
            g_parameter_token[0] = text[pos];
            g_parameter_token[1] = '\0';
            push_parameter_text(g_parameter_token, &top);
            g_parameter_token[0] = '\0';
            pos++;
            break;
        case CODE_FUNCTION:
            g_parameter_token[0] = text[pos];
            g_parameter_token[1] = '\0';
            g_parameters[top].mark = MARK_FUNCTION;
            push_parameter_text(g_parameter_token, &top);
            g_parameter_token[0] = '\0';
            pos++;
            break;
        case CODE_DIGIT:
        case CODE_QUALIFIED:
            if (kind == CODE_DIGIT) {
                rc = copy_counted_name(&text[pos], g_parameter_token, &tok_len);
            } else {
                rc = copy_qualified_name(&text[pos], g_parameter_token,
                                         &tok_len);
            }
            if (rc != 0) {
                return -1;
            }
            g_parameters[top].mark = MARK_TYPE_END;
            push_parameter_text(g_parameter_token, &top);
            g_parameter_token[0] = '\0';
            pos += tok_len;
            // Both originals repeat the CODE_BUILTIN case's fold here. With
            // one copy that this case reaches by goto, VC4.1 builds the
            // function 868 bytes shorter in R10. VC5.0 builds it 488 bytes
            // shorter in R26.
            if (fold_pending == 1) {
                if (g_name_head == 0) {
                    g_name_head = (lnk_demangle_names *)stock_malloc(
                        (int)sizeof(lnk_demangle_names));
                    if (g_name_head == 0) {
                        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                        fatal_exit();
                    }
                    g_demangle_names = g_name_head;
                    g_name_head->next = 0;
                }
                fold_pending = 0;
                saved_top = top;
                for (; top != 0; top--) {
                    if (g_parameters[top].mark == MARK_FUNCTION) {
                        top--;
                        break;
                    }
                }
                for (; top; --top) {
                    if (g_parameters[top].mark == MARK_TYPE_END) {
                        ++top;
                        break;
                    } else if (g_parameters[top].mark == MARK_FUNCTION) {
                        ++top;
                        break;
                    }
                }
                if (top == 0) {
                    if (g_parameters[top].mark == MARK_FUNCTION ||
                        g_parameters[top].mark == MARK_TYPE_END) {
                        ++top;
                    }
                }
                for (j = saved_top; g_parameters[j].mark != MARK_RESULT; j--) {
                }
                j++;
                g_parameter_expr[0] = '\0';
                for (; j < saved_top; j++) {
                    strcat(g_parameter_expr, g_parameters[j].encoding);
                    g_parameters[j].mark = 0;
                }
                rc = format_type(g_parameter_expr, DEMANGLE_TYPE);
                if (rc != 0) {
                    return -1;
                }
                if (g_demangle_type.length > DEMANGLE_TEXT_BYTES) {
                    return -1;
                }
                strcpy(g_parameter_token, g_demangle_type.text);
                g_parameter_expr[0] = '\0';
                for (i = 0; g_parameters[top + i].mark != MARK_RESULT; i++) {
                    strcat(g_parameter_expr, g_parameters[top + i].encoding);
                    g_parameters[top + i].mark = 0;
                }
                g_parameters[top + i].mark = 0;
                rc = format_type(g_parameter_expr, DEMANGLE_TYPE);
                if (rc != 0) {
                    return -1;
                }
                if (g_demangle_type.length > DEMANGLE_TEXT_BYTES) {
                    return -1;
                }
                strcat(g_parameter_token, g_demangle_type.text);
                strcat(g_parameter_token, g_str_rparen);
                g_saved_names[g_name_count].encoding =
                    save_demangle_name(g_parameter_token);
                g_saved_names[g_name_count].mark = MARK_IN_USE;
                stock_sprintf(reference, g_saved_fmt, g_name_count);
                reference[DEMANGLE_REFERENCE_LENGTH] = '\0';
                i = save_component_text(reference);
                g_name_count++;
                g_parameters[top].encoding = g_component_text + i;
                g_parameters[top].mark = MARK_TYPE_END;
                top++;
            }
            break;
        case CODE_REPEAT:
            rc = copy_type_index(&text[pos], g_parameter_token, &tok_len);
            if (rc != 0) {
                return -1;
            }
            g_parameters[top].mark = MARK_TYPE_END;
            push_parameter_text(g_parameter_token, &top);
            g_parameter_token[0] = '\0';
            pos += tok_len;
            break;
        case CODE_ARRAY:
            rc = copy_array_type(&text[pos], g_parameter_token, &tok_len);
            if (rc != 0) {
                return -1;
            }
            push_parameter_text(g_parameter_token, &top);
            g_parameter_token[0] = '\0';
            pos += tok_len;
            break;
        case CODE_MEMBER:
            rc = copy_member_type(&text[pos], g_parameter_token, &tok_len);
            if (rc != 0) {
                return -1;
            }
            push_parameter_text(g_parameter_token, &top);
            g_parameter_token[0] = '\0';
            pos += tok_len;
            break;
        case CODE_UNDERSCORE:
            if (demangle_digits(&text[pos + 1])) {
                // The cast stores a NUL in the caller's string, so the
                // caller loses the numeric suffix too.
                ((char *)text)[pos] = 0;
                break;
            }
            g_parameter_token[0] = text[pos];
            g_parameter_token[1] = '\0';
            g_parameters[top].mark = MARK_RESULT;
            push_parameter_text(g_parameter_token, &top);
            g_parameter_token[0] = '\0';
            pos++;
            fold_pending = 1;
            break;
        case CODE_SAVED_NAME:
            // A $$nnn reference is the five bytes at pos. This loop copies
            // text's first five bytes instead, and pos steps past the
            // reference all the same.
            for (i = 0; i < DEMANGLE_REFERENCE_LENGTH; i++) {
                g_parameter_token[i] = text[i];
            }
            push_parameter_text(g_parameter_token, &top);
            g_parameter_token[0] = '\0';
            pos += i;
            break;
        default:
            return -1;
        }
    }
    g_parameter_expr[0] = '\0';
    for (i = 0; i < top; i++) {
        strcat(g_parameter_expr, g_parameters[i].encoding);
    }
    // R10's code keeps this status in ESI across the frees below. With rc in
    // place of result, VC4.1 keeps it in EDI, and next in ESI.
    result = format_type(g_parameter_expr, which);
    next = g_name_head;
    while (next != 0) {
        cur = next;
        next = next->next;
        stock_free(cur);
    }
    return result;
}
#endif

short SHC_CDECL tag_class(const char *text)
{
    short i, found = 0;

    // Both originals set found, leave the loop and test it, here and in the
    // five lookups below. With a return in the loop, VC4.1 and VC5.0 leave
    // found out. tag_class is then 17 bytes shorter in R10 and 16 in R26.
    for (i = 0; i < LNK_TAG_COUNT; i++) {
        if (g_mangle_tags[i].code[0] == *text) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return g_mangle_tags[i].category;
    }
    return -1;
}

short SHC_CDECL modifier_index(const char *text)
{
    short i, found = 0;

    for (i = 0; i < LNK_MODIFIER_COUNT; i++) {
        if (g_modifiers[i].name[0] == *text) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return i;
    }
    return -1;
}

short SHC_CDECL builtin_index(const char *text)
{
    short i, found = 0;

    for (i = 0; i < LNK_BUILTIN_COUNT; i++) {
        if (g_builtin_types[i].name[0] == *text) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return i;
    }
    return -1;
}

short SHC_CDECL declarator_index(const char *text)
{
    short i, found = 0;

    for (i = 0; i < LNK_DECLARATOR_COUNT; i++) {
        if (g_declarators[i].name[0] == *text) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return i;
    }
    return -1;
}

short SHC_CDECL operator_index(const char *text)
{
    short i, found = 0;

    for (i = 0; i < LNK_OPERATOR_COUNT; i++) {
        if (strcmp(g_operators[i].name, text) == 0) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return i;
    }
    return -1;
}

short SHC_CDECL special_index(const char *text)
{
    short i, found = 0;

    for (i = 0; i < LNK_SPECIAL_COUNT; i++) {
        if (strcmp(g_specials[i].name, text) == 0) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return i;
    }
    return -1;
}

#if !defined(_MSC_VER)
// Append the declarator stack to text and empty the stack, as
// write_declarators does, and return 0. Return -1 when the stack or text has
// no room for the result.
static int flush_type(short *top, char *text)
{
    int i;
    int length = strlen(text);

    // write_declarators adds a space entry between a top entry marked
    // MARK_BASE_TYPE and an entry marked MARK_MEMBER_POINTER under it. The
    // space takes one more entry and one more byte. This counts the byte only
    // for a member pointer directly under the top entry.
    // That is where R26 puts the space. R10 can put it past other
    // declarators, where this misses its byte.
    if (*top > TYPE_ENTRIES) {
        return -1;
    }
    for (i = 0; i < *top; ++i) {
        length += strlen(g_declarators_stack[i].encoding);
    }
    if (*top >= 2 && g_declarators_stack[*top - 1].mark == MARK_BASE_TYPE &&
        g_declarators_stack[*top - 2].mark == MARK_MEMBER_POINTER) {
        ++length;
    }
    if (length >= DEMANGLE_TEXT_BYTES) {
        return -1;
    }
    write_declarators(top, text);
    return 0;
}
#endif

short SHC_CDECL format_type(const char *text, int which)
{
    int tok_len;
    // In the originals, a failed index lookup would return rc as the last
    // decoder left it, or uninitialized. No lookup fails, since each byte
    // tag_class puts in classes CODE_MODIFIER to CODE_FUNCTION is in that
    // class's table.
    short rc;
    short top;
    int pos;
    int i;
    short kind;
    short next_kind;
    short idx;

#if !defined(_MSC_VER)
    short result = -1;
#endif

    top = 0;
    g_argument_type_count = 0;
    g_type_token[0] = '\0';
    g_type_text[0] = '\0';
    g_declarator_head = 0;
    g_declarator_tail = 0;
    g_argument_type_head = 0;
    g_argument_type_tail = 0;
    reset_demangle(which);
    for (i = 0; i < DEMANGLE_STACK_ENTRIES; i++) {
        g_declarators_stack[i].mark = 0;
    }
    for (i = 0; i < DEMANGLE_STACK_ENTRIES; i++) {
        g_argument_types[i].mark = 0;
    }
    pos = 0;
    init_demangle_blocks();
    while (text[pos] != '\0') {
#if !defined(_MSC_VER)
        if (top >= TYPE_ENTRIES) {
            goto done;
        }
#endif
        kind = tag_class(&text[pos]);
        switch (kind) {
        case CODE_MODIFIER:
            idx = modifier_index(&text[pos]);
            if (idx == -1) {
                TYPE_FAILURE(rc);
            }
            JOIN_TYPE(g_type_token, g_modifiers[idx].encoding);
            next_kind = tag_class(&text[pos + 1]);
            switch (next_kind) {
            case CODE_BUILTIN:
                JOIN_TYPE(g_type_token, g_demangle_space);
                if (text[pos + 1] == 'm') {
                    rc = decode_counted_name(&text[pos + 2], g_type_text,
                                             &tok_len);
                    if (rc != 0) {
                        TYPE_FAILURE(rc);
                    }
                    JOIN_TYPE(g_type_token, g_enum_prefix);
                    JOIN_TYPE(g_type_token, g_type_text);
                } else {
                    idx = builtin_index(&text[pos + 1]);
                    if (idx == -1) {
                        TYPE_FAILURE(rc);
                    }
                    JOIN_TYPE(g_type_token, g_builtin_types[idx].encoding);
                }
                g_declarators_stack[top].mark = MARK_BASE_TYPE;
                push_declarator(g_type_token, &top);
                g_type_token[0] = '\0';
                // Both originals clear g_type_text here and again in
                // WRITE_TYPE. With the second store alone, the function is 8
                // bytes shorter in R10 and 4 in R26.
                g_type_text[0] = '\0';
                if (text[pos + 1] == 'm') {
                    pos += tok_len + 2;
                } else {
                    pos += 2;
                }
                WRITE_TYPE();
                SAVE_TYPE(g_type_text);
                NEXT_ARGUMENT();
                break;
            case CODE_DIGIT:
            case CODE_QUALIFIED:
                JOIN_TYPE(g_type_token, g_demangle_space);
                if (next_kind == CODE_DIGIT) {
                    rc = decode_counted_name(&text[pos + 1], g_type_text,
                                             &tok_len);
                } else {
                    rc = decode_qualified_name(&text[pos + 1], g_type_text,
                                               &tok_len);
                }
                if (rc != 0) {
                    TYPE_FAILURE(rc);
                }
                JOIN_TYPE(g_type_token, g_type_text);
                g_declarators_stack[top].mark = MARK_BASE_TYPE;
                push_declarator(g_type_token, &top);
                g_type_token[0] = '\0';
                pos += tok_len + 1;
                WRITE_TYPE();
                SAVE_TYPE(g_type_text);
                NEXT_ARGUMENT();
                break;
            case CODE_POINTER:
            case CODE_MEMBER:
                push_declarator(g_type_token, &top);
                g_type_token[0] = '\0';
                pos++;
                break;
            case CODE_MODIFIER:
                JOIN_TYPE(g_type_token, g_demangle_space);
                pos++;
                break;
            default:
                TYPE_FAILURE(-1);
            }
            break;
        case CODE_BUILTIN:
            if (text[pos] == 'm') {
                JOIN_TYPE(g_type_token, g_enum_prefix);
                rc = decode_counted_name(&text[pos + 1],
                                         &g_type_token[ENUM_PREFIX_LENGTH],
                                         &tok_len);
                if (rc != 0) {
                    TYPE_FAILURE(rc);
                }
            } else {
                idx = builtin_index(&text[pos]);
                if (idx == -1) {
                    TYPE_FAILURE(rc);
                }
                JOIN_TYPE(g_type_token, g_builtin_types[idx].encoding);
            }
            g_declarators_stack[top].mark = MARK_BASE_TYPE;
            push_declarator(g_type_token, &top);
            g_type_token[0] = '\0';
            if (text[pos] == 'm') {
                pos += tok_len + 1;
            } else {
                pos++;
            }
            WRITE_TYPE();
            SAVE_TYPE(g_type_text);
            NEXT_ARGUMENT();
            break;
        case CODE_POINTER:
            idx = declarator_index(&text[pos]);
            if (idx == -1) {
                TYPE_FAILURE(rc);
            }
            JOIN_TYPE(g_type_token, g_declarators[idx].encoding);
            push_declarator(g_type_token, &top);
            g_type_token[0] = '\0';
            pos++;
            break;
        case CODE_FUNCTION:
            append_demangle(g_str_lparen, which);
            idx = declarator_index(&text[pos]);
            if (idx == -1) {
                TYPE_FAILURE(rc);
            }
            JOIN_TYPE(g_type_token, g_declarators[idx].encoding);
            if (top != 0) {
                WRITE_TYPE();
                g_type_text[0] = '\0';
                append_demangle(g_type_token, which);
                g_type_token[0] = '\0';
                pos++;
            } else {
                TYPE_FAILURE(-1);
            }
            break;
        case CODE_DIGIT:
        case CODE_QUALIFIED:
            if (kind == CODE_DIGIT) {
                rc = decode_counted_name(&text[pos], g_type_token, &tok_len);
            } else {
                rc = decode_qualified_name(&text[pos], g_type_token, &tok_len);
            }
            if (rc != 0) {
                TYPE_FAILURE(rc);
            }
            g_declarators_stack[top].mark = MARK_BASE_TYPE;
            push_declarator(g_type_token, &top);
            g_type_token[0] = '\0';
            pos += tok_len;
            WRITE_TYPE();
            SAVE_TYPE(g_type_text);
            NEXT_ARGUMENT();
            break;
        case CODE_REPEAT:
            rc = decode_type_index(&text[pos], g_type_token, &tok_len);
            if (rc != 0) {
                TYPE_FAILURE(rc);
            }
            push_declarator(g_type_token, &top);
            g_type_token[0] = '\0';
            pos += tok_len;
            WRITE_TYPE();
#if SHC_RELEASE == 5010
            // R10 saves a T's type as an argument of its own, as the mangler
            // counts it. R26 doesn't, so a T whose index lies past another T
            // finds the wrong argument or none. R26 refuses FPiT1PcT3, which
            // the mangler writes for two int pointers and two char pointers.
            SAVE_TYPE(g_type_text);
#endif
            NEXT_ARGUMENT();
            break;
        case CODE_ARRAY:
            rc = decode_array_type(&text[pos], g_type_token, &tok_len);
            if (rc != 0) {
                TYPE_FAILURE(rc);
            }
            if (top != 0) {
                strcpy(g_array_text, g_str_lparen);
                FLUSH_TYPE(&top, g_array_text);
                JOIN_TYPE(g_array_text, g_str_rparen);
                push_declarator(g_type_token, &top);
                push_declarator(g_array_text, &top);
            } else {
                push_declarator(g_type_token, &top);
            }
            g_type_token[0] = '\0';
            g_array_text[0] = '\0';
            pos += tok_len;
            break;
        case CODE_MEMBER:
            rc = decode_member_type(&text[pos], g_type_token, &tok_len);
            if (rc != 0) {
                TYPE_FAILURE(rc);
            }
            g_declarators_stack[top].mark = MARK_MEMBER_POINTER;
            push_declarator(g_type_token, &top);
            g_type_token[0] = '\0';
            pos += tok_len;
            break;
        case CODE_SAVED_NAME:
            rc = decode_saved_name(&text[pos], g_type_token, &tok_len);
            if (rc != 0) {
                TYPE_FAILURE(rc);
            }
            push_declarator(g_type_token, &top);
            g_type_token[0] = '\0';
            pos += tok_len;
            WRITE_TYPE();
            SAVE_TYPE(g_type_text);
            NEXT_ARGUMENT();
            break;
        default:
            TYPE_FAILURE(-1);
        }
    }
    // Declarators left on the stack when text ends are never written, and
    // format_type still returns 0.
#if !defined(_MSC_VER)
    result = 0;
done:
    // Clear the argument types, whose text lies in the blocks freed below.
    for (i = 0; i < g_argument_type_count; ++i) {
        g_argument_types[i].mark = 0;
    }
    g_argument_type_count = 0;
    free_demangle_blocks();
    g_declarator_head = g_declarator_tail = 0;
    g_argument_type_head = g_argument_type_tail = 0;
    return result;
#else
    free_demangle_blocks();
    return 0;
#endif
}
