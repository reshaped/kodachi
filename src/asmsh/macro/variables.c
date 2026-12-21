// The preprocessor variables of .ASSIGNA and .ASSIGNC, and the numbers the
// macro processor evaluates.
#include "asmsh_diagnostic.h"
#include "asmsh_expression.h"
#include "asmsh_listing.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_operand.h"
#include "asmsh_tables.h"

// The digits of the largest int, and the power of ten of the first.
#define INT_DIGITS 10
#define INT_TOP_DIGIT 1000000000

int SHC_CDECL outside_macro(void)
{
    if (g_source_kind == SOURCE_MACRO) {
        return 0;
    } else {
        return 1;
    }
}

void SHC_CDECL restore_macro_line(void)
{
    char *source = g_macro_line;
    char *dst = g_source_text;

    while (*source) {
        *dst++ = *source++;
    }
    *dst = 0;
}

void SHC_CDECL macro_decimal(int value, char *output)
{
    short digit;
    short written;
    int scale;
    short decimal_index;
    char *block, *pointer;
    short index;

    block = output;
    pointer = block;
    for (index = 0; index < MACRO_TEXT_BYTES; index++) {
        *pointer++ = 0;
    }
    if (value < 0) {
        *output++ = '-';
    }
    scale = INT_TOP_DIGIT;
    written = 0;
    for (decimal_index = 0; decimal_index < INT_DIGITS; decimal_index++) {
        digit = (short)(abs(value / scale) + '0');
        value %= scale;
        if (digit != '0' || written) {
            *output++ = (char)digit;
            written++;
        }
        scale /= 10;
    }
    if (!written) {
        *output = '0';
    }
}

asmsh_variable *SHC_CDECL bind_label_variable(void)
{
    asmsh_variable *entry, *tail;
    int j;
    char *name, *out;
    asmsh_macro_value *value;

    if (!g_has_label) {
        return NULL;
    } else {
        if (g_label.size == SPELLING_LONG || g_label.size == SPELLING_CUT) {
            g_label.length = MACRO_NAME_BYTES;
            g_label.spelling[MACRO_NAME_BYTES] = 0;
            if (g_label.size == SPELLING_LONG) {
                report_error(ASMSH_SYMBOL_NAME_TOO_LONG, g_field_text);
            }
        }
        if (g_label_local == 1) {
            report_error(ASMSH_ILLEGAL_LOCAL_LABEL, NULL);
            return NULL;
        }
    }
    if (g_label.spelling[0] == '$' && !g_label.spelling[1]) {
        return NULL;
    }
    for (j = 0; j < MACRO_NAME_BYTES; j++) {
        if (!g_label.spelling[j]) {
            break;
        }
    }
    for (; j < MACRO_NAME_BYTES; j++) {
        g_label.spelling[j] = ' ';
    }
    name = g_label.spelling;
    entry = find_variable(name);
    if (!entry) {
        entry = acquire_block(BLOCK_VARIABLE);
        out = entry->name;
        for (j = 0; j < MACRO_NAME_BYTES; j++) {
            *out++ = *name++;
        }
        if (!g_variables) {
            g_variables = entry;
        } else {
            tail = g_variables;
            while (tail->next) {
                tail = tail->next;
            }
            tail->next = entry;
        }
        value = acquire_block(BLOCK_MACRO_VALUE);
        entry->value = value;
        entry->fixed = 0;
    }
    return entry;
}

