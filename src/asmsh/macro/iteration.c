// The iterations: .AWHILE and .AREPEAT, their bodies captured, .AENDW and
// .AENDR, and .ALIMIT.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_pass.h"
#include "asmsh_sysrof.h"

// The rows of g_iteration_directives, and the column of g_iteration_codes
// that holds each name's length.
#define ROW_END 0
#define ROW_AENDW 2
#define ROW_AENDR 4
#define ITERATION_DIRECTIVES 5
#define CODE_LENGTH 2

asmsh_while_condition *SHC_CDECL read_while_condition(void)
{
    UNUSED_LOCAL(char unused[SOURCE_LINE_BYTES]);
    asmsh_while_condition *condition;
    UNUSED_LOCAL(int unread);
    asmsh_condition_value *value;
    int chars;

    condition = NULL;
    value = acquire_block(BLOCK_CONDITION_VALUE);
    if ((chars = collect_operand_text(value->text)) != 0) {
        condition = acquire_block(BLOCK_WHILE_CONDITION);
        condition->expression = value;
        value->length = (short)chars;
        finish_listing_event();
        condition->count = 0;
        condition->limit = g_while_limit;
    } else {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_640);
        release_block(BLOCK_CONDITION_VALUE, (void **)&value);
    }
    return condition;
}

int SHC_CDECL read_count_operand(int *count)
{
    int status;
    int number;
    UNUSED_LOCAL(int idle);
    // R10's original clears cleared, which nothing reads.
    short cleared;
    UNUSED_LOCAL(int unused_room[2]);
    short quoted;
    UNUSED_LOCAL(int unwritten);
    asmsh_condition_value *buffer;
    short length;
    UNUSED_LOCAL(int unused[2]);
    char operand[SOURCE_LINE_BYTES];
    short expansion_result;

    status = 0;
    for (length = 0; length < SOURCE_LINE_BYTES;
         operand[length] = 0, length++) {
    }
    if (collect_operand_text(operand)) {
        buffer = acquire_block(BLOCK_CONDITION_VALUE);
        expansion_result = expand_variables(operand, buffer->text, EXPAND_LINE);
        if (expansion_result <= 0) {
            length = 0;
            cleared = 0;
            (void)cleared;
            quoted = 0;
            while (buffer->text[length]) {
                if (buffer->text[length] == '"') {
                    if (!quoted) {
                        quoted = 1;
                    } else {
                        quoted = 0;
                    }
                } else if (buffer->text[length] == ',') {
                    if (!length) {
                        report_preprocessor_error(
                            PP_SYNTAX_ERROR_IN_OPERAND_640);
                        status = -1;
                        break;
                    } else if (!quoted) {
                        report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
                        buffer->text[length] = 0;
                        break;
                    }
                }
                length++;
            }
            if (status != -1) {
                status = evaluate_macro_number((unsigned char *)buffer->text,
                                               length, &number);
                release_block(BLOCK_CONDITION_VALUE, (void **)&buffer);
                if (status > 0) {
                    if (status == MACRO_NUMBER_UNKNOWN) {
                        report_preprocessor_error(
                            PP_ILLEGAL_SYMBOL_IN_OPERAND_604);
                        status = -1;
                    }
                    finish_listing_event();
                    finish_line_marks();
                    clear_listing();
                } else {
                    finish_listing_event();
                    *count = number;
                    status = 0;
                }
            } else {
                finish_listing_event();
                finish_line_marks();
                clear_listing();
            }
        } else {
            finish_listing_event();
            finish_line_marks();
            clear_listing();
            status = -1;
        }
    } else {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_640);
        status = -1;
    }
    return status;
}

