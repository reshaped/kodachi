// A directive's fields: the reader of each operand, and the readers that
// take one as a number, a string or a floating constant.
#include "asmsh_diagnostic.h"
#include "asmsh_dsp.h"
#include "asmsh_field.h"
#include "asmsh_number.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_symbol.h"

// A blank: a control byte other than NUL, a space or DEL.
#define IS_BLANK(c) (((c) >= 1 && (c) <= ' ') || (c) == 127)

int SHC_CDECL assignment_length(const char *text, int length)
{
    // The originals test length once for each byte. A loop would test it
    // again before the '='.
scan:
    if (length) {
        if (IS_BLANK(*text)) {
            text++;
            length--;
            goto scan;
        } else if (*text == '=') {
        value:
            text++;
            if (!--length) {
                goto missing;
            }
            if (IS_BLANK(*text)) {
                goto value;
            }
            return length;
        } else {
            goto missing;
        }
    }
missing:
    return 0;
}

void SHC_CDECL read_operand_field(int join)
{
    char *start;
    int size;
    char end;
    char *last;
    int status;

    // Both originals jump back to each read. Written as loops, R10's code is
    // 25 bytes longer and R26's 4.
next_field:
    status = read_statement_token(READ_OPERAND, &start, &size, &end);
    g_field_status = (char)status;
    g_field_text = start;
    g_field_length = (short)size;
    g_field_separator = end;
    if (!g_field_status) {
        if (IS_BLANK(g_field_separator)) {
            if (!join) {
                return;
            } else if (!g_field_length) {
                goto next_field;
            }
        next_word:
            g_field_length++;
            status = read_statement_token(READ_OPERAND, &start, &size, &end);
            if (!status) {
                g_field_length = (short)(g_field_length + size);
                if (IS_BLANK(end)) {
                    goto next_word;
                }
                g_field_separator = end;
                if (g_field_length) {
                    last = g_field_text + g_field_length - 1;
                    while (g_field_length) {
                        if (IS_BLANK(*last)) {
                            last--;
                            g_field_length--;
                        } else {
                            return;
                        }
                    }
                }
            } else {
                g_field_status = READ_END;
            }
        } else if ((!g_field_separator || g_field_separator == ';') &&
                   !g_field_length) {
            status = read_statement_token(READ_SKIP, &start, &size, &end);
            goto next_field;
        }
    }
}

int SHC_CDECL check_field_end(void)
{
    int status;
    int len;
    int extra;
    char *start;
    char end;

    if (!FIELD_SEPARATOR || FIELD_SEPARATOR == ';') {
        extra = 0;
        goto done;
    }
    if (IS_BLANK(FIELD_SEPARATOR)) {
        status = read_statement_token(READ_REST, &start, &len, &end);
        // R10's original jumps over a jump to the report. VC4.0 at /Od
        // builds that pair only from a goto.
        if (status == READ_EXTRA) {
            goto refuse;
        }
        extra = 0;
        goto done;
    }
refuse:
    report_error(ASMSH_TOO_MANY_OPERANDS_OR_ILLEGAL_COMMENT, g_field_text);
    extra = 1;
done:
    return extra;
}

void SHC_CDECL set_exclusive_option(char *option, char value)
{
    char previous;

    previous = *option;
    if (!previous) {
        *option = value;
    } else if (previous != value) {
        report_error(ASMSH_EXCLUSIVE_DIRECTIVES, NULL);
    }
}

void SHC_CDECL read_operand_value(const asmsh_expression *operand,
                                  asmsh_value *value, short *id,
                                  asmsh_section **section)
{
    narrow_signed(&operand->value, value, 4);
    *id = 0;
    *section = NULL;
    if (operand->place & PLACE_SECTION) {
        if (g_address_symbol) {
            const asmsh_symbol *symbol;

            symbol = g_address_symbol;
            *id = (short)symbol->section_id;
            *section = symbol->section;
        } else {
            *id = (short)g_section_id;
            *section = g_section;
        }
    }
}

int SHC_CDECL normalize_word(asmsh_value *value)
{
    unsigned int extension, low;

    extension = value->high;
#if SHC_VC4
    // The originals move value to its low word, read that, and move value
    // back. VC4.0 reads value->low in place.
    value = (asmsh_value *)((unsigned char *)value + sizeof(value->high));
    low = *(unsigned int *)value;
    value = (asmsh_value *)((unsigned char *)value - sizeof(value->high));
#else
    low = value->low;
#endif
    if (low & 0x80000000U) {
        if (extension == 0 || extension == 0xffffffffU) {
            value->high = 0;
            return 0;
        }
        return 1;
    } else if (extension == 0) {
        return 0;
    }
    return 1;
}

