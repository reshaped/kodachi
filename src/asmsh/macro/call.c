// A macro call: its lookup, its arguments bound to the parameters, and the
// lines of its body read back.
#include "asmsh_diagnostic.h"
#include "asmsh_dsp.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_symbol.h"
#include "asmsh_sysrof.h"

int SHC_CDECL lookup_macro_call(const char *name, int invoke)
{
    asmsh_macro_definition *entry;
    int status;

    status = 1;
    // Both originals test the list before the loop that tests it. Without
    // the if, R10's code is 13 bytes shorter and R26's 5.
    if (g_macro_definitions) {
        entry = g_macro_definitions;
        while (entry && status) {
            if (!compare_macro_names(entry->name, name)) {
                if (invoke && g_branch == BRANCH_ASSEMBLED) {
                    if (*g_field_text == '.') {
                        report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, NULL);
                    }
                    define_macro_label();
                    g_statement_kind = STATEMENT_MACRO_CALL;
                    open_macro_call(entry);
                }
                status = 0;
            } else {
                entry = entry->next;
            }
        }
    }
    return status;
}

void SHC_CDECL open_macro_call(asmsh_macro_definition *definition)
{
    asmsh_macro_call *call;
    asmsh_macro_block *start;
    char *flags;
    short i;
    UNUSED_LOCAL(int unused);
    UNUSED_LOCAL(int gap[2]);

    call = acquire_block(BLOCK_MACRO_CALL);
    if (definition->count) {
        flags = malloc(definition->count);
        if (!flags) {
            report_memory_overflow();
        }
    } else {
        flags = NULL;
    }
    call->bound = flags;
    for (i = 0; i < definition->count; i++) {
        *flags++ = 0;
    }
    call->definition = definition;
    call->parent = g_macro_call;
    g_macro_call = call;
    start = definition->first;
    call->block = start;
    call->cursor = start->data;
    if (g_source->kind == SOURCE_MACRO) {
        call->depth = call->parent->depth;
    }
    g_argument_index = -1;
    g_reading_arguments = 1;
    read_macro_arguments();
    g_reading_arguments = 0;
}

char *SHC_CDECL read_bracket_argument(int mode)
{
    short depth, status;
    char *argument, *write_to;
    short inside_quote;
    char peek;
    UNUSED_LOCAL(int unread);

    (void)mode;
    argument = acquire_block(BLOCK_MACRO_VALUE);
    write_to = argument;
    inside_quote = 0;
    operand_stream(STREAM_NEXT);
    status = 0;
    depth = 1;
    while (!status) {
        if (operand_stream(STREAM_PEEK)) {
            if (operand_stream(STREAM_PEEK) != '"') {
                if (operand_stream(STREAM_PEEK) == '<') {
                    depth++;
                } else if (operand_stream(STREAM_PEEK) == '>') {
                    if (!--depth) {
                        status = 1;
                    }
                }
            } else if (!inside_quote) {
                inside_quote = 1;
            } else {
                peek = (char)operand_stream(STREAM_NEXT);
                operand_stream(STREAM_BACK);
                if (peek == '"') {
                    *write_to++ = (char)operand_stream(STREAM_PEEK);
                    operand_stream(STREAM_NEXT);
                } else {
                    inside_quote = 0;
                }
            }
            if (!status) {
                *write_to++ = (char)operand_stream(STREAM_PEEK);
                operand_stream(STREAM_NEXT);
            }
        } else {
            status = -2;
            while (depth > 1) {
                *write_to++ = '>';
                depth--;
            }
            report_preprocessor_error(PP_INVALID_DELIMITER);
        }
    }
    operand_stream(STREAM_NEXT);
    return argument;
}

