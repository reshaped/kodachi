// Check a path, a section or macro name, a -define value or a number that an
// option takes. Read a number into g_tok.parsed_num, and check a decimal one
// against its range.
#include "shcprm_io.h"
#include "shcprm_options.h"

int SHC_CDECL check_path_length_and_chars(const char *str,
                                          const shcprm_val_opt *spec, int level)
{
    if (str != 0 && strlen(str) <= (unsigned int)SHCPRM_PATH_LIMIT) {
        return check_path_token(str, spec, level) != 0;
    }
    return 0;
}

#if SHC_RELEASE >= 5103
int SHC_CDECL is_valid_c_identifier(const char *str, const shcprm_val_opt *spec,
                                    int level, int allow_dollar)
#else
int SHC_CDECL is_valid_c_identifier(const char *str, const shcprm_val_opt *spec,
                                    int level)
#endif
{
    int i;

    (void)spec;
    (void)level;
#if SHC_RELEASE >= 5103
    if (!SHCPRM_ISALPHA(str[0]) && str[0] != '_' &&
        !(str[0] == '$' && allow_dollar == 1)) {
#else
    if (!SHCPRM_ISALPHA(str[0]) && str[0] != '_') {
#endif
        return 0;
    }
    i = 1;
    if (str[i] != '\0') {
        // i is already 1. VC4.1 builds R10 to R03 only with the second
        // store. VC6 builds either. VC4.1 keeps the 1 in two registers,
        // one for i and one for the g_mb_cur_max compare. With the second
        // store, VC4.1 copies the 1 from one to the other after the JE on
        // str[1]. Without it, VC4.1 makes that copy before the JE. Then 5
        // of the 165 bytes differ, and 15 of R03's 195. A plain for loop
        // over str differs as much.
#if SHC_VC4
        i = 1;
#endif
        do {
#if SHC_RELEASE >= 5103
            if (!SHCPRM_ISALNUM(str[i]) && str[i] != '_' &&
                !(str[i] == '$' && allow_dollar == 1)) {
#else
            if (!SHCPRM_ISALNUM(str[i]) && str[i] != '_') {
#endif
                break;
            }
            ++i;
        } while (str[i] != '\0');
    }
    return str[i] == '\0';
}

// Whether value lies outside spec's range_min to range_max. In R04 and
// later, VC6 builds the original only with each limit named before the
// value. It then compares each limit in memory with EAX. With the value
// first, it compares EAX with each limit. Its JG and JGE then become JL and
// JLE. VC4.1 builds either order.
#define SHCPRM_OUT_OF_RANGE(spec, value)                                       \
    ((spec)->range_min > (value) || (spec)->range_max < (value))

int SHC_CDECL parse_and_check_decimal(const char *unused,
                                      const shcprm_val_opt *spec, int level)
{
    long value;
    int i;
    int digits;

    (void)unused;
    g_tok.parsed_num = 0L;
    i = 0;
    while (g_tok.cur[i] != '\0' && SHCPRM_ISDIGIT(g_tok.cur[i])) {
        i++;
    }
    if (g_tok.cur[i] != '\0') {
        return 0;
    }
    i = 0;
    // A '0' is never the NUL, and the originals test for both. VC4.1 and VC6
    // emit the second test. Without it, VC4.1 is 6 bytes short.
    while (g_tok.cur[i] == '0' && g_tok.cur[i] != '\0') {
        i++;
    }
    if (g_tok.cur[i] == '\0') {
        // parsed_num has held 0 since the function began. The originals store
        // it again. Without this line, VC4.1 builds 470 bytes, not 473. VC6
        // then emits no second store.
        g_tok.parsed_num = 0L;
        value = 0L;
    } else {
        digits = 0;
        while (g_tok.cur[i] != '\0' &&
               (unsigned int)digits < sizeof(g_num_scratch) - 1U) {
            g_num_scratch[digits] = g_tok.cur[i];
            i++;
            digits++;
        }
        if (digits >= SHCPRM_DECIMAL_TOO_MANY_DIGITS) {
            return 0;
        }
        g_num_scratch[digits] = '\0';
        if (parse_long_decimal(g_num_scratch, &value) == 0) {
            return 0;
        }
        g_tok.parsed_num = value;
    }
    // The originals repeat the two range checks for each level. With the checks
    // written once for both levels, VC4.1 builds 404 bytes, not 473. VC6
    // builds 336, not 350.
    if (level == SHCPRM_LEVEL_SUBOPTION) {
        if (spec->range_kind == SHCPRM_RANGE_BETWEEN) {
            if (SHCPRM_OUT_OF_RANGE(spec, value)) {
                return 0;
            }
        } else if (spec->range_kind == SHCPRM_RANGE_OR_EXTRA) {
            if (SHCPRM_OUT_OF_RANGE(spec, value) &&
                spec->range_extra != value) {
                return 0;
            }
        } else if (spec->range_kind == SHCPRM_RANGE_EXACT) {
            if (spec->range_min != value) {
                return 0;
            }
        }
    } else if (level == SHCPRM_LEVEL_VALUE) {
        if (spec->range_kind == SHCPRM_RANGE_BETWEEN) {
            if (SHCPRM_OUT_OF_RANGE(spec, value)) {
                return 0;
            }
        } else if (spec->range_kind == SHCPRM_RANGE_OR_EXTRA) {
            if (SHCPRM_OUT_OF_RANGE(spec, value) &&
                spec->range_extra != value) {
                return 0;
            }
        }
    } else {
        report_message(SHCPRM_MSG_BAD_OPTION_ENTRY);
    }
    return 1;
}

int SHC_CDECL parse_hex_value(const char *str, const shcprm_val_opt *spec,
                              int level)
{
    int ok;
    int i;

    (void)spec;
    (void)level;
    i = 0;
    while (str[i] != '\0') {
        if ((str[i] < '0' || str[i] > '9') && (str[i] < 'a' || str[i] > 'f') &&
            (str[i] < 'A' || str[i] > 'F')) {
            break;
        }
        i++;
    }
    ok = (str[i] == '\0');
    parse_hex_ulong(str, (unsigned long *)&g_tok.parsed_num);
    return ok;
}

int SHC_CDECL check_path_token(const char *unused, const shcprm_val_opt *spec,
                               int level)
{
    int i;

    (void)unused;
    (void)level;
    if (is_inside_subcommand() != 0 && g_tok.was_quoted != 0) {
        if (spec->kind != SHCPRM_KIND_INCLUDE_DIR) {
#if SHC_RELEASE >= 5031
            return is_valid_dos_basename(g_tok.cur, g_tok.len, 0);
#else
            return is_valid_dos_basename(g_tok.cur, g_tok.len);
#endif
        }
        return 1;
    }
    for (i = 0; g_tok.cur[i] != '\0'; i++) {
        if (!SHCPRM_IS_ASCII(g_tok.cur[i]) || g_tok.cur[i] == '-' ||
            g_tok.cur[i] == ' ') {
            break;
        }
    }
    return g_tok.cur[i] == '\0';
}

int SHC_CDECL check_define_value(const char *tok, const shcprm_val_opt *spec,
                                 int level)
{
    int ok;
    int i;
    int is_neg;
    int dot_count;
    int non_octal;

    (void)level;
    ok = 1;
    is_neg = 0;
    dot_count = 0;
#if SHC_RELEASE >= 5103
    if (is_valid_c_identifier(tok, spec, SHCPRM_LEVEL_VALUE, 0) == 0) {
#else
    if (is_valid_c_identifier(tok, spec, SHCPRM_LEVEL_VALUE) == 0) {
#endif
        if (tok[0] == '0' && (tok[1] == 'x' || tok[1] == 'X')) {
            for (i = 2; tok[i] != '\0'; i++) {
                if (!SHCPRM_ISXDIGIT(tok[i])) {
                    ok = 0;
                    break;
                }
            }
        } else {
            non_octal = 0;
            if (SHCPRM_IS_TEXT(tok, g_str_dash, 2U)) {
                is_neg = 1;
                g_tok.advance_fn();
                if (g_tok.kind == SHCPRM_TOKEN_END) {
                    ok = 0;
                } else {
                    tok = g_tok.cur;
                }
            }
            for (i = 0; tok[i] != '\0' && ok == 1; i++) {
                if (!SHCPRM_ISDIGIT(tok[i])) {
                    if (tok[i] == '.') {
                        dot_count++;
                        if (dot_count >= 2) {
                            ok = 0;
                        }
                    } else {
                        ok = 0;
                    }
                } else if (tok[i] == '8' || tok[i] == '9') {
                    non_octal = 1;
                }
            }
            if (ok == 1 && dot_count == 0 && tok[0] == '0' &&
                (non_octal == 1 || is_neg == 1)) {
                ok = 0;
            }
        }
        if (ok == 1 && is_neg == 1) {
            concat_prev_and_current_token();
        }
    }
    return ok;
}

int SHC_CDECL check_section_name(const char *tok, const shcprm_val_opt *spec,
                                 int level)
{
    char *trunc;

    (void)level;
#if SHC_RELEASE >= 5103
    if (is_valid_c_identifier(tok, spec, SHCPRM_LEVEL_VALUE, 1) == 0) {
        return 0;
    }
    if (SHCPRM_IS_TEXT(tok, g_str_dollar_g0, 4U) ||
        SHCPRM_IS_TEXT(tok, g_str_dollar_g1, 4U) ||
        SHCPRM_IS_TEXT(tok, g_str_dollar, 2U)) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
#else
    if (is_valid_c_identifier(tok, spec, SHCPRM_LEVEL_VALUE) == 0) {
        return 0;
    }
#endif
    if ((int)strlen(tok) > SHCPRM_IDENT_LIMIT) {
        trunc = dup_string_n(tok, SHCPRM_IDENT_LIMIT);
        stock_free(g_tok.cur);
        g_tok.cur = trunc;
    }
    return 1;
}