void SHC_CDECL assign_number_variable(void)
{
    char text[SOURCE_LINE_BYTES + 2], buffer[SOURCE_LINE_BYTES + 2];
    int result_code;
    asmsh_variable *binding;
    int parsed_value;
    char *token;
    int size;
    char delim;
    int read_status, nbytes, character;
    short failed;

    parsed_value = 0;
    binding = bind_label_variable();
    if (binding) {
        for (character = 0; character < SOURCE_LINE_BYTES;
             text[character++] = 0) {
        }
        for (character = 0; character < SOURCE_LINE_BYTES;
             buffer[character++] = 0) {
        }
        failed = 0;
        // R10's original clears nbytes twice.
        nbytes = 0;
        character = 0;
        nbytes = 0;
        while (character < SOURCE_LINE_BYTES) {
            read_status =
                read_statement_token(READ_OPERAND, &token, &size, &delim);
            if (!nbytes && read_status) {
                failed = 1;
                break;
            }
            nbytes += size;
            while (size--) {
                text[character++] = *token++;
            }
            if (delim == '\t' || delim == ' ') {
                text[character++] = delim;
            }
            if (read_status || !delim || delim == ';') {
                break;
            }
            if (delim == ',') {
                failed = 1;
                break;
            }
        }
        if (!failed) {
            expand_variables(text, buffer, EXPAND_LINE);
            size = SOURCE_LINE_BYTES - 2;
#if defined(_MSC_VER)
            // The originals read buffer[-1] after an empty expansion.
            while (!buffer[size] && size >= 0) {
#else
            while (size >= 0 && !buffer[size]) {
#endif
                size--;
            }
            size++;
            result_code = evaluate_macro_number((unsigned char *)buffer, size,
                                                &parsed_value);
            if (result_code == MACRO_NUMBER_UNKNOWN) {
                report_preprocessor_error(PP_ILLEGAL_SYMBOL_IN_OPERAND_604);
            }
            if (!binding->fixed) {
                macro_decimal(parsed_value, binding->value->text);
            }
            if (delim == ';') {
                read_status =
                    read_statement_token(READ_SKIP, &token, &size, &delim);
            } else if (delim == ',') {
                report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
                read_status =
                    read_statement_token(READ_SKIP, &token, &size, &delim);
            } else if ((read_status = read_statement_token(
                            READ_REST, &token, &size, &delim)) == READ_EXTRA) {
                report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
            }
        } else {
            macro_decimal(parsed_value, binding->value->text);
            report_preprocessor_error(PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603);
        }
    } else {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603);
    }
}

void SHC_CDECL assign_string_variable(void)
{
    char copy[SOURCE_LINE_BYTES + 2], buffer[SOURCE_LINE_BYTES + 2];
    asmsh_variable *binding;
    int i, failed, saved_state;

    trace_macro(g_setc_start);
    failed = 0;
    binding = bind_label_variable();
    if (binding) {
        operand_stream(STREAM_RESET);
        if (operand_stream(STREAM_PEEK) == '"') {
            // copy keeps a fixed variable's value, which is put back.
            if (binding->fixed) {
                for (i = 0; i < SOURCE_LINE_BYTES; i++) {
                    copy[i] = binding->value->text[i];
                }
            }
            binding->value = (asmsh_macro_value *)read_quoted_value();
            expand_variables(binding->value->text, buffer, EXPAND_LINE);
            for (i = 0; i < SOURCE_LINE_BYTES; i++) {
                binding->value->text[i] = buffer[i];
            }
            if (binding->fixed) {
                for (i = 0; i < SOURCE_LINE_BYTES; i++) {
                    binding->value->text[i] = copy[i];
                }
            }
        } else {
            failed = 1;
        }
    } else {
        failed = 1;
    }
    if (failed == 1) {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603);
    } else if (operand_stream(STREAM_REST) == READ_EXTRA) {
        report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
    }
    trace_macro(g_setc_end);
    // clear_listing stages the line that waits. One that is staged already
    // is kept from it, and waits on.
    saved_state = 0;
    if (g_source_text[0] != '+' && g_listing_event == EVENT_STAGED) {
        saved_state = g_listing_pending;
        g_listing_pending = 0;
    }
    clear_listing();
    g_listing_pending = saved_state;
}

char *SHC_CDECL read_quoted_value(void)
{
    void *quoted;
    char *start, *limit, *output, *target;

    trace_macro(g_getstr_start);
    quoted = read_macro_string();
    if (quoted) {
        trace_macro(g_getstr_set);
        output = acquire_block(BLOCK_MACRO_VALUE);
        start = (char *)quoted + 1;
        limit = (char *)quoted + MACRO_TEXT_BYTES - 1;
        while (*limit != '"') {
            limit--;
        }
        *limit = 0;
        target = output;
        while (*start) {
            *target++ = *start++;
        }
        release_block(BLOCK_MACRO_VALUE, &quoted);
        trace_macro(g_getstr_return);
        return output;
    } else {
        return quoted;
    }
}

// The operator stack's bytes that the originals save, of its
// OPERATOR_STACK_BYTES.
#define SAVED_OPERATORS 500

