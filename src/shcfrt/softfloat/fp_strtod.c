// Parse a floating literal into the bytes of a float or double.
#include "shc_release.h"
#include "shcfrt/trace.h"

// R01's VC4.1 build must count parse_float_literal's name at its definition,
// not at shcfrt_fp.h's prototype, so the define renames the prototype. From
// the prototype's place, it swaps ECX and EDX where it folds the suffix to
// lower case, and 6 bytes differ.
#if SHC_VC4 && SHC_RELEASE == 5101
#define parse_float_literal shcfrt_unused_parse_float_literal
#endif
#include "shcfrt_crt.h"
#include "shcfrt_fp.h"
#include "shcfrt_token.h"
#ifdef parse_float_literal
#undef parse_float_literal
#endif

// From R03 on, a literal of more than 17 significant digits keeps its first
// 17, and the next digit rounds them half up unless SHC_FPU_ROUND_TO_ZERO is
// set. Earlier releases store an infinity.
#if SHC_RELEASE >= 5103
#define ST_ROUND_MANTISSA
#endif

// From R31 on, the original reads the character classes from its own copy,
// g_fp_ctype_table. The native build reads g_ctype_table.
#if SHC_RELEASE >= 5031 && (SHC_VC4 || SHC_VC6)
#define ST_CTYPE g_fp_ctype_table
#else
#define ST_CTYPE g_ctype_table
#endif

#define ST_ISSPACE(c) (ST_CTYPE[(unsigned char)(c)] & SHCFRT_CTYPE_SPACE)
#define ST_ISDIGIT(c) (ST_CTYPE[(unsigned char)(c)] & SHCFRT_CTYPE_DIGIT)
#define ST_TOLOWER(c)                                                          \
    ((ST_CTYPE[(unsigned char)(c)] & SHCFRT_CTYPE_UPPER) ? ((c) + 0x20) : (c))

