// A macro call's arguments, scanned and expanded on their own.
// push_macro_arg_to_buf serves expansion but stays here. In expand.c, VC4.1
// builds R32's original only with counts of names that break
// dispatch_macro_expand and pop_finished_macros.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

#include <stddef.h>

// Advance pos to the newline or NUL, which count leaves out. VC6 builds R04 to
// R13 only with each byte read into ch. Without ch, VC6 indexes from pos by
// count instead of advancing pos. VC4.1 builds R26, R32, R01 and R03 only
// without ch, and VC4.0 builds R28 only without it. They then compare each
// byte in memory. With ch, they load each byte into CL first.
#if SHC_VC6
#define COUNT_TO_END(pos, count)                                               \
    do {                                                                       \
        char ch;                                                               \
                                                                               \
        (count) = 0;                                                           \
        ch = *(pos);                                                           \
        while (ch != '\n' && ch) {                                             \
            ch = *++(pos);                                                     \
            ++(count);                                                         \
        }                                                                      \
    } while (0)
#else
#define COUNT_TO_END(pos, count)                                               \
    do {                                                                       \
        (count) = 0;                                                           \
        while (*(pos) != '\n' && *(pos)) {                                     \
            ++(pos);                                                           \
            ++(count);                                                         \
        }                                                                      \
    } while (0)
#endif

#define SKIP_TO_END(pos)                                                       \
    while (*(pos) != '\n' && *(pos)) {                                         \
        ++(pos);                                                               \
    }

char *SHC_CDECL scan_macro_arg_token(char *pos, shcprep_token *tok, int mode,
                                     int kw_suppress, char *buffer,
                                     int skip_space, int *error)
{
    int line;
    int saved;
    int written;
    ptrdiff_t len;
    const char *end;
    char *prefix;

    len = 0;
    prefix = 0;
    saved = 0;
    written = 0;
    g_comment_newline_flag = 0;
    line = g_tok_line_no;
    do {
        // A comment can span several lines. The first refill would
        // destroy the bytes the raw copy still needs. The original tests
        // for newline before testing for '/'.
        if (saved == 0 && line == g_tok_line_no && *pos != '\n' &&
            *pos == '/' && pos[1] == '*' && g_macro_arg_src) {
            saved = 1;
            len = pos - g_macro_arg_src;
            if (len < 0) {
                len = 0;
            }
            prefix = stock_malloc(len + 1);
            CHECK_SPACE(prefix);
            stock_strncpy(prefix, g_macro_arg_src, len);
            prefix[len] = '\0';
        }
        pos = scan_token(pos, tok, mode, kw_suppress);
        if (g_comment_newline_flag) {
            if (g_macro_arg_src) {
                g_macro_arg_src = pos;
            }
            if (g_eof_flag == 1) {
                if (buffer != g_input_line_buf) {
                    pos = buffer + SHCPREP_EXP_TEXT_MAX;
                    g_macro_span->src_pos = pos;
                    g_macro_span->buf_pos = pos;
                }
                if (g_macro_arg_src) {
                    g_macro_arg_src = pos;
                }
                tok->len = 0;
            }
            if (written == 0 && g_macro_arg_src && g_eof_flag != 1) {
                if (g_macro_arg_out + len >=
                    g_macro_arg_buf + SHCPREP_EXP_TEXT_MAX) {
                    g_line_overflow_flag = 1;
                    REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
                    *error = 1;
                } else {
                    stock_strncpy(g_macro_arg_out, prefix, len);
                    g_macro_arg_out += len;
                    *g_macro_arg_out++ = ' ';
                }
                written = 1;
            }

            if (buffer != g_input_line_buf && g_eof_flag != 1) {
                // The expansion buffer already has a newline.
                end = pos;
                len = 0;
                while (*end != '\n' && *end) {
                    ++end;
                    ++len;
                }
                g_comment_newline_ptr -= len;
                stock_strncpy(g_comment_newline_ptr, pos, len);
                g_macro_span->src_pos = pos;
                g_macro_span->buf_pos = g_comment_newline_ptr;
                pos = g_comment_newline_ptr;
                if (g_macro_arg_src) {
                    g_macro_arg_src = pos;
                }
            }
            g_comment_newline_flag = 0;
            g_tok_file_id = tok->file_no;
            g_tok_line_no = tok->line_no;
            g_tok_list_no = tok->list_no;
        }
    } while (skip_space && tok->sidc == SHCPREP_SPACE && g_eof_flag != 1 &&
             !*error);
    if (prefix) {
        stock_free(prefix);
    }
    return pos;
}