void SHC_CDECL define_directive_label(void)
{
    asmsh_symbol *label;
    short found;

    if (g_has_label) {
        found = lookup_symbol(LOOKUP_DEFINE, &g_label, &label);
        if (found & FOUND_REGISTER) {
            report_at(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, g_label.line,
                      0);
        } else if (found & FOUND_REDEFINED) {
            report_at(ASMSH_MULTIPLE_SYMBOLS, g_label.line, 0);
        } else {
            if (g_label_local != 1) {
                begin_local_block();
            }
            check_repeat_bound(label, STATEMENT_DIRECTIVE,
                               g_operation->directive.code);
        }
    }
}

void SHC_CDECL read_suffix(int *code, char *letter)
{
    const asmsh_suffix *suffix;

    suffix = g_suffix;
    *code = (signed char)suffix->code;
    if (suffix->letter != ' ') {
        *letter = suffix->letter;
    }
}

int SHC_CDECL read_integer_field(asmsh_expression **out, int width)
{
    int empty;
    short field;

    field = parse_integer_field(out, width);
    if (field != FIELD_MISSING) {
        empty = 0;
        if (field & FIELD_FLOAT) {
            *out = NULL;
            report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
        } else if (field == FIELD_FAILED) {
            *out = NULL;
        }
    } else {
        empty = 1;
    }
    return empty;
}

