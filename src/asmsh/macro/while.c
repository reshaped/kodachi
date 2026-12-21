// The iterations' lines: the variables of a line expanded, an .AWHILE's
// condition tested, and the lines of a body read back.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"

short SHC_CDECL expand_variables(char *input, char *output, short mode)
{
    char *fill;
    char *source;
    char var_name[MACRO_NAME_BYTES];
    unsigned char *value;
    char *dst;
    short quoted, status, handler;
    char c;
    UNUSED_LOCAL(int idle);
    short index, after;
    asmsh_variable *lookup;
    UNUSED_LOCAL(int empty);

    fill = output;
    for (status = 0; status < SOURCE_LINE_BYTES - 1; status++) {
        *fill++ = 0;
    }
    *fill++ = EXPANSION_END;
    *fill = 0;
    source = input;
    dst = output;
    // status is as expand_macro_text's, one more than the result.
    status = 0;
    quoted = 0;
    while (!status) {
        if (*source != '\\') {
            status = (short)macro_separator((unsigned char *)source, mode,
                                            &quoted, &quoted);
            if (!status) {
                c = *source++;
                if (MACRO_CLASS(c) == ESCAPE_FUNCTION && g_macro_depth) {
                    handler = find_string_function((const char **)&source);
                    if (handler < 0) {
                        status = write_macro_byte(c, (unsigned char *)dst++);
                    } else {
                        status = g_string_function_handlers[handler](
                            (unsigned char **)&source, &value);
                        if (!status) {
                            status = append_macro_text((unsigned char **)&dst,
                                                       value);
                        } else {
                            status = EXPANSION_FUNCTION_FAILED + 1;
                        }
                        release_block(BLOCK_MACRO_VALUE, (void **)&value);
                    }
                } else {
                    status = write_macro_byte(c, (unsigned char *)dst++);
                }
            }
        } else {
            source++;
            if (*source == '&') {
                source++;
                g_macro_cursor = source;
                for (index = 0; index < MACRO_NAME_BYTES;
                     var_name[index++] = ' ') {
                }
                // R10's original stores after, which nothing reads.
                after = scan_macro_name(var_name);
                (void)after;
                source = g_macro_cursor;
                lookup = find_variable(var_name);
                if (lookup) {
                    status = append_macro_text(
                        (unsigned char **)&dst,
                        (const unsigned char *)lookup->value->text);
                } else {
                    status = -1;
                    report_preprocessor_error(
                        PP_UNDEFINED_PREPROCESSOR_VARIABLE);
                }
                // A ' after the name joins it to the text that follows.
                if (source[-1] != '\'') {
                    g_macro_cursor--;
                    source--;
                }
            } else if (*dst != EXPANSION_END) {
                *dst++ = '\\';
                status = (short)macro_separator((unsigned char *)source, mode,
                                                &quoted, &quoted);
                if (!status) {
                    if (*dst != EXPANSION_END) {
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
    if (status == OUTPUT_FULL) {
        report_preprocessor_error(PP_EXPANSION_TOO_LONG_645);
    } else {
        *dst = 0;
    }
    return (short)(status - 1);
}

int SHC_CDECL evaluate_while(asmsh_while_condition *condition, short retest)
{
    char source[CONDITION_TEXT_BYTES];
    const char *scan;
    short l_chars, r_chars, operator_code;
    asmsh_condition_value *lhs_word, *rhs_word;
    int value, left_type, right_type;
    short expansion_result;

    expansion_result =
        expand_variables(condition->expression->text, source, EXPAND_LINE);
    if (expansion_result <= 0) {
        scan = source;
        lhs_word = acquire_block(BLOCK_CONDITION_VALUE);
        rhs_word = acquire_block(BLOCK_CONDITION_VALUE);
        if (!scan_quoted_word(&scan, lhs_word->text)) {
            if ((operator_code = (short)scan_while_relation(&scan)) >= 0) {
                if (scan_quoted_word(&scan, rhs_word->text) <= 0) {
                    l_chars = 0;
                    r_chars = 0;
                    while (lhs_word->text[l_chars++]) {
                    }
                    while (rhs_word->text[r_chars++]) {
                    }
                    left_type = quoted_length(lhs_word->text, l_chars);
                    right_type = quoted_length(rhs_word->text, r_chars);
                    lhs_word->length = l_chars;
                    rhs_word->length = r_chars;
                    if (left_type > STRING_NUMBER_BYTES &&
                        right_type > STRING_NUMBER_BYTES) {
                        value = compare_condition_text(lhs_word, operator_code,
                                                       rhs_word);
                    } else if (left_type <= STRING_NUMBER_BYTES &&
                               right_type <= STRING_NUMBER_BYTES) {
                        value = compare_condition_numbers(
                            lhs_word, operator_code, rhs_word);
                    } else {
                        value = operator_code == RELATION_NE ? CONDITION_HOLDS
                                                             : CONDITION_FAILS;
                    }
                    if (value < 0) {
                        if (!retest) {
                            finish_line_marks();
                        } else {
                            queue_line_marks();
                        }
                    } else if (!retest) {
                        while (*scan && *scan != ';') {
                            if (IS_TEXT_BYTE(*scan)) {
                                report_preprocessor_error(
                                    PP_UNNECESSARY_CHARACTER);
                                finish_line_marks();
                                break;
                            }
                            scan++;
                        }
                    }
                } else {
                    report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_640);
                    value = CONDITION_REFUSED;
                }
            } else {
                value = CONDITION_REFUSED;
            }
        } else {
            report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_640);
            value = CONDITION_REFUSED;
        }
        condition->count++;
        if (!value && condition->limit < condition->count) {
            value = CONDITION_OVER_LIMIT;
        }
        release_block(BLOCK_CONDITION_VALUE, (void **)&lhs_word);
        release_block(BLOCK_CONDITION_VALUE, (void **)&rhs_word);
    } else {
        value = CONDITION_REFUSED;
    }
    return value;
}

short SHC_CDECL count_iteration(asmsh_iteration *iteration)
{
    short done;

    iteration->remaining--;
    if (iteration->remaining > 0) {
        done = 0;
    } else {
        done = 1;
    }
    return done;
}

int SHC_CDECL read_iteration_line(void)
{
    char *out, *cursor, *dst, byte;
    short index, count, status;

    g_iteration_line = g_iteration->cursor;
    count = 0;
    cursor = out = g_macro_line;
    dst = g_source_text;
    for (index = 0; index < SOURCE_LINE_BYTES - 1; index++) {
        *cursor++ = 0;
        *dst++ = 0;
    }
    g_macro_line[SOURCE_LINE_BYTES - 1] = EXPANSION_END;
    status = 0;
    while (!status) {
        status = next_iteration_byte(&byte);
        count++;
        if (!status) {
            *out++ = byte;
        } else if (status == BODY_COUNT) {
            expand_byte_run(byte, &out);
            status = 0;
        } else if (status == BODY_ENDED && count == 1) {
            // The closing directive, the body's last line, didn't end the
            // iteration, as in a branch that is skipped.
            if (g_branch == BRANCH_SKIPPED) {
                g_statement_skipped = 0;
                report_preprocessor_error(PP_ILLEGAL_AENDW_OR_AENDR_POSITION);
                queue_line_marks();
                g_iteration_ending = 1;
                g_listing_pending = 0;
                while (g_branch == BRANCH_SKIPPED) {
                    step_conditional(STEP_END);
                }
                // The line becomes " .AENDW" or " .AENDR".
                g_source_text[0] = ' ';
                g_source_text[1] = '.';
                g_source_text[2] = 'A';
                g_source_text[3] = 'E';
                g_source_text[4] = 'N';
                g_source_text[5] = 'D';
                if (g_iteration->kind == ITERATION_WHILE) {
                    g_source_text[6] = 'W';
                } else {
                    g_source_text[6] = 'R';
                }
                g_source_text[7] = 0;
                return 0;
            } else {
                report_code(ASMSH_INTERNAL_ERROR_940, NULL);
            }
        }
    }
    if (match_iteration_directive(ITERATION_WHILE,
                                  (unsigned char *)g_macro_line) <= 0 &&
        match_iteration_directive(ITERATION_REPEAT,
                                  (unsigned char *)g_macro_line) <= 0 &&
        g_capturing != CAPTURE_ITERATION && g_iteration_in_macro == 1) {
        cursor = g_macro_line;
        dst = g_source_text;
        expand_variables(cursor, dst, EXPAND_LINE);
    } else {
        for (index = 0; index < SOURCE_LINE_BYTES; index++) {
            g_source_text[index] = g_macro_line[index];
            if (!g_source_text[index]) {
                break;
            }
        }
        g_source_text[SOURCE_LINE_BYTES - 1] = 0;
    }
    return 0;
}

short SHC_CDECL next_iteration_byte(char *byte)
{
    char c;
    short status;
    asmsh_macro_block *next;

    status = BODY_LINKED;
    while (status == BODY_LINKED) {
        c = *g_iteration->cursor++;
        if (c == BODY_LINK) {
            next = g_iteration->last->next;
            if (next) {
                g_iteration->last = next;
                g_iteration->cursor = next->data;
            } else {
                status = BODY_ENDED;
            }
        } else {
            CLASSIFY_BODY_BYTE(c, status);
        }
    }
    *byte = c;
    return status;
}

int SHC_CDECL scan_quoted_word(const char **src, char *dest)
{
    int found, result, quoted;
    char character;
    const char *p = *src;

    found = 0;
    while (!found) {
        character = *p++;
        if (!character) {
            return WORD_MISSING;
        }
        if (character != ' ' && character != '\t') {
            found = 1;
        }
    }
    p--;
    quoted = 0;
    // 1 once a blank or the end has ended the word, and 2 once the end has
    // come inside quotes.
    found = 0;
    result = 0;
    while (!found) {
        character = *p++;
        if (!quoted) {
            if (character == ' ' || character == '\t' || !character) {
                found = 1;
            } else {
                if (character == '"') {
                    quoted = 1;
                }
                *dest++ = character;
            }
        } else {
            *dest++ = character;
            if (!character) {
                found = 2;
            } else if (character == '"') {
                if (*p != '"') {
                    quoted = 0;
                } else {
                    character = *p++;
                    *dest++ = character;
                }
            }
        }
    }
    if (found != 1) {
        result = WORD_QUOTE_OPEN;
    } else if (!character) {
        result = WORD_LAST;
    }
    *src = p;
    return result;
}

int SHC_CDECL scan_while_relation(const char **cursor)
{
    const char *p;
    char separator, c1, c2;
    int found, index;
    UNUSED_LOCAL(int unused_pair[2]);

    p = *cursor;
    found = 0;
    while (!found) {
        c1 = *p++;
        if (!c1) {
            return RELATION_MISSING;
        }
        if (c1 != ' ' && c1 != '\t') {
            found = 1;
        }
    }
    c2 = *p++;
    if (c1 >= 'a' && c1 <= 'z') {
        c1 -= 'a' - 'A';
    }
    if (c2 >= 'a' && c2 <= 'z') {
        c2 -= 'a' - 'A';
    }
    separator = *p++;
    if (c2 >= 'A' && c2 <= 'Z' && IS_TEXT_BYTE(separator)) {
        report_preprocessor_error(PP_INVALID_RELATIONAL_OPERATOR);
        return RELATION_UNKNOWN;
    }
    index = 0;
    found = 0;
    while (index < RELATIONS && !found) {
        if (g_relations[index][0] == c1 && g_relations[index][1] == c2) {
            found = 1;
        } else {
            index++;
        }
    }
    if (!found) {
        report_preprocessor_error(PP_INVALID_RELATIONAL_OPERATOR);
        index = RELATION_UNKNOWN;
    } else if (!separator) {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_640);
        index = RELATION_UNKNOWN;
    }
    *cursor = p;
    return index;
}
