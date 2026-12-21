// The expansion of a macro call's lines: its parameters, its variables,
// its \@ label and its string functions, written into g_source_text. The
// originals read the text's bytes as signed chars.
#include "asmsh_diagnostic.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"

// The digits of a call's \@ label.
#define LABEL_DIGITS 5

short SHC_CDECL expand_macro_line(short offset)
{
    unsigned char *dst, *text;
    short status;
    int i;

    text = (unsigned char *)g_macro_line + offset;
    for (i = 0; i < SOURCE_LINE_BYTES + 1; i++) {
        g_source_text[i] = 0;
    }
    g_source_text[SOURCE_LINE_BYTES - 1] = EXPANSION_END;
    if (!offset) {
        dst = (unsigned char *)&g_source_text[0];
    } else {
        dst = (unsigned char *)&g_source_text[1];
    }
    status = expand_macro_text(&text, &dst, EXPAND_LINE);
    if (status == EXPANSION_FUNCTION_FAILED) {
        restore_macro_line();
    }
    g_source_text[SOURCE_LINE_BYTES - 1] = 0;
    return status;
}

void SHC_CDECL release_macro_call(void)
{
    asmsh_macro_parameter *entry;
    asmsh_macro_value *previous;
    char *flag, *first;
    void *active;
    int n;

    if (!g_macro_call) {
        return;
    }
    flag = g_macro_call->bound;
    // R10's original stores first, which nothing reads.
    first = flag;
    (void)first;
    entry = g_macro_call->definition->parameters;
    for (n = 0; n < g_macro_call->definition->count; n++) {
        if (*flag) {
            previous = entry->value->previous;
            release_block(BLOCK_MACRO_VALUE, (void **)&entry->value);
            entry->value = previous;
        }
        entry = entry->next;
        flag++;
    }
    active = g_macro_call;
    g_macro_call = g_macro_call->parent;
    release_block(BLOCK_MACRO_CALL, &active);
}

asmsh_macro_value *SHC_CDECL
select_macro_value(short index, asmsh_macro_parameter *parameter)
{
    asmsh_macro_value *selected;

    if (g_macro_call->bound[index]) {
        selected = parameter->value;
    } else {
        selected = parameter->fallback;
    }
    return selected;
}

short SHC_CDECL append_macro_label(unsigned char **cursor)
{
    unsigned char *dst;
    unsigned char *check;
    short code;
    short n;
    char *label;
    short position;

    dst = *cursor;
    check = dst;
    code = 0;
    for (n = 0; n < LABEL_DIGITS; n++) {
        if ((char)*check++ == EXPANSION_END) {
            code = OUTPUT_FULL;
            *check = 0;
            break;
        }
    }
    if (!code) {
        if (!g_macro_call->label[0]) {
            if (g_macro_serial >= MACRO_SERIAL_LIMIT) {
                report_preprocessor_error(PP_MACRO_SERIAL_NUMBER_OVERFLOW);
                g_macro_serial = 0;
            }
            format_macro_number(&g_macro_serial, sizeof(g_macro_serial),
                                (unsigned char *)g_macro_call->label,
                                LABEL_DIGITS);
            g_macro_serial++;
        }
        // R10's original stores label, which nothing reads.
        label = g_macro_call->label;
        (void)label;
        for (position = 0; position < LABEL_DIGITS; position++) {
            *dst++ = g_macro_call->label[position];
        }
        *cursor = dst;
    }
    return code;
}

asmsh_variable *SHC_CDECL find_variable(const char *key)
{
    asmsh_variable *entry;
    const char *candidate, *sought;
    UNUSED_LOCAL(int gap[3]);
    short status, j;

    status = -1;
    entry = g_variables;
    j = 0;
    (void)j;
    while (entry && status == -1) {
        candidate = entry->name;
        sought = key;
        if (!compare_macro_names(candidate, sought)) {
            status = 0;
        } else {
            entry = entry->next;
        }
    }
    return entry;
}

short SHC_CDECL write_macro_byte(unsigned char byte, unsigned char *out)
{
    short status;

    if ((char)*out != EXPANSION_END) {
        *out = byte;
        status = 0;
    } else {
        *out = 0;
        status = OUTPUT_FULL;
    }
    return status;
}

short SHC_CDECL append_macro_text(unsigned char **cursor,
                                  const unsigned char *text)
{
    unsigned char *p = *cursor;
    short status = 0;

    while (!status) {
        if ((char)*text) {
            status = write_macro_byte(*text++, p++);
        } else {
            status = 1;
        }
    }
    *cursor = p;
    if (status == OUTPUT_FULL) {
        return OUTPUT_FULL;
    } else {
        return (short)(status - 1);
    }
}

