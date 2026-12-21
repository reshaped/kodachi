// The names and the arguments of the macro processor's statements, and the
// writers of a body's bytes.
#include "asmsh_diagnostic.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"

short SHC_CDECL compare_macro_names(const char *left, const char *right)
{
    short unequal = 0;
    int i;

    for (i = 0; i < MACRO_NAME_BYTES; i++) {
        if (*left == ' ' && *right == ' ') {
            break;
        }
        if (*left++ != *right++) {
            unequal = 1;
            break;
        }
    }
    return unequal;
}

short SHC_CDECL finish_argument_name(void)
{
    short status = 0;

    while (!status) {
        status = g_name_following[CLASS_COLUMN(operand_stream(STREAM_PEEK))];
        if (!status) {
            operand_stream(STREAM_STEP);
        }
    }
    return status;
}

short SHC_CDECL finish_macro_name(void)
{
    short status = 0;

    while (!status) {
        status = g_name_following[CLASS_COLUMN(*g_macro_cursor)];
        if (!status) {
            g_macro_cursor++;
        }
    }
    return status;
}

short SHC_CDECL read_argument_name(char *name)
{
    short status, count;
    char c;

    SKIP_OPERAND_BLANKS();
    count = 0;
    status = g_name_initial[CLASS_COLUMN(operand_stream(STREAM_PEEK))];
    c = (char)operand_stream(STREAM_PEEK);
    if (c && status == ARGUMENT_NONE) {
        return status;
    }
    *name++ = c;
    operand_stream(STREAM_NEXT);
    while (!status && count < MACRO_NAME_BYTES - 1) {
        status = g_name_following[CLASS_COLUMN(operand_stream(STREAM_PEEK))];
        if (!status) {
            c = (char)operand_stream(STREAM_PEEK);
            *name++ = c;
            operand_stream(STREAM_NEXT);
            count++;
        }
    }
    if (!status) {
        status = finish_argument_name();
    }
    SKIP_OPERAND_BLANKS();
    status = g_name_following[CLASS_COLUMN(operand_stream(STREAM_PEEK))];
    operand_stream(STREAM_NEXT);
    // g_name_following's entries are the ARGUMENT_ numbers plus 1.
    return (short)(status - 1);
}

short SHC_CDECL scan_macro_name(char *out)
{
    short status;
    char c;
    short count;

    count = 0;
    status = g_name_initial[CLASS_COLUMN(*g_macro_cursor)];
    c = *g_macro_cursor++;
    *out++ = c;
    while (!status && count < MACRO_NAME_BYTES - 1) {
        status = g_name_following[CLASS_COLUMN(*g_macro_cursor)];
        if (!status) {
            c = *g_macro_cursor++;
            *out++ = c;
            count++;
        }
    }
    if (!status) {
        status = finish_macro_name();
    }
    g_macro_cursor++;
    return (short)(status - 1);
}

char *SHC_CDECL read_macro_string(void)
{
    char *argument, *out;
    void *plain;
    short status;
    char peek;
    UNUSED_LOCAL(int unused);

    argument = acquire_block(BLOCK_MACRO_VALUE);
    out = argument;
    *out++ = (char)operand_stream(STREAM_PEEK);
    operand_stream(STREAM_STEP);
    status = 0;
    while (!status) {
        if (operand_stream(STREAM_PEEK) == '"') {
            peek = (char)operand_stream(STREAM_STEP);
            operand_stream(STREAM_BACK);
            if (peek != '"') {
                if (!QUOTE_END(peek)) {
                    while (g_quote_following[CLASS_COLUMN(
                               operand_stream(STREAM_PEEK))] < 0) {
                        operand_stream(STREAM_STEP);
                    }
                    status = -1;
                    break;
                }
                *out++ = '"';
                operand_stream(STREAM_STEP);
                status = 1;
                break;
            } else {
                *out++ = (char)operand_stream(STREAM_PEEK);
            }
            operand_stream(STREAM_STEP);
        } else if (!operand_stream(STREAM_PEEK)) {
            status = -1;
        }
        if (status >= 0) {
            *out++ = (char)operand_stream(STREAM_PEEK);
            operand_stream(STREAM_STEP);
        }
    }
    if (status == 1) {
        if (g_keep_argument_spaces) {
            while (operand_stream(STREAM_PEEK) == ' ' ||
                   operand_stream(STREAM_PEEK) == '\t') {
                *out++ = (char)operand_stream(STREAM_PEEK);
                operand_stream(STREAM_STEP);
            }
        }
        if (g_quote_following[CLASS_COLUMN(operand_stream(STREAM_PEEK))] < 0 &&
            !g_keep_argument_spaces) {
            plain = read_plain_argument();
            copy_text(plain, out);
            release_block(BLOCK_MACRO_VALUE, &plain);
        }
    } else {
        *out = '"';
        report_preprocessor_error(PP_INVALID_CHARACTER_STRING_FORMAT);
    }
    return argument;
}

