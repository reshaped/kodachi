// Decimal floating constants. A double carries its high word first.
#include "shc_cmn_options.h"
#include "shcprep/trace.h"
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_fp.h"
#include "shcprep_memory.h"

#define IS_SPACE(c) (g_ctype_table[(unsigned char)(c)] & SHCPREP_CTYPE_SPACE)
#define IS_DIGIT(c) (g_ctype_table[(unsigned char)(c)] & SHCPREP_CTYPE_DIGIT)
#define LOWER(c)                                                               \
    ((g_ctype_table[(unsigned char)(c)] & SHCPREP_CTYPE_UPPER)                 \
         ? (c) + ('a' - 'A')                                                   \
         : (c))

#define EXPONENT_DIGITS 3
// The first two bytes of a positive infinity.
#define INFINITY_BYTE0 0x7f
#define FLOAT_INFINITY_BYTE1 0x80
#define DOUBLE_INFINITY_BYTE1 0xf0

// An infinity needs the precision, as a converted value does, since a
// float and a double spell it differently. A zero doesn't. The request's
// double_as_float bit applies only to an unsuffixed spelling.
//
// VC6 builds R04 to R13 only with this bare block. It merges the six copies
// of a converted value into one call, after a call of
// convert_dec_to_ieee_float. Inside do and while (0), that call follows a
// call of convert_dec_to_ieee_double instead.
#define BY_PRECISION(single, dbl)                                              \
    {                                                                          \
        if (g_cmn_info->fpu_precision == SHCPREP_PRECISION_SINGLE) {           \
            single;                                                            \
        } else if (g_cmn_info->fpu_precision == SHCPREP_PRECISION_DOUBLE) {    \
            dbl;                                                               \
        } else {                                                               \
            switch (suffix) {                                                  \
            case 'F':                                                          \
            case 'f':                                                          \
                single;                                                        \
                break;                                                         \
            case 'L':                                                          \
            case 'l':                                                          \
                dbl;                                                           \
                break;                                                         \
            default:                                                           \
                if (g_cmn_info->double_as_float & 1) {                         \
                    single;                                                    \
                } else {                                                       \
                    dbl;                                                       \
                }                                                              \
                break;                                                         \
            }                                                                  \
        }                                                                      \
    }

#if SHC_RELEASE < 5103
#define COPY_INFINITY(bytes)                                                   \
    for (i = 0; i < (int)sizeof(bytes); ++i) {                                 \
        g_fp_raw_buf[i] = (unsigned char)bytes[i];                             \
    }
#endif

