// The statement's token reader: its first field, its operands, and the '+'
// lines that continue it.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_macro.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"

// What a line reader returns when its source has ended and been popped.
// The read goes on in the source below.
#define SOURCE_ENDED (-1)

// Read the next line from the source on top, a file, a macro call or an
// iteration, and note the count of marks before and after the read.
#define READ_SOURCE_LINE(status, note_before, note_after)                      \
    switch (g_source_kind) {                                                   \
    case SOURCE_FILE:                                                          \
        note_before;                                                           \
        g_listing_pending = 1;                                                 \
        status = read_first_pass_line();                                       \
        note_after;                                                            \
        g_from_expansion = 0;                                                  \
        break;                                                                 \
    case SOURCE_MACRO:                                                         \
        note_before;                                                           \
        g_listing_pending = 1;                                                 \
        status = read_macro_line();                                            \
        note_after;                                                            \
        if (status == SOURCE_ENDED) {                                          \
            clear_listing();                                                   \
        }                                                                      \
        g_from_expansion = 1;                                                  \
        break;                                                                 \
    case SOURCE_UNUSED:                                                        \
        report_error(ASMSH_INTERNAL_ERROR_980, NULL);                          \
        break;                                                                 \
    case SOURCE_ITERATION:                                                     \
        note_before;                                                           \
        g_listing_pending = 1;                                                 \
        status = read_iteration_line();                                        \
        note_after;                                                            \
        if (status == SOURCE_ENDED) {                                          \
            clear_listing();                                                   \
        }                                                                      \
        g_from_expansion = 1;                                                  \
        break;                                                                 \
    }

// Move the reader to the line's end.
#define SKIP_LINE()                                                            \
    for (;;) {                                                                 \
        if (!*g_token_cursor) {                                                \
            break;                                                             \
        } else {                                                               \
            g_token_cursor++;                                                  \
        }                                                                      \
    }

// read_statement_token counts the marks before and after each read, as
// read_operand_token does, and never reads the counts. Only R10's original
// keeps those stores.
#if SHC_VC4 && SHC_RELEASE == 5010
#define NOTE_MARKS(count) ((count) = g_line_mark_count)
#else
#define NOTE_MARKS(count) ((void)0)
#endif

int SHC_CDECL read_statement_token(int mode, char **text, int *length,
                                   char *separator)
{
    int rest, line_status, index;
#if SHC_VC4 && SHC_RELEASE == 5010
    int after, before;
#endif
    UNUSED_LOCAL(int unread);

#if !defined(_MSC_VER)
    line_status = 0;
#endif
    g_token_mode = (unsigned char)mode;
    if (!g_source_line) {
        g_previous_line = 0;
    }
    switch (mode) {
    case READ_STATEMENT:
        g_statement_lines = 1;
        if (g_source->ended == 1) {
            g_source->held = 0;
        }
        if (!g_source->held) {
            if (!(signed char)g_previous_line && g_source_line > 0) {
                finish_source_line();
            }
            do {
                READ_SOURCE_LINE(line_status, NOTE_MARKS(before),
                                 NOTE_MARKS(after))
                if (g_source->ended == 1) {
                    g_source->held = 0;
                }
                if (line_status == SOURCE_ENDED && g_source->held == 1) {
                    for (index = 0; index < SOURCE_LINE_BYTES + 1; index++) {
                        g_source_text[index] = g_source->held_text[index];
                        if (!g_source_text[index]) {
                            break;
                        }
                    }
                    g_listing_pending = 1;
                    line_status = 0;
                    g_source->held = 0;
                    g_from_expansion = g_source->held_expanded;
                    NOTE_MARKS(before);
                    for (index = 0; index < g_source->mark_count; index++) {
                        report_error(g_source->codes[index], NULL);
                    }
                    NOTE_MARKS(after);
                    g_source->mark_count = 0;
                }
            } while (line_status == SOURCE_ENDED);
        } else {
            finish_line_marks();
            for (index = 0; index < SOURCE_LINE_BYTES + 1; index++) {
                g_source_text[index] = g_source->held_text[index];
                if (!g_source_text[index]) {
                    break;
                }
            }
            g_source->held = 0;
            g_from_expansion = g_source->held_expanded;
            g_listing_pending = 1;
            NOTE_MARKS(before);
            for (index = 0; index < g_source->mark_count; index++) {
                report_error(g_source->codes[index], NULL);
            }
            NOTE_MARKS(after);
            g_source->mark_count = 0;
        }
        substitute_defines(DEFINES_NEWEST, g_source_text);
        track_source_line(LINE_COUNT);
        g_token_cursor = g_source_text;
        rest = classify_line_rest();
        switch (rest) {
        case REST_CONTINUATION:
            g_previous_line = 0;
            g_token_status = READ_CONTINUATION;
            break;
        case REST_COMMENT:
        case REST_END:
            g_previous_line = 1;
            g_token_status = READ_EMPTY;
            break;
        case REST_TEXT:
            scan_token();
            g_previous_line = 0;
            g_token_started = 0;
            g_token_status = READ_TOKEN;
            break;
        }
        break;
    case READ_FIELD:
        rest = classify_line_rest();
        if (rest == REST_COMMENT || rest == REST_END) {
            SKIP_LINE()
            g_token_status = READ_END;
        } else {
            read_operand_token();
        }
        break;
    case READ_OPERAND:
        if (!g_token_started) {
            g_token_started = 1;
            rest = classify_line_rest();
            if (rest == REST_COMMENT || rest == REST_END) {
                SKIP_LINE()
                g_token_status = READ_END;
            } else {
                read_operand_token();
            }
        } else {
            read_operand_token();
        }
        break;
    case READ_REST:
        rest = classify_line_rest();
        if (rest == REST_TEXT) {
            SKIP_LINE()
            g_token_status = READ_EXTRA;
        } else {
            SKIP_LINE()
            g_token_status = READ_TOKEN;
        }
        break;
    case READ_SKIP:
        SKIP_LINE()
        g_token_status = READ_TOKEN;
    }
    *text = g_token_start;
    *length = g_token_length;
    *separator = g_token_separator;
    return g_token_status;
}

