// Native format_parameters checks the text and stack bounds. It leaves a
// numeric suffix in the caller's string and copies a $$nnn reference whole.
// The Windows implementation lives in mangle/demangle_types.c.
#include "lnk_demangle.h"
#include "lnk_driver.h"
#include "lnk_io.h"

// Append text to out, which holds DEMANGLE_TEXT_BYTES, and return 0. Return -1
// and leave out unchanged when text doesn't fit.
static int join_text(char *out, const char *text)
{
    if (strlen(out) + strlen(text) >= DEMANGLE_TEXT_BYTES) {
        return -1;
    }
    strcat(out, text);
    return 0;
}

// Format entries first to end - 1 of g_parameters into g_demangle_type as one
// run of types. Clear their marks, and return format_type's status, or -1
// when the run doesn't fit in DEMANGLE_TEXT_BYTES.
static int format_slice(short first, short end)
{
    char expr[DEMANGLE_TEXT_BYTES];

    expr[0] = 0;
    for (; first < end; ++first) {
        if (join_text(expr, g_parameters[first].encoding)) {
            return -1;
        }
        g_parameters[first].mark = 0;
    }
    return format_type(expr, DEMANGLE_TYPE);
}

// Fold the function type at the top of g_parameters into saved name index,
// and return 0. The type runs from the declarators before its F to the end
// of its result. The result follows the _ marked MARK_RESULT. The folded text
// is the result, then the declarators and arguments, then ")", as in
// void(*)(int). The reference $$ and index, marked MARK_TYPE_END, takes the
// type's place, and *depth drops to just past it. Return -1 when the type
// lacks its F, holds a code format_type can't read, or doesn't fit.
static int fold_function(short *depth, int index)
{
    char token[DEMANGLE_TEXT_BYTES], reference[12];
    short first, separator;
    int off;

    for (separator = *depth - 1; separator >= 0; --separator) {
        if (g_parameters[separator].mark == MARK_RESULT) {
            break;
        }
    }
    if (separator <= 0) {
        return -1;
    }
    for (first = separator - 1; first >= 0; --first) {
        if (g_parameters[first].mark == MARK_FUNCTION) {
            break;
        }
    }
    if (first < 0) {
        return -1;
    }
    while (first > 0 && g_parameters[first - 1].mark != MARK_FUNCTION &&
           g_parameters[first - 1].mark != MARK_TYPE_END) {
        --first;
    }
    if (format_slice(separator + 1, *depth) ||
        g_demangle_type.length >= DEMANGLE_TEXT_BYTES) {
        return -1;
    }
    strcpy(token, g_demangle_type.text);
    if (format_slice(first, separator) ||
        join_text(token, g_demangle_type.text) || join_text(token, ")")) {
        return -1;
    }
    g_parameters[separator].mark = 0;
    g_saved_names[index].encoding = save_demangle_name(token);
    if (!g_saved_names[index].encoding) {
        return -1;
    }
    g_saved_names[index].mark = MARK_IN_USE;
    stock_sprintf(reference, g_saved_fmt, index);
    off = save_component_text(reference);
    if (off < 0) {
        return -1;
    }
    g_parameters[first].encoding = g_component_text + off;
    g_parameters[first].mark = MARK_TYPE_END;
    *depth = first + 1;
    return 0;
}