int SHC_CDECL macro_separator(const unsigned char *text, short mode,
                              short *quoted, short *depth)
{
    if (!(char)*text || (char)*text == EXPANSION_END) {
        if (!*quoted) {
            return SEPARATOR_END;
        } else {
            *quoted = 0;
            return SEPARATOR_QUOTE_OPEN;
        }
    } else if ((char)*text == '"') {
        if (!*quoted) {
            *quoted = 1;
        } else {
            *quoted = 0;
        }
        return 0;
    } else if (!*quoted) {
        if (mode == EXPAND_TO_CLOSING_PAREN) {
            if ((char)*text == '(') {
                (*depth)++;
                return 0;
            } else if ((char)*text == ')' && *depth >= 1) {
                (*depth)--;
                return 0;
            }
        }
        if ((char)g_macro_delimiters[mode][0] == (char)*text ||
            (char)g_macro_delimiters[mode][1] == (char)*text) {
            return SEPARATOR_FOUND;
        } else {
            return 0;
        }
    } else {
        return 0;
    }
}

short SHC_CDECL expand_macro_text(unsigned char **input, unsigned char **output,
                                  short mode)
{
    unsigned char *source;
    char var_name[MACRO_NAME_BYTES];
    short pos;
    char c;
    short handler;
    short quoted;
    UNUSED_LOCAL(int unused_first);
    short padding;
    unsigned char *dst;
    UNUSED_LOCAL(int unused_one);
    int suppressed;
    asmsh_variable *lookup;
    UNUSED_LOCAL(int gap);
    asmsh_macro_parameter *parameter;
    UNUSED_LOCAL(int unused_word[2]);
    short paren_depth;
    short status, find_result;
    UNUSED_LOCAL(int idle_word);
    short scan_end;
    UNUSED_LOCAL(int free_word);
    unsigned char *value;
    UNUSED_LOCAL(int empty);

    source = *input;
    dst = *output;
    // While the expansion goes on, status is 0. What ends it leaves one more
    // than the result.
    status = 0;
    quoted = 0;
    paren_depth = 0;
    // This is above 0 for a line that opens an iteration.
    suppressed = match_iteration_directive(ITERATION_WHILE, source) +
                 match_iteration_directive(ITERATION_REPEAT, source);
    trace_macro(g_expansion_trace);
    while (!status) {
        if ((char)*source != '\\') {
            status =
                (short)macro_separator(source, mode, &quoted, &paren_depth);
            if (!status) {
                c = *source++;
                if (MACRO_CLASS(c) == ESCAPE_FUNCTION &&
                    g_capturing != CAPTURE_ITERATION && suppressed <= 0) {
                    handler = find_string_function((const char **)&source);
                    if (handler < 0) {
                        status = write_macro_byte(c, dst++);
                    } else {
                        status = g_string_function_handlers[handler](&source,
                                                                     &value);
                        if (!status) {
                            status = append_macro_text(&dst, value);
                        } else {
                            status = EXPANSION_FUNCTION_FAILED + 1;
                        }
                        release_block(BLOCK_MACRO_VALUE, (void **)&value);
                    }
                } else {
                    status = write_macro_byte(c, dst++);
                }
            } else if (status == SEPARATOR_QUOTE_OPEN) {
                status = EXPANSION_QUOTE_OPEN + 1;
                if (mode != EXPAND_LINE) {
                    report_preprocessor_error(
                        PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603);
                }
            } else if (status == SEPARATOR_END) {
                status = EXPANSION_TEXT_ENDED + 1;
            }
        } else {
            source++;
            if ((char)*source == '$') {
                source++;
                c = MACRO_CLASS((char)*source);
                if (c == ESCAPE_DIGIT || c == ESCAPE_NAME) {
                    c = ESCAPE_NAME;
                } else {
                    c = 0;
                }
            } else {
                c = MACRO_CLASS((char)*source);
                source++;
            }
            switch (c) {
            case ESCAPE_COMMENT:
                status = 1;
                if (dst == (unsigned char *)&g_source_text[0]) {
                    g_macro_comment = 1;
                }
                break;
            case ESCAPE_NAME:
                g_macro_cursor = (char *)source - 1;
                for (padding = 0; padding < MACRO_NAME_BYTES;
                     var_name[padding++] = ' ') {
                }
                // R10's original stores scan_end, which nothing reads.
                scan_end = scan_macro_name(var_name);
                (void)scan_end;
                source = (unsigned char *)g_macro_cursor;
                find_result =
                    find_macro_parameter(g_macro_call->definition->parameters,
                                         var_name, &parameter, &pos);
                if (find_result >= 0) {
                    value = (unsigned char *)select_macro_value(pos, parameter);
                    if (value) {
                        status = append_macro_text(&dst, value);
                    }
                } else {
                    status = EXPANSION_NAME_UNKNOWN + 1;
                    report_preprocessor_error(PP_ILLEGAL_MACRO_PARAMETER);
                }
                if ((char)source[-1] != '\'') {
                    g_macro_cursor--;
                    source--;
                }
                break;
            case ESCAPE_VARIABLE:
                if (g_capturing != CAPTURE_ITERATION && suppressed <= 0) {
                    g_macro_cursor = (char *)source;
                    for (padding = 0; padding < MACRO_NAME_BYTES;
                         var_name[padding++] = ' ') {
                    }
                    scan_end = scan_macro_name(var_name);
                    source = (unsigned char *)g_macro_cursor;
                    lookup = find_variable(var_name);
                    if (lookup) {
                        status = append_macro_text(
                            &dst, (const unsigned char *)lookup->value->text);
                    } else {
                        status = EXPANSION_NAME_UNKNOWN + 1;
                        report_preprocessor_error(
                            PP_UNDEFINED_PREPROCESSOR_VARIABLE);
                    }
                    if ((char)source[-1] != '\'') {
                        g_macro_cursor--;
                        source--;
                    }
                } else if ((char)*dst != EXPANSION_END) {
                    *dst++ = '\\';
                    if ((char)*dst != EXPANSION_END) {
                        *dst++ = source[-1];
                    } else {
                        status = OUTPUT_FULL;
                        *dst = 0;
                    }
                } else {
                    status = OUTPUT_FULL;
                    *dst = 0;
                }
                break;
            case ESCAPE_LABEL:
                status = append_macro_label(&dst);
                break;
            case ESCAPE_TEXT:
                status =
                    copy_unexpanded_text((const unsigned char **)&source, &dst);
                break;
            default:
                if ((char)*dst != EXPANSION_END) {
                    *dst++ = '\\';
                    source--;
                    status = (short)macro_separator(source, mode, &quoted,
                                                    &paren_depth);
                    if (!status) {
                        if ((char)*dst != EXPANSION_END) {
                            *dst++ = *source++;
                        } else {
                            status = OUTPUT_FULL;
                            *dst = 0;
                        }
                    }
                } else {
                    status = OUTPUT_FULL;
                    *dst = 0;
                }
            }
        }
    }
    if (status == OUTPUT_FULL) {
        report_preprocessor_error(PP_MACRO_EXPANSION_TOO_LONG);
    } else {
        *dst = 0;
    }
    *input = source;
    *output = dst;
    return (short)(status - 1);
}

