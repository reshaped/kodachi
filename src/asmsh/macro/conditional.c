// The conditionals: .AIF, .AIFDEF, .AELIF, .AELSE, .AENDI and .AERROR, and
// the conditions they test.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_symbol.h"

void SHC_CDECL conditional_if(void)
{
    char *text;
    int chars;
    char delim;
    UNUSED_LOCAL(int idle_word);
    int status, read_status;

    operand_stream(STREAM_RESET);
    if (g_branch == BRANCH_SKIPPED) {
        step_conditional(STEP_IF_FAILS);
        return;
    }
    g_listing_event = EVENT_CONDITIONAL;
    SKIP_OPERAND_BLANKS();
    status = evaluate_conditional();
    if (status < 0) {
        if (g_listing_event == EVENT_STAGED) {
            finish_line_marks();
            g_listing_pending = 0;
        }
        clear_listing();
        return;
    }
    read_status = read_statement_token(READ_REST, &text, &chars, &delim);
    if (read_status == READ_EXTRA) {
        report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
    }
    step_conditional(status);
}

void SHC_CDECL conditional_else(void)
{
    UNUSED_LOCAL(char unused);

    if (g_branch == BRANCH_ASSEMBLED) {
        g_listing_event = EVENT_CONDITIONAL;
    }
    operand_stream(STREAM_RESET);
    if (operand_stream(STREAM_REST) == READ_EXTRA) {
        report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
    }
    step_conditional(STEP_ELSE);
}

void SHC_CDECL conditional_end(void)
{
    UNUSED_LOCAL(char unused);

    if (g_listing_event == EVENT_SKIPPING) {
        choose_listing_kind(LISTING_KIND_PLAIN);
    }
    if (g_listing_event != EVENT_STAGED) {
        g_listing_event = EVENT_END_CONDITIONAL;
    }
    operand_stream(STREAM_RESET);
    if (operand_stream(STREAM_REST) == READ_EXTRA) {
        report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
    }
    step_conditional(STEP_END);
}

int SHC_CDECL evaluate_conditional(void)
{
    asmsh_condition_value *left_source, *expanded_left;
    int left_type;
    asmsh_condition_value *expanded_right, *right_source;
    int right_type;
    UNUSED_LOCAL(int idle_word);
    short length_a, length_b;
    int matched;
    short relation;

    matched = CONDITION_REFUSED;
    read_conditional_value(&left_source);
    if (!left_source) {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_640);
        return CONDITION_REFUSED;
    }
    operand_stream(STREAM_RESET);
    relation = (short)read_conditional_relation();
    if (relation < 0) {
        if (relation == RELATION_MISSING) {
            report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_640);
        } else {
            report_preprocessor_error(PP_INVALID_RELATIONAL_OPERATOR);
        }
        return CONDITION_REFUSED;
    }
    operand_stream(STREAM_RESET);
    read_conditional_value(&right_source);
    if (!right_source) {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_640);
        return CONDITION_REFUSED;
    }
    expanded_left = acquire_block(BLOCK_CONDITION_VALUE);
    expanded_right = acquire_block(BLOCK_CONDITION_VALUE);
    expand_variables(left_source->text, expanded_left->text, EXPAND_LINE);
    expand_variables(right_source->text, expanded_right->text, EXPAND_LINE);
    length_a = 0;
    while (expanded_left->text[length_a]) {
        length_a++;
    }
    length_b = 0;
    while (expanded_right->text[length_b]) {
        length_b++;
    }
    expanded_left->length = length_a;
    expanded_right->length = length_b;
    left_type = quoted_length(expanded_left->text, expanded_left->length);
    right_type = quoted_length(expanded_right->text, expanded_right->length);
    if (left_type > STRING_NUMBER_BYTES && right_type > STRING_NUMBER_BYTES) {
        matched =
            compare_condition_text(expanded_left, relation, expanded_right);
    } else if (left_type <= STRING_NUMBER_BYTES &&
               right_type <= STRING_NUMBER_BYTES) {
        matched =
            compare_condition_numbers(expanded_left, relation, expanded_right);
    } else {
        if (relation == RELATION_NE) {
            matched = CONDITION_HOLDS;
        } else {
            matched = CONDITION_FAILS;
        }
    }
    // Both originals test the two sources before they release them, though
    // the returns above leave neither NULL. Without the tests, R10's code is
    // 20 bytes shorter and R26's 14.
    if (left_source) {
        release_block(BLOCK_CONDITION_VALUE, (void **)&left_source);
    }
    if (right_source) {
        release_block(BLOCK_CONDITION_VALUE, (void **)&right_source);
    }
    if (expanded_left) {
        release_block(BLOCK_CONDITION_VALUE, (void **)&expanded_left);
    }
    if (expanded_right) {
        release_block(BLOCK_CONDITION_VALUE, (void **)&expanded_right);
    }
    return matched;
}