unsigned char *SHC_CDECL parse_float_literal(char *str, char **end)
{
    char suffix;
#if SHC_RELEASE >= 5103
    char discarded;
    int carry;
#endif
    // VC4.0 builds R28's original only with count and sign first. It then
    // folds the suffix letter in ECX and keeps the raw byte in EDX. In the
    // default order, it exchanges the two. VC4.1 builds R32's and R03's
    // originals only with length first and sign last. In the default
    // order, R32 keeps str in EBX, not ESI, and R03 compares EBP with ECX
    // in the exponent loop, not ECX with EBP. The others take the default
    // order.
#if SHC_VC4 && SHC_RELEASE == 5028
    int count;
    int sign;
#elif SHC_VC4 && SHC_RELEASE >= 5031
    int length;
#else
    int sign;
#endif
    int saw_digit;
    int range;
    int exp_sign;
#if SHC_RELEASE < 5103
    int too_many;
#endif
    char exponent[EXPONENT_DIGITS];
    char digits[SHCPREP_FP_DIGITS];
#if SHC_VC4 && SHC_RELEASE == 5028
    int length;
    int i;
#else
    int count;
    int i;
#if SHC_VC4 && SHC_RELEASE >= 5031
    int sign;
#else
    int length;
#endif
#endif
    int scale;
    int exp10;

    if (g_debug_flags) {
        stock_printf(TRACE_STRTOD_START);
        for (i = 0; str[i] != '\n'; ++i) {
            stock_printf("%c", str[i]);
        }
        stock_printf(">\n");
    }
    // VC6 stores the blank suffix where the source assigns it. VC6 builds
    // R04 to R13 only with that store among the first clears. With scale's
    // -1 moved ahead of the suffix, no release matches.
    count = 0;
    range = 0;
    length = 0;
    suffix = ' ';
    sign = 1;
    saw_digit = 0;
    scale = -1;
    exp_sign = 1;
#if SHC_RELEASE >= 5103
    discarded = 0;
    carry = 0;
#else
    too_many = 0;
#endif
    while (IS_SPACE(*str)) {
        ++str;
    }
    if (*str == '+' || *str == '-') {
        if (*str == '-') {
            sign = -1;
        }
        ++str;
    }

    // With a point just after the first significant digit the
    // exponent is one less than the number of integer digits.
    // Integer digits past the precision still count toward it.
    while (*str == '0') {
        saw_digit = 1;
        ++str;
    }
    while (IS_DIGIT(*str)) {
        if (count < SHCPREP_FP_DIGITS) {
            digits[count++] = *str;
        } else {
#if SHC_RELEASE >= 5103
            if (discarded == 0 &&
                (g_cmn_info->fpu_flags & SHC_FPU_ROUND_TO_ZERO) == 0) {
                discarded = *str;
            }
#endif
            g_fp_err_code = SHCPREP_FP_TOO_MANY_DIGITS;
        }
        ++str;
        ++scale;
        if (g_debug_flags) {
            stock_printf(TRACE_EXP_INC, scale);
        }
    }
    if (*str == '.') {
        ++str;
        if (count == 0) {
            while (*str == '0') {
                saw_digit = 1;
                ++str;
                --scale;
                if (g_debug_flags) {
                    stock_printf(TRACE_EXP_DEC, scale);
                }
            }
        }
        while (IS_DIGIT(*str)) {
            saw_digit = 1;
            if (count < SHCPREP_FP_DIGITS) {
                digits[count++] = *str;
            } else {
#if SHC_RELEASE >= 5103
                if (discarded == 0 &&
                    (g_cmn_info->fpu_flags & SHC_FPU_ROUND_TO_ZERO) == 0) {
                    discarded = *str;
                }
#endif
                g_fp_err_code = SHCPREP_FP_TOO_MANY_DIGITS;
            }
            ++str;
        }
    }
    if (count == 0) {
        memset(g_fp_raw_buf, 0, SHCPREP_FP_LITERAL_BYTES);
        if (sign == -1) {
            g_fp_raw_buf[0] |= SHCPREP_FP_SIGN_BIT;
        }
        // Zero can take any exponent. With no digit, even a suffix
        // belongs to the next token.
        if (saw_digit == 1) {
            if (LOWER(*str) == 'e') {
                ++str;
                if (*str == '+' || *str == '-') {
                    ++str;
                }
                while (IS_DIGIT(*str)) {
                    ++str;
                }
            }
            {
                // VC4.1 builds R26, R32, R01 and R03 only with the first
                // fold in letter. It then tests for f in EAX and l in ECX.
                // With both folds in the test, it exchanges the two
                // registers. VC4.0 in R28 and VC6 build either.
                int letter = LOWER(*str);

                if (letter == 'f' || LOWER(*str) == 'l') {
                    ++str;
                }
            }
        }
    } else {
#if SHC_RELEASE < 5103
        // An exponent error replaces the status, but excess digits
        // have already settled the value in the earlier parser.
        if (g_fp_err_code == SHCPREP_FP_TOO_MANY_DIGITS) {
            too_many = 1;
        }
#endif
        if (LOWER(*str) == 'e') {
            ++str;
            if (*str == '+' || *str == '-') {
                if (*str == '-') {
                    exp_sign = -1;
                }
                ++str;
            }
            while (*str == '0') {
                ++str;
            }
            while (IS_DIGIT(*str)) {
                if (length < EXPONENT_DIGITS) {
                    exponent[length++] = *str;
                } else {
                    if (exp_sign == 1) {
                        g_fp_err_code = SHCPREP_FP_RANGE;
                        range = 1;
                    } else {
                        g_fp_err_code = SHCPREP_FP_UNDERFLOW;
                        range = -1;
                    }
                    if (g_debug_flags) {
                        stock_printf(TRACE_EP_OVERFLOW, length);
                    }
                }
                ++str;
                if (g_debug_flags) {
                    stock_printf(TRACE_FP_EXPONENT, length);
                }
            }
        }
        if (LOWER(*str) == 'f' || LOWER(*str) == 'l') {
            suffix = *str++;
        }
#if SHC_RELEASE < 5103
        if (too_many) {
            BY_PRECISION(COPY_INFINITY(g_fp_lit_inf_f32),
                         COPY_INFINITY(g_fp_lit_inf_f64));
            if (sign == -1) {
                g_fp_raw_buf[0] |= SHCPREP_FP_SIGN_BIT;
            }
        } else
#endif
        {
            if (range == 0) {
                for (; count < SHCPREP_FP_DIGITS; ++count) {
                    digits[count] = '0';
                }
#if SHC_RELEASE >= 5103
                // Decimal ties round up in magnitude. The later
                // binary conversion has its own rounding step.
                if (discarded >= '5') {
                    while (count > 0) {
                        if (digits[count - 1] == '9') {
                            digits[count - 1] = '0';
                            --count;
                        } else {
                            ++digits[count - 1];
                            break;
                        }
                    }
                    if (count == 0) {
                        digits[count] = '1';
                        carry = 1;
                    }
                }
#endif
                exp10 = 0;
                if (g_debug_flags) {
                    stock_printf(TRACE_EXP_EP, scale, length);
                }
                for (i = 0; i < length; ++i) {
                    exp10 = exp10 * 10 + (exponent[i] - '0');
                }
                if (exp_sign == -1) {
                    exp10 = -exp10;
                }
                exp10 += scale;
#if SHC_RELEASE >= 5103
                exp10 += carry;
#endif
                if (exp10 >= SHCPREP_FP_EXPONENT_LIMIT) {
                    g_fp_err_code = SHCPREP_FP_EXP_OVERFLOW;
                    range = 1;
                    if (g_debug_flags) {
                        stock_printf(TRACE_EVALUE_OVERFLOW, exp10);
                    }
                } else if (exp10 <= -SHCPREP_FP_EXPONENT_LIMIT) {
                    g_fp_err_code = SHCPREP_FP_UNDERFLOW;
                    range = -1;
                }
            }
            // The exponent limits alone produce unsigned zero and
            // infinity. Only ordinary conversion passes sign on.
            switch (range) {
            case -1:
                memset(g_fp_raw_buf, 0, SHCPREP_FP_LITERAL_BYTES);
                break;
            case 1:
                BY_PRECISION(g_fp_raw_buf[1] = FLOAT_INFINITY_BYTE1,
                             g_fp_raw_buf[1] = DOUBLE_INFINITY_BYTE1);
                g_fp_raw_buf[0] = INFINITY_BYTE0;
                memset(g_fp_raw_buf + 2, 0, SHCPREP_FP_LITERAL_BYTES - 2);
                break;
            default:
                BY_PRECISION(
                    c_memmove(g_fp_raw_buf,
                              convert_dec_to_ieee_float(sign, digits, exp10),
                              4),
                    c_memmove(g_fp_raw_buf,
                              convert_dec_to_ieee_double(sign, digits, exp10),
                              8));
                break;
            }
        }
    }
    // Reverse the bytes within each word. A double keeps its high
    // word first.
    for (i = 0; i < 3; ++i) {
        bswap32_to_ptr(g_fp_raw_buf + i * sizeof(int),
                       g_fp_endian_buf + i * sizeof(int));
    }
    if (end) {
        *end = str;
    }
    if (g_debug_flags) {
        stock_printf(TRACE_STRTOD_RETURN);
        for (i = 0; i < 8; ++i) {
            stock_printf("%02x", g_fp_endian_buf[i]);
        }
        stock_printf(">\n");
        stock_printf(TRACE_ERRNO, g_fp_err_code);
    }
    return (unsigned char *)g_fp_endian_buf;
}
