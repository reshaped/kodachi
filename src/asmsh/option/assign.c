// The ASSIGNA, ASSIGNC and DEFINE options: names given values on the
// command line.
#include "asmsh_expression.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_source.h"
#include "asmsh_tables.h"

// The longest name, and the longest value with its terminator.
#define NAME_BYTES 32
#define VALUE_BYTES 256

int SHC_CDECL parse_assigna_option(void)
{
    char identifier[NAME_BYTES + 2], literal[VALUE_BYTES + 1];
    char argument_text[VALUE_BYTES];
    char *text;
    asmsh_variable *entry;
    short width, position;
    int exit_code = 0;

    if (*g_option_cursor == '=') {
        g_option_cursor++;
        for (;;) {
            width = (short)scan_option_arg(SCAN_WORD, g_option_cursor,
                                           NAME_BYTES, identifier, 0);
            g_option_cursor += width;
            if (width < 1 || width > NAME_BYTES) {
                exit_code = MALFORMED_OPTION;
                break;
            }
            width = validate_name(identifier);
            if (width) {
                exit_code = ASSIGNA_REFUSED;
                break;
            }
            if (*g_option_cursor == '=') {
                g_option_cursor++;
                width = (short)scan_option_arg(SCAN_ITEM, g_option_cursor,
                                               VALUE_BYTES - 1, literal, 1);
                g_option_cursor += width;
                if (width < 1 || width > VALUE_BYTES - 1) {
                    exit_code = MALFORMED_OPTION;
                    break;
                }
                width = convert_option_number(literal, argument_text);
                if (width) {
                    exit_code = ASSIGNA_REFUSED;
                    break;
                }
                entry = bind_option(identifier);
                text = entry->value->text;
                for (position = 0; position < VALUE_BYTES; position++, text++) {
                    if (!(*text = argument_text[position])) {
                        break;
                    }
                }
                if (*g_option_cursor != ',') {
                    break;
                } else {
                    g_option_cursor++;
                }
            } else {
                exit_code = MALFORMED_OPTION;
            }
        }
    } else {
        exit_code = MALFORMED_OPTION;
    }
    return exit_code;
}

int SHC_CDECL parse_assignc_option(void)
{
    char argument[NAME_BYTES + 2], argument_text[VALUE_BYTES + 3];
    char *text;
    asmsh_variable *entry;
    short width, copied;
    int outer, value_size, exit_code = 0;

    if (*g_option_cursor == '=') {
        g_option_cursor++;
        for (;;) {
            width = (short)scan_option_arg(SCAN_WORD, g_option_cursor,
                                           NAME_BYTES, argument, 0);
            g_option_cursor += width;
            if (width < 1 || width > NAME_BYTES) {
                exit_code = MALFORMED_OPTION;
                break;
            }
            width = validate_name(argument);
            if (width) {
                exit_code = ASSIGNC_REFUSED;
                break;
            }
            if (*g_option_cursor == '=') {
                g_option_cursor++;
                width =
                    (short)scan_option_arg(SCAN_VALUE, g_option_cursor,
                                           VALUE_BYTES + 1, argument_text, 0);
                g_option_cursor += width;
                if (width < 1) {
                    exit_code = MALFORMED_OPTION;
                    break;
                }
                outer = strip_outer_quotes(width, argument_text);
                if (outer == -1 || outer < 1) {
                    exit_code = MALFORMED_OPTION;
                    break;
                }
                value_size = collapse_quotes(outer, argument_text);
                if (value_size == -1 || value_size > VALUE_BYTES - 1) {
                    exit_code = MALFORMED_OPTION;
                    break;
                }
                entry = bind_option(argument);
                text = entry->value->text;
                for (copied = 0; copied < VALUE_BYTES; copied++, text++) {
                    if (!(*text = argument_text[copied])) {
                        break;
                    }
                }
                if (*g_option_cursor != ',') {
                    break;
                } else {
                    g_option_cursor++;
                }
            } else {
                exit_code = MALFORMED_OPTION;
            }
        }
    } else {
        exit_code = MALFORMED_OPTION;
    }
    return exit_code;
}