char *SHC_CDECL read_next_macro_line(char *pos, shcprep_token *tok, int collect,
                                     char **expanded, char **expanded_limit,
                                     char **raw, char **raw_limit, int *error,
                                     short unexpanded, char *buffer)
{
    int status;
    int crossed;
    shcprep_token space;
    int len;

    crossed = 0;
    while (tok->sidc == SHCPREP_NEWLINE && g_line_overflow_flag == 0) {
        if (g_macro_arg_src && !*error) {
            if (g_macro_arg_out + (tok->text - g_macro_arg_src) >=
                g_macro_arg_buf + SHCPREP_EXP_TEXT_MAX) {
                *error = 1;
            } else {
                stock_strncpy(g_macro_arg_out, g_macro_arg_src,
                              tok->text - g_macro_arg_src);
                g_macro_arg_out += tok->text - g_macro_arg_src;
                *g_macro_arg_out++ = ' ';
            }
            if (buffer == g_input_line_buf) {
                g_macro_arg_src = g_input_line_buf;
            } else {
                g_macro_arg_src = buffer + SHCPREP_EXP_TEXT_MAX;
            }
        }
        crossed = 1;
        if (g_eof_flag != 1) {
            if (g_cmn_info->list_flags & SHC_LIST_EXPANSION) {
                emit_source_listing_line(tok->text, 1, g_tok_line_no,
                                         SHCPREP_LIST_EXPANDED, g_tok_list_no);
            } else if (g_cmn_info->cpp_info->preprocessor == 1) {
                // Lookahead for '(' can join a bare name to the next line.
                // That line writes the newline again. At EOF the .pp file
                // can lose the name altogether.
                emit_pp_raw_line(g_str_newline, 1, 1, SHCPREP_PP_TEXT);
            }
            status = read_logical_line();
            if (buffer == g_input_line_buf) {
                pos = g_line_ptr;
            } else {
                ++pos;
                len = status == -1 ? 1 : (int)strlen(g_line_ptr);
                pos -= len;
                stock_strncpy(pos, g_line_ptr, len);
                g_macro_span->src_pos = g_input_line_buf;
                g_macro_span->buf_pos = pos;
                if (g_macro_arg_src) {
                    g_macro_arg_src = pos;
                }
            }
            if (status) {
                pos = 0;
                break;
            }
            // Lookahead discards spaces. Collection needs both spellings
            // to keep them, even when this argument skips macro lookup.
            // The originals have a call for each case. With one call that
            // passes unexpanded and !collect, VC4.1 is 34 bytes short, and VC6
            // is 72 bytes short.
            if (collect) {
                if (unexpanded) {
                    pos = scan_macro_arg_token(pos, tok, SHCPREP_NO_MACROS,
                                               SHCPREP_SCAN_SPELLING, buffer, 0,
                                               error);
                } else {
                    pos = scan_macro_arg_token(pos, tok, SHCPREP_FIND_MACROS,
                                               SHCPREP_SCAN_SPELLING, buffer, 0,
                                               error);
                }
            } else if (unexpanded) {
                pos = scan_macro_arg_token(pos, tok, SHCPREP_NO_MACROS,
                                           SHCPREP_SCAN_SPELLING, buffer, 1,
                                           error);
            } else {
                pos = scan_macro_arg_token(pos, tok, SHCPREP_FIND_MACROS,
                                           SHCPREP_SCAN_SPELLING, buffer, 1,
                                           error);
            }
            g_tok_file_id = tok->file_no;
            g_tok_line_no = tok->line_no;
            g_tok_list_no = tok->list_no;
        } else {
            pos = 0;
            break;
        }
    }
    if (crossed && collect) {
#if !defined(_MSC_VER)
        // The original reads the unset length, then replaces it with 1.
        space.len = 1;
#endif
        space.sidc = SHCPREP_SPACE;
        *expanded =
            append_macro_arg_tok(*expanded, &space, *expanded_limit, error);
        *raw = append_macro_arg_tok(*raw, &space, *raw_limit, error);
    }
    return pos;
}

