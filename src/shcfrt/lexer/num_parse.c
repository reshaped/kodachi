// Integer literal and directive number parser with 32-bit range detection.
#include "shcfrt/trace.h"
#include "shcfrt_crt.h"
#include "shcfrt_lexer.h"
#include "shcfrt_token.h"

#define NUM_ISSPACE(c)                                                         \
    ((g_ctype_table[(unsigned char)(c)] & SHCFRT_CTYPE_SPACE) != 0)
#define NUM_ISDIGIT(c)                                                         \
    ((g_ctype_table[(unsigned char)(c)] & SHCFRT_CTYPE_DIGIT) != 0)
#define NUM_ISALNUM(c)                                                         \
    ((g_ctype_table[(unsigned char)(c)] & SHCFRT_CTYPE_ALNUM) != 0)
#define NUM_TOLOWER(c)                                                         \
    (((g_ctype_table[(unsigned char)(c)] & SHCFRT_CTYPE_UPPER) != 0)           \
         ? ((c) + 0x20)                                                        \
         : (c))

#if defined(_M_IX86) || defined(__i386__)
#define SHCFRT_NUM_ULONG unsigned long
#define SHCFRT_NUM_MAX 0xffffffffUL
#define SHCFRT_NUM_MIN 0x80000000UL
#else
#define SHCFRT_NUM_ULONG unsigned int
#define SHCFRT_NUM_MAX 0xffffffffU
#define SHCFRT_NUM_MIN 0x80000000U
#endif

int SHC_CDECL parse_int_str(const char *str, char **end_out, int base)
{
    int neg;
    int ovf;
    char max_ch;
    SHCFRT_NUM_ULONG val;
    int digit;
    int i;

    if ((g_debug_flags & 0xff) != 0) {
        stock_printf(TRACE_STRTOL_START);
        for (i = 0; str[i] != '\n'; ++i) {
            stock_printf("%c", str[i]);
        }
        stock_printf(">\n");
    }
    val = 0;
    neg = 0;
    while (NUM_ISSPACE(*str)) {
        ++str;
    }
    if (*str == '+' || *str == '-') {
        if (*str == '-') {
            neg = 1;
        }
        ++str;
    }
    if (base == 0) {
        if (*str == '0') {
            ++str;
            if (NUM_TOLOWER(*str) == 'x') {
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
        if (NUM_TOLOWER(*str) == 'x') {
            ++str;
        }
    }
    if (base >= 2 && base <= 36) {
        max_ch = (char)((base > 10) ? (base + 'a' - 11) : (base + '0' - 1));
        if (NUM_ISALNUM(*str) && NUM_TOLOWER(*str) <= max_ch) {
            while (*str == '0') {
                ++str;
            }
            // val is 0 already. The originals clear it again. Without the
            // store, VC4.1 emits 690 bytes instead of 688, and VC6 emits 779
            // instead of 753.
            val = 0;
            ovf = 0;
            while (NUM_ISALNUM(*str) && NUM_TOLOWER(*str) <= max_ch) {
                // With neg == 1 and digit == 0, SHCFRT_NUM_MAX + neg - digit
                // wraps modulo 2^32 to 0, flagging "-10" with
                // SHCFRT_INT_ERR_RANGE while letting "-4294967296" wrap to 0
                // without error.
                //
                // VC6 builds the originals of R04 and later only from this
                // arm: from the other, it has 769 bytes for 753. VC4.1 builds
                // R10's and R26's only from the other: from this one, 22 of
                // 688 bytes differ.
#if SHC_VC6
                if (NUM_ISDIGIT(*str)) {
                    digit = *str - '0';
                } else {
                    digit = NUM_TOLOWER(*str) - 'a' + 10;
                }
                if (val > (SHCFRT_NUM_ULONG)(SHCFRT_NUM_MAX + neg - digit) /
                              (SHCFRT_NUM_ULONG)base) {
#else
                char ch;

                ch = *str;
                if (NUM_ISDIGIT(ch)) {
                    digit = ch - '0';
                } else {
                    digit = NUM_TOLOWER(ch) - 'a' + 10;
                }
                if ((SHCFRT_NUM_ULONG)(SHCFRT_NUM_MAX + neg - digit) /
                        (SHCFRT_NUM_ULONG)base <
                    val) {
#endif
                    ovf = 1;
                }
                val = val * (SHCFRT_NUM_ULONG)base + (SHCFRT_NUM_ULONG)digit;
                ++str;
            }
            if (ovf == 0) {
                if (neg != 0) {
                    val *= (SHCFRT_NUM_ULONG)-1;
                }
            } else {
                g_fp_err_code = SHCFRT_INT_ERR_RANGE;
                if (neg != 0) {
                    val = SHCFRT_NUM_MIN;
                }
            }
            // VC6 builds the originals of R04 and later only with this
            // redundant store: without it, it has 777 bytes for 753. With it,
            // VC4.1 has 692 bytes for 688.
#if SHC_VC6
        } else {
            val = 0;
#endif
        }
        if (NUM_TOLOWER(*str) == 'u') {
            ++str;
            if (NUM_TOLOWER(*str) == 'l') {
                ++str;
            }
        }
        if (NUM_TOLOWER(*str) == 'l') {
            ++str;
            if (NUM_TOLOWER(*str) == 'u') {
                ++str;
            }
        }
    } else {
        g_fp_err_code = SHCFRT_INT_ERR_BAD_BASE;
    }
    if (end_out != 0) {
        *end_out = (char *)str;
    }
    if ((g_debug_flags & 0xff) != 0) {
        stock_printf(TRACE_STRTOL_RETURN);
        stock_printf("%ld", (long)(int)val);
        stock_printf(">\n");
    }
    return (int)val;
}