unsigned char *SHC_CDECL parse_float_literal(char *str, char **endptr)
{
    char mant[SHCFRT_FP_DIGITS];
#ifdef ST_ROUND_MANTISSA
    char exp_buf[3];
#else
    char exp_buf[4];
#endif
    int mp;
    int ep;
    int ovf;
    int sign;
    int saw_zero;
    int exp_sign;
#ifdef ST_ROUND_MANTISSA
    char round_digit;
    int carry;
#else
    int prec_trunc;
#endif
    int exp_val;
    int evalue SHCFRT_NATIVE_INIT(0);
    // A 4-digit exponent overflows before the loop that sets i. The original
    // then stores 0xf0 at g_fp_work_buf[i] with i left from the trace loop,
    // or never set. The native build starts i at 1, where the L suffix's
    // overflow stores it.
    int i SHCFRT_NATIVE_INIT(1);
    int j;
    char suffix;

    if (g_debug_flags != 0) {
        stock_printf(TRACE_STRTOD_START);
        for (i = 0; str[i] != '\n'; i++) {
            // VC4.1 builds R32's original, which R28 links, only with the
            // character in its own local. Without it, it swaps ECX and EDX
            // where it folds the suffix to lower case, and 6 bytes differ.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
            int c = str[i];

            stock_printf("%c", c);
#else
            stock_printf("%c", str[i]);
#endif
        }
        stock_printf(">\n");
    }
    // VC6 builds R04's original only with the clears in this order. In the
    // order below, 26 of its 1819 bytes differ.
#if SHC_VC6 && defined(ST_ROUND_MANTISSA)
    mp = 0;
    ovf = 0;
    ep = 0;
    suffix = ' ';
    sign = 1;
    saw_zero = 0;
    exp_val = -1;
    exp_sign = 1;
    round_digit = 0;
    carry = 0;
#else
    mp = 0;
    ep = 0;
    ovf = 0;
    sign = 1;
    saw_zero = 0;
    exp_sign = 1;
#ifdef ST_ROUND_MANTISSA
    round_digit = 0;
    carry = 0;
#else
    prec_trunc = 0;
#endif
    suffix = ' ';
    exp_val = -1;
#endif
    while (ST_ISSPACE(*str)) {
        str++;
    }
    if (*str == '+' || *str == '-') {
        if (*str == '-') {
            sign = -1;
        }
        str++;
    }
    while (*str == '0') {
        saw_zero = 1;
        str++;
    }
    while (ST_ISDIGIT(*str)) {
        if (mp < SHCFRT_FP_DIGITS) {
            mant[mp] = *str;
            mp++;
        } else {
#ifdef ST_ROUND_MANTISSA
            if (round_digit == 0 &&
                (g_cmn_info->fpu_flags & SHC_FPU_ROUND_TO_ZERO) == 0) {
                round_digit = *str;
            }
#endif
            g_fp_err_code = SHCFRT_FP_TOO_MANY_DIGITS;
        }
        str++;
        exp_val++;
        if (g_debug_flags != 0) {
            stock_printf(TRACE_EXP_INC, exp_val);
        }
    }
    if (*str == '.') {
        str++;
        if (mp == 0) {
            while (*str == '0') {
                saw_zero = 1;
                str++;
                exp_val--;
                if (g_debug_flags != 0) {
                    stock_printf(TRACE_EXP_DEC, exp_val);
                }
            }
        }
        while (ST_ISDIGIT(*str)) {
            saw_zero = 1;
            if (mp < SHCFRT_FP_DIGITS) {
                mant[mp] = *str;
                mp++;
            } else {
#ifdef ST_ROUND_MANTISSA
                if (round_digit == 0 &&
                    (g_cmn_info->fpu_flags & SHC_FPU_ROUND_TO_ZERO) == 0) {
                    round_digit = *str;
                }
#endif
                g_fp_err_code = SHCFRT_FP_TOO_MANY_DIGITS;
            }
            str++;
        }
    }
    if (mp == 0) {
        memset(g_fp_work_buf, 0, 12);
        if (sign == -1) {
            g_fp_work_buf[0] |= SHCFRT_FP_SIGN_BIT;
        }
        if (saw_zero == 1) {
            if (ST_TOLOWER(*str) == 'e') {
                str++;
                if (*str == '+' || *str == '-') {
                    str++;
                }
                while (ST_ISDIGIT(*str)) {
                    str++;
                }
            }
            // VC4.1 builds R32's and R03's originals only with the suffix's
            // lower case in its own local. Without it, it swaps EAX and ECX
            // where it folds the suffix, and 14 bytes differ.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5103)
            {
                int lower = ST_TOLOWER(*str);

                if (lower == 'f' || ST_TOLOWER(*str) == 'l') {
                    str++;
                }
            }
#else
            if (ST_TOLOWER(*str) == 'f' || ST_TOLOWER(*str) == 'l') {
                str++;
            }
#endif
        }
    } else {
#ifndef ST_ROUND_MANTISSA
        if (g_fp_err_code == SHCFRT_FP_TOO_MANY_DIGITS) {
            prec_trunc = 1;
        }
#endif
        if (ST_TOLOWER(*str) == 'e') {
            str++;
            if (*str == '+' || *str == '-') {
                if (*str == '-') {
                    exp_sign = -1;
                }
                str++;
            }
            while (*str == '0') {
                str++;
            }
            while (ST_ISDIGIT(*str)) {
                if (ep < 3) {
                    exp_buf[ep] = *str;
                    ep++;
                } else {
                    if (exp_sign == 1) {
                        g_fp_err_code = SHCFRT_FP_RANGE;
                        ovf = 1;
                    } else {
                        g_fp_err_code = SHCFRT_FP_UNDERFLOW;
                        ovf = -1;
                    }
                    if (g_debug_flags != 0) {
                        stock_printf(TRACE_EP_OVERFLOW, ep);
                    }
                }
                str++;
                if (g_debug_flags != 0) {
                    stock_printf(TRACE_FP_EXPONENT, ep);
                }
            }
        }
        if (ST_TOLOWER(*str) == 'f' || ST_TOLOWER(*str) == 'l') {
            suffix = *str;
            str++;
        }
#ifndef ST_ROUND_MANTISSA
        if (prec_trunc != 0) {
#if SHC_RELEASE >= 5026
            if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE) {
                for (i = 0; i < 4; i++) {
                    g_fp_work_buf[i] = (unsigned char)g_fp_trunc_f32[i];
                }
            } else if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_DOUBLE) {
                for (i = 0; i < 8; i++) {
                    g_fp_work_buf[i] = (unsigned char)g_fp_trunc_f64[i];
                }
            } else {
#endif
                switch (suffix) {
                case 'F':
                case 'f':
                    for (i = 0; i < 4; i++) {
                        g_fp_work_buf[i] = (unsigned char)g_fp_trunc_f32[i];
                    }
                    break;
                case 'L':
                case 'l':
                    for (i = 0; i < 8; i++) {
                        g_fp_work_buf[i] = (unsigned char)g_fp_trunc_f64[i];
                    }
                    break;
                default:
                    if ((g_cmn_info->double_as_float &
                         SHCFRT_DOUBLE_AS_FLOAT) != 0) {
                        for (i = 0; i < 4; i++) {
                            g_fp_work_buf[i] = (unsigned char)g_fp_trunc_f32[i];
                        }
                    } else {
                        for (i = 0; i < 8; i++) {
                            g_fp_work_buf[i] = (unsigned char)g_fp_trunc_f64[i];
                        }
                    }
                    break;
                }
#if SHC_RELEASE >= 5026
            }
#endif
            if (sign == -1) {
                g_fp_work_buf[0] |= SHCFRT_FP_SIGN_BIT;
            }
        } else