short SHC_CDECL copy_unexpanded_text(const unsigned char **input,
                                     unsigned char **output)
{
    const unsigned char *start;
    unsigned char *dst;
    short status;

    start = *input;
    dst = *output;
    status = 0;
    while ((char)*start && (char)*start != ')') {
        if ((char)*dst != EXPANSION_END) {
            *dst++ = *start++;
        } else {
            *dst = 0;
            status = OUTPUT_FULL;
            break;
        }
    }
    *output = dst;
    *input = start + 1;
    if (status != OUTPUT_FULL) {
        if ((char)*start == ')') {
            status = 0;
        } else {
            report_preprocessor_error(PP_PAREN_NOT_FOUND);
            status = 1;
        }
    }
    return status;
}

void SHC_CDECL format_macro_number(const int *number, short size,
                                   unsigned char *out, short width)
{
    int scale, amount;
    short pos, current_digit;
    UNUSED_LOCAL(int unused);
    UNUSED_LOCAL(int gap);
    UNUSED_LOCAL(int idle_word);

    (void)size;
    amount = 0;
    scale = 1;
    amount = *number;
    for (pos = 0; pos < width; pos++) {
        scale *= 10;
    }
    if (amount >= scale) {
        for (pos = 0; pos < width; pos++) {
            *out++ = '*';
        }
    } else {
        scale /= 10;
        for (pos = 0; pos < width; pos++) {
            current_digit = 0;
            while (amount >= scale) {
                current_digit++;
                amount -= scale;
            }
            *out++ = (unsigned char)('0' + current_digit);
            scale /= 10;
        }
    }
}