char *SHC_CDECL append_macro_arg_tok(char *dst, const shcprep_token *tok,
                                     char *limit, int *error)
{
    int bytes;

    if (!*error) {
        bytes = tok->len;
        if (tok->sidc == SHCPREP_SPACE) {
            bytes = 1;
        }
        if (dst + bytes > limit) {
            REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
            *error = 1;
            bytes = 0;
            g_line_overflow_flag = 1;
        }
        if (tok->sidc == SHCPREP_SPACE) {
            for (; bytes > 0; --bytes) {
                stock_strncpy(dst, " ", 1);
                ++dst;
            }
        } else {
            stock_strncpy(dst, tok->text, bytes);
        }
        return dst + bytes;
    }
#if !defined(_MSC_VER)
    return dst;
#endif
}

void SHC_CDECL push_macro_arg_to_buf(const char *text,
                                     unsigned short invocation_col)
{
#if SHC_VC4 && SHC_RELEASE == 5026
    // VC4.1 builds R26's original only with len declared before start. That
    // keeps start in EDI and len in ESI. In the default order, VC4.1
    // exchanges the two registers.
    int len;
    char *start;
#else
    char *start;
    int len;
#endif

    if (g_macro_span->buf_pos < g_exp_buf_ptr) {
        if (g_macro_span->active == 1) {
            g_macro_span->src_pos += g_exp_buf_ptr - g_macro_span->buf_pos;
            g_macro_span->invocation_col = invocation_col;
        }
        g_macro_span->buf_pos = g_exp_buf_ptr;
        g_macro_span->active = 1;
    }
#if SHC_VC4
    // VC4.1 builds R26 to R03 only with the destination computed from
    // g_exp_buf_ptr after the scan. It then subtracts the extra byte with
    // DEC. Saving the pointer first loads it before the scan and folds
    // that byte into the length. VC6 builds R04 to R13 only from the saved
    // pointer. Computed after the scan, the space's address becomes
    // [ESI+EDI], not [EDI+ESI].
    len = strlen(text);
    start = g_exp_buf_ptr - len - 1;
#else
    start = g_exp_buf_ptr;
    len = (int)strlen(text);
    start -= len + 1;
#endif
    if (start >= g_exp_pool_buf) {
        stock_strncpy(start, text, len);
        start[len] = ' ';
        g_exp_buf_ptr = start;
    } else {
        REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
        g_line_overflow_flag = 1;
    }
}

int SHC_CDECL append_macro_chunk(char *dst, const char *src, int len,
                                 int *error, int used)
{
    int copied;

    if (used + len < SHCPREP_EXP_TEXT_MAX) {
        stock_strncpy(dst, src, len);
        copied = len;
    } else {
        *error = 1;
        copied = 0;
    }
    return copied;
}

