// expand_func_macro reads the arguments of a function-like macro call
// and expands each. It has a file of its own because VC4.1 builds R32's
// original only from the names these headers declare, in this order.
// In function_macros.c, below its includes, VC4.1 compares exp with
// marker_limit. The original compares marker_limit with exp.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_memory.h"

#include "shcprep_macro.h"

#include "shcprep_lexer.h"
#include "shcprep_source.h"

// The strict bounds in the trim loops leave room to look back two bytes.
#define ENDS_IN_MARKER(end) SHCPREP_IS_END_MARKER((end) - SHCPREP_MARK_LEN)

// These steps share expand_func_macro's token and cursors. The first
// scan skips spaces. Later scans keep them in both spellings. The originals
// have a call for each mode. With one call for each parenthesis, passing
// g_arg_unexpanded, VC4.1 and VC4.0 are 6 bytes short, and VC6 is 22 bytes
// short.
#define SCAN_ARGUMENT(from, mode, skip)                                        \
    scan_macro_arg_token((from), &tok, (mode), SHCPREP_SCAN_SPELLING, buffer,  \
                         (skip), &error)

#define FIRST_ARGUMENT_TOKEN(from)                                             \
    do {                                                                       \
        if (is_param_only_stringized_or_pasted(param, def)) {                  \
            g_arg_unexpanded = SHCPREP_NO_MACROS;                              \
            pos = SCAN_ARGUMENT(from, SHCPREP_NO_MACROS, 1);                   \
        } else {                                                               \
            g_arg_unexpanded = SHCPREP_FIND_MACROS;                            \
            pos = SCAN_ARGUMENT(from, SHCPREP_FIND_MACROS, 1);                 \
        }                                                                      \
    } while (0)

// Both a supplied argument and a missing one need a private copy of
// the parameter. Link the argument through that initial member.
#define NEW_ARGUMENT()                                                         \
    do {                                                                       \
        *exp++ = '\0';                                                         \
        *raw++ = '\0';                                                         \
        arg = stock_malloc(sizeof(*arg));                                      \
        if (arg == 0) {                                                        \
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,                 \
                                 SHC_MSG_MEMORY_OVERFLOW, 0);                  \
            abort_listing_line(SHC_STAGE_STATUS_FATAL);                        \
        }                                                                      \
        copy_dwords(param, &arg->param, sizeof(*param) / 4);                   \
        param = param->next;                                                   \
        arg->param.next = 0;                                                   \
    } while (0)

#define LINK_ARGUMENT()                                                        \
    do {                                                                       \
        if (last == 0) {                                                       \
            first = &arg->param;                                               \
        } else {                                                               \
            last->next = &arg->param;                                          \
        }                                                                      \
        last = &arg->param;                                                    \
    } while (0)