#if SHC_VC4
// R26's original compares the operator stack's depth in memory at each byte
// it puts back, and stores the byte before it steps. VC4.0 at /O2 does so
// only for volatile objects, and compares the copy of a plain depth. R10's
// code is the same either way.
#define g_operator_depth (*(volatile int *)&g_operator_depth)
#define g_operator_stack ((volatile signed char *)g_operator_stack)
#endif

#if defined(_MSC_VER)
// The parser's state as the originals save it: three runs of globals, from
// g_expression_text, from g_pending_token and from g_first_operand, each
// copied whole. The runs hold words that no name reaches.
typedef struct asmsh_entry_run {
    int words[8], expression_capacity, rest[35];
} asmsh_entry_run;
typedef struct asmsh_token_run {
    int words[21];
} asmsh_token_run;
typedef struct asmsh_operand_run {
    asmsh_operand_context *first;
    int number, words[4];
    asmsh_operand_context *context;
} asmsh_operand_run;
#define ENTRY_RUN (*(asmsh_entry_run *)&g_expression_text)
#define TOKEN_RUN (*(asmsh_token_run *)&g_pending_token)
#define OPERAND_RUN (*(asmsh_operand_run *)&g_first_operand)
#else
#include "asmsh_sysrof.h"

// The native build's globals lie in no fixed order, so it saves those of
// the three runs one by one.
// clang-format off
#define PARSER_STATE(X)                                                       \
    X(g_pending_token)                                                        \
    X(g_saved_token)                                                          \
    X(g_has_atom)                                                             \
    X(g_atom_text)                                                            \
    X(g_atom_length)                                                          \
    X(g_atom_flags)                                                           \
    X(g_previous_term)                                                        \
    X(g_current_term)                                                         \
    X(g_operand_flags)                                                        \
    X(g_operand_state)                                                        \
    X(g_restricted_atom)                                                      \
    X(g_prefix_position)                                                      \
    X(g_grammar_state)                                                        \
    X(g_grammar_path)                                                         \
    X(g_unary_minus)                                                          \
    X(g_restored_terms)                                                       \
    X(g_atom_mode)                                                            \
    X(g_dispatched_token)                                                     \
    X(g_operand_pending)                                                      \
    X(g_expression_cursor)                                                    \
    X(g_previous_state)                                                       \
    X(g_expression_text)                                                      \
    X(g_at_depth)                                                             \
    X(g_paren_depth)                                                          \
    X(g_parse_flags)                                                          \
    X(g_operand_lead)                                                         \
    X(g_term_capacity)                                                        \
    X(g_term_count)                                                           \
    X(g_term_head)                                                            \
    X(g_term_tail)                                                            \
    X(g_expression_capacity)                                                  \
    X(g_expression_count)                                                     \
    X(g_expressions)                                                          \
    X(g_expression_tail)                                                      \
    X(g_operand_base)                                                         \
    X(g_node_capacity)                                                        \
    X(g_node_count)                                                           \
    X(g_node_pool)                                                            \
    X(g_node_tail)                                                            \
    X(g_expression_end)                                                       \
    X(g_operand_marker)                                                       \
    X(g_operand_delimiter)                                                    \
    X(g_current_expression)                                                   \
    X(g_last_node)                                                            \
    X(g_operand_end)                                                          \
    X(g_expression_mode)                                                      \
    X(g_outer_depth)                                                          \
    X(g_required_suffix)                                                      \
    X(g_nested_depth)                                                         \
    X(g_prior_at_depth)                                                       \
    X(g_inner_depth)                                                          \
    X(g_parse_width)                                                          \
    X(g_operand_parse)                                                        \
    X(g_precision)                                                            \
    X(g_address_symbol)                                                       \
    X(g_line_flags)                                                           \
    X(g_operand_count)                                                        \
    X(g_number_parse)                                                         \
    X(g_hex_float)                                                            \
    X(g_first_operand)                                                        \
    X(g_operand_number)                                                       \
    X(g_operand_nodes)                                                        \
    X(g_operand_text)                                                         \
    X(g_operand_error)                                                        \
    X(g_template_length)                                                      \
    X(g_operand_context)
// clang-format on
#define SAVE_SPACE(name) unsigned char saved_##name[sizeof(name)];
#define SAVE(name) memcpy(saved_##name, &name, sizeof(name));
#define RESTORE(name) memcpy(&name, saved_##name, sizeof(name));
#endif