int SHC_CDECL quoted_length(char *value, int length)
{
    int count;

    if (*value != '"') {
        return 0;
    }
    value++;
    length--;
    count = 0;
    while (length > 1) {
        if (*value == '"') {
            if (value[1] == '"') {
                value++;
                length--;
            } else {
                return count;
            }
        }
        count++;
        value++;
        length--;
    }
    if (*value == '"') {
        return count;
    }
    return 0;
}

int SHC_CDECL compare_condition_text(asmsh_condition_value *left,
                                     short relation,
                                     asmsh_condition_value *right)
{
    char *left_scan;
    int limit;
    // R10's original reads each byte where it compares it, and its frame holds
    // left_byte's word all the same.
    char left_byte;
    char *right_scan;
    int found_difference;
    int length_a, length_b, i;
    int fails;

#if SHC_VC4
    // The originals test for a relation below 0 and above 5 at once, which
    // never holds. The native build leaves the test out, where it would
    // warn.
    if (relation < RELATION_EQ && relation > RELATION_LT) {
        report_preprocessor_error(PP_INVALID_RELATIONAL_OPERATOR);
        return -1;
    }
#endif
    // found_difference is the first two bytes that differ, the left's less
    // the right's. R26's original ends left's text at [EAX+EDI-2]. From
    // R10's spelling, VC4.0 at /O2 at best adds the two registers the other
    // way round.
    length_a = left->length;
    length_b = right->length;
#if SHC_VC4 && SHC_RELEASE == 5010
    left->text[length_a - 1] = 0;
    right->text[length_b - 1] = 0;
    left_scan = left->text + 1;
    right_scan = right->text + 1;
    found_difference = 0;
    if (length_b < length_a) {
        limit = length_a;
    } else {
        limit = length_b;
    }
    for (i = 1; limit - 1 > i; i++) {
        if (*right_scan != *left_scan && !found_difference) {
            found_difference = *left_scan - *right_scan;
        }
        left_scan++;
        right_scan++;
    }
#else
    found_difference = 0;
    left_scan = left->text + 1;
    right_scan = right->text + 1;
    left_scan[length_a - 2] = 0;
    right_scan[length_b - 2] = 0;
    limit = length_a;
    if (length_b >= length_a) {
        limit = length_b;
    }
    for (i = 1; i < limit - 1; i++) {
        char right_byte = *right_scan;

        left_byte = *left_scan;
        if (left_byte != right_byte && !found_difference) {
            found_difference = left_byte - right_byte;
        }
        left_scan++;
        right_scan++;
    }
#endif
    if (!found_difference) {
        if (relation == RELATION_EQ || relation == RELATION_GE ||
            relation == RELATION_LE) {
            fails = 0;
        } else {
            fails = 1;
        }
    } else if (found_difference > 0) {
        if (relation == RELATION_NE || relation == RELATION_GE ||
            relation == RELATION_GT) {
            fails = 0;
        } else {
            fails = 1;
        }
    } else {
        if (relation == RELATION_NE || relation == RELATION_LE ||
            relation == RELATION_LT) {
            fails = 0;
        } else {
            fails = 1;
        }
    }
    return fails;
}

