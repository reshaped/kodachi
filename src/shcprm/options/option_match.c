// Match options, suboptions and values against the option tables, and read
// each source file's name.
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_options.h"
#include "shcprm_request.h"

// The bytes parse_source_filename's copy of a name has for an extension:
// the longest, ".cpp", and a spare byte.
#define SHCPRM_EXT_ROOM 5

void SHC_CDECL parse_option_switches(void)
{
    int i;

    g_tok.mode = SHCPRM_SCAN_VALUE;
    g_tok.advance_fn();
    while (g_tok.kind == SHCPRM_TOKEN_DELIMITER && g_tok.leading_spaces >= 1 &&
           (strcmp(g_tok.lower, g_tok.delim_slash) == 0 ||
            strcmp(g_tok.lower, g_tok.delim_dash) == 0)) {
        match_primary_option(g_primary_opt_table, SHCPRM_PRIMARY_OPT_COUNT);
        g_prm.parsed_count++;
    }
    // The originals compare i with the last index, here and at the end of
    // match_suboption_list. With the test written as i < count, VC4.1 and
    // VC6 compare i with the count here. They emit JB or JL instead of JBE
    // or JLE. In match_suboption_list, they test count before the loop, where
    // the originals test count - 1.
    for (i = 0; i <= SHCPRM_PRIMARY_OPT_COUNT - 1; i++) {
        if (g_primary_opt_table[i].seen_flag != 0) {
            *g_primary_opt_table[i].seen_flag = 0;
        }
    }
}

void SHC_CDECL match_primary_option(shcprm_primary_opt *table, int count)
{
    int i;
    int j;
    int mismatch;

    g_tok.advance_fn();
    // VC4.1 and VC6 build the original in every release only from this
    // loop, which tests i against count twice for each row. From a for loop
    // that tests i < count in its head and checks the tail under an else,
    // VC4.1 makes 601 bytes, not 579, with a SUB ESP,4 and one test of
    // count ahead of the loop. VC6 makes 634 bytes, not 598.
    for (i = 0;; i++) {
        if (i < count && (g_tok.kind != SHCPRM_TOKEN_TEXT ||
                          stock_strncmp(g_tok.lower, table[i].name,
                                        (unsigned int)table[i].min_len) != 0)) {
            continue;
        }
        if (i >= count) {
            break;
        }
        j = (int)table[i].min_len;
        mismatch = 0;
        while (j < (int)table[i].max_len && j < g_tok.len && mismatch == 0) {
            if (table[i].name[j] != g_tok.lower[j]) {
                mismatch = 1;
            }
            j++;
        }
        if (mismatch == 1) {
            continue;
        }
        goto matched;
    }
    report_message(SHC_MSG_INVALID_PARAM);
    goto after_check;
matched:
    while (g_tok.lower[j] != '\0') {
        if (table[i].char_check_fn((int)g_tok.lower[j]) == 0) {
            report_message(SHC_MSG_INVALID_PARAM);
        }
        j++;
    }
after_check:
    if (table[i].pre_hook != 0) {
        table[i].pre_hook();
    }
    switch (table[i].arg_mode) {
    case SHCPRM_ARG_NONE:
        if (table[i].action != 0 && table[i].action->apply_fn != 0) {
            table[i].action->apply_fn(table[i].action, SHCPRM_LEVEL_OPTION, i);
        }
        g_tok.mode = SHCPRM_SCAN_VALUE;
        g_tok.advance_fn();
        break;
    case SHCPRM_ARG_REQUIRED:
        g_tok.advance_fn();
        if (g_tok.kind == SHCPRM_TOKEN_DELIMITER) {
            if (strcmp(g_tok.lower, table[i].delim) != 0) {
                report_message(SHC_MSG_INVALID_PARAM);
            }
        } else {
            if (g_tok.cur != 0) {
                stock_free(g_tok.cur);
            }
            g_tok.cur = 0;
            g_tok.kind = SHCPRM_TOKEN_END;
            report_message(SHC_MSG_INVALID_PARAM);
        }
        match_suboption_list(table[i].sub_table, table[i].sub_count, &table[i]);
        break;
    case SHCPRM_ARG_OPTIONAL:
        if (table[i].action != 0 && table[i].action->apply_fn != 0) {
            table[i].action->apply_fn(table[i].action, SHCPRM_LEVEL_OPTION, i);
        }
        // The next token is scanned as a word, so an "=" stands alone. A
        // source name there ends at an '=' too. Before R03, the scan takes
        // its quote as a byte of the name.
        g_tok.advance_fn();
        if (g_tok.kind == SHCPRM_TOKEN_DELIMITER &&
            strcmp(g_tok.lower, table[i].delim) == 0) {
            match_suboption_list(table[i].sub_table, table[i].sub_count,
                                 &table[i]);
        }
        break;
    }
    if (table[i].seen_flag != 0) {
        if (*table[i].seen_flag == 1) {
            report_message(SHCPRM_MSG_SPECIFIED_TWICE);
        } else {
            *table[i].seen_flag = 1;
        }
    }
}