int SHC_CDECL evaluate_macro_number(unsigned char *text, int length, int *value)
{
    asmsh_expression *expression;
    asmsh_value low_word;
    asmsh_operand_context saved_context;
#if defined(_MSC_VER)
    asmsh_operand_run current_input;
    asmsh_entry_run entry_run;
    asmsh_token_run saved_tokens;
#else
    PARSER_STATE(SAVE_SPACE)
    int saved_capacity;
#endif
    struct {
        int depth;
        signed char stack[SAVED_OPERATORS];
    } stack_copy;
    int return_value;
    short error_code;
    int index;
    char saved_radix, reason;
    short saved_narrowed;
    UNUSED_LOCAL(int unread);

    return_value = 0;
    if (length) {
#if defined(_MSC_VER)
        entry_run = ENTRY_RUN;
        saved_tokens = TOKEN_RUN;
        current_input = OPERAND_RUN;
#else
        PARSER_STATE(SAVE)
        saved_capacity = g_expression_capacity;
#endif
        if (g_operand_number > 0) {
            saved_context = *g_operand_context;
        }
        stack_copy.depth = g_operator_depth;
#if SHC_RELEASE == 5010
        for (index = 0; index < g_operator_depth; index++) {
            stack_copy.stack[index] = g_operator_stack[index];
        }
#else
        // R26's original copies the bytes with REP MOVSD and REP MOVSB.
        // From the loop, VC4.0 at /O2 copies them one by one.
        if (stack_copy.depth > 0) {
            memcpy(stack_copy.stack, (const void *)g_operator_stack,
                   stack_copy.depth);
        }
#endif
        saved_radix = g_default_radix;
        g_default_radix = RADIX_DECIMAL;
        g_grammar_state = 0;
        g_prefix_position = 0;
        g_grammar_path = NULL;
        error_code = (short)parse_expression(PARSE_NUMBER, (const char *)text,
                                             length, &expression, 4);
        reason = g_number_parse;
        g_default_radix = saved_radix;
#if defined(_MSC_VER)
        if (entry_run.expression_capacity) {
#else
        if (saved_capacity) {
#endif
            g_operator_depth = stack_copy.depth;
#if SHC_RELEASE == 5010
            for (index = 0; index < g_operator_depth; index++) {
                g_operator_stack[index] = stack_copy.stack[index];
            }
#else
            // R26's original tests the copy of the depth, in ECX, before
            // the first byte. From a for, VC4.0 at /O2 tests the depth in
            // memory there too.
            index = 0;
            if (stack_copy.depth > 0) {
                do {
                    g_operator_stack[index] = stack_copy.stack[index];
                    index++;
                } while (index < g_operator_depth);
            }
#endif
#if defined(_MSC_VER)
            ENTRY_RUN = entry_run;
            TOKEN_RUN = saved_tokens;
            OPERAND_RUN = current_input;
#else
            PARSER_STATE(RESTORE)
#endif
#if SHC_VC4 && SHC_RELEASE != 5010
            // R26's original reads the operand's number and context from
            // the copy it has just put back.
            if (current_input.number > 0) {
                *current_input.context = saved_context;
            }
#else
            if (g_operand_number > 0) {
                *g_operand_context = saved_context;
            }
#endif
        }
        if (!error_code) {
            if (expression->kind == EXPR_VALUE) {
                if (!(expression->flags & VALUE_NOT_PLAIN)) {
                    saved_narrowed =
                        (short)narrow_signed(&expression->value, &low_word, 4);
                    if (saved_narrowed) {
                        report_preprocessor_error(PP_INTERNAL_ERROR_605);
                    }
                    *value = low_word.low;
                } else {
                    return_value = MACRO_NUMBER_UNKNOWN;
                    *value = 0;
                }
            } else {
                return_value = MACRO_NUMBER_FAILED;
                *value = 0;
                report_preprocessor_error(PP_ILLEGAL_SYMBOL_IN_OPERAND_604);
            }
        } else if (reason == NUMBER_REFUSED) {
            return_value = MACRO_NUMBER_UNKNOWN;
            *value = 0;
        } else {
            return_value = MACRO_NUMBER_FAILED;
            *value = 0;
        }
    } else {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, NULL);
        return_value = MACRO_NUMBER_EMPTY;
    }
    return return_value;
}