void SHC_CDECL read_macro_arguments(void)
{
    UNUSED_LOCAL(char unused_far[20]);
    short status;
    UNUSED_LOCAL(char unused_near[20]);

    g_listing_event = EVENT_CALL;
    finish_listing_event();
    operand_stream(STREAM_RESET);
    status = 0;
    while (!status) {
        SKIP_OPERAND_BLANKS();
        if (operand_stream(STREAM_PEEK)) {
            if (operand_stream(STREAM_PEEK) == '<') {
                status = (short)bind_positional_argument();
            } else if (!argument_is_named()) {
                status = (short)bind_positional_argument();
            } else {
                status = (short)bind_named_argument();
            }
        } else {
            status = BIND_LIST_ENDED;
        }
    }
    finish_line_marks();
    if (g_source_text[0] != '+' && g_listing_event == EVENT_STAGED) {
        g_listing_pending = 0;
    }
    clear_listing();
    g_listing_event = EVENT_CALLED;
    if (status == BIND_LIST_ENDED) {
        ensure_current_section();
        open_line_entry(LINE_EXPANSION);
        g_macro_call->depth = g_conditional_depth;
        choose_listing_kind(LISTING_KIND_EXPANSION);
        g_capturing = CAPTURE_NONE;
        push_source(SOURCE_MACRO);
        g_macro_depth++;
    } else {
        release_macro_call();
    }
}

int SHC_CDECL argument_is_named(void)
{
    char byte;
    int found, count;
    UNUSED_LOCAL(int gap);

    count = 0;
    found = 0;
    // The loop test settles whether the byte marks the end. Both
    // originals test it again. Without the second test, R10's code is
    // 12 bytes shorter and R26's 4.
    while ((byte = (char)operand_stream(STREAM_PEEK)) != 0) {
        if (byte == '=') {
            found = 1;
            break;
        } else if (!byte || byte == '"' || byte == ',' || byte == ';') {
            break;
        }
        operand_stream(STREAM_NEXT);
        count++;
    }
    while (count--) {
        operand_stream(STREAM_BACK);
    }
    return found;
}