short SHC_CDECL validate_name(const char *text)
{
    short i, width;
    const char *src;

    width = (short)strlen(text);
    if (width < 1 || width > NAME_BYTES) {
        return 1;
    }
    if (width == 1 && *text == '$') {
        return 2;
    }
    src = text;
    if (!((signed char)g_name_flags[BYTE_INDEX(*src)] & STARTS_NAME)) {
        return 2;
    }
    src++;
    for (i = 1; i < width; i++, src++) {
        if (!((signed char)g_name_flags[BYTE_INDEX(*src)] & FOLLOWS_NAME)) {
            return 2;
        }
    }
    return 0;
}

asmsh_variable *SHC_CDECL bind_option(const char *name)
{
    char name_buffer[MACRO_NAME_BYTES + 1];
    short length;
    asmsh_variable *current, *binding_last;
    const char *input_src;
    char *option_dst;
    asmsh_macro_value *definition;

    // A variable's name is padded with blanks.
    input_src = name;
    for (length = 0; length < MACRO_NAME_BYTES; length++) {
        name_buffer[length] = input_src[length];
        if (!name_buffer[length]) {
            break;
        }
    }
    for (; length < MACRO_NAME_BYTES; length++) {
        name_buffer[length] = ' ';
    }
    name_buffer[length] = 0;
    input_src = name_buffer;
    current = find_variable(input_src);
    if (!current) {
        current = (asmsh_variable *)acquire_block(BLOCK_VARIABLE);
        option_dst = current->name;
        for (length = 0; length < MACRO_NAME_BYTES;
             length++, option_dst++, input_src++) {
            *option_dst = *input_src;
        }
        current->fixed = 1;
        if (!g_variables) {
            g_variables = current;
        } else {
            binding_last = g_variables;
            while (binding_last->next) {
                binding_last = binding_last->next;
            }
            binding_last->next = current;
        }
        definition = (asmsh_macro_value *)acquire_block(BLOCK_MACRO_VALUE);
        current->value = definition;
    }
    return current;
}

short SHC_CDECL convert_option_number(const char *text, char *value)
{
    char token[256];
    short base, invalid;
    unsigned int number;
    const char *at;
    short length;

    at = text;
    length = option_radix(at, &base);
    at += length;
    if (!base) {
        base = RADIX_DECIMAL;
    }
    length = scan_option_digits(at, base, token);
    at += length;
    if (*at) {
        invalid = 2;
        return invalid;
    }
    if (!*token) {
        invalid = 2;
        return invalid;
    }
    invalid = check_option_range(token, base);
    if (invalid) {
        return invalid;
    }
    switch (base) {
    case RADIX_BINARY:
        read_binary(token, &number);
        break;
    case RADIX_OCTAL:
        read_octal(token, &number);
        break;
    case RADIX_DECIMAL:
        read_decimal(token, &number);
        break;
    case RADIX_HEX:
        read_hex(token, &number);
        break;
#if !defined(_MSC_VER)
    // base is always one of the four. The native compiler can't see that.
    default:
        invalid = 2;
        return invalid;
#endif
    }
    write_decimal(number, value);
    return invalid;
}

short SHC_CDECL option_radix(const char *text, short *base)
{
    short length;
    const char *p = text;

    switch (*p) {
    case 'B':
        if (*++p == '\'') {
            length = 2;
            *base = RADIX_BINARY;
        } else {
            length = 0;
            *base = 0;
        }
        break;
    case 'Q':
        if (*++p == '\'') {
            length = 2;
            *base = RADIX_OCTAL;
        } else {
            length = 0;
            *base = 0;
        }
        break;
    case 'D':
        if (*++p == '\'') {
            length = 2;
            *base = RADIX_DECIMAL;
        } else {
            length = 0;
            *base = 0;
        }
        break;
    case 'H':
        if (*++p == '\'') {
            length = 2;
            *base = RADIX_HEX;
        } else {
            length = 0;
            *base = 0;
        }
        break;
    default:
        *base = 0;
        length = 0;
        break;
    }
    return length;
}