// Demangle text, a mangled parameter list, into the buffer selected by which,
// and return 0. Return -1 for a code it can't read or a text that doesn't
// fit. A function type folds into a saved name once a builtin or a named type
// follows its _. format_type then formats what is left.
short SHC_CDECL format_parameters(const char *text, int which)
{
    lnk_demangle_names *head = 0, *next;
    char token[DEMANGLE_TEXT_BYTES];
    short top = 0, kind, mark, fold_pending = 0, status = -1;
    int i, n, count = 0;

    g_component_pos = g_parameter_pos = g_demangle_name_pos = 0;
    g_demangle_names = 0;
    begin_demangle(DEMANGLE_TYPE);
    for (i = 0; i < DEMANGLE_STACK_ENTRIES; ++i) {
        g_parameters[i].mark = 0;
        g_saved_names[i].mark = 0;
    }
    while (*text) {
        if (top >= DEMANGLE_STACK_ENTRIES) {
            goto done;
        }
        kind = tag_class(text);
        mark = 0;
        n = 1;
        token[0] = *text;
        token[1] = 0;
        switch (kind) {
        case CODE_MODIFIER:
        case CODE_POINTER:
            break;
        case CODE_BUILTIN:
            if (*text == 'm') {
                if (copy_counted_name(text + 1, token + 1, &n)) {
                    goto done;
                }
                ++n;
            }
            mark = MARK_TYPE_END;
            break;
        case CODE_FUNCTION:
            mark = MARK_FUNCTION;
            break;
        case CODE_DIGIT:
        case CODE_QUALIFIED:
            if (kind == CODE_DIGIT ? copy_counted_name(text, token, &n)
                                   : copy_qualified_name(text, token, &n)) {
                goto done;
            }
            mark = MARK_TYPE_END;
            break;
        case CODE_ARRAY:
            if (copy_array_type(text, token, &n)) {
                goto done;
            }
            break;
        case CODE_MEMBER:
            if (copy_member_type(text, token, &n)) {
                goto done;
            }
            break;
        case CODE_REPEAT:
            if (copy_type_index(text, token, &n)) {
                goto done;
            }
            mark = MARK_TYPE_END;
            break;
        case CODE_SAVED_NAME:
            // A $$nnn reference is the five bytes here. The originals copy
            // the list's first five bytes instead, and past them the token
            // keeps what an earlier token left. This build copies the
            // reference.
            if (strlen(text) < DEMANGLE_REFERENCE_LENGTH) {
                goto done;
            }
            strncpy(token, text, DEMANGLE_REFERENCE_LENGTH);
            token[DEMANGLE_REFERENCE_LENGTH] = 0;
            n = DEMANGLE_REFERENCE_LENGTH;
            break;
        case CODE_UNDERSCORE:
            // An _ followed only by digits is a numeric suffix, and ends text.
            // The originals store a NUL there, in the caller's string, and this
            // build leaves the string whole.
            if (demangle_digits(text + 1)) {
                goto finish;
            }
            mark = MARK_RESULT;
            fold_pending = 1;
            break;
        default:
            goto done;
        }
        if (n <= 0 || n >= DEMANGLE_POOL_BYTES - g_parameter_pos) {
            goto done;
        }
        g_parameters[top].mark = mark;
        push_parameter_text(token, &top);
        text += n;
        // After an _, a builtin or a named type folds the function. The first
        // fold allocates the block the saved names go into. A failed allocation
        // reports LNK_MEMORY_OVERFLOW and exits.
        if (fold_pending && (kind == CODE_BUILTIN || kind == CODE_DIGIT ||
                             kind == CODE_QUALIFIED)) {
            if (!head) {
                head = stock_malloc(sizeof(*head));
                if (!head) {
                    report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                    fatal_exit();
                    goto done;
                }
                g_demangle_names = head;
                head->next = 0;
            }
            if (count >= DEMANGLE_STACK_ENTRIES ||
                fold_function(&top, count++)) {
                goto done;
            }
            fold_pending = 0;
        }
    }
finish:
    token[0] = 0;
    for (i = 0; i < top; ++i) {
        if (join_text(token, g_parameters[i].encoding)) {
            goto done;
        }
    }
    status = format_type(token, which);
done:
    while (head) {
        next = head->next;
        stock_free(head);
        head = next;
    }
    g_demangle_names = 0;
    for (i = 0; i < count; ++i) {
        g_saved_names[i].mark = 0;
    }
    return status;
}