char *SHC_CDECL expand_func_macro(char *scan, char *out, shcprep_symbol *def,
                                  char *limit, char *buffer, short *unexpanded)
{
    shcprep_symbol call;
    shcprep_token tok;
#if SHC_RELEASE != 5028
    char *unused;
#endif
    int count;
    SHCPREP_EXP_BUFFER(original);
    SHCPREP_EXP_BUFFER(expanded);
    SHCPREP_EXP_BUFFER(nested);
    shcprep_macro_param *first;
    // VC4.1 builds R32 to R03 only with exp_start declared here. It then
    // compares exp_start in EAX with exp on the stack. Declared below param,
    // exp_start reverses the operands of the empty argument test.
    char *exp;
    char *exp_start;
    // VC4.1 and VC4.0 also pick the trim registers by declaration order.
    // VC4.1 builds R26's original, and VC4.0 builds R28's, only with
    // space_limit declared below the local last, where both space loops
    // share it. Declaring space_limit here exchanges EAX and ECX in R26's
    // raw space loop and reverses the comparison in R28's. VC4.1 builds
    // R03's original only with a bound named for the raw space loop alone.
    // VC4.1 builds R01's original only with raw and raw_start exchanged.
    // With raw and raw_start in their default places, VC4.1 reverses the
    // operands of the raw marker loop's comparison.
#if SHC_VC4 && SHC_RELEASE < 5031
    char *raw_start;
    char *raw_limit;
    char *capture;
#elif SHC_VC4 && SHC_RELEASE == 5103
    char *raw_space;
    char *raw;
#elif SHC_VC4 && SHC_RELEASE == 5101
    char *space_limit;
    char *capture;
    char *raw;
#else
    char *space_limit;
    char *capture;
    char *raw_start;
#endif
    char *exp_limit;
    int depth;
    shcprep_macro_param *param;
    shcprep_macro_param *last;
#if SHC_VC4 && SHC_RELEASE < 5031
    char *space_limit;
    char *raw;
#define raw_space space_limit
#elif SHC_VC4 && SHC_RELEASE == 5103
    char *raw_limit;
    char *capture;
    char *raw_start;
#elif SHC_VC4 && SHC_RELEASE == 5101
    char *raw_limit;
    char *raw_space;
    char *raw_start;
#else
    char *raw_limit;
    char *raw_space;
    char *raw;
#endif
#if SHC_VC4 && SHC_RELEASE == 5028
    // VC4.0 builds R28's original only with marker_limit declared here and
    // error last. In the default places, it exchanges EAX and ECX in the
    // exp space loop and EAX and EDX in the marker loop.
    char *marker_limit;
    short empty;
    int line;
#else
    int line;
    short empty;
    int error;
#endif
    char *pos;
    char *next;
    int hidden;
    char *replay;
    shcprep_macro_argument *arg;
    shcprep_macro_param *binding;
#if SHC_VC4 && SHC_RELEASE == 5101
    // VC4.1 builds R01's original only with the raw marker bound kept in
    // raw_marker, in EAX. With the bound computed in the loop test, VC4.1
    // exchanges EAX and EDX.
    char *raw_marker;
    char *marker_limit;
    shcprep_macro_param *following;
#else
    shcprep_macro_param *following;
#if SHC_VC4 && SHC_RELEASE == 5028
    int error;
#elif !SHC_VC4 || SHC_RELEASE != 5103
    char *marker_limit;
#endif
#endif

#if SHC_RELEASE != 5028
    SHCPREP_ACQUIRE_EXP(expanded);
    SHCPREP_ACQUIRE_EXP(original);
    SHCPREP_ACQUIRE_EXP(nested);
    // The original allocates a fourth buffer and never uses its bytes.
    SHCPREP_ACQUIRE_EXP(unused);
#endif
    error = 0;
    empty = 0;
    exp = expanded;
    exp_start = expanded;
    exp_limit = expanded + SHCPREP_EXP_TEXT_MAX;
    raw = original;
    raw_start = original;
    raw_limit = original + SHCPREP_EXP_TEXT_MAX;
    capture = g_macro_arg_out;
    first = 0;
    last = 0;
    param = def->params;
    count = 0;
    depth = 0;
    copy_dwords(def, &call, sizeof(call) / 4);

    // The name stands alone unless lookahead finds '('. Across a line
    // break the saved position moves to the following line.
    pos = scan;
    // error is still 0. VC4.1, VC4.0 and VC6 each store it again here
    // only with this second clear.
    error = 0;
    line = g_tok_line_no;
    next = SCAN_ARGUMENT(pos, SHCPREP_FIND_MACROS, 1);
    while (tok.sidc == SHCPREP_EXPANSION_END) {
        next = SCAN_ARGUMENT(next, SHCPREP_FIND_MACROS, 1);
    }
    if (line < g_tok_line_no) {
        pos = next - tok.len;
    }
    scan = pos;
    if (tok.sidc == SHCPREP_NEWLINE && g_exp_one_line == 0) {
        pop_finished_macros(next + 1, buffer);
        next =
            read_next_macro_line(next, &tok, 0, 0, 0, 0, 0, &error, 0, buffer);
        if (next == 0) {
            if (buffer == g_input_line_buf) {
                next = g_line_ptr;
            } else {
                next = buffer + SHCPREP_EXP_TEXT_MAX;
            }
            scan = next;
        } else {
            scan = next - tok.len;
        }
        g_exp_list_mark = SHCPREP_LIST_EXPANDED;
    }
    if (tok.delc == SHCPREP_LPAREN) {
        pop_finished_macros(next, buffer);
        depth = 1;
        FIRST_ARGUMENT_TOKEN(next);
        if (tok.sidc == SHCPREP_NEWLINE) {
            if (g_exp_one_line == 0) {
                pop_finished_macros(pos + 1, buffer);
                pos = read_next_macro_line(pos, &tok, 0, 0, 0, 0, 0, &error,
                                           g_arg_unexpanded, buffer);
                if (pos == 0) {
                    if (buffer == g_input_line_buf) {
                        pos = g_line_ptr;
                    } else {
                        pos = buffer + SHCPREP_EXP_TEXT_MAX;
                    }
                }
            } else {
                g_arg_eof_abort_flag = 1;
            }
        }
        if (g_macro_arg_src) {
            if (g_macro_arg_out + (pos - tok.len - g_macro_arg_src) >=
                g_macro_arg_buf + SHCPREP_EXP_TEXT_MAX) {
                REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
                g_line_overflow_flag = 1;
                error = 1;
            } else {
                stock_strncpy(g_macro_arg_out, g_macro_arg_src,
                              pos - tok.len - g_macro_arg_src);
                g_macro_arg_out += pos - tok.len - g_macro_arg_src;
                *g_macro_arg_out = '\n';
                capture = g_macro_arg_out;
                g_macro_arg_src = pos - tok.len;
            }
        }

        while (depth > 0 && tok.sidc != SHCPREP_NEWLINE && g_eof_flag != 1 &&
               error == 0) {
            if (tok.delc == SHCPREP_LPAREN) {
                exp = append_macro_arg_tok(exp, &tok, exp_limit, &error);
                raw = append_macro_arg_tok(raw, &tok, raw_limit, &error);
                ++depth;
                if (g_arg_unexpanded) {
                    pos = SCAN_ARGUMENT(pos, SHCPREP_NO_MACROS, 0);
                } else {
                    pos = SCAN_ARGUMENT(pos, SHCPREP_FIND_MACROS, 0);
                }
            } else if (tok.delc == SHCPREP_RPAREN && --depth > 0) {
                exp = append_macro_arg_tok(exp, &tok, exp_limit, &error);
                raw = append_macro_arg_tok(raw, &tok, raw_limit, &error);
                if (g_arg_unexpanded) {
                    pos = SCAN_ARGUMENT(pos, SHCPREP_NO_MACROS, 0);
                } else {
                    pos = SCAN_ARGUMENT(pos, SHCPREP_FIND_MACROS, 0);
                }
            } else if (tok.varc == SHCPREP_WORD_MACRO) {
                // A nested call consumes more than its name. Replay just
                // this call's part of the capture with lookup disabled.
                if (g_macro_arg_src == 0) {
                    raw = append_macro_arg_tok(raw, &tok, raw_limit, &error);
                    g_macro_arg_src = pos;
                    g_macro_arg_out = g_macro_arg_buf;
                } else if (g_macro_arg_out + (pos - g_macro_arg_src) >=
                           g_macro_arg_buf + SHCPREP_EXP_TEXT_MAX) {
                    REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
                    g_line_overflow_flag = 1;
                    error = 1;
                } else {
                    stock_strncpy(g_macro_arg_out, g_macro_arg_src,
                                  pos - g_macro_arg_src);
                    g_macro_arg_out += pos - g_macro_arg_src;
                    *g_macro_arg_out = '\n';
                    g_macro_arg_src = pos;
                    capture = g_macro_arg_out - tok.len;
                }
                if (error == 0) {
                    hidden = SHCPREP_IS_HIDE_MARKER(pos);
                    pop_finished_macros(pos, buffer);
                    pos = expand_macro_arg_recursive(
                        pos, nested, &tok, nested + SHCPREP_EXP_TEXT_MAX,
                        buffer, &error);
                    replay = capture == 0 ? g_macro_arg_buf : capture;
                    while (replay < g_macro_arg_out) {
                        replay = scan_token(replay, &tok, SHCPREP_NO_MACROS,
                                            SHCPREP_SCAN_SPELLING);
                        raw =
                            append_macro_arg_tok(raw, &tok, raw_limit, &error);
                    }
                    if (hidden == 1) {
                        stock_strncpy(raw, g_hide_marker, SHCPREP_MARK_LEN);
                        raw += SHCPREP_MARK_LEN;
                    }
                    capture = g_macro_arg_out;
                }
                if (capture == 0) {
                    g_macro_arg_src = 0;
                    g_macro_arg_buf[0] = '\0';
                    g_macro_arg_out = 0;
                }
                if (error == 0) {
                    if (exp + strlen(nested) <= exp_limit) {
                        stock_strncpy(exp, nested, strlen(nested));
                        exp += strlen(nested);
                    } else {
                        REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
                        g_line_overflow_flag = 1;
                        error = 1;
                    }
                    pos = SCAN_ARGUMENT(pos, SHCPREP_FIND_MACROS, 0);
                }
            } else if ((depth == 1 && tok.delc == SHCPREP_COMMA) ||
                       depth == 0) {
                if (depth == 0 && exp == exp_start && count == 0) {
                    empty = 1;
                } else {
                    ++count;
                    if (count > SHCPREP_MACRO_PARAM_LIMIT) {
                        REPORT(SHCPREP_MSG_TOO_MANY_PARAMS);
                        abort_listing_line(SHC_STAGE_STATUS_FATAL);
                    }
                }
                if (param) {
                    // Strip trailing spaces, then trailing end markers.
                    // Spaces that the second pass exposes stay. Each
                    // loop spares the first byte, so a lone space or a
                    // lone end marker also stays.
#if SHC_VC4 && SHC_RELEASE == 5103
                    // VC4.1 builds R03's original only with both bounds of
                    // exp computed in their loops' tests. Through
                    // space_limit or marker_limit, it reverses the
                    // operands of the trim loops' comparisons.
                    while (exp > exp_start + 1 && exp[-1] == ' ') {
#else
                    space_limit = exp_start + 1;
                    while (exp > space_limit && exp[-1] == ' ') {
#endif
                        --exp;
                    }
                    raw_space = raw_start + 1;
                    while (raw > raw_space && raw[-1] == ' ') {
                        --raw;
                    }
#if SHC_VC4 && SHC_RELEASE == 5103
                    while (exp > exp_start + SHCPREP_MARK_LEN &&
                           ENDS_IN_MARKER(exp)) {
#else
                    marker_limit = exp_start + SHCPREP_MARK_LEN;
                    while (exp > marker_limit && ENDS_IN_MARKER(exp)) {
#endif
                        exp -= SHCPREP_MARK_LEN;
                    }
#if SHC_VC4 && SHC_RELEASE == 5101
                    raw_marker = raw_start + SHCPREP_MARK_LEN;
                    while (raw > raw_marker && ENDS_IN_MARKER(raw)) {
#else
                    while (raw > raw_start + SHCPREP_MARK_LEN &&
                           ENDS_IN_MARKER(raw)) {
#endif
                        raw -= SHCPREP_MARK_LEN;
                    }
                    NEW_ARGUMENT();
                    arg->exp_text = exp_start;
                    arg->raw_text = raw_start;
                    exp_start = exp;
                    raw_start = raw;
                    LINK_ARGUMENT();
                }
                if (depth > 0) {
                    FIRST_ARGUMENT_TOKEN(pos);
                }
            } else {
                exp = append_macro_arg_tok(exp, &tok, exp_limit, &error);
                raw = append_macro_arg_tok(raw, &tok, raw_limit, &error);
                if (g_arg_unexpanded) {
                    if (SHCPREP_IS_HIDE_MARKER(pos)) {
                        stock_strncpy(raw, g_hide_marker, SHCPREP_MARK_LEN);
                        raw += SHCPREP_MARK_LEN;
                        pos += SHCPREP_MARK_LEN;
                    }
                    pos = SCAN_ARGUMENT(pos, SHCPREP_NO_MACROS, 0);
                } else {
                    pos = SCAN_ARGUMENT(pos, SHCPREP_FIND_MACROS, 0);
                }
            }

            if (tok.sidc == SHCPREP_NEWLINE && error == 0) {
                if (g_exp_one_line == 0) {
                    pop_finished_macros(pos + 1, buffer);
                    pos = read_next_macro_line(pos, &tok, 1, &exp, &exp_limit,
                                               &raw, &raw_limit, &error,
                                               g_arg_unexpanded, buffer);
                    if (pos == 0) {
                        if (buffer == g_input_line_buf) {
                            pos = g_line_ptr;
                        } else {
                            pos = buffer + SHCPREP_EXP_TEXT_MAX;
                        }
                    }
                } else {
                    g_arg_eof_abort_flag = 1;
                }
            }
            if (error) {
                while (tok.sidc != SHCPREP_NEWLINE && g_eof_flag != 1) {
                    pos = scan_token(pos, &tok, SHCPREP_FIND_MACROS,
                                     SHCPREP_SCAN_SPELLING);
                    while (tok.sidc == SHCPREP_SPACE) {
                        pos = scan_token(pos, &tok, SHCPREP_FIND_MACROS,
                                         SHCPREP_SCAN_SPELLING);
                    }
                }
            }
        }

        if (count != def->param_cnt && (def->param_cnt != 1 || empty != 1)) {
            error = 1;
        }
        if (g_arg_eof_abort_flag == 0) {
            g_exp_list_mark = SHCPREP_LIST_EXPANDED;
        }
    } else {
        pos = scan;
        *unexpanded = 1;
    }

    if (!*unexpanded) {
        if (error == 1 && depth == 0) {
            REPORT(SHCPREP_MSG_ARGUMENT_COUNT);
            while (param) {
                NEW_ARGUMENT();
                arg->exp_text = exp_start;
                exp_start = exp;
                arg->raw_text = raw_start;
                raw_start = raw;
                LINK_ARGUMENT();
            }
        }
        call.params = first;
        if (depth) {
            *out = '\0';
            REPORT(SHCPREP_MSG_SYNTAX);
            if (g_arg_eof_abort_flag == 1) {
                stock_strncpy(out, def->back.bucket->name,
                              def->back.bucket->name_len);
                out[def->back.bucket->name_len] = '(';
                out[def->back.bucket->name_len + 1] = '\0';
                *unexpanded = 1;
            }
        } else if (def->param_cnt == 0) {
            expand_object_macro(out, def);
        } else if (def->body) {
            substitute_macro_params(out, &call, expanded, limit);
        } else {
            *out = '\0';
        }
        binding = first;
        while (binding) {
            following = binding->next;
            stock_free(binding);
            binding = following;
        }
    } else {
        stock_strncpy(out, def->back.bucket->name, def->back.bucket->name_len);
        out[def->back.bucket->name_len] = '\0';
    }
#if SHC_RELEASE != 5028
    stock_free(expanded);
    stock_free(original);
    stock_free(nested);
    stock_free(unused);
#endif
    g_func_macro_unexpanded = *unexpanded;
    return pos;
}
#if SHC_VC4 && SHC_RELEASE < 5031
#undef raw_space
#endif
