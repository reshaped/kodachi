// Integer constants: their value, read past any U or L suffix. The scanner
// gives the token its type.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_fp.h"

#if SHC_RELEASE >= 5031 && (SHC_VC4 || SHC_VC6)
#define CLASS(c) (g_num_ctype_table[(unsigned char)(c)])
#else
#define CLASS(c) (g_ctype_table[(unsigned char)(c)])
#endif
#define IS_SPACE(c) (CLASS(c) & SHCPREP_CTYPE_SPACE)
#define IS_DIGIT(c) (CLASS(c) & SHCPREP_CTYPE_DIGIT)
#define IS_ALNUM(c) (CLASS(c) & SHCPREP_CTYPE_ALNUM)
#define LOWER(c) ((CLASS(c) & SHCPREP_CTYPE_UPPER) ? (c) + ('a' - 'A') : (c))

// The integer trace reads just the first byte of the flags word.
#define TRACE_INTEGER (*(unsigned char *)&g_debug_flags)
#define MAX_MAGNITUDE 0xffffffffU
#define MIN_SIGNED_BITS 0x80000000U

int SHC_CDECL parse_int_str(char *str, char **end, int base)
{
    int negative;
    char last;
    unsigned int magnitude;
    int digit;

    if (TRACE_INTEGER) {
        int i;

        stock_printf(g_fmt_strtol_start);
        for (i = 0; str[i] != '\n'; ++i) {
            stock_printf(g_fmt_strtol_char, str[i]);
        }
        stock_printf(g_trace_close);
    }
    magnitude = 0;
    negative = 0;
    while (IS_SPACE(*str)) {
        ++str;
    }
    if (*str == '+' || *str == '-') {
        if (*str == '-') {
            negative = 1;
        }
        ++str;
    }
    if (base == 0) {
        if (*str == '0') {
            ++str;
            if (LOWER(*str) == 'x') {
                ++str;
                base = 16;
            } else {
                base = 8;
            }
        } else {
            base = 10;
        }
    } else if (base == 16 && *str == '0') {
        ++str;
        if (LOWER(*str) == 'x') {
            ++str;
        }
    }
    if (base >= 2 && base <= 36) {
        last = (char)(base > 10 ? base + 'a' - 11 : base + '0' - 1);
        if (IS_ALNUM(*str) && LOWER(*str) <= last) {
            int overflow;

            while (*str == '0') {
                ++str;
            }
            // magnitude is still 0. VC4.1 builds R26 to R03, and VC6 builds
            // R04 to R13, only with it cleared again. Without that, VC4.1 is 2
            // bytes longer, and VC6 is 26 bytes longer.
            magnitude = 0;
            overflow = 0;
            while (IS_ALNUM(*str) && LOWER(*str) <= last) {
                if (IS_DIGIT(*str)) {
                    digit = *str - '0';
                } else {
                    digit = LOWER(*str) - 'a' + 10;
                }
                // For a negative input the numerator wraps to zero
                // on a zero digit. Every other digit permits exactly
                // 2^32, which wraps the accumulator instead. The
                // scanner handles the sign as a separate token.
                if (magnitude >
                    (MAX_MAGNITUDE + negative - digit) / (unsigned int)base) {
                    overflow = 1;
                }
                magnitude = magnitude * base + digit;
                ++str;
            }
            if (overflow == 0) {
                if (negative) {
                    magnitude *= (unsigned int)-1;
                }
            } else {
                g_fp_err_code = SHCPREP_FP_RANGE;
                if (negative) {
                    magnitude = MIN_SIGNED_BITS;
                }
            }
#if SHC_VC6
        } else {
            // magnitude is 0 already. VC6 builds R04 to R13 only with this
            // store, which keeps magnitude in EBP. Without it, VC6 keeps
            // magnitude in a stack slot and overflow in EBP. VC4.1 builds
            // R26 to R03 only without it. With it, VC4.1 adds XOR EDI,EDI
            // and a JMP.
            magnitude = 0;
#endif
        }
        if (LOWER(*str) == 'u') {
            ++str;
            if (LOWER(*str) == 'l') {
                ++str;
            }
        }
        if (LOWER(*str) == 'l') {
            ++str;
            if (LOWER(*str) == 'u') {
                ++str;
            }
        }
    } else {
        g_fp_err_code = SHCPREP_FP_BAD_BASE;
    }
    if (end) {
        *end = str;
    }
    if (TRACE_INTEGER) {
        stock_printf(g_fmt_strtol_ret);
        stock_printf(g_fmt_strtol_val, (long)(int)magnitude);
        stock_printf(g_trace_close);
    }
    return (int)magnitude;
}