short SHC_CDECL next_macro_byte(char *byte)
{
    char c;
    short status;
    asmsh_macro_block *next;

    status = BODY_LINKED;
    while (status == BODY_LINKED) {
        c = *g_macro_call->cursor++;
        if (c == BODY_LINK) {
            next = g_macro_call->block->next;
            if (next) {
                g_macro_call->block = next;
                g_macro_call->cursor = next->data;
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

short SHC_CDECL expand_byte_run(char count, char **out)
{
    char c;
    char *target;
    short n;
    short limit;
    short status;

    if (count > RUN_LIMIT) {
        return 0;
    }
    target = *out;
    c = target[-1];
    limit = count;
    n = 0;
    status = 0;
    while (!status && limit > n) {
        if (*target != EXPANSION_END) {
            *target++ = c;
            n++;
        } else {
            status = BODY_LINE_FULL;
        }
    }
    *out = target;
    return status;
}

short SHC_CDECL discard_macro_line(void)
{
    char c;
    short status = 0;

    while (status >= 0) {
        status = next_macro_byte(&c);
    }
    return status;
}

int SHC_CDECL read_macro_body_line(void)
{
    asmsh_macro_call *previous;
    char *out, *cell, c;
    short index;
    short status;

    if (g_reading_arguments == 1) {
        previous = g_macro_call;
        g_macro_call = g_macro_call->parent;
    }
    out = g_macro_line;
    cell = out;
    for (index = 0; index < SOURCE_LINE_BYTES - 1; index++) {
        *cell++ = 0;
    }
    *cell = EXPANSION_END;
    status = 0;
    while (!status) {
        status = next_macro_byte(&c);
        if (!status) {
            if (*out != EXPANSION_END) {
                *out++ = c;
            } else {
                status = BODY_LINE_FULL;
            }
        } else if (status == BODY_COUNT) {
            status = expand_byte_run(c, &out);
        }
    }
    if (status == BODY_LINE_FULL) {
        report_preprocessor_error(PP_MACRO_EXPANSION_TOO_LONG);
        status = discard_macro_line();
    }
    if (status == BODY_ENDED) {
        pop_source();
        if (g_reading_arguments == 1) {
            g_macro_call = previous;
        }
        g_listing_pending = 0;
        g_macro_depth--;
        close_expansion_line(0);
        return -1;
    } else {
        expand_macro_line(0);
        if (g_reading_arguments == 1) {
            g_macro_call = previous;
        }
        return 0;
    }
}

int SHC_CDECL bind_positional_argument(void)
{
    asmsh_macro_parameter *parameter;
    int i;
    UNUSED_LOCAL(int free_word);

    g_argument_index++;
    if (g_macro_call->definition->count < g_argument_index + 1) {
        while (operand_stream(STREAM_PEEK)) {
            operand_stream(STREAM_NEXT);
        }
        report_preprocessor_error(PP_MACRO_PARAMETERS_MISMATCH);
        return BIND_TOO_MANY;
    }
    parameter = g_macro_call->definition->parameters;
    for (i = 0; i < g_argument_index; i++) {
        parameter = parameter->next;
    }
    i = bind_macro_argument(parameter, g_argument_index);
    return i;
}

int SHC_CDECL bind_named_argument(void)
{
    char name[MACRO_NAME_BYTES];
    asmsh_macro_parameter *parameter;
    short status;
    int i;
    short offset, invalid;
    int outcome;

    invalid = 0;
    outcome = 0;
    for (i = 0; i < MACRO_NAME_BYTES; i++) {
        name[i] = ' ';
    }
    status = read_argument_name(name);
    if (status != ARGUMENT_EQUALS) {
        invalid = 1;
    }
    if (!invalid) {
        status = find_macro_parameter(g_macro_call->definition->parameters,
                                      name, &parameter, &offset);
        if (status >= 0) {
            outcome = bind_macro_argument(parameter, offset);
        } else {
            report_preprocessor_error(PP_ILLEGAL_MACRO_PARAMETER);
            outcome = BIND_LIST_ENDED;
        }
    }
    if (invalid == 1) {
        while (operand_stream(STREAM_PEEK) != ',' &&
               operand_stream(STREAM_PEEK)) {
            operand_stream(STREAM_NEXT);
        }
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603);
        outcome = BIND_LIST_ENDED;
    }
    return outcome;
}

int SHC_CDECL bind_macro_argument(asmsh_macro_parameter *parameter, int index)
{
    asmsh_macro_value *argument, *previous;
    int status;

    status = 0;
    SKIP_OPERAND_BLANKS();
    if (operand_stream(STREAM_PEEK) == '<') {
        argument = (asmsh_macro_value *)read_bracket_argument(0);
    } else if (operand_stream(STREAM_PEEK) == '"') {
        argument = (asmsh_macro_value *)read_quoted_value();
    } else {
        argument = (asmsh_macro_value *)read_plain_argument();
    }
    if (argument->text[0]) {
        g_macro_call->bound[index] = 1;
        previous = parameter->value;
        parameter->value = argument;
        argument->previous = previous;
    } else if (g_macro_call->bound[index] == 1) {
        parameter->value->text[0] = 0;
    }
    SKIP_OPERAND_BLANKS();
    if (operand_stream(STREAM_PEEK) && operand_stream(STREAM_PEEK) != ',') {
        report_preprocessor_error(PP_INVALID_DELIMITER);
        status = BIND_LIST_ENDED;
    }
    if (operand_stream(STREAM_PEEK) == ',') {
        operand_stream(STREAM_NEXT);
    }
    return status;
}

void SHC_CDECL define_macro_label(void)
{
    asmsh_symbol *label;
    int result;

    if (g_has_label == 1) {
        ensure_current_section();
        flush_pool_at_label();
        result = lookup_symbol(LOOKUP_DEFINE, &g_label, &label);
        if (result & FOUND_REGISTER) {
            report_at(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, g_label.line,
                      0);
        } else if (result & FOUND_REDEFINED) {
            report_at(ASMSH_MULTIPLE_SYMBOLS, g_label.line, 0);
        } else {
            g_row_flags = ROW_LABEL;
            if (g_label_local != 1) {
                begin_local_block();
            }
            check_repeat_bound(label, 0, 0);
        }
    }
}

int SHC_CDECL read_macro_line(void)
{
    int status;

    do {
        g_macro_comment = 0;
        status = read_macro_body_line();
    } while (g_macro_comment == 1);
    return status;
}