void SHC_CDECL start_while(void)
{
    asmsh_while_condition *predicate;
    void *last;
    int result;
    asmsh_iteration *body;

    predicate = read_while_condition();
    if (predicate) {
        result = evaluate_while(predicate, 0);
        if (result >= 0) {
            body = allocate_iteration(ITERATION_WHILE, 0, predicate);
            g_iteration_writer = body;
            if (!capture_iteration_body(ITERATION_WHILE) && !result) {
                ensure_current_section();
                open_line_entry(LINE_EXPANSION);
                g_iteration = g_iteration_writer;
                g_iteration->cursor = g_iteration->first->data;
                g_iteration->last = g_iteration->first;
                g_iteration->depth = g_conditional_depth;
                g_awhile_depth++;
                finish_line_marks();
                clear_listing();
                choose_listing_kind(LISTING_KIND_EXPANSION);
                push_source(SOURCE_ITERATION);
            } else {
                if (result == CONDITION_OVER_LIMIT) {
                    report_error(ASMSH_AWHILE_ABORTED_BY_ALIMIT, NULL);
                }
                last = g_iteration;
                g_iteration = g_iteration_writer;
                release_iteration();
                finish_line_marks();
                clear_listing();
                g_listing_event = EVENT_NONE;
                g_iteration = last;
            }
        } else {
            finish_line_marks();
            clear_listing();
            g_listing_event = EVENT_NONE;
        }
    } else {
        g_listing_event = EVENT_NONE;
    }
}

void SHC_CDECL start_repeat(void)
{
    int count, status;
    asmsh_iteration *writer;
    void *last;

    status = read_count_operand(&count);
    if (!status) {
        writer = allocate_iteration(ITERATION_REPEAT, count, NULL);
        g_iteration_writer = writer;
        if (!capture_iteration_body(ITERATION_REPEAT)) {
            if (count > 0) {
                ensure_current_section();
                open_line_entry(LINE_EXPANSION);
                g_iteration = g_iteration_writer;
                g_iteration->cursor = g_iteration->first->data;
                g_iteration->last = g_iteration->first;
                g_iteration->depth = g_conditional_depth;
                g_arepeat_depth++;
                finish_line_marks();
                clear_listing();
                choose_listing_kind(LISTING_KIND_EXPANSION);
                push_source(SOURCE_ITERATION);
            } else {
                last = g_iteration;
                g_iteration = g_iteration_writer;
                release_iteration();
                finish_line_marks();
                clear_listing();
                g_listing_event = EVENT_NONE;
                g_iteration = last;
            }
        } else {
            last = g_iteration;
            g_iteration = g_iteration_writer;
            release_iteration();
            finish_line_marks();
            clear_listing();
            g_listing_event = EVENT_NONE;
            g_iteration = last;
        }
    } else {
        g_listing_event = EVENT_NONE;
    }
}

void SHC_CDECL release_iteration(void)
{
    asmsh_macro_block *block, *current;

    block = g_iteration->first;
    while (block) {
        current = block;
        block = block->next;
        release_block(BLOCK_MACRO_BODY, (void **)&current);
    }
    if (g_iteration->kind == ITERATION_WHILE) {
        release_block(BLOCK_WHILE_CONDITION, (void **)&g_iteration->condition);
    }
    release_block(BLOCK_ITERATION, (void **)&g_iteration);
}

asmsh_iteration *SHC_CDECL allocate_iteration(short kind, int count,
                                              asmsh_while_condition *condition)
{
    asmsh_iteration *writer;
    asmsh_macro_block *first;
    short i;
    char *dest;

    writer = acquire_block(BLOCK_ITERATION);
    first = acquire_block(BLOCK_MACRO_BODY);
    writer->kind = kind;
    writer->remaining = count;
    writer->condition = condition;
    writer->free_bytes = BODY_BLOCK_BYTES;
    writer->first = first;
    writer->last = first;
    writer->cursor = first->data;
    dest = first->data;
    FILL_BODY_BLOCK(dest, i);
    return writer;
}

