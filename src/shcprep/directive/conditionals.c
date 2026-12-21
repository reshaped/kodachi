// #if and its family, which choose the groups to read.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_expr.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_pragma.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

// The first two states are the possible results of eval_if_expr_line.
// Once an outer group is skipped, its nested conditionals stay in
// OUTER_SKIPPED right through their #else.
#define NONE_TAKEN 0
#define TAKEN 1
#define OUTER_SKIPPED 2
#define ELSE_TAKEN 3
#define ELSE_SKIPPED 4
#define PAST_TAKEN 5

#define PUSH_CONDITIONAL()                                                     \
    do {                                                                       \
        if (g_cond_sp == 0) {                                                  \
            g_cond_sp = g_cond_stack;                                          \
        } else {                                                               \
            ++g_cond_sp;                                                       \
            if (g_cond_sp > &g_cond_stack[SHCPREP_COND_LIMIT - 1]) {           \
                REPORT(SHCPREP_MSG_CONDITIONAL_DEPTH);                         \
                abort_listing_line(SHC_STAGE_STATUS_FATAL);                    \
            }                                                                  \
        }                                                                      \
    } while (0)

#define REJECT_LINE(code)                                                      \
    do {                                                                       \
        REPORT(code);                                                          \
        if (g_cond_skip_state == 1) {                                          \
            skip_to_next_line();                                               \
        } else {                                                               \
            ECHO_AND_ADVANCE();                                                \
        }                                                                      \
    } while (0)

void SHC_CDECL handle_if_directive(void)
{
    PUSH_CONDITIONAL();
    if (g_cond_skip_state == 0) {
        *g_cond_sp = eval_if_expr_line();
        if (*g_cond_sp == NONE_TAKEN) {
            skip_to_next_line();
            g_cond_skip_state = 1;
        } else {
            BLANK_AND_ADVANCE();
        }
    } else {
        *g_cond_sp = OUTER_SKIPPED;
        skip_to_next_line();
    }
}