int SHC_CDECL read_string_field(int *length)
{
    int status;
    const char *text;

    read_operand_field(1);
    if (!g_field_status) {
        text = g_field_text;
        if (g_field_length == 2 && text[0] == '"' && text[1] == '"') {
            *length = 0;
            g_packet.length = 0;
            status = STRING_EMPTY;
            return status;
        }
        if (g_field_length) {
            status = parse_string_field(length);
        } else {
            status = STRING_REFUSED;
            report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
        }
    } else {
        status = STRING_REFUSED;
        g_field_text = NULL;
        g_field_separator = 0;
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    return status;
}

int SHC_CDECL read_scaled_field(asmsh_field_result *value, int scale,
                                int allow_zero)
{
    asmsh_expression *operand;
    short field;
    int status;

    field = parse_value_field(&operand, value->words, 1);
    if (field == FIELD_ABSOLUTE) {
        status = check_scaled_value(&value->integer, scale, g_field_text,
                                    allow_zero);
        value->integer.high = 0;
    } else if (field != FIELD_MISSING) {
        status = SCALED_REFUSED;
        if (field & FIELD_FLOAT) {
            report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
        } else if (field &
                   (FIELD_IMPORTED | FIELD_UNDEFINED | FIELD_RELOCATABLE)) {
            report_error(ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502, g_field_text);
        }
    } else {
        status = SCALED_MISSING;
    }
    return status;
}

short SHC_CDECL parse_value_field(asmsh_expression **out, int *words,
                                  int integer)
{
    asmsh_expression *expression;
    char after[2];
    int saved;
    char *tail;
    short code, kind;

    read_operand_field(1);
    if (!g_field_status) {
        if (g_field_length) {
            if (!integer) {
                // normalize_float_precision may write the two bytes past
                // the field.
                tail = g_field_text + g_field_length;
                after[0] = tail[0];
                after[1] = tail[1];
                saved = g_field_length;
                normalize_float_precision();
                code = parse_expression(PARSE_FLOAT, g_field_text,
                                        g_field_length, &expression, 4);
                tail[0] = after[0];
                tail[1] = after[1];
                g_field_length = (short)saved;
            } else {
                code = parse_expression(PARSE_EXPRESSION, g_field_text,
                                        g_field_length, &expression, 4);
            }
            *out = expression;
            kind = extract_operand_value(code, expression, words, g_field_text);
        } else {
            kind = FIELD_MISSING;
            report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
        }
    } else {
        kind = FIELD_MISSING;
        g_field_text = NULL;
        g_field_separator = 0;
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    return kind;
}

short SHC_CDECL parse_integer_field(asmsh_expression **out, int width)
{
    asmsh_expression *operand;
    int size, read_width;
    int words[3];
    short field, code;

    read_operand_field(1);
    if (!g_field_status) {
        if (g_field_length) {
            size = g_field_length;
            read_width = width;
            if (g_operation->directive.code == DIRECTIVE_XDATA) {
                code = parse_expression(PARSE_FIXED, g_field_text, size,
                                        &operand, read_width);
                if (operand->flags == VALUE_UNDEFINED) {
                    field = FIELD_FAILED;
                    report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_atom_text);
                    return field;
                }
            } else {
                code = parse_expression(PARSE_FIELD, g_field_text, size,
                                        &operand, read_width);
            }
            *out = operand;
            field = extract_operand_value(code, operand, words, g_field_text);
        } else {
            field = FIELD_MISSING;
            report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
        }
    } else {
        field = FIELD_MISSING;
        g_field_text = NULL;
        g_field_separator = 0;
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    return field;
}

short SHC_CDECL extract_operand_value(short status,
                                      const asmsh_expression *expression,
                                      int *out, const char *detail)
{
    short field;
    char flags;
    const int *source;
    const asmsh_term *item;

    if (!(status & STATUS_FAULTS)) {
        if (expression->kind == EXPR_VALUE) {
            flags = expression->flags;
            *out++ = expression->value.high;
            *out = expression->value.low;
            if (!(flags & VALUE_UNRESOLVED)) {
                field = FIELD_ABSOLUTE;
            } else if (!(flags & (VALUE_UNDEFINED | VALUE_EXTERNAL))) {
                field = FIELD_RELOCATABLE;
            } else if (flags & VALUE_UNDEFINED) {
                field = FIELD_UNDEFINED;
            } else {
                field = FIELD_IMPORTED;
            }
        } else if ((expression->kind & 0xff) == (EXPR_FLOAT & 0xff)) {
            // R10's original compares the kind's byte in memory. VC4.0 at
            // /Od does so for the masked byte, and loads and widens the
            // kind for a plain comparison.
            item = expression->first;
            if ((signed char)item->kind == ATOM_SINGLE) {
                field = FIELD_SINGLE;
                out[0] = expression->value.low;
            } else if ((signed char)item->kind == ATOM_DOUBLE) {
                field = FIELD_DOUBLE;
                *out++ = expression->value.high;
                *out = expression->value.low;
            } else {
                // A constant of three words is held elsewhere, and the
                // low word is its address.
                field = FIELD_EXTENDED;
                source = (const int *)(size_t)expression->value.low;
                *out++ = *source++;
                *out++ = *source++;
                *out = *source;
            }
        } else {
            field = FIELD_FAILED;
            report_error(ASMSH_ILLEGAL_OPERAND_506, detail);
        }
    } else {
        field = FIELD_FAILED;
    }
    return field;
}

int SHC_CDECL parse_string_field(int *length)
{
    int size, bytes;
    short status;
    int present, done;
    asmsh_expression *expression;
    int closed;
    char *begin;
    int invalid;
    unsigned char c;
    char *cursor;
    unsigned char *p;

    cursor = g_field_text;
    p = g_packet.data;
    size = 0;
    invalid = 0;
    switch (*cursor) {
    case '"':
    quoted:
        cursor++;
        closed = 0;
        while (!closed) {
            switch (*cursor) {
            case '"':
                cursor++;
                if (IS_BLANK(*cursor)) {
                    closed = 1;
                    while (IS_BLANK(*cursor)) {
                        cursor++;
                    }
                    switch (*cursor) {
                    case '<':
                        goto expression;
                    case 0:
                    case ',':
                    case ';':
                        break;
                    default:
                        g_field_separator = 0;
                        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, cursor);
                        break;
                    }
                } else {
                    switch (*cursor) {
                    case '"':
                        *p++ = (unsigned char)*cursor++;
                        size++;
                        break;
                    case 0:
                    case ',':
                    case ';':
                        closed = 1;
                        break;
                    case '<':
                        goto expression;
                    default:
                        closed = 1;
                        g_field_separator = 0;
                        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, cursor);
                        break;
                    }
                }
                break;
            case 0:
                closed = 1;
                g_field_separator = 0;
                report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, cursor);
                break;
            default:
                *p++ = (unsigned char)*cursor++;
                size++;
                break;
            }
        }
        if (!size) {
            invalid = 1;
        }
        break;
    case '<':
    expression:
        cursor++;
        present = 0;
        begin = cursor;
        done = 0;
        while (!done) {
            switch (*cursor) {
            case 0:
            case ',':
            case ';':
                done = 1;
                *p++ = 0;
                size++;
                g_field_separator = 0;
                report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, cursor);
                break;
            case '>':
                c = 0;
                if (present) {
                    bytes = (int)(cursor - begin);
                    status = parse_expression(PARSE_EXPRESSION, begin, bytes,
                                              &expression, 4);
                    if (!status) {
                        if (expression->kind == EXPR_VALUE) {
                            if (!(expression->flags & VALUE_NOT_PLAIN)) {
                                if (!expression->value.high &&
                                    !(expression->value.low & 0xffffff00U)) {
                                    c = (unsigned char)expression->value.low;
                                } else {
                                    report_error(
                                        ASMSH_ILLEGAL_VALUE_IN_OPERAND_508,
                                        cursor);
                                }
                            } else {
                                report_error(
                                    ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502,
                                    cursor);
                            }
                        } else {
                            report_error(ASMSH_ILLEGAL_OPERAND_506, cursor);
                        }
                    }
                } else {
                    report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, cursor);
                }
                *p++ = c;
                cursor++;
                size++;
                while (IS_BLANK(*cursor)) {
                    cursor++;
                }
                switch (*cursor) {
                case '"':
                    goto quoted;
                case '<':
                    goto expression;
                case 0:
                case ',':
                case ';':
                    done = 1;
                    break;
                default:
                    done = 1;
                    g_field_separator = 0;
                    report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, cursor);
                    break;
                }
                // The originals fall into the next case, whose step the
                // loop never reads.
                // fall through
            default:
                if (IS_BLANK(*cursor)) {
                    cursor++;
                } else {
                    present++;
                    cursor++;
                }
                break;
            }
        }
        break;
    default:
        invalid = 1;
        g_field_separator = 0;
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, cursor);
        break;
    }
    g_packet.length = (unsigned char)size;
    *length = size;
    return invalid;
}

