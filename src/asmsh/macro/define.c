// A macro's definition: its .MACRO statement, its parameters, its body
// captured up to .ENDM, and .ENDM and .EXITM.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_symbol.h"
#include "asmsh_sysrof.h"
#include "asmsh_tables.h"

void SHC_CDECL read_macro_parameters(void)
{
    UNUSED_LOCAL(int unused_words[2]);
    asmsh_macro_parameter *before;
    short i, existing_index, done;
    UNUSED_LOCAL(int idle_word);
    short fallback_end;
    asmsh_macro_parameter *added;
    short status;
    char spelling[MACRO_NAME_BYTES];
    char *cursor;
    short duplicate;

    operand_stream(STREAM_RESET);
    done = 0;
    while (!done) {
        // R10's original clears the name in the loop's step. VC4.0 at /Od
        // builds a step and a body at different places.
        for (i = 0; i < MACRO_NAME_BYTES; spelling[i] = ' ', i++) {
        }
        status = read_argument_name(spelling);
        if (!spelling[0]) {
            if (g_macro_definition->count > 0) {
                report_preprocessor_error(PP_INVALID_DELIMITER);
            }
            return;
        }
        if (status == ARGUMENT_END) {
            done = 1;
        }
        if (status >= 0) {
            if (spelling[0] != '$' || spelling[1] != ' ') {
                duplicate =
                    find_macro_parameter(g_macro_definition->parameters,
                                         spelling, &added, &existing_index);
                if (duplicate == -1) {
                    added = acquire_block(BLOCK_MACRO_PARAMETER);
                    cursor = added->name;
                    for (i = 0; i < MACRO_NAME_BYTES; i++) {
                        *cursor++ = spelling[i];
                    }
                    before = g_macro_definition->parameters;
                    if (!before) {
                        g_macro_definition->parameters = added;
                    } else {
                        while (before->next) {
                            before = before->next;
                        }
                        before->next = added;
                    }
                    g_macro_definition->count++;
                    if (status == ARGUMENT_EQUALS) {
                        fallback_end = read_macro_default(added);
                        if (fallback_end) {
                            done = 1;
                        }
                        if (fallback_end == ARGUMENT_NONE) {
                            report_preprocessor_error(PP_INVALID_CHARACTER);
                        }
                    }
                } else {
                    report_preprocessor_error(PP_MULTIPLE_MACRO_PARAMETERS);
                }
            } else {
                report_preprocessor_error(PP_MULTIPLE_MACRO_PARAMETERS);
            }
        } else {
            report_preprocessor_error(PP_INVALID_CHARACTER);
            done = -1;
        }
    }
}

void SHC_CDECL capture_macro_body(void)
{
    char times;
    UNUSED_LOCAL(int free_word);
    int i;
    UNUSED_LOCAL(int gap[3]);
    char c;
    UNUSED_LOCAL(int unused);
    short end;
    char prior;

    end = 0;
    while (!end) {
        times = 0;
        prior = -1;
        BY_BODY_CODE(c = BODY_END_EUC, c = BODY_END_SJIS);
        end = 0;
        if (!g_source->held) {
            finish_listing_event();
            read_first_pass_line();
            g_listing_pending = 1;
            g_from_expansion = 0;
        } else {
            finish_line_marks();
            for (i = 0; i < SOURCE_LINE_BYTES + 1; i++) {
                g_source_text[i] = g_source->held_text[i];
                if (!g_source_text[i]) {
                    break;
                }
            }
            g_source->held = 0;
            g_previous_line = 0;
            g_from_expansion = g_source->held_expanded;
            for (i = 0; g_source->mark_count > i; i++) {
                report_error(g_source->codes[i], NULL);
            }
            g_source->mark_count = 0;
        }
        substitute_defines(0, g_source_text);
        if (g_source->ended == 1) {
            report_preprocessor_error(PP_ENDM_NOT_FOUND);
            finish_line_marks();
            end_macro(0);
            return;
        }
        track_source_line(LINE_COUNT);
        g_macro_cursor = g_source_text;
        end = g_source_kind;
        if ((signed char)g_pass_flags & PASS_INPUT_ENDED) {
            g_listing_pending = 0;
        }
        if (!end) {
            end = (short)match_macro_end();
            if (end == END_NONE) {
                STORE_BODY_LINE(put_definition_byte, c, prior, times);
            } else if (end == END_ENDM) {
                end_macro(0);
            } else if (end == END_MACRO) {
                report_preprocessor_error(PP_ILLEGAL_MACRO_POSITION);
                end = 0;
            } else {
                if ((signed char)g_pass_flags & PASS_INPUT_ENDED) {
                    report_preprocessor_error(PP_ENDM_NOT_FOUND);
                    finish_line_marks();
                } else {
                    report_preprocessor_error(PP_ILLEGAL_END_POSITION_615);
                }
                end_macro(0);
            }
        }
    }
}