void SHC_CDECL match_suboption_list(shcprm_sub_opt *table, int count,
                                    shcprm_primary_opt *parent)
{
    int cont;
    int i;
    int j;
    int mismatch;

    if ((table[0].kind == SHCPRM_KIND_PATH ||
         table[0].kind == SHCPRM_KIND_INCLUDE_DIR) &&
        count == 1) {
        g_tok.mode = SHCPRM_SCAN_VALUE;
    }
    if (table[0].kind == SHCPRM_KIND_REST_OF_LINE && count == 1) {
        g_tok.mode = SHCPRM_SCAN_TO_END;
    }
    g_tok.advance_fn();
    if (g_tok.kind == SHCPRM_TOKEN_DELIMITER &&
        SHCPRM_IS_TEXT(g_tok.lower, g_str_lparen, 2U)) {
        if (parent->takes_list == 1) {
            parent->seen_flag[1] = 1;
        } else {
            report_message(SHC_MSG_INVALID_PARAM);
        }
        if ((table[0].kind == SHCPRM_KIND_PATH ||
             table[0].kind == SHCPRM_KIND_INCLUDE_DIR) &&
            count == 1) {
            g_tok.mode = SHCPRM_SCAN_VALUE;
        }
        if (table[0].kind == SHCPRM_KIND_REST_OF_LINE && count == 1) {
            g_tok.mode = SHCPRM_SCAN_TO_END;
        }
        g_tok.advance_fn();
    }
    do {
        if (table[0].kind == SHCPRM_KIND_KEYWORD) {
            for (i = 0; i < count; i++) {
                if (g_tok.kind == SHCPRM_TOKEN_TEXT &&
                    stock_strncmp(g_tok.lower, table[i].name,
                                  (unsigned int)table[i].min_len) == 0) {
                    break;
                }
            }
            if (i >= count) {
                report_message(SHC_MSG_INVALID_PARAM);
            } else {
                j = (int)table[i].min_len;
                mismatch = 0;
                while (j < (int)table[i].max_len && j < g_tok.len &&
                       mismatch == 0) {
                    if (table[i].name[j] != g_tok.lower[j]) {
                        mismatch = 1;
                    }
                    j++;
                }
                if (mismatch == 1) {
                    report_message(SHC_MSG_INVALID_PARAM);
                }
                while (g_tok.lower[j] != '\0') {
                    if (table[i].char_check_fn((int)g_tok.lower[j]) == 0) {
                        report_message(SHC_MSG_INVALID_PARAM);
                    }
                    j++;
                }
            }
        } else {
            if (g_tok.kind == SHCPRM_TOKEN_END) {
                report_message(SHC_MSG_INVALID_PARAM);
            }
            i = 0;
            if (table[0].val_check_fn(g_tok.cur,
                                      (const shcprm_val_opt *)&table[0],
                                      SHCPRM_LEVEL_SUBOPTION) == 0) {
                report_message(SHC_MSG_INVALID_PARAM);
            }
        }
        if (table[i].pre_hook != 0) {
            table[i].pre_hook();
        }
        switch (table[i].arg_mode) {
        case SHCPRM_ARG_NONE:
            if (table[i].action != 0 && table[i].action->apply_fn != 0) {
                table[i].action->apply_fn(table[i].action,
                                          SHCPRM_LEVEL_SUBOPTION, i);
            }
            g_tok.mode = SHCPRM_SCAN_VALUE;
            g_tok.advance_fn();
            break;
        case SHCPRM_ARG_REQUIRED:
            g_tok.advance_fn();
            if (g_tok.kind == SHCPRM_TOKEN_DELIMITER) {
                if (strcmp(g_tok.lower, table[i].delim) != 0) {
                    report_message(SHC_MSG_INVALID_PARAM);
                }
            } else {
                if (g_tok.cur != 0) {
                    stock_free(g_tok.cur);
                }
                g_tok.cur = 0;
                g_tok.kind = SHCPRM_TOKEN_END;
                report_message(SHC_MSG_INVALID_PARAM);
            }
            match_suboption_value(table[i].val_table, table[i].val_count,
                                  &table[i]);
            break;
        case SHCPRM_ARG_OPTIONAL:
            if (table[i].action != 0 && table[i].action->apply_fn != 0) {
                table[i].action->apply_fn(table[i].action,
                                          SHCPRM_LEVEL_SUBOPTION, i);
            }
            // As in match_primary_option, the next token is scanned as a
            // word.
            g_tok.advance_fn();
            if (g_tok.kind == SHCPRM_TOKEN_DELIMITER &&
                strcmp(g_tok.lower, table[i].delim) == 0) {
                match_suboption_value(table[i].val_table, table[i].val_count,
                                      &table[i]);
            }
            break;
        }
        if (table[i].seen_flag != 0) {
            if (*table[i].seen_flag == 1) {
                report_message(SHCPRM_MSG_SPECIFIED_TWICE);
            } else {
                *table[i].seen_flag = 1;
            }
        }
        if (g_tok.kind == SHCPRM_TOKEN_DELIMITER &&
            SHCPRM_IS_TEXT(g_tok.lower, g_str_comma, 2U) &&
            parent->takes_list == 1) {
            cont = 1;
            // After a comma, only an include directory is scanned as a
            // value. A -preinclude name there is scanned as a word.
            if (table[0].kind == SHCPRM_KIND_INCLUDE_DIR) {
                g_tok.mode = SHCPRM_SCAN_VALUE;
            }
            g_tok.advance_fn();
        } else if (g_tok.kind == SHCPRM_TOKEN_DELIMITER &&
                   SHCPRM_IS_TEXT(g_tok.lower, g_str_rparen, 2U)) {
            if (parent->takes_list == 1 && parent->seen_flag[1] == 1) {
                parent->seen_flag[1] = 0;
                g_tok.mode = SHCPRM_SCAN_VALUE;
                g_tok.advance_fn();
            } else {
                report_message(SHC_MSG_INVALID_PARAM);
            }
            cont = 0;
        } else {
            if (parent->seen_flag[1] == 1) {
                report_message(SHC_MSG_INVALID_PARAM);
            } else {
                cont = 0;
            }
        }
    } while (cont == 1);
    for (i = 0; i <= count - 1; i++) {
        if (table[i].seen_flag != 0) {
            *table[i].seen_flag = 0;
        }
    }
}

