// The string functions of a macro's lines: LEN, INSTR and SUBSTR, and the
// helpers they share.
#include "asmsh_diagnostic.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"

// The string functions, and the bytes of each name in g_string_functions,
// which pads it with spaces.
#define FUNCTION_COUNT 3
#define FUNCTION_NAME_BYTES 7

// An argument's buffer: ARGUMENT_STOP bytes of text, and the 0xff that stops
// an expansion. append_macro_label can clear the byte after the 0xff, which
// the originals' buffers don't hold.
#define ARGUMENT_STOP 257
#if defined(_MSC_VER)
#define ARGUMENT_BYTES (ARGUMENT_STOP + 1)
#else
#define ARGUMENT_BYTES (ARGUMENT_STOP + 2)
#endif
#if SHC_VC4
// The originals store the 0xff as a char's -1. VC4.0 at /O2 then makes
// R26's stores from a register that holds -1, where it loads 0xff for an
// unsigned char's.
#define STOP_ARGUMENT(text) (((char *)(text))[ARGUMENT_STOP] = -1)
#else
#define STOP_ARGUMENT(text) ((text)[ARGUMENT_STOP] = 0xff)
#endif

// The digits of a count or a place that a function gives.
#define RESULT_DIGITS 3

#define SKIP_BLANKS(p)                                                         \
    while ((signed char)*(p) == ' ' || (signed char)*(p) == '\t') {            \
        (p)++;                                                                 \
    }

short SHC_CDECL find_string_function(const char **cursor)
{
    char copy[256];
    const char *scan;
    short n, i, result;
    char *q;
    const char *candidate;

    scan = *cursor;
    for (n = 0; n < FUNCTION_NAME_BYTES; copy[n++] = ' ') {
    }
    copy[FUNCTION_NAME_BYTES] = 0;
    q = copy;
    n = 0;
    while (*scan != '(' && *scan != ' ' && *scan != '\t' && *scan) {
        n++;
        if (*scan >= 'a' && *scan <= 'z') {
            *q++ = *scan - ('a' - 'A');
        } else {
            *q++ = *scan;
        }
        scan++;
    }
    while (*scan == ' ' || *scan == '\t') {
        scan++;
    }
    // Both originals set result to -1 in each arm. Setting it once before
    // the test shortens R10's code and R26's by 14 bytes each.
    if (*scan != '(' || n > FUNCTION_NAME_BYTES - 1) {
        result = -1;
    } else {
        result = -1;
        i = 0;
        while (result && i < FUNCTION_COUNT) {
            q = copy;
            candidate = g_string_functions[i];
            result = match_prefix(q, candidate);
            if (!result) {
                *cursor = scan;
                return i;
            } else {
                i++;
            }
        }
    }
    return result;
}

short SHC_CDECL unquote_macro_text(unsigned char **input,
                                   unsigned char **output)
{
    short status, size, stop;
    signed char *in, *dst;

    in = (signed char *)*input;
    dst = (signed char *)*output;
    stop = 0;
    status = -1;
    in++;
    size = 0;
    while (*in && *in != EXPANSION_END && stop != 1) {
        if (*in == '"') {
            in++;
            if (*in == '"') {
                *dst++ = *in++;
                size++;
            } else {
                stop = 1;
                if (!*in || *in == EXPANSION_END) {
                    status = 0;
                } else {
                    while (*in == ' ' || *in == '\t') {
                        *in++ = 0;
                    }
                    if (!*in || *in == EXPANSION_END) {
                        status = 0;
                    }
                }
            }
        } else {
            *dst++ = *in++;
            size++;
        }
    }
    // R10's original counts the bytes copied in size, which nothing reads.
    (void)size;
    *input = (unsigned char *)in;
    *output = (unsigned char *)dst;
    return status;
}