int SHC_CDECL match_macro_end(void)
{
    short space_count, seen_label, handle_suffix;
    int directive, next_char;
    const char *word_name;
    int mismatch;
    char *current_pos, *directive_start, *label_end, *tail;
    int code_result;

    space_count = 0;
    seen_label = 0;
    directive_start = g_source_text;
    while (*directive_start && *directive_start != ';') {
        if (*directive_start == ' ' || *directive_start == '\t') {
            directive_start++;
            space_count++;
        } else {
            break;
        }
    }
    if (!space_count) {
        while (*directive_start != ' ' && *directive_start != '\t' &&
               *directive_start != ';' && *directive_start) {
            directive_start++;
        }
        while (*directive_start == ' ' || *directive_start == '\t') {
            directive_start++;
        }
        if (!*directive_start || *directive_start == ';') {
            return END_NONE;
        }
        seen_label = 1;
    } else {
        label_end = directive_start;
        while (*label_end != ' ' && *label_end != '\t' && *label_end != ';' &&
               *label_end) {
            label_end++;
        }
        if (label_end[-1] == ':') {
            while (*label_end == ' ' || *label_end == '\t') {
                label_end++;
            }
            if (!*label_end || *label_end == ';') {
                return END_NONE;
            }
            directive_start = label_end;
            seen_label = 1;
        }
    }
    code_result = END_NONE;
    directive = 0;
    while (directive < END_MACRO) {
        mismatch = 0;
        word_name = g_macro_end_names[directive];
        current_pos = directive_start;
        for (next_char = 0; next_char < g_macro_end_lengths[directive];
             next_char++) {
            if (*current_pos == *word_name ||
                *word_name + ('a' - 'A') == *current_pos) {
                current_pos++;
                word_name++;
            } else {
                mismatch = 1;
            }
        }
        if (!mismatch && (*current_pos == ' ' || *current_pos == '\t' ||
                          !*current_pos || *current_pos == EXPANSION_END ||
                          *current_pos == ';' || *current_pos == '.')) {
            if (*current_pos == '.') {
                report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, NULL);
            }
            if (directive == END_ENDM - 1) {
                handle_suffix = 1;
                tail = current_pos;
                while (*tail != ' ' && *tail != '\t' && *tail &&
                       *tail != EXPANSION_END && *tail != ';') {
                    tail++;
                }
                while (*tail && *tail != ';' && handle_suffix == 1) {
                    if (IS_TEXT_BYTE(*tail)) {
                        report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
                        handle_suffix = 0;
                    }
                    tail++;
                }
            }
            if (seen_label == 1) {
                if (directive == END_END - 1) {
                    report_error(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, NULL);
                } else {
                    report_preprocessor_error(PP_ILLEGAL_SYMBOL_DEFINITION_850);
                }
            }
            return directive + 1;
        }
        directive++;
    }
    return code_result;
}

