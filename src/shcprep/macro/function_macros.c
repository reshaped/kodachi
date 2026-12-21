// A function-like macro's replacement list, with its arguments put in.
#include "shc_cmn_options.h"
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_pragma.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

#include <ctype.h>

// The original passes a signed char to ctype. The native build's ctype
// functions need an unsigned byte for every character, including 0xff.
#if defined(_MSC_VER)
#define CTYPE_ARG(c) ((int)(c))
#else
#define CTYPE_ARG(c) ((unsigned char)(c))
#endif

// The first two bits describe the left operand of the next paste.
// The last two record the copy that omitted a right hide marker.
#define LEFT_NAME 1
#define LEFT_MARKED 2
#define DROPPED_MARKER 4
#define COPIED_RIGHT 8

#define REPORT_OVERFLOW()                                                      \
    do {                                                                       \
        overflow = 1;                                                          \
        g_line_overflow_flag = 1;                                              \
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,                     \
                             SHCPREP_MSG_MACRO_OVERFLOW, 0);                   \
    } while (0)

void SHC_CDECL substitute_macro_params(char *out, const shcprep_symbol *call,
                                       char *expanded, char *limit)
{
    short quoted;
    int len;
    short consumed;
    short flags;
    short space;
    short overflow;
    unsigned char pasting;
    char *scan;
    char *join;
    char *end;
    char *opening;
    const char *markers;
    shcprep_token tok;
    const shcprep_macro_argument *arg;
    const char *right;
    char *p;
    char *left SHCPREP_NATIVE_INIT(out);
    char quote;
    char *text;

    (void)expanded;
    markers = out;
    flags = 0;
    space = 0;
    overflow = 0;
    pasting = 0;
    join = out;
    scan = call->body;
    scan = scan_token(scan, &tok, SHCPREP_NO_MACROS, SHCPREP_SCAN_SPELLING);
    while (tok.sidc != SHCPREP_NEWLINE && overflow == 0) {
        if (tok.pcdc == SHCPREP_STRINGIZE) {
            scan = scan_token(scan, &tok, SHCPREP_NO_MACROS,
                              SHCPREP_SCAN_SPELLING);
            while (tok.sidc == SHCPREP_SPACE) {
                scan = scan_token(scan, &tok, SHCPREP_NO_MACROS,
                                  SHCPREP_SCAN_SPELLING);
            }
            arg = (const shcprep_macro_argument *)find_macro_param(&tok, call);
            if (arg == 0) {
                REPORT(SHCPREP_MSG_EXPECTED_PARAMETER);
                abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
            }
            text = arg->raw_text;
            while (SHCPREP_IS_END_MARKER(text)) {
                text += SHCPREP_MARK_LEN;
            }
            while (*text == ' ') {
                ++text;
            }
            // Reserve both quotes. An overflow inside the string
            // discards even the opening quote.
            if (out + 2 <= limit) {
                opening = out;
                *out++ = '"';
                while (*text && out <= limit - 1) {
                    if (*text != '"' && *text != '\'') {
                        if (*text == ' ') {
                            if (space) {
                                ++text;
                            } else {
                                *out++ = *text++;
                                space = 1;
                            }
                            continue;
                        } else if (SHCPREP_IS_HIDE_MARKER(text)) {
                            // The originals have an arm for each marker. With
                            // one for both, VC4.1 and VC4.0 are 5 bytes short,
                            // and VC6 is 1 byte short.
                            text += SHCPREP_MARK_LEN;
                        } else if (SHCPREP_IS_END_MARKER(text)) {
                            text += SHCPREP_MARK_LEN;
                        } else {
                            *out++ = *text++;
                        }
                        space = 0;
                    } else {
                        quote = *text == '"' ? '"' : '\'';
                        quoted =
                            measure_stringized_literal(text, quote, &consumed);
                        if (out + quoted > limit - 1) {
                            break;
                        }
                        copy_stringized_literal(out, text, quote, &consumed);
                        out += quoted;
                        text += consumed;
                        space = 0;
                    }
                }
                if (!*text && out <= limit) {
                    *out++ = '"';
                    join = out;
                } else {
                    REPORT_OVERFLOW();
                    out = opening;
                }
            } else {
                REPORT_OVERFLOW();
            }
            pasting = 0;
        } else if (tok.pcdc == SHCPREP_PASTE) {
            pasting = 1;
            out = join;
        } else if ((tok.varc == SHCPREP_WORD_IDENT ||
                    tok.varc == SHCPREP_WORD_MACRO ||
                    tok.varc == SHCPREP_WORD_ALT_OP ||
                    SHCPREP_IS_KEYWORD(tok)) &&
                   (arg = (const shcprep_macro_argument *)find_macro_param(
                        &tok, call)) != 0) {
            // Look ahead for ##. scan stays at the following token so
            // that the main loop will read it again.
            p = scan_token(scan, &tok, SHCPREP_NO_MACROS,
                           SHCPREP_SCAN_SPELLING);
            while (tok.sidc == SHCPREP_SPACE) {
                p = scan_token(p, &tok, SHCPREP_NO_MACROS,
                               SHCPREP_SCAN_SPELLING);
            }
            if (pasting == 0 && tok.pcdc != SHCPREP_PASTE) {
                text = arg->exp_text;
            } else {
                text = arg->raw_text;
                while (SHCPREP_IS_END_MARKER(text)) {
                    text += SHCPREP_MARK_LEN;
                }
                while (*text == ' ') {
                    ++text;
                }
            }

            if (out + strlen(text) <= limit) {
                // A digit on the right leaves LEFT_MARKED set. The
                // next paste can then rewind past that digit.
                if (pasting && (flags & LEFT_NAME)) {
                    if (isalpha(CTYPE_ARG(*text)) || *text == '_') {
                        if (flags & LEFT_MARKED) {
                            flags &= ~LEFT_MARKED;
                            out = left;
                        }
                        right = find_substring(text, g_hide_marker_copy);
                        if (right) {
                            p = text + 1;
                            while (p != right) {
                                if (!isalnum(CTYPE_ARG(*p)) && *p != '_') {
                                    break;
                                }
                                ++p;
                            }
                            if (p == right) {
                                len = (int)(right - text);
                                stock_strncpy(out, text, len);
                                end = out + len;
#if SHC_VC4
                                // An int holds any such length, so the
                                // test never fails. VC4.0 builds R28, and
                                // VC4.1 builds R26, R32, R01 and R03, only
                                // with it. Without it they keep len in a
                                // stack slot, not ESI, and form end with
                                // MOV and ADD, not LEA.
                                if (right - text != len) {
                                    goto overflowed;
                                }
#endif
                                strcpy(end, right + SHCPREP_MARK_LEN);
                                flags |= COPIED_RIGHT | DROPPED_MARKER;
                            }
                        }
                        flags &= ~LEFT_NAME;
                    }
                }

                // The original looks back two bytes even with fewer than
                // two bytes of text. The native build keeps its reads in
                // the argument.
#if defined(_MSC_VER)
                if (tok.pcdc == SHCPREP_PASTE) {
#else
                if (tok.pcdc == SHCPREP_PASTE && *text) {
#endif
                    end = text + strlen(text) - 1;
#if defined(_MSC_VER)
                    if (SHCPREP_IS_HIDE_MARKER(end - 1)) {
#else
                    if (end != text && SHCPREP_IS_HIDE_MARKER(end - 1)) {
#endif
                        flags |= LEFT_NAME | LEFT_MARKED;
                        left = out + strlen(text) - SHCPREP_MARK_LEN;
                    }
                    if (isalnum(CTYPE_ARG(*end)) || *end == '_') {
                        flags |= LEFT_NAME;
                    }
                }
                if (flags & COPIED_RIGHT) {
                    flags &= ~COPIED_RIGHT;
                } else {
                    strcpy(out, text);
                }
                out += strlen(text);
                join = out;
                if (flags & DROPPED_MARKER) {
                    out -= SHCPREP_MARK_LEN;
                    flags &= ~DROPPED_MARKER;
                }
            } else {
                REPORT_OVERFLOW();
            }
            pasting = 0;
        } else if (pasting == 0 || tok.sidc != SHCPREP_SPACE) {
            if (out + tok.len <= limit) {
                stock_strncpy(out, tok.text, tok.len);
                out += tok.len;
                if (tok.sidc != SHCPREP_SPACE) {
                    join = out;
                }
            } else {
#if SHC_VC4
            overflowed:
#endif
                REPORT_OVERFLOW();
            }
            pasting = 0;
        }
        scan = scan_token(scan, &tok, SHCPREP_NO_MACROS, SHCPREP_SCAN_SPELLING);
    }

    *out = '\0';
    while ((markers = find_substring(markers, g_hide_marker_copy)) != 0) {
        markers += SHCPREP_MARK_LEN;
        ++g_hide_marker_cnt;
    }
}

shcprep_macro_param *SHC_CDECL find_macro_param(const shcprep_token *tok,
                                                const shcprep_symbol *def)
{
    shcprep_macro_param *match;
    int len;
    shcprep_macro_param *param;

    match = 0;
    len = tok->len;
    if (len > SHCPREP_MACRO_NAME_LIMIT) {
        len = SHCPREP_MACRO_NAME_LIMIT;
    }
    for (param = def->params; param && match == 0; param = param->next) {
        if (param->name_len == len &&
            stock_strncmp(param->name, tok->text, len) == 0) {
            match = param;
        }
    }
    return match;
}

// Read one token of the definition past any spaces. Leave after at
// the next byte. The saved positions can each point at a space.
#define READ_BODY_TOKEN(from, tok, after)                                      \
    do {                                                                       \
        (after) = scan_token((from), &(tok), SHCPREP_NO_MACROS,                \
                             SHCPREP_SCAN_SPELLING);                           \
        while ((tok).sidc == SHCPREP_SPACE) {                                  \
            (after) = scan_token((after), &(tok), SHCPREP_NO_MACROS,           \
                                 SHCPREP_SCAN_SPELLING);                       \
        }                                                                      \
    } while (0)

short SHC_CDECL is_param_only_stringized_or_pasted(
    const shcprep_macro_param *param, const shcprep_symbol *def)
{
    short used;
    char *next;
    char *here;
    char *previous;
    char *scan;
    shcprep_token tok;
    shcprep_token neighbor;

    if (def->body_len == 0 || def->param_cnt == 0 || param == 0) {
        return 0;
    }
    previous = def->body;
    here = previous;
    used = 0;
    READ_BODY_TOKEN(here, tok, next);
    while (tok.sidc != SHCPREP_NEWLINE) {
        if (param->name_len == tok.len &&
            stock_strncmp(param->name, tok.text, tok.len) == 0) {
            READ_BODY_TOKEN(previous, neighbor, scan);
            if (neighbor.pcdc == SHCPREP_STRINGIZE ||
                neighbor.pcdc == SHCPREP_PASTE) {
                used = 1;
            } else {
                READ_BODY_TOKEN(next, neighbor, scan);
                if (neighbor.pcdc == SHCPREP_PASTE) {
                    used = 1;
                } else {
                    used = 0;
                    break;
                }
            }
        }
        previous = here;
        here = next;
        READ_BODY_TOKEN(next, tok, next);
    }
    return used;
}

// The two literal loops compare each byte with the delimiter, which the
// caller promotes to int. VC4.1 builds R26 to R03, and VC6 R04 to R13, only
// with the delimiter cast back to char. Without the cast, both sign-extend
// *scan before they compare it.
short SHC_CDECL measure_stringized_literal(const char *src, int quote,
                                           short *consumed)
{
#if SHC_VC4 && SHC_RELEASE == 5028
    // VC4.1 builds R28's original only with scan declared first, which
    // puts the cursor in ESI and the count in DI. VC4.1 builds R26's, which
    // R32, R01 and R03 share, only with len first, which puts the cursor in
    // EDI and the count in SI. VC6 builds either.
    const char *scan;
    short len;
#else
    short len;
    const char *scan;
#endif

    len = 0;
    if ((char)quote == '"') {
        ++len;
    }
    ++len;
    scan = src + 1;
    while (*scan != (char)quote) {
        if (*scan == '\\') {
            len += 2;
            ++scan;
            if (*scan == '"' || *scan == '\\') {
                len += 2;
                ++scan;
            } else if ((char)quote == '\'' && *scan == '\'') {
                ++len;
                ++scan;
            }
        } else if (*scan == '"') {
            len += 2;
            ++scan;
        } else if (is_mb_lead_char(*scan)) {
            len = (short)(len + get_mb_char_bytes(*scan));
            scan += get_mb_char_bytes(*scan);
        } else {
            ++len;
            ++scan;
        }
    }
    if ((char)quote == '"') {
        ++len;
    }
    ++len;
    *consumed = (short)(scan - src + 1);
    return len;
}

char *SHC_CDECL copy_stringized_literal(char *dst, const char *src, int quote,
                                        short *consumed)
{
    char *write;
    const char *scan;

    write = dst;
    if (*src == '"') {
        *write++ = '\\';
    }
    *write = *src;
    scan = src + 1;
    ++write;
    while (*scan != (char)quote) {
        if (*scan == '\\') {
            *write++ = '\\';
            *write++ = *scan++;
            if (*scan == '"' || *scan == '\\') {
                *write++ = '\\';
                *write++ = *scan++;
            } else if ((char)quote == '\'' && *scan == '\'') {
                *write++ = *scan++;
            }
        } else if (*scan == '"') {
            *write++ = '\\';
            *write++ = *scan++;
        } else if (is_mb_lead_char(*scan)) {
            copy_mb_char(write, scan);
            write += get_mb_char_bytes(*scan);
            scan += get_mb_char_bytes(*scan);
        } else {
            *write++ = *scan++;
        }
    }
    if ((char)quote == '"') {
        *write++ = '\\';
    }
    *write = *scan;
    write[1] = '\0';
    ++scan;
    *consumed = (short)(scan - src);
    return dst;
}