int SHC_CDECL capture_iteration_body(int kind)
{
    char times;
    UNUSED_LOCAL(int gap[2]);
    int failed;
    char c;
    short code;
    int other_count;
    char prior;
    int openers;

    // The iterations open in the body, of kind and of the other kind.
    openers = 1;
    other_count = 0;
    code = 0;
    failed = 1;
    g_capturing = CAPTURE_ITERATION;
    while (!code) {
        times = 0;
        prior = -1;
        code = 0;
        switch (g_source_kind) {
        case SOURCE_FILE:
            code = (short)read_first_pass_line();
            g_from_expansion = 0;
            break;
        case SOURCE_MACRO:
            code = (short)read_macro_line();
            g_from_expansion = 1;
            break;
        case SOURCE_ITERATION:
            code = (short)read_iteration_line();
            g_from_expansion = 1;
        }
        substitute_defines(0, g_source_text);
        if ((signed char)g_pass_flags & PASS_INPUT_ENDED) {
            g_listing_pending = 0;
        } else {
            g_listing_pending = 1;
        }
        finish_listing_event();
        track_source_line(LINE_COUNT);
        g_macro_cursor = g_source_text;
        if (g_source->ended == 1) {
            report_preprocessor_error(PP_ILLEGAL_END_POSITION_642);
            g_capturing = CAPTURE_NONE;
            return 1;
        }
        g_iteration_scanning = 1;
        code = (short)match_iteration_directive(kind,
                                                (unsigned char *)g_source_text);
        if (code != MATCH_END) {
            // Store the line, the closing directive's too, after which
            // end_iteration stores the body's end byte.
            BY_BODY_CODE(c = BODY_END_EUC, c = BODY_END_SJIS);
            STORE_BODY_LINE(put_iteration_byte, c, prior, times);
            if (code != MATCH_OTHER && code != -MATCH_OTHER) {
                openers += code;
                code = 0;
                if (!openers) {
                    code = 1;
                    end_iteration(kind);
                    failed = 0;
                }
            } else {
                other_count += code / MATCH_OTHER;
                if (other_count < 0) {
                    if ((kind == ITERATION_WHILE && !g_arepeat_depth) ||
                        (kind == ITERATION_REPEAT && !g_awhile_depth)) {
                        other_count = 0;
                        code = 0;
                    } else {
                        report_preprocessor_error(PP_DIRECTIVE_MISMATCH);
                        g_capturing = CAPTURE_NONE;
                        if (g_iteration) {
                            g_iteration->cursor = g_iteration_line;
                        }
                        finish_line_marks();
                        g_iteration_ending = 1;
                        return 2;
                    }
                } else {
                    code = 0;
                }
            }
        } else {
            report_preprocessor_error(PP_ILLEGAL_END_POSITION_642);
            failed = 1;
        }
        g_iteration_scanning = 0;
    }
    g_capturing = CAPTURE_NONE;
    return failed;
}

void SHC_CDECL end_iteration(int kind)
{
    int result;
    asmsh_while_condition *condition;

    if (g_source_kind == SOURCE_ITERATION && g_capturing != CAPTURE_ITERATION) {
        if (g_iteration->kind != kind) {
            report_preprocessor_error(PP_END_DIRECTIVE_MISMATCH);
            return;
        } else {
            track_source_line(LINE_TAKE_BACK);
            g_repeat_listing = 1;
        }
        if (g_iteration_ending) {
            result = 1;
            g_iteration_ending = 0;
        } else {
            if (kind == ITERATION_WHILE) {
                condition = g_iteration->condition;
                result = evaluate_while(condition, 1);
            } else {
                result = count_iteration(g_iteration);
            }
        }
        g_listing_pending = 0;
        if (!result) {
            g_iteration->cursor = g_iteration->first->data;
            g_iteration->last = g_iteration->first;
        } else {
            release_iteration();
            pop_source();
            finish_line_marks();
            clear_listing();
            if (kind == ITERATION_WHILE) {
                g_awhile_depth--;
            } else {
                g_arepeat_depth--;
            }
            if (result == CONDITION_OVER_LIMIT) {
                report_error(ASMSH_AWHILE_ABORTED_BY_ALIMIT, NULL);
                queue_line_marks();
            }
            close_expansion_line(0);
        }
    } else if (g_capturing == CAPTURE_ITERATION) {
        g_capturing = CAPTURE_NONE;
        g_capture_mode = CAPTURE_NONE;
        BY_BODY_CODE(put_iteration_byte(BODY_END_EUC),
                     put_iteration_byte(BODY_END_SJIS));
    } else {
        report_preprocessor_error(PP_END_DIRECTIVE_MISMATCH);
    }
}