void SHC_CDECL match_suboption_value(shcprm_val_opt *table, int count,
                                     shcprm_sub_opt *parent)
{
    int row;

    (void)count;
    (void)parent;
    g_tok.advance_fn();
    if (table[0].kind == SHCPRM_KIND_KEYWORD) {
        report_message(SHCPRM_MSG_BAD_OPTION_ENTRY);
#if !defined(_MSC_VER)
        // report_message ends the run for SHCPRM_MSG_BAD_OPTION_ENTRY, so
        // row, unset on this path, is never read. The native compiler can't
        // see that the call doesn't return.
        return;
#endif
    } else {
        if (g_tok.kind == SHCPRM_TOKEN_END) {
            report_message(SHC_MSG_INVALID_PARAM);
        }
        row = 0;
        if (table[0].val_check_fn(g_tok.cur, &table[0], SHCPRM_LEVEL_VALUE) ==
            0) {
            report_message(SHC_MSG_INVALID_PARAM);
        }
    }
    if (table[row].action != 0 && table[row].action->apply_fn != 0) {
        table[row].action->apply_fn(table[row].action, SHCPRM_LEVEL_VALUE, row);
    }
    g_tok.mode = SHCPRM_SCAN_VALUE;
    g_tok.advance_fn();
}

void SHC_CDECL parse_source_filename(void)
{
    char *base;
    int i;
    int j;
#if SHC_RELEASE >= 5031
    // From R31 on, VC4.1 and VC6 build the originals only with k unsigned.
    // The tests of k after its loops then branch on JB or JBE, where a
    // signed k has JL or JLE.
    unsigned int k;
    char *suffix;
#else
    int k;
#endif
    char *candidate;
    shc_file *fp;

    switch (g_tok.kind) {
    case SHCPRM_TOKEN_END:
#if SHC_RELEASE >= 5103
        if (g_prm.request->logo == 1) {
            print_banner();
        }
#endif
        report_message(SHCPRM_MSG_SOURCE_NOT_FOUND);
        break;
    case SHCPRM_TOKEN_DELIMITER:
        report_message(SHC_MSG_INVALID_PARAM);
        break;
    }
    if (g_tok.len > SHCPRM_PATH_LIMIT) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
    if (g_tok.leading_spaces < 1) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
    if (is_inside_subcommand() != 0 && g_tok.was_quoted != 0) {
#if SHC_RELEASE >= 5031
        if (is_valid_dos_basename(g_tok.cur, g_tok.len, 0) == 0) {
#else
        if (is_valid_dos_basename(g_tok.cur, g_tok.len) == 0) {
#endif
            report_message(SHC_MSG_INVALID_PARAM);
        }
    } else {
        for (j = 0; g_tok.cur[j] != '\0'; j++) {
            if (!SHCPRM_IS_ASCII(g_tok.cur[j]) || g_tok.cur[j] == '-' ||
                g_tok.cur[j] == ' ') {
                break;
            }
        }
        if (g_tok.cur[j] != '\0') {
            report_message(SHC_MSG_INVALID_PARAM);
        }
    }
    // base is a copy of the file's name, and i its length. In R04 and later,
    // VC6 builds the original only where suffix and j take them first.
    // Without j, VC6 adds a JMP after the report of an empty name. VC4.1
    // builds the original only without those. With them, VC4.1 keeps the
    // copy in ESI for the scan for a dot. R32 to R03 keep i there and read
    // base from the stack.
#if SHC_VC6
    suffix = dup_string_n(file_name_of(g_tok.cur), 0);
    base = suffix;
    j = (int)strlen(base);
    if (j == 0) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
    i = j;
#else
    base = dup_string_n(file_name_of(g_tok.cur), 0);
    i = (int)strlen(base);
    if (i == 0) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
#endif
    while (i >= 0 && base[i] != '.') {
        i--;
    }
    if (i < 0) {
        candidate = dup_string_n(g_tok.cur, g_tok.len + SHCPRM_EXT_ROOM);
        switch (g_prm.cpp_driver) {
        case 1:
            for (k = 0; k < SHCPRM_DEFAULT_EXT_COUNT; k++) {
                strcat(candidate, g_default_exts[k]);
                fp = stock_fopen(candidate, g_str_mode_r);
                if (fp != 0) {
                    stock_fclose(fp);
                    break;
                }
                candidate[g_tok.len] = '\0';
            }
#if SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101
            // k is the index of the extension that opened, or
            // SHCPRM_DEFAULT_EXT_COUNT when none did. R31 to R01 test
            // k <= SHCPRM_DEFAULT_EXT_COUNT, which holds either way.
            if (k <= SHCPRM_DEFAULT_EXT_COUNT) {
#else
            if (k < SHCPRM_DEFAULT_EXT_COUNT) {
#endif
                break;
            }
            // fall through
        case 0:
            // ".c", which from R31 on is the last of g_default_exts.
#if SHC_RELEASE >= 5031
            strcat(candidate, g_default_exts[SHCPRM_DEFAULT_EXT_COUNT - 1]);
#else
            strcat(candidate, g_c_ext);
#endif
            fp = stock_fopen(candidate, g_str_mode_r);
            if (fp != 0) {
                stock_fclose(fp);
#if SHC_RELEASE >= 5031
                g_prm.request->cpp_mode = 0;
            } else {
                candidate[g_tok.len] = '\0';
                for (k = 0; k < SHCPRM_CPP_SOURCE_EXT_COUNT; k++) {
                    strcat(candidate, g_cpp_source_exts[k]);
                    fp = stock_fopen(candidate, g_str_mode_r);
                    if (fp != 0) {
                        stock_fclose(fp);
                        if (g_prm.request->language != SHCPRM_LANGUAGE_C) {
                            g_prm.request->cpp_mode = 1;
                        }
                        break;
                    }
                    candidate[g_tok.len] = '\0';
                }
                if (k < SHCPRM_CPP_SOURCE_EXT_COUNT) {
                    break;
                }
#else
            } else {
#endif
                candidate[g_tok.len] = '\0';
                g_prm.request->src_file = candidate;
#if SHC_RELEASE >= 5103
                if (g_prm.request->logo == 1) {
                    print_banner();
                }
#endif
                report_message(SHCPRM_MSG_CANNOT_OPEN_SOURCE);
            }
            break;
        }
#if SHC_RELEASE >= 5101
        if (strlen(candidate) > (unsigned int)SHCPRM_PATH_LIMIT) {
            report_message(SHC_MSG_INVALID_PARAM);
        }
#endif
        g_prm.request->src_file = candidate;
    } else {
        g_prm.request->src_file = dup_string_n(g_tok.cur, 0);
        fp = stock_fopen(g_tok.cur, g_str_mode_r);
        if (fp != 0) {
            stock_fclose(fp);
        } else {
#if SHC_RELEASE >= 5103
            if (g_prm.request->logo == 1) {
                print_banner();
            }
#endif
            report_message(SHCPRM_MSG_CANNOT_OPEN_SOURCE);
        }
#if SHC_RELEASE >= 5031
        // VC6's suffix already holds base. VC6 builds the original only by
        // adding i to suffix. With suffix = base + i, it holds base in EBX
        // and forms suffix with LEA EBP,[ESI+EBX]. The original holds base
        // in EBP and adds ESI to it.
#if SHC_VC6
        suffix += i;
#else
        suffix = base + i;
#endif
        for (k = 0; k < SHCPRM_CPP_SOURCE_EXT_COUNT; k++) {
            if (strcmp(suffix, g_cpp_source_exts[k]) == 0 &&
                g_prm.request->language != SHCPRM_LANGUAGE_C) {
                g_prm.request->cpp_mode = 1;
                break;
            }
        }
#endif
    }
    stock_free(base);
    g_prm.parsed_count++;
}