short SHC_CDECL macro_len(unsigned char **input, unsigned char **result)
{
    unsigned char unquoted[ARGUMENT_BYTES], quoted[ARGUMENT_BYTES];
    unsigned char *expansion, *target, *source, *result_text;
    short length, status, pos;

    status = -1;
    for (pos = 0; pos < ARGUMENT_STOP; pos++) {
        quoted[pos] = 0;
        unquoted[pos] = 0;
    }
    STOP_ARGUMENT(quoted);
    STOP_ARGUMENT(unquoted);
    result_text = acquire_block(BLOCK_MACRO_VALUE);
    source = *input;
    expansion = quoted;
    SKIP_BLANKS(source);
    if ((signed char)*source == '(') {
        source++;
        SKIP_BLANKS(source);
        status = expand_macro_text(&source, &expansion, EXPAND_TO_PAREN);
        if (!status) {
            if ((signed char)quoted[0] == '"') {
                expansion = quoted;
                target = unquoted;
                status = unquote_macro_text(&expansion, &target);
                if (!status) {
                    length = 0;
                    target = unquoted;
                    while ((signed char)*target++) {
                        length++;
                    }
                    format_function_number(&length, sizeof(length), result_text,
                                           RESULT_DIGITS);
                } else {
                    status = -1;
                    report_preprocessor_error(
                        PP_SYNTAX_ERROR_IN_STRING_FUNCTION);
                }
            } else {
                status = -1;
                report_preprocessor_error(PP_SYNTAX_ERROR_IN_STRING_FUNCTION);
            }
        } else {
            if (status == EXPANSION_TEXT_ENDED) {
                report_preprocessor_error(PP_SYNTAX_ERROR_IN_STRING_FUNCTION);
            }
            status = -1;
        }
    } else {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_STRING_FUNCTION);
    }
    *input = source + 1;
    *result = result_text;
    return status;
}

short SHC_CDECL match_prefix(const char *text, const char *prefix)
{
    short result = 0;

    if (!*prefix) {
        if (*text) {
            result = -1;
            // R10's original jumps over an empty else here. VC4.0 at /Od
            // builds that jump only for one that is written.
        } else {
        }
    } else {
        while (*prefix && !result) {
            if (*text++ != *prefix++) {
                result = -1;
            }
        }
    }
    return result;
}

// What SUBSTR and INSTR do for a step that fails, each with -1 left in s:
// a number refused, an argument's expansion that failed, and a missing '('
// or an argument that is no string.
#define NUMBER_FAILED(s)                                                       \
    do {                                                                       \
        if ((s) == MACRO_NUMBER_UNKNOWN) {                                     \
            report_preprocessor_error(PP_ILLEGAL_SYMBOL_IN_OPERAND_604);       \
        }                                                                      \
        if ((s) == MACRO_NUMBER_FAILED || (s) == MACRO_NUMBER_EMPTY) {         \
            report_preprocessor_error(PP_SYNTAX_ERROR_IN_STRING_FUNCTION);     \
        }                                                                      \
        (s) = -1;                                                              \
    } while (0)
#define EXPANSION_FAILED(s)                                                    \
    do {                                                                       \
        if ((s) == EXPANSION_TEXT_ENDED) {                                     \
            report_preprocessor_error(PP_SYNTAX_ERROR_IN_STRING_FUNCTION);     \
        }                                                                      \
        (s) = -1;                                                              \
    } while (0)
#define SYNTAX_FAILED(s)                                                       \
    do {                                                                       \
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_STRING_FUNCTION);         \
        (s) = -1;                                                              \
    } while (0)