int SHC_CDECL compare_condition_numbers(asmsh_condition_value *left,
                                        short relation,
                                        asmsh_condition_value *right)
{
    int a, b, status;
    short order;
    int test_result;

    if (relation < RELATION_EQ || relation > RELATION_LT) {
        report_preprocessor_error(PP_INVALID_RELATIONAL_OPERATOR);
        return CONDITION_REFUSED;
    }
    status =
        evaluate_macro_number((unsigned char *)left->text, left->length, &a);
    if (status > 0) {
        if (status == MACRO_NUMBER_UNKNOWN) {
            report_preprocessor_error(PP_ILLEGAL_SYMBOL_IN_OPERAND_604);
        }
        return CONDITION_REFUSED;
    }
    status =
        evaluate_macro_number((unsigned char *)right->text, right->length, &b);
    if (status > 0) {
        if (status == MACRO_NUMBER_UNKNOWN) {
            report_preprocessor_error(PP_ILLEGAL_SYMBOL_IN_OPERAND_604);
        }
        return CONDITION_REFUSED;
    }
    if (a == b) {
        order = 0;
    } else if (a > b) {
        order = 1;
    } else {
        order = -1;
    }
    if (!order) {
        if (relation == RELATION_EQ || relation == RELATION_GE ||
            relation == RELATION_LE) {
            test_result = CONDITION_HOLDS;
        } else {
            test_result = CONDITION_FAILS;
        }
    } else if (order == 1) {
        if (relation == RELATION_NE || relation == RELATION_GE ||
            relation == RELATION_GT) {
            test_result = CONDITION_HOLDS;
        } else {
            test_result = CONDITION_FAILS;
        }
    } else {
        if (relation == RELATION_NE || relation == RELATION_LE ||
            relation == RELATION_LT) {
            test_result = CONDITION_HOLDS;
        } else {
            test_result = CONDITION_FAILS;
        }
    }
    return test_result;
}

int SHC_CDECL read_conditional_relation(void)
{
    char separator, c1, c2;
    int index;
    UNUSED_LOCAL(int unused_pair[2]);

    c1 = (char)operand_stream(STREAM_PEEK);
    while (c1 == ' ' || c1 == '\t') {
        operand_stream(STREAM_RESET);
        c1 = (char)operand_stream(STREAM_PEEK);
    }
    if (!c1) {
        return RELATION_MISSING;
    }
    // Both originals read the byte again, which c1 holds. Without that read,
    // R10's code is 13 bytes shorter and R26's 8.
    c1 = (char)operand_stream(STREAM_PEEK);
    operand_stream(STREAM_STEP);
    if (c1 >= 'a' && c1 <= 'z') {
        c1 -= 'a' - 'A';
    }
    c2 = (char)operand_stream(STREAM_PEEK);
    operand_stream(STREAM_STEP);
    if (c2 >= 'a' && c2 <= 'z') {
        c2 -= 'a' - 'A';
    }
    separator = (char)operand_stream(STREAM_PEEK);
    operand_stream(STREAM_STEP);
    if (separator != ' ' && separator != '\t' && separator) {
        return RELATION_UNKNOWN;
    }
    for (index = 0; index < RELATIONS; index++) {
        if (g_relations[index][0] == c1 && g_relations[index][1] &&
            g_relations[index][1] == c2) {
            break;
        }
    }
    if (index < RELATIONS) {
        if (separator) {
            return index;
        } else {
            return RELATION_MISSING;
        }
    }
    return RELATION_UNKNOWN;
}

void SHC_CDECL read_conditional_value(asmsh_condition_value **out)
{
    int quote_mode, finished;
    char saved;
    asmsh_condition_value *operand;
    int lookahead;
    char character, *write_to;
    int characters, start;

    start = 0;
    while (!start) {
        character = (char)operand_stream(STREAM_PEEK);
        operand_stream(STREAM_STEP);
        if (!character) {
            *out = NULL;
            return;
        }
        if (character != ' ' && character != '\t') {
            start = 1;
        } else {
            operand_stream(STREAM_RESET);
        }
    }
    // While lookahead is set, saved is the next byte, read already.
    saved = character;
    lookahead = 1;
    operand = acquire_block(BLOCK_CONDITION_VALUE);
    write_to = operand->text;
    characters = 0;
    quote_mode = 0;
    finished = 0;
    while (!finished) {
        if (lookahead) {
            character = saved;
            lookahead = 0;
        } else {
            character = (char)operand_stream(STREAM_PEEK);
            operand_stream(STREAM_STEP);
        }
        if (!quote_mode) {
            if (character == ' ' || character == '\t' || !character) {
                operand->length = (short)characters;
                finished = 1;
            } else {
                if (character == ',') {
                    release_block(BLOCK_CONDITION_VALUE, (void **)&operand);
                    *out = NULL;
                    return;
                }
                if (character == '"') {
                    quote_mode = 1;
                }
                *write_to++ = character;
                characters++;
            }
        } else if (character == '"') {
            lookahead = 1;
            saved = (char)operand_stream(STREAM_PEEK);
            operand_stream(STREAM_STEP);
            if (saved == '"') {
                *write_to++ = character;
                *write_to++ = saved;
                characters += 2;
                lookahead = 0;
            } else {
                if (!QUOTE_END(saved)) {
                    release_block(BLOCK_CONDITION_VALUE, (void **)&operand);
                    *out = NULL;
                    return;
                }
                *write_to++ = character;
                characters++;
                quote_mode = 0;
            }
        } else if (!character) {
            release_block(BLOCK_CONDITION_VALUE, (void **)&operand);
            finished = 1;
        } else {
            *write_to++ = character;
            characters++;
        }
    }
    *out = operand;
}