char *SHC_CDECL read_plain_argument(void)
{
    char *argument, *out;
    void *quoted;
    short status;
    UNUSED_LOCAL(int unused);

    argument = acquire_block(BLOCK_MACRO_VALUE);
    out = argument;
    status = 0;
    while (!status) {
        if (g_keep_argument_spaces) {
            while (operand_stream(STREAM_PEEK) == ' ' ||
                   operand_stream(STREAM_PEEK) == '\t') {
                *out++ = (char)operand_stream(STREAM_PEEK);
                operand_stream(STREAM_NEXT);
            }
        }
        status = g_argument_end[CLASS_COLUMN(operand_stream(STREAM_PEEK))];
        if (operand_stream(STREAM_PEEK) == '<') {
            break;
        }
        if (!status) {
            if (operand_stream(STREAM_PEEK) != '"') {
                *out++ = (char)operand_stream(STREAM_PEEK);
                operand_stream(STREAM_NEXT);
            } else {
                status = 1;
                quoted = read_macro_string();
                copy_text(quoted, out);
                release_block(BLOCK_MACRO_VALUE, &quoted);
            }
        }
    }
    return argument;
}

// Append c to body, a macro's definition or an iteration.
#define PUT_BODY_BYTE(body, c)                                                 \
    asmsh_macro_block *block;                                                  \
    char *p;                                                                   \
    short index;                                                               \
                                                                               \
    if ((body)->free_bytes == 1) {                                             \
        *(body)->cursor = BODY_LINK;                                           \
        block = acquire_block(BLOCK_MACRO_BODY);                               \
        p = block->data;                                                       \
        FILL_BODY_BLOCK(p, index);                                             \
        (body)->last->next = block;                                            \
        (body)->last = block;                                                  \
        (body)->cursor = block->data;                                          \
        (body)->free_bytes = BODY_BLOCK_BYTES;                                 \
    }                                                                          \
    *(body)->cursor = (c);                                                     \
    (body)->cursor++;                                                          \
    (body)->free_bytes--

void SHC_CDECL put_iteration_byte(char c)
{
    PUT_BODY_BYTE(g_iteration_writer, c);
}

void SHC_CDECL put_definition_byte(char c)
{
    PUT_BODY_BYTE(g_macro_definition, c);
}

#if !defined(_MSC_VER)
// The bytes that each table of classes covers.
#define LOW_BYTES 128

int SHC_CDECL class_column(int c)
{
    c &= 0xff;
    return c < LOW_BYTES ? g_name_class[c] + 1 : 0;
}

int SHC_CDECL macro_class(int c)
{
    c &= 0xff;
    return c < LOW_BYTES ? g_macro_classes[c] : g_name_class[c - LOW_BYTES];
}

int SHC_CDECL quote_end(int c)
{
    c &= 0xff;
    return c < LOW_BYTES ? g_quote_end[c] : g_macro_classes[c - LOW_BYTES];
}
#endif
