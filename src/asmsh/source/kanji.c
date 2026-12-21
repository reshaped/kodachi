// The checks of a line's EUC or Shift JIS characters.
#include "asmsh_source.h"

// ASCII's printable bytes.
#define PRINTABLE(c) IN_RANGE(c, 0x20, 0x7e)

// In each scan, every path past a character steps src on its own. R10's
// original has an INC of the pointer for each byte on each path, and VC4.0
// at /Od builds them only from steps written apart.

short SHC_CDECL scan_euc(char *line)
{
    char *src;
    short found = 0;
    int comment_mode = 0, in_quote = 0;

    src = line;
    while (*src) {
        if (*src == '"') {
            in_quote = !in_quote;
            src++;
        } else if (*src == ';') {
            if (!in_quote) {
                comment_mode = 1;
            }
            src++;
        } else if (*src == '\t' || PRINTABLE(*src)) {
            src++;
        } else if (*src == (char)EUC_KANA || EUC_BYTE(*src)) {
            if (!src[1]) {
                *src++ = ' ';
            } else if (EUC_BYTE(src[1])) {
                if (comment_mode == 1) {
                    src++;
                    src++;
                } else {
                    src++;
                    src++;
                    found = 1;
                }
            } else {
                *src++ = ' ';
                *src++ = ' ';
            }
        } else if (*src == (char)EUC_TRIPLE) {
            if (!src[1]) {
                *src++ = ' ';
            } else if (!src[2]) {
                *src++ = ' ';
                *src++ = ' ';
            } else if (EUC_BYTE(src[1])) {
                if (EUC_BYTE(src[2])) {
                    if (comment_mode == 1) {
                        src++;
                        src++;
                        src++;
                    } else {
                        src++;
                        src++;
                        src++;
                        found = 1;
                    }
                } else {
                    *src++ = ' ';
                    *src++ = ' ';
                    *src++ = ' ';
                }
            } else {
                *src++ = ' ';
                *src++ = ' ';
                *src++ = ' ';
            }
        } else if (*src == '\n') {
            *src++ = 0;
            break;
        } else {
            *src++ = ' ';
        }
    }
    return found;
}

short SHC_CDECL scan_euc_code(char *line)
{
    char *src;
    short found = 0;
    int comment_mode = 0, in_quote = 0;

    src = line;
    while (*src) {
        if (*src == '"') {
            in_quote = !in_quote;
            src++;
        } else if (*src == ';') {
            if (!in_quote) {
                comment_mode = 1;
            }
            src++;
        } else if (*src == '\t' || PRINTABLE(*src)) {
            src++;
        } else if (*src == (char)EUC_KANA || EUC_BYTE(*src)) {
            if (!src[1]) {
                *src++ = ' ';
            } else if (EUC_BYTE(src[1])) {
                if (comment_mode == 1) {
                    src++;
                    src++;
                } else if (in_quote == 1) {
                    src++;
                    src++;
                } else {
                    src++;
                    src++;
                    found = 1;
                }
            } else {
                *src++ = ' ';
                *src++ = ' ';
            }
        } else if (*src == (char)EUC_TRIPLE) {
            if (!src[1]) {
                *src++ = ' ';
            } else if (!src[2]) {
                *src++ = ' ';
                *src++ = ' ';
            } else if (EUC_BYTE(src[1])) {
                if (EUC_BYTE(src[2])) {
                    if (comment_mode == 1) {
                        src++;
                        src++;
                        src++;
                    } else if (in_quote == 1) {
                        src++;
                        src++;
                        src++;
                    } else {
                        src++;
                        src++;
                        src++;
                        found = 1;
                    }
                } else {
                    *src++ = ' ';
                    *src++ = ' ';
                    *src++ = ' ';
                }
            } else {
                *src++ = ' ';
                *src++ = ' ';
                *src++ = ' ';
            }
        } else if (*src == '\n') {
            *src++ = 0;
            break;
        } else {
            *src++ = ' ';
        }
    }
    return found;
}

short SHC_CDECL scan_sjis(char *line)
{
    char *src;
    short found = 0;
    int comment_mode = 0, in_quote = 0;

    src = line;
    while (*src) {
        if (*src == '"') {
            in_quote = !in_quote;
            src++;
        } else if (*src == ';') {
            if (!in_quote) {
                comment_mode = 1;
            }
            src++;
        } else if (*src == '\t' || PRINTABLE(*src)) {
            src++;
        } else if (SJIS_KANA(*src)) {
            if (comment_mode == 1) {
                src++;
            } else {
                src++;
                found = 1;
            }
        } else if (SJIS_FIRST(*src)) {
            if (!src[1]) {
                *src++ = ' ';
            } else if (SJIS_SECOND(src[1])) {
                if (comment_mode == 1) {
                    src++;
                    src++;
                } else {
                    src++;
                    src++;
                    found = 1;
                }
            } else {
                *src++ = ' ';
                *src++ = ' ';
            }
        } else if (*src == '\n') {
            *src++ = 0;
            break;
        } else {
            *src++ = ' ';
        }
    }
    return found;
}

short SHC_CDECL scan_sjis_code(char *line)
{
    int in_quote;
    char *src;
    short found;
    int comment_mode;

    found = 0;
    comment_mode = 0;
    in_quote = 0;
    src = line;
    while (*src) {
        if (*src == '"') {
            in_quote = !in_quote;
            src++;
        } else if (*src == ';') {
            if (!in_quote) {
                comment_mode = 1;
            }
            src++;
        } else if (*src == '\t' || PRINTABLE(*src)) {
            src++;
        } else if (SJIS_KANA(*src)) {
            if (comment_mode == 1) {
                src++;
            } else if (in_quote == 1) {
                src++;
            } else {
                src++;
                found = 1;
            }
        } else if (SJIS_FIRST(*src)) {
            if (!src[1]) {
                *src++ = ' ';
            } else if (SJIS_SECOND(src[1])) {
                if (comment_mode == 1) {
                    src++;
                    src++;
                } else if (in_quote == 1) {
                    src++;
                    src++;
                } else {
                    src++;
                    src++;
                    found = 1;
                }
            } else {
                *src++ = ' ';
                *src++ = ' ';
            }
        } else if (*src == '\n') {
            *src++ = 0;
            break;
        } else {
            *src++ = ' ';
        }
    }
    return found;
}