short SHC_CDECL macro_substr(unsigned char **input, unsigned char **result)
{
    unsigned char str_text[ARGUMENT_BYTES];
    unsigned char *src;
    unsigned char argument_text[ARGUMENT_BYTES];
    short err;
    unsigned char *data, *length_ptr, *arg_ptr, *out, *string_ptr;
    unsigned char count_text[ARGUMENT_BYTES];
    short len;
    int span;
    unsigned char index_arg[ARGUMENT_BYTES];
    int start;

    for (len = 0; len < ARGUMENT_STOP; argument_text[len] = 0,
        str_text[len] = 0, index_arg[len] = 0, count_text[len] = 0, len++) {
    }
    STOP_ARGUMENT(argument_text);
    STOP_ARGUMENT(str_text);
    STOP_ARGUMENT(index_arg);
    STOP_ARGUMENT(count_text);
    src = *input;
    data = acquire_block(BLOCK_MACRO_VALUE);
    out = argument_text;
    SKIP_BLANKS(src);
    if ((signed char)*src == '(') {
        src++;
        SKIP_BLANKS(src);
        err = expand_macro_text(&src, &out, EXPAND_TO_COMMA);
        if (!err) {
            src++;
            out = argument_text;
            if ((signed char)*out == '"') {
                string_ptr = str_text;
                err = unquote_macro_text(&out, &string_ptr);
                if (!err) {
                    SKIP_BLANKS(src);
                    arg_ptr = index_arg;
                    err = expand_macro_text(&src, &arg_ptr, EXPAND_TO_COMMA);
                    if (!err) {
                        src++;
                        len = 0;
                        arg_ptr = index_arg;
                        while ((signed char)*arg_ptr++) {
                            len++;
                        }
                        arg_ptr = index_arg;
                        err = evaluate_macro_number(arg_ptr, len, &start);
                        if (!err) {
                            SKIP_BLANKS(src);
                            length_ptr = count_text;
                            err = expand_macro_text(&src, &length_ptr,
                                                    EXPAND_TO_CLOSING_PAREN);
                            if (!err) {
                                src++;
                                len = 0;
                                length_ptr = count_text;
                                while ((signed char)*length_ptr++) {
                                    len++;
                                }
                                length_ptr = count_text;
                                err = evaluate_macro_number(length_ptr, len,
                                                            &span);
                                if (err) {
                                    NUMBER_FAILED(err);
                                }
                            } else {
                                EXPANSION_FAILED(err);
                            }
                        } else {
                            NUMBER_FAILED(err);
                        }
                    } else {
                        EXPANSION_FAILED(err);
                    }
                } else {
                    SYNTAX_FAILED(err);
                }
            } else {
                SYNTAX_FAILED(err);
            }
        } else {
            EXPANSION_FAILED(err);
        }
    } else {
        SYNTAX_FAILED(err);
    }
    if (!err) {
        len = 0;
        string_ptr = str_text;
        while ((signed char)*string_ptr++) {
            len++;
        }
#if defined(_MSC_VER)
        string_ptr = str_text + start;
#endif
        arg_ptr = data;
        if (start >= 0 && span >= 0 && len - start >= span) {
#if !defined(_MSC_VER)
            // The originals point into the string before testing start,
            // which C leaves undefined for a start out of range.
            string_ptr = str_text + start;
#endif
            *arg_ptr++ = '"';
            while (span > 0) {
                if ((signed char)*string_ptr == '"') {
                    *arg_ptr++ = '"';
                }
                *arg_ptr++ = *string_ptr++;
                span--;
            }
            *arg_ptr = '"';
        } else {
            *arg_ptr++ = '"';
            *arg_ptr++ = '"';
        }
    }
    *result = data;
    *input = src;
    return err;
}

