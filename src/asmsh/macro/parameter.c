// A macro's parameters: the lookup of one by name, and the default that
// .MACRO gives one.
#include "asmsh_diagnostic.h"
#include "asmsh_macro.h"

short SHC_CDECL find_macro_parameter(asmsh_macro_parameter *chain,
                                     const char *name,
                                     asmsh_macro_parameter **out, short *index)
{
    short pos;
    const char *declared;
    short result, status, offset;
    const char *key;
    asmsh_macro_parameter *current;

    status = -1;
    *out = NULL;
    *index = -1;
    current = chain;
    pos = 0;
    while (current && status < 0) {
        key = name;
        declared = current->name;
        result = 0;
        offset = 0;
        // name ends at a terminator or a blank, and a parameter's name at
        // its first blank.
        while (!result && offset < MACRO_NAME_BYTES) {
            if (!*key && *declared == ' ') {
                result = 1;
            } else if (*key != *declared) {
                result = -1;
            } else if (*key != ' ') {
                key++;
                declared++;
                offset++;
            } else {
                result = 1;
            }
        }
        if (result == -1) {
            pos++;
            current = current->next;
        } else {
            *out = current;
            *index = pos;
            status = 0;
        }
    }
    return status;
}

short SHC_CDECL read_macro_default(asmsh_macro_parameter *parameter)
{
    asmsh_macro_value *value;
    short status;
    UNUSED_LOCAL(int unread);

    SKIP_OPERAND_BLANKS();
    if (operand_stream(STREAM_PEEK) == '"') {
        value = (asmsh_macro_value *)read_quoted_value();
    } else if (operand_stream(STREAM_PEEK) == '<') {
        value = (asmsh_macro_value *)read_bracket_argument(0);
    } else {
        value = (asmsh_macro_value *)read_plain_argument();
    }
    if (value) {
        parameter->fallback = value;
        SKIP_OPERAND_BLANKS();
        status = g_quote_following[CLASS_COLUMN(operand_stream(STREAM_PEEK))];
        operand_stream(STREAM_NEXT);
        if (status < 0) {
            report_preprocessor_error(PP_INVALID_DELIMITER);
        }
        // g_quote_following's entries are the ARGUMENT_ numbers plus 1.
        return status - 1;
    }
    return ARGUMENT_NONE;
}