char *SHC_CDECL expand_macro_arg_recursive(char *scan, char *out,
                                           shcprep_token *tok, char *limit,
                                           char *buffer, int *error)
{
    shcprep_token current;
    int rescanned;
    // VC4.0 builds R28's original only with input declared after space. It
    // then compares pos in EBP with input in EDI. Declared here, input
    // reverses the comparisons throughout the rescan.
#if !SHC_VC4 || SHC_RELEASE != 5028
    char *input;
#endif
    char *end;
    shcprep_macro_span saved;
    int depth;
    // VC4.0 builds R28's original, and VC4.1 R03's, only with line and
    // nested_line declared in these places. Each comparison of them with
    // g_tok_line_no then takes the global as its first operand. VC4.1
    // builds R01's only in the default places, which put the local first.
    // VC4.1 in R26 and R32 and VC6 build either.
#if SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE == 5103)
    int nested_line;
#else
    int expanded;
#endif
    int from_body;
    char *start;
    SHCPREP_EXP_BUFFER(work);
#if SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE == 5103)
    int skip;
    int expanded;
#else
    int line;
    int nested_line;
#endif
#if SHC_RELEASE == 5028
    char raw[SHCPREP_EXP_BUF_SIZE];
    char replacement[SHCPREP_EXP_BUF_SIZE];
#elif SHC_VC4
    // VC4.1 builds R26, R32, R01 and R03 only with these three buffer
    // pointers in one struct. Separate pointers move their stack slots and
    // the ones after them. VC6 builds R04 to R13 only with separate
    // pointers, since the struct adds a word to its frame.
    struct {
        char *capture;
        char *result;
        char *newline;
    } buffers;
#define raw buffers.capture
#define replacement buffers.result
#else
    char *raw;
    char *replacement;
#endif
    short unexpanded;
    char space;
#if SHC_VC4 && SHC_RELEASE == 5028
    char *input;
#endif
    // VC6 builds R04 to R13 only with the cursor kept in out. A separate
    // cursor adds a word to its frame. VC4.1 builds R26, R32, R01 and R03
    // only with the separate cursor. Through out, it exchanges ECX and EDX
    // where it scans the caller's text to its end. VC4.0 in R28 builds
    // either.
#if SHC_VC6
#define cursor out
#else
    char *cursor;
#endif
    char *pos;
    char *p;
#if SHC_VC4
    char *first;
#endif
    int used;
#if SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE == 5103)
    int line;
#else
    int skip;
#endif
    int len;
#if SHC_VC4
    int marker;
#endif

    space = ' ';
    SHCPREP_ACQUIRE_EXP(replacement);
    SHCPREP_ACQUIRE_EXP(work);
    SHCPREP_ACQUIRE_EXP(raw);
    copy_dwords(g_macro_span, &saved, sizeof(saved) / 4);
    g_macro_span->invocation_col = tok->attr;
    *error = 0;
    end = replacement + SHCPREP_EXP_TEXT_MAX;
    copy_dwords(tok, &current, sizeof(current) / 4);
#if SHC_VC4 && SHC_RELEASE != 5028
    buffers.newline = work + SHCPREP_EXP_TEXT_MAX;
    start = buffers.newline;
    *buffers.newline = '\n';
#else
    start = work + SHCPREP_EXP_TEXT_MAX;
    *start = '\n';
#endif
#if !defined(_MSC_VER)
    // With no replacement the rescan stops at this newline before it
    // can read input. VC6 leaves input unset in that case.
    input = start;
#endif
    unexpanded = 0;
    line = g_tok_line_no;
    scan = dispatch_macro_expand(scan, replacement, &current, &expanded, end,
                                 buffer, &unexpanded);
    used = (int)(scan - g_macro_arg_src);
    if (g_macro_arg_out + used >= g_macro_arg_buf + SHCPREP_EXP_TEXT_MAX) {
        *error = 1;
        REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
        g_line_overflow_flag = 1;
        *g_macro_arg_out = '\n';
        return scan;
    }
    if (!SHCPREP_IS_HIDE_MARKER(g_macro_arg_src)) {
        stock_strncpy(g_macro_arg_out, g_macro_arg_src, used);
        g_macro_arg_out += used;
    }

    // A nested call reuses both capture cursors and the entire buffer.
    // Save through the byte at the write cursor.
    used = (int)(g_macro_arg_out - g_macro_arg_buf) + 1;
    c_memmove(raw, g_macro_arg_buf, used);
#if SHC_VC4
    first = g_macro_arg_src;
#endif
    g_macro_arg_out = 0;
    g_macro_arg_src = 0;
    g_macro_arg_buf[0] = '\0';
    if (expanded == 1) {
        if (unexpanded == 0) {
            // input divides the replacement from the caller's text.
            // The span can start even later when this call itself
            // came from another replacement.
            p = scan;
            SKIP_TO_END(p);
            if (SHCPREP_IN_INPUT_LINE(scan)) {
                g_macro_span->src_pos = scan;
#if SHC_VC4 && SHC_RELEASE == 5101
            } else {
                // VC4.1 builds R01's original only with anchor. It then tests
                // the buffer position in EAX against scan. Without anchor,
                // VC4.1 tests scan first.
                char *anchor = g_macro_span->buf_pos;

                if (anchor < scan) {
                    g_macro_span->src_pos += scan - anchor;
                }
#else
            } else if (g_macro_span->buf_pos < scan) {
                g_macro_span->src_pos += scan - g_macro_span->buf_pos;
#endif
            }
            len = (int)(p - scan);
#if SHC_VC4
            // VC4.1 builds R26, R32, R01 and R03, and VC4.0 R28, only with the
            // caller's text copied through input, which they keep in EDI.
            // Lowering start first puts the new start in a stack slot and adds
            // 20 or 21 bytes. VC6 builds R04 to R13 only by lowering start
            // first.
#if SHC_RELEASE == 5028
            input = work + SHCPREP_EXP_TEXT_MAX - len;
#else
            input = buffers.newline - len;
#endif
            stock_strncpy(input, scan, len);
            push_macro_hide_entry(&current, input, work);
#else
            start -= len;
            stock_strncpy(start, scan, len);
            push_macro_hide_entry(&current, start, work);
            input = start;
#endif
            if (g_macro_span->active == 0 ||
                (g_macro_span->active == 1 && g_macro_span->buf_pos < scan)) {
                g_macro_span->buf_pos = input;
            } else {
#if SHC_VC4 && SHC_RELEASE == 5028
                // VC4.0 builds R28's original, which counts in ECX, only with
                // offset declared first. With boundary first, VC4.0 counts in
                // EDX.
                int offset;
                char **boundary = &g_macro_span->buf_pos;
#else
                // VC4.1 builds R01's and R03's originals only with buf_pos
                // reached through boundary. That keeps boundary in ECX and
                // the count in EDX. With buf_pos read and written directly,
                // VC4.1 exchanges the two registers. VC4.1 in R26, which R32
                // shares, and VC6 build either.
                char **boundary = &g_macro_span->buf_pos;
                int offset;
#endif

                p = *boundary;
                COUNT_TO_END(p, offset);
                *boundary = work + SHCPREP_EXP_TEXT_MAX - offset;
            }
            g_macro_span->active = 1;
            start = prepend_macro_expansion(input, replacement, work);
            cursor = out;
        } else {
            unexpanded = 0;
            if (out + current.len + 1 <= limit) {
                cursor = out;
                stock_strncpy(cursor, current.text, current.len);
                cursor += current.len;
                if (g_tok_line_no > line) {
                    *cursor++ = ' ';
                }
            } else {
                cursor = out;
                REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
                g_line_overflow_flag = 1;
            }
#if SHC_VC4
            // VC4.1 builds R26, R32, R01 and R03, and VC4.0 R28, only
            // with start reloaded through volatile. With a plain load,
            // VC4.1 moves its stack slots, and VC4.0 adds an LEA that
            // recomputes start.
            input = *(char *volatile *)&start;
#endif
        }
    } else {
        cursor = out;
        stock_strncpy(cursor, current.text, current.len);
        cursor += current.len;
        stock_strncpy(cursor, g_hide_marker, SHCPREP_MARK_LEN);
        cursor += SHCPREP_MARK_LEN;
#if SHC_VC4
        // Every path leaves input at start. On a hide marker, VC4.1 in R26,
        // R32, R01 and R03 and VC4.0 in R28 load start into EDI twice. One load
        // comes before the branch on the marker's second byte, and one after
        // it. Without volatile, VC4.1 loses that branch and the second load.
        // VC4.0 instead recomputes start with an LEA in both places. Qualifying
        // start itself costs VC4.1 another stack word.
        if ((unsigned char)first[0] == SHCPREP_HIDE_MARK_LEAD) {
            marker = first[1];
            first = input = *(char *volatile *)&start;
            if (marker != SHCPREP_MARK_TRAIL) {
                input = first;
                goto rescan;
            }
        }
        input = *(char *volatile *)&start;
#endif
    }

#if SHC_VC4
rescan:
#endif
    pos =
        scan_token(start, &current, SHCPREP_FIND_MACROS, SHCPREP_SCAN_SPELLING);
    pop_finished_macros(pos, work);
    depth = 0;
    rescanned = 0;
    // The saved copy includes the byte at the write cursor. The raw
    // spelling ends just before it.
    --used;
    while (current.sidc != SHCPREP_NEWLINE && !*error) {
        // A comma produced by a replacement stays in this argument.
        if (depth == 0 &&
            (current.delc == SHCPREP_COMMA || current.delc == SHCPREP_RPAREN) &&
            pos > input) {
            break;
        }
        rescanned = 1;
        if (current.varc == SHCPREP_WORD_MACRO) {
            unexpanded = 0;
            g_macro_arg_buf[0] = '\0';
            g_macro_arg_src = pos;
            g_macro_arg_out = g_macro_arg_buf;
            while (g_macro_arg_src < input && *g_macro_arg_src == ' ') {
                ++g_macro_arg_src;
            }
            // A function name can take arguments across the boundary.
            // Skip the part of the capture supplied by the replacement.
            if (g_macro_arg_src < input) {
                from_body = 1;
                skip = (int)(g_macro_span->buf_pos - g_macro_arg_src);
            } else {
                from_body = 0;
                skip = 0;
            }
            if (pos > input) {
                used += append_macro_chunk(raw + used, current.text,
                                           current.len, error, used);
            }
            nested_line = g_tok_line_no;
            pos = dispatch_macro_expand(pos, replacement, &current, &expanded,
                                        end, work, &unexpanded);
            if (g_tok_line_no > nested_line) {
                input = g_macro_span->buf_pos;
                len = (int)(g_macro_arg_out - g_macro_arg_buf);
                if (from_body == 1) {
                    len -= skip;
                }
                used += append_macro_chunk(raw + used, g_macro_arg_buf + skip,
                                           len, error, used);
                len = (int)(pos - g_macro_arg_src);
                if (!*error) {
                    used += append_macro_chunk(raw + used, g_macro_arg_src, len,
                                               error, used);
                }
            } else if (pos > input) {
                if (g_macro_arg_src > input && from_body == 0) {
                    len = (int)(g_macro_arg_out - g_macro_arg_buf);
                    used += append_macro_chunk(raw + used, g_macro_arg_buf, len,
                                               error, used);
                    len = (int)(pos - g_macro_arg_src);
                    if (!*error) {
                        used += append_macro_chunk(raw + used, g_macro_arg_src,
                                                   len, error, used);
                    }
                } else {
                    len = (int)(pos - input);
                    used +=
                        append_macro_chunk(raw + used, input, len, error, used);
                }
            }

            pop_finished_macros(pos, work);
            if (expanded == 1) {
                push_macro_hide_entry(&current, pos, work);
                if (unexpanded == 0) {
                    if (input < pos) {
                        input = pos;
                        if (g_macro_span->buf_pos < pos) {
                            g_macro_span->src_pos +=
                                pos - g_macro_span->buf_pos;
                            g_macro_span->buf_pos = pos;
                        }
                        g_macro_span->invocation_col = current.attr;
                    }
                    pos = prepend_macro_expansion(pos, replacement, work);
                } else if (cursor + current.len + 1 <= limit) {
                    stock_strncpy(cursor, current.text, current.len);
                    cursor += current.len;
                    if (g_tok_line_no > nested_line) {
                        *cursor++ = ' ';
                    }
                } else {
                    *error = 1;
                    g_line_overflow_flag = 1;
                }
            } else if (cursor + current.len + SHCPREP_MARK_LEN <= limit) {
                stock_strncpy(cursor, current.text, current.len);
                cursor += current.len;
                stock_strncpy(cursor, g_hide_marker, SHCPREP_MARK_LEN);
                cursor += SHCPREP_MARK_LEN;
            } else {
                *error = 1;
                g_line_overflow_flag = 1;
            }
        } else {
            if (current.sidc == SHCPREP_SPACE) {
                current.len = 1;
                current.text = &space;
            }
            if (cursor + current.len <= limit) {
                stock_strncpy(cursor, current.text, current.len);
                cursor += current.len;
                if (pos > input) {
                    used += append_macro_chunk(raw + used, current.text,
                                               current.len, error, used);
                }
            } else {
                *error = 1;
                g_line_overflow_flag = 1;
            }
        }

        if (current.delc == SHCPREP_LPAREN && pos > input) {
            ++depth;
        } else if (current.delc == SHCPREP_RPAREN && pos > input) {
            --depth;
        }
        if (g_macro_span->buf_pos <= pos) {
#if SHC_VC4 && SHC_RELEASE != 5028
            scan_token(buffers.newline, &current, SHCPREP_FIND_MACROS,
                       SHCPREP_SCAN_SPELLING);
#else
            scan_token(work + SHCPREP_EXP_TEXT_MAX, &current,
                       SHCPREP_FIND_MACROS, SHCPREP_SCAN_SPELLING);
#endif
        } else {
            pos = scan_token(pos, &current, SHCPREP_FIND_MACROS,
                             SHCPREP_SCAN_SPELLING);
        }
        pop_finished_macros(pos, work);
    }
    // scan_token consumed the delimiter. The argument collector still
    // needs it to tell the last argument from the others.
    if (current.delc == SHCPREP_COMMA || current.delc == SHCPREP_RPAREN) {
        --pos;
    }

    // The caller resumes at the same distance from its line end. Copy
    // the unread text back when the caller has its own rescan buffer.
    if (rescanned == 1 && !*error) {
        len = (int)(work + SHCPREP_EXP_TEXT_MAX + 1 - pos);
        if (SHCPREP_IN_INPUT_LINE(scan)) {
            p = g_input_line_buf;
            SKIP_TO_END(p);
            ++p;
            scan = p - len;
        } else {
            p = scan;
            SKIP_TO_END(p);
            ++p;
            scan = p - len;
            stock_strncpy(scan, pos, len);
            if (saved.active) {
                p = g_macro_span->buf_pos;
                COUNT_TO_END(p, len);
                p = saved.buf_pos;
                SKIP_TO_END(p);
                saved.buf_pos = p - len;
                p = g_macro_span->src_pos;
                SKIP_TO_END(p);
                saved.src_pos = p - len;
            }
        }
    } else if (*error) {
        REPORT(SHCPREP_MSG_MACRO_OVERFLOW);
        g_line_overflow_flag = 1;
        p = g_input_line_buf;
        SKIP_TO_END(p);
        if (saved.active) {
            saved.src_pos = p;
            p = saved.buf_pos;
            SKIP_TO_END(p);
            saved.buf_pos = p;
        }
        if (SHCPREP_IN_INPUT_LINE(scan)) {
            scan = p;
        } else {
            p = scan;
            SKIP_TO_END(p);
            scan = p;
        }
    } else if (saved.active) {
        saved.src_pos = g_macro_span->src_pos;
        saved.buf_pos = g_macro_span->buf_pos;
    }
    pop_finished_macros(pos + 1, work);
    *cursor = '\0';
    c_memmove(g_macro_arg_buf, raw, used);
    g_macro_arg_out = g_macro_arg_buf + used;
    *g_macro_arg_out = '\n';
    g_macro_arg_src = scan;
    copy_dwords(&saved, g_macro_span, sizeof(saved) / 4);
    SHCPREP_RELEASE_EXP(replacement);
    SHCPREP_RELEASE_EXP(work);
    SHCPREP_RELEASE_EXP(raw);
    return scan;
}
#if SHC_VC4 && SHC_RELEASE != 5028
#undef raw
#undef replacement
#endif
#if SHC_VC6
#undef cursor
#endif