int SHC_CDECL match_iteration_directive(int kind, const unsigned char *input)
{
    int row, result, comparison_length, j;
    char *keyword, *src, *end, *line;
    int unequal;
    short labeled, check, checking;
#if SHC_RELEASE == 5010
    // R10's original counts the leading blanks in j, and sets dead_count,
    // which nothing reads. R26's counts them in a local of their own.
    int dead_count = 0;
#define blanks j

    (void)dead_count;
#else
    int blanks;
#endif

    src = (char *)input;
    blanks = 0;
    while (*src && (*src == ' ' || *src == '\t')) {
        blanks++;
        src++;
    }
    if (!*src || blanks <= 0) {
        return 0;
    } else {
        line = src;
        row = ROW_END;
        result = 0;
        labeled = 0;
        while (row < ITERATION_DIRECTIVES && !result && !labeled) {
            unequal = 0;
            j = 0;
            comparison_length = g_iteration_codes[row][CODE_LENGTH];
            src = line;
            keyword = g_iteration_directives[row];
            while (!unequal && j < comparison_length) {
                if (*src == *keyword || *keyword + ('a' - 'A') == *src) {
                    src++;
                    keyword++;
                    j++;
                } else {
                    unequal = 1;
                }
            }
            if (!unequal) {
                end = src;
                while (*end != ' ' && *end != '\t' && *end &&
                       *end != EXPANSION_END && *end != ';') {
                    end++;
                }
                end--;
                if (*end == ':') {
                    labeled = 1;
                } else if (*src == ' ' || *src == '\t' || !*src ||
                           *src == EXPANSION_END || *src == ';' ||
                           *src == '.') {
                    result = g_iteration_codes[row][kind];
                    if (g_capturing == CAPTURE_ITERATION) {
                        check = 0;
                        if (*src == '.') {
                            report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807,
                                         NULL);
                            check = 1;
                        }
                        if (check == 1) {
                            while (src <= end) {
                                *src++ = ' ';
                            }
                        }
                        if (row == ROW_AENDW || row == ROW_AENDR) {
                            if (g_iteration_scanning == 1) {
                                end++;
                                checking = 1;
                                while (*end && *end != ';' && checking == 1) {
                                    if (IS_TEXT_BYTE(*end)) {
                                        report_preprocessor_error(
                                            PP_UNNECESSARY_CHARACTER);
                                        checking = 0;
                                    }
                                    end++;
                                }
                            }
                        }
                    }
                }
                if (g_iteration_scanning == 1) {
                    finish_line_marks();
                }
            }
            row++;
        }
    }
#if SHC_RELEASE == 5010
#undef blanks
#endif
    return result;
}

int SHC_CDECL collect_operand_text(char *out)
{
    int length, used, literal, finished;
    char *p, current_byte;

    used = 0;
    current_byte = 0;
    length = 0;
    literal = 0;
    finished = read_statement_token(READ_OPERAND, &p, &length, &current_byte);
    while (!finished) {
        current_byte = *p++;
        if (!current_byte) {
            finished = 1;
        }
        if (current_byte == ';') {
            if (literal == 1) {
                *out++ = current_byte;
                used++;
            } else {
                finished = 1;
            }
        } else {
            *out++ = current_byte;
            used++;
            if (current_byte == '"') {
                if (literal == 1) {
                    if (*p == '"') {
                        *out++ = *p++;
                        used++;
                    } else {
                        if (!QUOTE_END(*p) && *p != ';') {
                            return 0;
                        }
                        literal = 0;
                    }
                } else {
                    literal = 1;
                }
            }
        }
    }
    if (literal == 1) {
        used = 0;
    }
    return used;
}

void SHC_CDECL set_while_limit(void)
{
    int limit, status;

    status = read_count_operand(&limit);
    if (!status) {
        g_while_limit = limit;
    } else {
        g_listing_event = EVENT_NONE;
    }
}