int SHC_CDECL check_scaled_value(const asmsh_value *value, unsigned int scale,
                                 const char *detail, int allow_zero)
{
    asmsh_value product, factor, count;
    int status, failure;

    count.high = value->high;
    count.low = value->low;
    if (count.high || count.low) {
        status = normalize_word(&count);
    } else if (allow_zero == 1) {
        return 0;
    } else {
        status = 1;
    }
    if (!status) {
        factor.high = 0;
        factor.low = scale;
        failure = value_multiply(&count, &factor, &product);
        if (!failure) {
            status = normalize_word(&product);
        } else {
            status = 1;
        }
    }
    if (status) {
        report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_508, detail);
    }
    return status;
}

int SHC_CDECL read_float_field(int *words)
{
    asmsh_expression *operand;
    int empty;
    short field;

    g_hex_float = 1;
    field = parse_value_field(&operand, words, 0);
    g_hex_float = 0;
    if (field != FIELD_MISSING) {
        empty = 0;
        if (!(field & FIELD_FLOAT)) {
            *words++ = 0;
            *words++ = 0;
            *words = 0;
            if (field != FIELD_FAILED) {
                report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
            }
        }
    } else {
        empty = 1;
    }
    return empty;
}

// The letter a floating constant must have, which R10's original reaches
// through the parser's block, and whether the one at p is another.
#if SHC_VC4 && SHC_RELEASE == 5010
#define FLOAT_LETTER REQUIRED_SUFFIX
#else
#define FLOAT_LETTER g_required_suffix
#endif
#if SHC_VC4 && SHC_RELEASE != 5010
// R26's original loads the letter at p into AL and compares AL with the
// other in memory. VC4.0 at /O2 compares the memory with AL, unless AL
// holds a local.
#define WRONG_LETTER()                                                         \
    (FLOAT_LETTER != (letter = *p) && letter != (FLOAT_LETTER ^ 0x20))
#else
#define WRONG_LETTER() (FLOAT_LETTER != *p && *p != (FLOAT_LETTER ^ 0x20))
#endif

void SHC_CDECL normalize_float_precision(void)
{
    char *start;
    int length, blanked;
    char *p;
    int pos, suffixed;
#if SHC_VC4 && SHC_RELEASE != 5010
    char letter;
#endif

    start = g_field_text;
    length = g_field_length;
    blanked = 0;
    p = start;
    for (pos = 0; pos < length; pos++) {
        if (IS_BLANK(*p)) {
            blanked = 1;
            break;
        }
        p++;
    }
    if (!blanked) {
        if ((*start == 'F' || *start == 'f') && start[1] == '\'') {
            p = start + 2;
            for (pos = 2; pos < length; pos++) {
                if (IS_LETTER(*p)) {
                    if (WRONG_LETTER()) {
                        report_error(ASMSH_ILLEGAL_PRECISION, NULL);
                        *p = FLOAT_LETTER;
                    }
                    break;
                }
                p++;
            }
        } else if ((*start == 'H' || *start == 'h') && start[1] == '\'') {
            p = start + 2;
            suffixed = 0;
            for (pos = 2; pos < length; pos++) {
                if (*p == '.') {
                    // Both originals make this test, which can't fail.
                    // Without it, R10's code is 17 bytes shorter and
                    // R26's 8.
                    if (pos < length) {
                        p++;
                        if (IS_LETTER(*p)) {
                            if (WRONG_LETTER()) {
                                report_error(ASMSH_ILLEGAL_PRECISION, NULL);
                            }
                            *p = FLOAT_LETTER;
                        }
                        suffixed = 1;
                        break;
                    }
                    break;
                }
                p++;
            }
            if (!suffixed) {
                *p++ = '.';
                *p = FLOAT_LETTER;
                g_field_length = (short)(g_field_length + 2);
            }
        }
    }
}