#endif
        {
            if (ovf == 0) {
#ifdef ST_ROUND_MANTISSA
                for (; mp < SHCFRT_FP_DIGITS; mp++) {
                    mant[mp] = '0';
                }
                if (round_digit >= '5') {
                    while (mp > 0) {
                        if (mant[mp - 1] == '9') {
                            mant[mp - 1] = '0';
                            mp--;
                        } else {
                            mant[mp - 1]++;
                            break;
                        }
                    }
                    if (mp == 0) {
                        mant[mp] = '1';
                        carry = 1;
                    }
                }
#else
                if (mp < SHCFRT_FP_DIGITS) {
                    memset(&mant[mp], '0',
                           (unsigned int)(SHCFRT_FP_DIGITS - mp));
                }
#endif
                evalue = 0;
                if (g_debug_flags != 0) {
                    stock_printf(TRACE_EXP_EP, exp_val, ep);
                }
                for (i = 0; i < ep; i++) {
                    evalue = evalue * 10 + (exp_buf[i] - '0');
                }
                if (exp_sign == -1) {
                    evalue = -evalue;
                }
                evalue += exp_val;
#ifdef ST_ROUND_MANTISSA
                evalue += carry;
#endif
                if (evalue >= 1000) {
                    g_fp_err_code = SHCFRT_FP_EXP_RANGE;
                    ovf = 1;
                    if (g_debug_flags != 0) {
                        stock_printf(TRACE_EVALUE_OVERFLOW, evalue);
                    }
                } else if (evalue <= -1000) {
                    g_fp_err_code = SHCFRT_FP_UNDERFLOW;
                    ovf = -1;
                }
            }
            switch (ovf) {
            default:
#if SHC_RELEASE >= 5026
                if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE) {
                    c_memmove(g_fp_work_buf,
                              convert_dec_to_ieee_float(sign, mant, evalue), 4);
                } else if (g_cmn_info->fpu_precision ==
                           SHCFRT_PRECISION_DOUBLE) {
                    c_memmove(g_fp_work_buf,
                              convert_dec_to_ieee_double(sign, mant, evalue),
                              8);
                } else {
#endif
                    switch (suffix) {
                    case 'F':
                    case 'f':
                        c_memmove(g_fp_work_buf,
                                  convert_dec_to_ieee_float(sign, mant, evalue),
                                  4);
                        break;
                    case 'L':
                    case 'l':
                        c_memmove(
                            g_fp_work_buf,
                            convert_dec_to_ieee_double(sign, mant, evalue), 8);
                        break;
                    default:
                        if ((g_cmn_info->double_as_float &
                             SHCFRT_DOUBLE_AS_FLOAT) != 0) {
                            c_memmove(
                                g_fp_work_buf,
                                convert_dec_to_ieee_float(sign, mant, evalue),
                                4);
                        } else {
                            c_memmove(
                                g_fp_work_buf,
                                convert_dec_to_ieee_double(sign, mant, evalue),
                                8);
                        }
                        break;
                    }
#if SHC_RELEASE >= 5026
                }
#endif
                break;
            case -1:
                memset(g_fp_work_buf, 0, 12);
                break;
            case 1:
#if SHC_RELEASE >= 5026
                if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE) {
                    g_fp_work_buf[1] = 0x80;
                } else if (g_cmn_info->fpu_precision ==
                           SHCFRT_PRECISION_DOUBLE) {
                    // After the exponent loop, i counts the exponent's
                    // significant digits. Unless that count is 1, 0xf0 misses
                    // byte 1, which keeps the previous literal's value, and
                    // the stores below overwrite where it went.
                    g_fp_work_buf[i] = 0xf0;
                } else {
#endif
                    switch (suffix) {
                    case 'F':
                    case 'f':
                        g_fp_work_buf[1] = 0x80;
                        break;
                    case 'L':
                    case 'l':
                        g_fp_work_buf[1] = 0xf0;
                        break;
                    default:
                        if ((g_cmn_info->double_as_float &
                             SHCFRT_DOUBLE_AS_FLOAT) != 0) {
                            g_fp_work_buf[1] = 0x80;
                        } else {
                            g_fp_work_buf[1] = 0xf0;
                        }
                        break;
                    }
#if SHC_RELEASE >= 5026
                }
#endif
                g_fp_work_buf[0] = 0x7f;
                memset(&g_fp_work_buf[2], 0, 10);
                break;
            }
        }
    }
    for (j = 0; j < 3; j++) {
        bswap32_to_ptr(&g_fp_work_buf[j * sizeof(int)],
                       &g_fp_ret_buf[j * sizeof(int)]);
    }
    if (endptr != (char **)0) {
        *endptr = str;
    }
    if (g_debug_flags != 0) {
        stock_printf(TRACE_STRTOD_RETURN);
        for (j = 0; j < 8; j++) {
            stock_printf("%02x", (int)(signed char)g_fp_ret_buf[j]);
        }
        stock_printf(">\n");
        stock_printf(TRACE_ERRNO, g_fp_err_code);
    }
    return g_fp_ret_buf;
}