#if defined(_MSC_VER)
// The originals reach the include depth in classify_line_rest as the word
// after the line marks read back.
typedef struct asmsh_input_view {
    asmsh_line_mark read_marks[MARK_LIMIT];
    short include_level;
} asmsh_input_view;
extern asmsh_input_view g_input_state;
#define INCLUDE_LEVEL g_input_state.include_level
#else
#define INCLUDE_LEVEL g_include_level
#endif

int SHC_CDECL classify_line_rest(void)
{
    int changed;

    changed = 0;
    if ((signed char)g_token_mode != READ_STATEMENT) {
        if ((signed char)STATEMENT(from_expansion) !=
            (signed char)g_line_expanded) {
            changed = 1;
        }
        if (STATEMENT(statement_level) != INCLUDE_LEVEL) {
            changed = 1;
        }
    }
    if (!changed && g_token_cursor == g_source_text && *g_token_cursor == '+') {
        g_token_cursor++;
        return REST_CONTINUATION;
    }
    for (;;) {
        if (*g_token_cursor == ';') {
            return REST_COMMENT;
        } else if (!*g_token_cursor) {
            return REST_END;
        } else if ((*g_token_cursor >= 1 && *g_token_cursor <= ' ') ||
                   *g_token_cursor == 127) {
            g_token_cursor++;
        } else {
            return REST_TEXT;
        }
    }
}

void SHC_CDECL read_operand_token(void)
{
    // untouched is the line before its .DEFINE names are replaced.
    char untouched[SOURCE_LINE_BYTES + 1];
    int before, after, line_status, index, mark_slot, rest;
    UNUSED_LOCAL(int unwritten);

#if !defined(_MSC_VER)
    before = after = line_status = 0;
#endif
    if (*g_token_cursor) {
        scan_token();
        g_previous_line = 0;
        g_token_status = READ_TOKEN;
        return;
    }
    // R10's original jumps back here after a comment line. As a loop, its
    // code is 10 bytes longer.
again:
    if (g_source_line > 0) {
        finish_source_line();
    }
    do {
        READ_SOURCE_LINE(line_status, before = g_line_mark_count,
                         after = g_line_mark_count)
        if (line_status == SOURCE_ENDED && g_source->held == 1) {
            for (index = 0; index < SOURCE_LINE_BYTES + 1; index++) {
                g_source_text[index] = g_source->held_text[index];
                if (!g_source_text[index]) {
                    break;
                }
            }
            line_status = 0;
            g_listing_pending = 1;
            g_source->held = 0;
            g_from_expansion = g_source->held_expanded;
            before = g_line_mark_count;
            for (index = 0; index < g_source->mark_count; index++) {
                report_error(g_source->codes[index], NULL);
            }
            after = g_line_mark_count;
            g_source->mark_count = 0;
        }
    } while (line_status == SOURCE_ENDED);
    for (index = 0; index < SOURCE_LINE_BYTES + 1; index++) {
        untouched[index] = g_source_text[index];
        if (!untouched[index]) {
            break;
        }
    }
    substitute_defines(DEFINES_NEWEST, g_source_text);
    track_source_line(LINE_COUNT);
    g_token_cursor = g_source_text;
    rest = classify_line_rest();
    switch (rest) {
    case REST_CONTINUATION:
        g_statement_lines++;
        rest = classify_line_rest();
        if (rest == REST_COMMENT) {
            goto again;
        }
        scan_token();
        g_previous_line = 0;
        g_token_status = READ_TOKEN;
        break;
    case REST_COMMENT:
    case REST_TEXT:
    case REST_END:
        g_previous_line = 1;
        g_token_status = READ_END;
        for (index = 0; index < SOURCE_LINE_BYTES + 1; index++) {
            g_source->held_text[index] = untouched[index];
            if (!g_source->held_text[index]) {
                break;
            }
        }
        g_source->held = 1;
        g_source->held_expanded = g_from_expansion;
        g_source->mark_count = 0;
        mark_slot = 0;
        for (index = before; index < after; index++) {
            g_source->codes[mark_slot] = g_line_marks[index].code;
            mark_slot++;
            g_source->mark_count++;
        }
        g_line_mark_count = (char)before;
        track_source_line(LINE_TAKE_BACK);
        break;
    }
}