void SHC_CDECL handle_elif_directive(void)
{
    if (g_cond_sp != 0) {
        switch (*g_cond_sp) {
        case TAKEN:
        case PAST_TAKEN:
            *g_cond_sp = PAST_TAKEN;
            skip_to_next_line();
            g_cond_skip_state = 1;
            break;
        case NONE_TAKEN:
            *g_cond_sp = eval_if_expr_line();
            if (*g_cond_sp == TAKEN) {
                g_cond_skip_state = 0;
                BLANK_AND_ADVANCE();
            } else {
                // The listing marks this #elif as evaluated even when
                // the group it introduces will be skipped.
                g_cond_skip_state = 0;
                skip_to_next_line();
                g_cond_skip_state = 1;
            }
            break;
        case OUTER_SKIPPED:
            skip_to_next_line();
            break;
        case ELSE_TAKEN:
        case ELSE_SKIPPED:
            REJECT_LINE(SHCPREP_MSG_UNEXPECTED_ELIF);
            break;
        default:
            REPORT(SHCPREP_MSG_BAD_ELIF_STATE);
            abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
    } else {
        REPORT(SHCPREP_MSG_UNEXPECTED_ELIF);
        ECHO_AND_ADVANCE();
    }
}

void SHC_CDECL handle_else_directive(void)
{
    shcprep_token end;

    if (g_cond_sp != 0) {
        READ_SPELLING(end);
        if (end.sidc == SHCPREP_NEWLINE) {
            switch (*g_cond_sp) {
            case TAKEN:
            case PAST_TAKEN:
                *g_cond_sp = ELSE_SKIPPED;
                skip_to_next_line();
                g_cond_skip_state = 1;
                break;
            case NONE_TAKEN:
                *g_cond_sp = ELSE_TAKEN;
                g_cond_skip_state = 0;
                BLANK_AND_ADVANCE();
                break;
            case OUTER_SKIPPED:
                skip_to_next_line();
                break;
            case ELSE_TAKEN:
            case ELSE_SKIPPED:
                REJECT_LINE(SHCPREP_MSG_UNEXPECTED_ELSE);
                break;
            default:
                REPORT(SHCPREP_MSG_BAD_ELSE_STATE);
                abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
                break;
            }
        } else {
            REJECT_LINE(SHCPREP_MSG_SYNTAX);
        }
    } else {
        REPORT(SHCPREP_MSG_UNEXPECTED_ELSE);
        ECHO_AND_ADVANCE();
    }
}

#define POP_CONDITIONAL()                                                      \
    do {                                                                       \
        if (g_cond_sp == g_cond_stack) {                                       \
            g_cond_sp = 0;                                                     \
        } else {                                                               \
            --g_cond_sp;                                                       \
        }                                                                      \
    } while (0)

void SHC_CDECL handle_endif_directive(void)
{
    shcprep_token end;

    if (g_cond_sp == 0) {
        REPORT(SHCPREP_MSG_UNEXPECTED_ENDIF);
        ECHO_AND_ADVANCE();
        return;
    }
    READ_SPELLING(end);
    if (end.sidc == SHCPREP_NEWLINE) {
        // The original decrements before the bounds check. The native
        // build's pop avoids forming a pointer before the array.
#if defined(_MSC_VER)
        --g_cond_sp;
        if (g_cond_sp < g_cond_stack) {
            g_cond_sp = 0;
#else
        POP_CONDITIONAL();
        if (g_cond_sp == 0) {
#endif
            g_cond_skip_state = 0;
            BLANK_AND_ADVANCE();
        } else if (g_cond_skip_state == 1 &&
                   (*g_cond_sp == OUTER_SKIPPED || *g_cond_sp == PAST_TAKEN ||
                    *g_cond_sp == NONE_TAKEN || *g_cond_sp == ELSE_SKIPPED)) {
            skip_to_next_line();
        } else {
            g_cond_skip_state = 0;
            BLANK_AND_ADVANCE();
        }
    } else {
        REJECT_LINE(SHCPREP_MSG_SYNTAX);
    }
}

#define RECORD_USE(use, tok)                                                   \
    do {                                                                       \
        if (g_cmn_info->cpp_info->browser != 0) {                              \
            init_xref_macro_node(&(use), &(tok));                              \
            (use).flags |= SHCPREP_XREF_KIND_USE;                              \
            write_xref_symbol_list(&(use));                                    \
            stock_free((use).name);                                            \
        }                                                                      \
    } while (0)

void SHC_CDECL handle_ifdef_directive(void)
{
    shcprep_token end;
    shcprep_xref_node use;
    shcprep_token name;

    PUSH_CONDITIONAL();
    if (g_cond_skip_state == 0) {
        READ_VALUE(name);
        READ_SPELLING(end);
        if (end.sidc != SHCPREP_NEWLINE) {
            REPORT(SHCPREP_MSG_SYNTAX);
            POP_CONDITIONAL();
            BLANK_AND_ADVANCE();
        } else if (name.varc == SHCPREP_WORD_MACRO &&
                   name.symbol->subkind == SHCPREP_MACRO_UNDEFINED) {
            *g_cond_sp = NONE_TAKEN;
            skip_to_next_line();
            g_cond_skip_state = 1;
        } else if (name.varc == SHCPREP_WORD_MACRO) {
            *g_cond_sp = TAKEN;
            if (g_cmn_info->cpp_info->preprocessor == 1) {
                emit_pp_raw_line(g_str_directive_newline, 1, 0,
                                 SHCPREP_PP_BLANK_LINE);
            }
            RECORD_USE(use, name);
            g_line_read_status = flush_listing_and_read_line();
        } else if (SHCPREP_IS_MACRO_NAME(name)) {
            *g_cond_sp = NONE_TAKEN;
            skip_to_next_line();
            g_cond_skip_state = 1;
        } else {
            POP_CONDITIONAL();
            REPORT(SHCPREP_MSG_SYNTAX);
            BLANK_AND_ADVANCE();
        }
    } else {
        *g_cond_sp = OUTER_SKIPPED;
        skip_to_next_line();
    }
}

void SHC_CDECL handle_ifndef_directive(void)
{
    shcprep_token end;
    shcprep_xref_node use;
    shcprep_token name;

    PUSH_CONDITIONAL();
    if (g_cond_skip_state == 0) {
        READ_VALUE(name);
        READ_SPELLING(end);
        if (end.sidc != SHCPREP_NEWLINE) {
            REPORT(SHCPREP_MSG_SYNTAX);
            POP_CONDITIONAL();
            BLANK_AND_ADVANCE();
        } else if (name.varc == SHCPREP_WORD_MACRO &&
                   name.symbol->subkind == SHCPREP_MACRO_UNDEFINED) {
            *g_cond_sp = TAKEN;
            BLANK_AND_ADVANCE();
        } else if (name.varc == SHCPREP_WORD_MACRO) {
            *g_cond_sp = NONE_TAKEN;
            RECORD_USE(use, name);
            skip_to_next_line();
            g_cond_skip_state = 1;
        } else if (SHCPREP_IS_MACRO_NAME(name)) {
            *g_cond_sp = TAKEN;
            BLANK_AND_ADVANCE();
        } else {
            POP_CONDITIONAL();
            REPORT(SHCPREP_MSG_SYNTAX);
            BLANK_AND_ADVANCE();
        }
    } else {
        *g_cond_sp = OUTER_SKIPPED;
        skip_to_next_line();
    }
}

void SHC_CDECL report_open_conditional(int file_id, int line)
{
    if (g_cond_sp != 0) {
        emit_diag_by_file_id(file_id, line, SHCPREP_MSG_OPEN_CONDITIONAL, 0);
    }
}