void SHC_CDECL conditional_elseif(void)
{
    char *name;
    int chars;
    char sep;
    int value, read_status;

    if (g_branch == BRANCH_ASSEMBLED) {
        g_listing_event = EVENT_CONDITIONAL;
    }
    operand_stream(STREAM_RESET);
    SKIP_OPERAND_BLANKS();
    value = evaluate_conditional();
    if (value < 0) {
        if (g_listing_event == EVENT_STAGED) {
            finish_line_marks();
            g_listing_pending = 0;
        }
        clear_listing();
        return;
    }
    read_status = read_statement_token(READ_REST, &name, &chars, &sep);
    if (read_status == READ_EXTRA) {
        report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
    }
    value += STEP_ELIF_HOLDS;
    step_conditional(value);
}

void SHC_CDECL conditional_error(void)
{
    operand_stream(STREAM_RESET);
    if (operand_stream(STREAM_REST) == READ_EXTRA) {
        report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
    }
    if (g_conditional_depth > 0) {
        if (g_branch == BRANCH_ASSEMBLED) {
            report_error(ASMSH_SUCCESSFUL_AERROR, NULL);
        }
    } else {
        report_preprocessor_error(PP_END_DIRECTIVE_MISMATCH);
    }
    clear_listing();
}

void SHC_CDECL conditional_defined(void)
{
    char *text;
    int chars;
    char delim;
    UNUSED_LOCAL(int idle_word);
    int status, read_status;

    operand_stream(STREAM_RESET);
    if (g_branch == BRANCH_SKIPPED) {
        step_conditional(STEP_IF_FAILS);
        return;
    }
    g_listing_event = EVENT_CONDITIONAL;
    SKIP_OPERAND_BLANKS();
    status = evaluate_defined();
    if (status < 0) {
        if (g_listing_event == EVENT_STAGED) {
            finish_line_marks();
            g_listing_pending = 0;
        }
        clear_listing();
        return;
    }
    read_status = read_statement_token(READ_REST, &text, &chars, &delim);
    if (read_status == READ_EXTRA) {
        report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
    }
    step_conditional(status);
}

int SHC_CDECL evaluate_defined(void)
{
    asmsh_condition_value *item;
    asmsh_defined_name *entry;
    asmsh_symbol_name identifier;
    short len;
    int result, initial;
    signed char invalid_name;
    int match;

    result = CONDITION_REFUSED;
    read_conditional_value(&item);
    if (!item) {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_640);
        return CONDITION_REFUSED;
    }
    len = 0;
    while (item->text[len]) {
        len++;
    }
    invalid_name = read_symbol_name(item->text, len, &identifier);
    if (!invalid_name) {
        result = CONDITION_FAILS;
        initial = item->text[0] & 0x7f;
        // The names of a length are searched only if some name starts with
        // the operand's first byte.
        if (len < DEFINE_NAME_BYTES + 1 && g_defined_buckets[len].count &&
            (signed char)g_defined_initial[initial] == 1) {
            entry = g_defined_buckets[len].first;
            for (;;) {
                if (!entry) {
                    break;
                }
                match = strcmp(entry->name, item->text);
                if (!match) {
                    result = CONDITION_HOLDS;
                    break;
                } else {
                    entry = entry->next;
                }
            }
        }
    } else {
        report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_668, NULL);
    }
    // Both originals test item, which the test above has settled. Without
    // this test, R10's code is 10 bytes shorter and R26's 7.
    if (item) {
        release_block(BLOCK_CONDITION_VALUE, (void **)&item);
    }
    return result;
}