void SHC_CDECL scan_token(void)
{
    int angle;
    const asmsh_operation *instruction;

    angle = 0;
    if ((signed char)g_statement_kind == STATEMENT_DIRECTIVE) {
        instruction = g_operation;
        if (instruction && instruction->directive.code == DIRECTIVE_MACRO) {
            angle = 1;
        }
    } else if ((signed char)g_statement_kind == STATEMENT_MACRO_CALL) {
        angle = 1;
    }
    if (!angle) {
        scan_quoted_token();
    } else {
        scan_bracket_token();
    }
}

void SHC_CDECL scan_quoted_token(void)
{
    int quoted;
    char *end;

    g_token_start = g_token_cursor;
    g_token_length = 0;
    if ((signed char)g_token_mode == READ_STATEMENT ||
        (signed char)g_token_mode == READ_FIELD) {
        for (;;) {
            if ((*g_token_cursor >= 0 && *g_token_cursor <= ' ') ||
                *g_token_cursor == ';') {
                g_token_separator = *g_token_cursor;
                break;
            }
            g_token_length++;
            g_token_cursor++;
        }
    } else {
        quoted = 0;
        for (;;) {
            if (*g_token_cursor == '"') {
                if (!quoted) {
                    quoted = 1;
                } else {
                    quoted = 0;
                }
            } else if ((*g_token_cursor >= 1 && *g_token_cursor <= ' ') ||
                       *g_token_cursor == ';' || *g_token_cursor == ',') {
                if (!quoted) {
                    g_token_separator = *g_token_cursor;
                    end = g_token_cursor;
                    g_token_cursor++;
                    if (*end >= 1 && *end <= ' ' && !*g_token_cursor) {
                        g_token_separator = 0;
                    }
                    break;
                }
            } else if (!*g_token_cursor) {
                g_token_separator = *g_token_cursor;
                break;
            }
            g_token_length++;
            g_token_cursor++;
        }
    }
}

void SHC_CDECL scan_bracket_token(void)
{
    int quoted, bracket, n;
    char *end;

    g_token_start = g_token_cursor;
    g_token_length = 0;
    if ((signed char)g_token_mode == READ_STATEMENT ||
        (signed char)g_token_mode == READ_FIELD) {
        for (;;) {
            if ((*g_token_cursor >= 0 && *g_token_cursor <= ' ') ||
                *g_token_cursor == ';') {
                g_token_separator = *g_token_cursor;
                break;
            }
            g_token_length++;
            g_token_cursor++;
        }
    } else {
        quoted = 0;
        bracket = 0;
        n = 0;
        for (;;) {
            if (*g_token_cursor == '<' && !quoted) {
                n++;
                bracket = 1;
            } else if (*g_token_cursor == '>' && !quoted) {
                if (n > 0) {
                    n--;
                }
                if (n <= 0) {
                    bracket = 0;
                }
            } else if (*g_token_cursor == '"' && !bracket) {
                if (!quoted) {
                    quoted = 1;
                } else {
                    quoted = 0;
                }
            } else if ((*g_token_cursor >= 1 && *g_token_cursor <= ' ') ||
                       *g_token_cursor == ';' || *g_token_cursor == ',') {
                if (!quoted && !bracket) {
                    g_token_separator = *g_token_cursor;
                    end = g_token_cursor;
                    g_token_cursor++;
                    if (*end >= 1 && *end <= ' ' && !*g_token_cursor) {
                        g_token_separator = 0;
                    }
                    break;
                }
            } else if (!*g_token_cursor) {
                g_token_separator = *g_token_cursor;
                break;
            }
            g_token_length++;
            g_token_cursor++;
        }
    }
}