short SHC_CDECL scan_option_digits(const char *text, short base, char *digits)
{
    signed char mask;
    short count, i;
    char zero;

    switch (base) {
    case RADIX_BINARY:
        mask = DIGIT_BINARY;
        break;
    case RADIX_OCTAL:
        mask = DIGIT_OCTAL;
        break;
    case RADIX_DECIMAL:
        mask = DIGIT_DECIMAL;
        break;
    case RADIX_HEX:
        mask = DIGIT_HEX;
        break;
#if !defined(_MSC_VER)
    // Every caller passes one of the four. The native compiler can't see
    // that.
    default:
        mask = 0;
        break;
#endif
    }
    // Leading zeros are dropped, but a number of zeros alone keeps one.
    zero = 0;
    i = 0;
    count = 0;
    for (;;) {
#if !defined(_MSC_VER)
        // The originals index g_digit_flags with a signed char, so a byte
        // from 0x80 up takes its flags from before the table. The native
        // build ends the digits there.
        if (text[i] < 0) {
            break;
        }
#endif
        if (!(g_digit_flags[(int)text[i]] & mask)) {
            break;
        } else {
            if (text[i] == '0' && !count) {
                zero = 1;
            } else {
                digits[count++] = text[i];
            }
            i++;
        }
    }
    if (zero == 1 && !count) {
        digits[count++] = '0';
    }
    digits[count] = 0;
    return i;
}

short SHC_CDECL check_option_range(const char *digits, short base)
{
    short order;
    short status = 0;
    short length = (short)strlen(digits);

    switch (base) {
    case RADIX_BINARY:
        if (length > 32) {
            status = 1;
        }
        break;
    case RADIX_OCTAL:
        if (length > 11) {
            status = 1;
        } else if (length == 11) {
            order = (short)strcmp(digits, g_octal_limit);
            if (order > 0) {
                status = 1;
            }
        }
        break;
    case RADIX_DECIMAL:
        if (length > 10) {
            status = 1;
        } else if (length == 10) {
            order = (short)strcmp(digits, g_option_decimal_limit);
            if (order > 0) {
                status = 1;
            }
        }
        break;
    case RADIX_HEX:
        if (length > 8) {
            status = 1;
        }
        break;
    }
    return status;
}

int SHC_CDECL parse_define_option(void)
{
    char symbol[NAME_BYTES + 2], argument_text[VALUE_BYTES + 3];
    short width;
    int outer, value_size, exit_code = 0;

    if (*g_option_cursor == '=') {
        g_option_cursor++;
        for (;;) {
            width = (short)scan_option_arg(SCAN_WORD, g_option_cursor,
                                           NAME_BYTES, symbol, 0);
            g_option_cursor += width;
            if (width < 1 || width > NAME_BYTES) {
                exit_code = MALFORMED_OPTION;
                break;
            }
            width = validate_name(symbol);
            if (width) {
                exit_code = MALFORMED_OPTION;
                break;
            }
            if (*g_option_cursor == '=') {
                g_option_cursor++;
                width =
                    (short)scan_option_arg(SCAN_VALUE, g_option_cursor,
                                           VALUE_BYTES + 1, argument_text, 0);
                g_option_cursor += width;
                if (width < 1) {
                    exit_code = MALFORMED_OPTION;
                    break;
                }
                outer = strip_outer_quotes(width, argument_text);
                if (outer == -1 || outer < 1) {
                    exit_code = MALFORMED_OPTION;
                    break;
                }
                value_size = collapse_quotes(outer, argument_text);
                if (value_size == -1 || value_size > VALUE_BYTES - 1) {
                    exit_code = MALFORMED_OPTION;
                    break;
                }
                insert_define(DEFINE_FROM_OPTION, symbol, argument_text);
                if (*g_option_cursor != ',') {
                    break;
                } else {
                    g_option_cursor++;
                }
            } else {
                exit_code = MALFORMED_OPTION;
            }
        }
    } else {
        exit_code = MALFORMED_OPTION;
    }
    return exit_code;
}