void SHC_CDECL define_macro(void)
{
    asmsh_macro_definition *new_def;
    short n;
    int size;
    char *dest, *src;
    short status;
    UNUSED_LOCAL(int idle_word);
    asmsh_macro_block *block;
    char *text;
    char delim;
    asmsh_symbol_name symbol;
    char key[MACRO_NAME_BYTES];
    asmsh_macro_definition *last;

    if (!g_source_kind && !g_capturing) {
        status = (short)read_statement_token(READ_FIELD, &text, &size, &delim);
        if (!status) {
            if (size > MACRO_NAME_BYTES) {
                report_preprocessor_error(PP_ILLEGAL_MACRO_NAME);
                return;
            }
            for (n = 0; n < size; n++) {
                if (*text >= 'a') {
                    key[n] = *text++ - ('a' - 'A');
                } else {
                    key[n] = *text++;
                }
            }
            for (; n < MACRO_NAME_BYTES; n++) {
                key[n] = ' ';
            }
            if (key[0] != '$' || key[1] != ' ') {
                if (!find_opcode(key)) {
                    if (!find_directive(key)) {
                        if (!read_symbol_name(key, size, &symbol)) {
                            if (lookup_macro_call(key, 0) == 1) {
                                g_capturing = CAPTURE_MACRO;
                                g_capture_mode = CAPTURE_MACRO;
                                new_def = acquire_block(BLOCK_MACRO_DEFINITION);
                                block = acquire_block(BLOCK_MACRO_BODY);
                                dest = block->data;
                                FILL_BODY_BLOCK(dest, n);
                                new_def->first = block;
                                new_def->last = block;
                                new_def->cursor = block->data;
                                new_def->free_bytes = BODY_BLOCK_BYTES;
                                new_def->count = 0;
                                dest = new_def->name;
                                src = key;
                                for (n = 0; n < MACRO_NAME_BYTES; n++) {
                                    *dest++ = *src++;
                                }
                                g_macro_definition = new_def;
                                if (!g_macro_definitions) {
                                    g_macro_definitions = new_def;
                                } else {
                                    last = g_macro_definitions;
                                    while (last->next) {
                                        last = last->next;
                                    }
                                    last->next = new_def;
                                }
                                read_macro_parameters();
                                capture_macro_body();
                            } else {
                                report_preprocessor_error(
                                    PP_MULTIPLE_MACRO_NAMES);
                            }
                        } else {
                            report_preprocessor_error(PP_ILLEGAL_MACRO_NAME);
                        }
                    } else {
                        report_preprocessor_error(PP_ILLEGAL_MACRO_NAME);
                    }
                } else {
                    report_preprocessor_error(PP_ILLEGAL_MACRO_NAME);
                }
            } else {
                report_preprocessor_error(PP_ILLEGAL_MACRO_NAME);
            }
        } else {
            report_preprocessor_error(PP_MACRO_NAME_NOT_FOUND);
        }
    } else {
        report_preprocessor_error(PP_ILLEGAL_MACRO_POSITION);
    }
}

void SHC_CDECL end_macro(int executing)
{
    char *text;
    int nchars, read_status;
    char separator;

    separator = 0;
    nchars = 0;
    if (executing == 1) {
        if (g_source_kind == SOURCE_MACRO) {
            if (g_operation->directive.code != DIRECTIVE_ENDM) {
                while (g_macro_call->depth < g_conditional_depth) {
                    step_conditional(STEP_END);
                }
                read_status =
                    read_statement_token(READ_REST, &text, &nchars, &separator);
                if (read_status == READ_EXTRA) {
                    report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
                }
            }
            // A line with messages stays waiting to be listed. Any other is
            // taken back.
            g_listing_pending = 0;
            if (g_line_mark_count > 0) {
                g_listing_pending = 1;
            } else {
                track_source_line(LINE_TAKE_BACK);
                g_repeat_listing = 1;
            }
            clear_listing();
            pop_source();
            g_macro_depth--;
            close_expansion_line(0);
        } else if (g_operation->directive.code != DIRECTIVE_ENDM) {
            if (g_iteration) {
                while (g_iteration->depth < g_conditional_depth) {
                    step_conditional(STEP_END);
                }
                read_status =
                    read_statement_token(READ_REST, &text, &nchars, &separator);
                if (read_status == READ_EXTRA) {
                    report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
                }
                g_listing_pending = 0;
                g_listing_event = EVENT_NONE;
                if (g_line_mark_count > 0) {
                    g_listing_pending = 1;
                } else {
                    track_source_line(LINE_TAKE_BACK);
                    g_repeat_listing = 1;
                }
                clear_listing();
                if (g_iteration->kind == ITERATION_WHILE) {
                    g_awhile_depth--;
                } else {
                    g_arepeat_depth--;
                }
                release_iteration();
                pop_source();
                close_expansion_line(0);
            } else {
                report_preprocessor_error(PP_MACRO_DIRECTIVES_MISMATCH);
            }
        } else {
            report_preprocessor_error(PP_MACRO_DIRECTIVES_MISMATCH);
        }
    } else if (g_capturing == CAPTURE_MACRO) {
        g_capturing = CAPTURE_NONE;
        g_capture_mode = CAPTURE_NONE;
        put_definition_byte(' ');
        put_definition_byte('.');
        put_definition_byte('E');
        put_definition_byte('N');
        put_definition_byte('D');
        put_definition_byte('M');
        put_definition_byte(0);
        g_macro_definition = NULL;
    } else {
        report_preprocessor_error(PP_ENDM_NOT_FOUND);
    }
}