short SHC_CDECL macro_instr(unsigned char **input, unsigned char **result)
{
    unsigned char string_text[ARGUMENT_BYTES];
    unsigned char *line;
    unsigned char argument_text[ARGUMENT_BYTES];
    short err, index_char;
#if SHC_VC4 && SHC_RELEASE == 5010
    unsigned char *second_start;
#endif
    unsigned char *value;
    short steps, hit;
    unsigned char *offset_ptr;
#if SHC_RELEASE == 5010
    short max_pos;
#endif
    unsigned char *needle_ptr;
    short span;
    unsigned char *scan, *first;
    unsigned char offset_arg[ARGUMENT_BYTES];
    short length;
    char last;
    unsigned char needle[ARGUMENT_BYTES];
    int start;

    start = 0;
    for (length = 0; length < ARGUMENT_STOP; argument_text[length] = 0,
        string_text[length] = 0, needle[length] = 0, offset_arg[length] = 0,
        length++) {
    }
    STOP_ARGUMENT(argument_text);
    STOP_ARGUMENT(string_text);
    STOP_ARGUMENT(needle);
    STOP_ARGUMENT(offset_arg);
    value = acquire_block(BLOCK_MACRO_VALUE);
    line = *input;
    SKIP_BLANKS(line);
    if ((signed char)*line == '(') {
        line++;
        SKIP_BLANKS(line);
        scan = argument_text;
        err = expand_macro_text(&line, &scan, EXPAND_TO_COMMA);
        if (!err) {
            line++;
            scan = argument_text;
            if ((signed char)*scan == '"') {
                first = string_text;
                err = unquote_macro_text(&scan, &first);
                if (!err) {
                    for (index_char = 0; index_char < SOURCE_LINE_BYTES;
                         argument_text[index_char++] = 0) {
                    }
                    SKIP_BLANKS(line);
                    scan = argument_text;
#if SHC_VC4 && SHC_RELEASE == 5010
                    // R10's original stores this, which nothing reads.
                    second_start = line;
#endif
                    err = expand_macro_text(&line, &scan, EXPAND_TO_EITHER);
                    if (!err) {
                        scan = argument_text;
                        needle_ptr = needle;
                        if ((signed char)*scan == '"') {
                            err = unquote_macro_text(&scan, &needle_ptr);
                            if (!err) {
                                last = (char)*line++;
                                if (last == ',') {
                                    SKIP_BLANKS(line);
                                    offset_ptr = offset_arg;
                                    err = expand_macro_text(
                                        &line, &offset_ptr,
                                        EXPAND_TO_CLOSING_PAREN);
                                    if (!err) {
                                        line++;
                                        offset_ptr = offset_arg;
                                        length = 0;
                                        while ((signed char)*offset_ptr++) {
                                            length++;
                                        }
                                        offset_ptr = offset_arg;
                                        err = evaluate_macro_number(
                                            offset_ptr, length, &start);
                                        // R10's original jumps over the
                                        // else here, and over an empty one
                                        // at the end. VC4.0 at /Od builds
                                        // each jump only from arms that are
                                        // written.
                                        if (!err) {
                                        } else {
                                            NUMBER_FAILED(err);
                                        }
                                    } else {
                                        EXPANSION_FAILED(err);
                                    }
                                } else {
                                    start = 0;
                                }
                            } else {
                                SYNTAX_FAILED(err);
                            }
                        } else {
                            SYNTAX_FAILED(err);
                        }
                    } else {
                        EXPANSION_FAILED(err);
                    }
                } else {
                    SYNTAX_FAILED(err);
                }
            } else {
                SYNTAX_FAILED(err);
            }
        } else {
            EXPANSION_FAILED(err);
        }
    } else {
        SYNTAX_FAILED(err);
    }
    if (!err) {
        length = 0;
        first = string_text;
        while ((signed char)*first++) {
            length++;
        }
        span = 0;
        first = needle;
        while ((signed char)*first++) {
            span++;
        }
        if (length - start >= span && start >= 0 && span > 0) {
            // The search tries the places from start to length - span. R10's
            // original counts them in max_pos, and R26's in length.
#if SHC_RELEASE == 5010
            max_pos = (short)(length - start - span);
#else
            length -= (short)start;
            length -= span;
#endif
            steps = 0;
            hit = 0;
            while (!hit) {
                first = string_text + start;
                needle_ptr = needle;
                if (!match_prefix((char *)first, (char *)needle_ptr)) {
                    hit = 1;
                } else {
                    start++;
                    steps++;
#if SHC_RELEASE == 5010
                    if (steps > max_pos) {
#else
                    if (steps > length) {
#endif
                        hit = -1;
                    }
                }
            }
        } else {
            hit = -1;
        }
        if (hit < 0) {
            value[0] = '-';
            value[1] = '1';
        } else {
            format_function_number(&start, sizeof(start), value, RESULT_DIGITS);
        }
    } else {
    }
    *result = value;
    *input = line;
    return err;
}

void SHC_CDECL format_function_number(const void *number, short size,
                                      unsigned char *output, short width)
{
    int power;
    short count, digit, index, current_byte;
    int integer;
    const signed char *cursor;
    UNUSED_LOCAL(int unused_word);

    integer = 0;
    cursor = (const signed char *)number + size - 1;
    power = 1;
    count = 0;
    for (index = 0; index < size; index++) {
        if (*cursor < 0) {
            current_byte = (short)((*cursor & 0x7f) + 0x80);
        } else {
            current_byte = *cursor;
        }
        integer = (integer << 8) + current_byte;
        cursor--;
    }
    for (index = 0; index < width; index++) {
        power *= 10;
    }
    if (integer >= power) {
        for (index = 0; index < width; index++) {
            *output++ = '*';
        }
    } else {
        power /= 10;
        for (index = 0; index < width; index++) {
            digit = 0;
            while (integer >= power) {
                digit++;
                integer -= power;
            }
            // count stays 0 until a digit is written, so the leading zeros
            // are passed over. R10's original jumps past the empty arm.
            // VC4.0 at /Od builds that jump only while the arm is written.
            if (!digit && !count) {
            } else {
                *output++ = (unsigned char)('0' + digit);
                count++;
            }
            power /= 10;
        }
        if (!count) {
            *output = '0';
        }
    }
}
