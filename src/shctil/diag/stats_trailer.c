// Write the listing's trailer: the statistics pages, then the command
// parameters.

// shctil_listing.h stands first, apart from the sorted block. The headers'
// order moves VC4.1's ties as a count of names does. With all three in one
// sorted block, R28's and R32's emit_command_parameters test g_saved_argv[i]
// at [EAX+EDX], not [EDX+EAX]. R10's emit_listing_statistics then keeps pad
// in EBX, not EDX. No counts settle both functions in R32 with that order.
#include "shctil_listing.h"

#include "shctil_driver.h"
#include "shctil_io.h"

void SHC_CDECL emit_listing_trailer(void)
{
    g_listing_fp = stock_fopen(g_til_info->list_path, g_str_mode_a);
    if (g_listing_fp == 0) {
        report_error_and_exit(SHC_MSG_OPEN_FAILED);
    }
    if ((g_til_info->list_flags & SHC_LIST_STATISTICS) != 0) {
        emit_listing_statistics();
    }
    emit_command_parameters();
    if (stock_fclose(g_listing_fp) != 0) {
        report_error_and_exit(SHC_MSG_CLOSE_FAILED);
    }
    finalize_listing_file();
}

// The kind of the last $G section that the row loops skip, and whether a kind
// is a $G section's. R10 has a "$8" twin of each $G section.
#if SHC_RELEASE == 5010
#define SHCTIL_SEC_LAST_GBR SHC_SECTION_G1_8
#define SHCTIL_SEC_IS_GBR(kind)                                                \
    ((kind) == SHC_SECTION_G0 || (kind) == SHC_SECTION_G0_8 ||                 \
     (kind) == SHC_SECTION_G1 || (kind) == SHC_SECTION_G1_8)
#else
#define SHCTIL_SEC_LAST_GBR SHC_SECTION_G1
#define SHCTIL_SEC_IS_GBR(kind)                                                \
    ((kind) == SHC_SECTION_G0 || (kind) == SHC_SECTION_G1)
#endif

// Write the size at p to buf in hex: a section's int, or the long total.
// format_long_hex reads the four bytes at p. On a little-endian host they
// are a wider native long's low bytes.
#define format_stat_hex(p, buf) format_long_hex((const char *)(p), buf)

// Write one of a request's 32-bit counts in decimal. The original passes
// the count's address as a long's. A native long may be wider, so that
// build copies the count.
#if !defined(_MSC_VER)
static void format_stat_count(const int *count, char *buf)
{
    long value;

    value = *count;
    format_long_decimal(&value, buf);
}
#else
#define format_stat_count(count, buf)                                          \
    format_long_decimal((const long *)(count), buf)
#endif

void SHC_CDECL emit_listing_statistics(void)
{
    long total_syms;
    int page_no;
    int list_length;
    int line_no;
    int no_width_limit;
    long total_size;
    int no_page_limit;
    int more_sections;
    int row_idx;
    int max_row;
    int has_wrap;
    int list_width;
    int i;
    int j;
    int pad;
    shc_cmn_section *sec_node;
    int has_line;

    if (g_til_info != 0 && g_til_info->list_width != 0) {
        no_width_limit = 0;
        list_width = g_til_info->list_width;
    } else {
        no_width_limit = 1;
        list_width = 0;
    }
    if (g_til_info != 0 && g_til_info->list_length != 0) {
        no_page_limit = 0;
        list_length = g_til_info->list_length;
    } else {
        no_page_limit = 1;
        list_length = 0;
    }
    // The original has each of these loops, though some share a bound.
    for (i = 0; i < SHCTIL_STAT_LINE_CLEARED; i++) {
        g_stat_line_buf[i] = '\0';
    }
    for (i = 0; i < SHCTIL_STAT_LINE_CLEARED; i++) {
        g_stat_wrap_buf[i] = '\0';
    }
    for (i = 0; i < SHCTIL_STAT_COUNT_CLEARED; i++) {
        g_stat_warn_buf[i] = '\0';
        g_stat_err_buf[i] = '\0';
    }
    for (i = 0; i < SHCTIL_STAT_COUNT_CLEARED; i++) {
        g_stat_lines_buf[i] = '\0';
        g_stat_info_buf[i] = '\0';
    }
    for (i = 0; i < SHCTIL_STAT_SECNAME_CLEARED; i++) {
        g_stat_secname_buf[i] = '\0';
    }
    for (i = 0; i < SHCTIL_STAT_SIZE_CLEARED; i++) {
        g_stat_totalsize_buf[i] = '\0';
        g_stat_secsize_buf[i] = '\0';
    }
    for (i = 0; i < SHCTIL_STAT_COUNT_CLEARED; i++) {
        g_stat_extdef_buf[i] = '\0';
        g_stat_extref_buf[i] = '\0';
    }
    for (i = 0; i < SHCTIL_STAT_COUNT_CLEARED; i++) {
        g_stat_intext_buf[i] = '\0';
    }
    format_stat_count(&g_til_info->err_count, g_stat_err_buf);
    format_stat_count(&g_til_info->warn_count, g_stat_warn_buf);
    format_stat_count(&g_til_info->info_count, g_stat_info_buf);
    format_stat_count(&g_til_info->source_lines, g_stat_lines_buf);
    if (g_til_info != 0 && g_error_reported != 1) {
        max_row = SHCTIL_STAT_ROW_SYMBOLS;
        sec_node = g_til_info->section_list;
        total_size = 0;
        while (sec_node != 0) {
            total_size += sec_node->sizes[SHCTIL_SIZE_BSS] +
                          sec_node->sizes[SHCTIL_SIZE_PROGRAM] +
                          sec_node->sizes[SHCTIL_SIZE_CONST] +
                          sec_node->sizes[SHCTIL_SIZE_DATA];
            sec_node = sec_node->next;
        }
        format_stat_hex(&total_size, g_stat_totalsize_buf);
        format_stat_count(&g_til_info->extref_count, g_stat_extref_buf);
        format_stat_count(&g_til_info->extdef_count, g_stat_extdef_buf);
#if SHC_VC4 && SHC_RELEASE >= 5101
        {
            // VC4.1 builds R01's and R03's original only with each count loaded
            // through a volatile pointer and the three summed in a local.
            // Summed in one expression, it adds extref_count before
            // extdef_count.
            long count = ((volatile shc_cmn_info *)g_til_info)->label_count;
            count += ((volatile shc_cmn_info *)g_til_info)->extdef_count;
            count += ((volatile shc_cmn_info *)g_til_info)->extref_count;
            total_syms = count;
        }
#else
        total_syms = g_til_info->extdef_count + g_til_info->extref_count +
                     g_til_info->label_count;
#endif
        format_long_decimal(&total_syms, g_stat_intext_buf);
    } else {
        max_row = SHCTIL_STAT_ROW_SOURCE_LINES;
    }
    page_no = 1;
    has_wrap = 0;
    more_sections = 0;
    sec_node = g_til_info->section_list;
    row_idx = 0;
    format_listing_title(g_stat_line_buf, page_no);
    has_line = 1;
    while (has_line != 0 || has_wrap != 0) {
        for (line_no = 1; no_page_limit != 0 || line_no <= list_length;
             line_no++) {
            if (has_line == 0 && has_wrap == 0) {
                if (row_idx <= max_row) {
                    // Without message_all, the information row is blank,
                    // or holds the fatal line once g_fatal_reported is 1.
                    // The fatal row is then blank.
                    if (row_idx != SHCTIL_STAT_ROW_INFO ||
                        g_til_info->message_all != 0) {
                        strcpy(g_stat_line_buf, g_stats_rows[row_idx].label);
                    }
                    if (g_stats_rows[row_idx].mid != 0) {
                        if (row_idx >= SHCTIL_STAT_ROW_PROGRAM &&
                            row_idx <= SHCTIL_STAT_ROW_BSS) {
                            switch (row_idx) {
                            case SHCTIL_STAT_ROW_PROGRAM:
                                strcpy(g_stat_secname_buf,
                                       g_til_info->sec_program);
                                i = SHCTIL_SIZE_PROGRAM;
                                break;
                            case SHCTIL_STAT_ROW_CONST:
                                strcpy(g_stat_secname_buf,
                                       g_til_info->sec_const);
                                i = SHCTIL_SIZE_CONST;
                                break;
                            case SHCTIL_STAT_ROW_DATA:
                                if (!SHCTIL_SEC_IS_GBR(sec_node->kind)) {
                                    strcpy(g_stat_secname_buf,
                                           g_til_info->sec_data);
                                }
                                i = SHCTIL_SIZE_DATA;
                                break;
                            case SHCTIL_STAT_ROW_BSS:
                                strcpy(g_stat_secname_buf, g_til_info->sec_bss);
                                i = SHCTIL_SIZE_BSS;
                                break;
                            }
                            if (sec_node->kind == SHC_SECTION_G0) {
                                strcat(g_stat_secname_buf, g_str_sec_g0);
#if SHC_RELEASE == 5010
                            } else if (sec_node->kind == SHC_SECTION_G0_8) {
                                strcat(g_stat_secname_buf, "$G0$8");
#endif
                            } else if (sec_node->kind == SHC_SECTION_G1) {
                                strcat(g_stat_secname_buf, g_str_sec_g1);
#if SHC_RELEASE == 5010
                            } else if (sec_node->kind == SHC_SECTION_G1_8) {
                                strcat(g_stat_secname_buf, "$G1$8");
#endif
                            } else if (sec_node->name != 0) {
                                strcat(g_stat_secname_buf, sec_node->name);
                            }
                            format_stat_hex(&sec_node->sizes[i],
                                            g_stat_secsize_buf);
                            strcat(g_stat_line_buf, g_stats_rows[row_idx].mid);
                            for (i = 0; i < SHCTIL_STAT_SECNAME_CLEARED; i++) {
                                g_stat_secname_buf[i] = '\0';
                            }
                            sec_node = sec_node->next;
                            if (sec_node != 0 &&
                                row_idx == SHCTIL_STAT_ROW_DATA) {
                                // A $G section without data gets no data
                                // row. The original takes those sections
                                // to follow in order, and reads through a
                                // null if the list ends among them. The
                                // native build stops at the list's end.
#if !defined(_MSC_VER)
                                for (i = SHC_SECTION_G0;
                                     i <= SHCTIL_SEC_LAST_GBR && sec_node != 0;
                                     i++) {
                                    if (sec_node->kind == i &&
                                        sec_node->sizes[SHCTIL_SIZE_DATA] ==
                                            0) {
                                        sec_node = sec_node->next;
                                    }
                                }
#else
                                if (sec_node->kind == SHC_SECTION_G0 &&
                                    sec_node->sizes[SHCTIL_SIZE_DATA] == 0) {
                                    sec_node = sec_node->next;
                                }
#if SHC_RELEASE == 5010
                                if (sec_node->kind == SHC_SECTION_G0_8 &&
                                    sec_node->sizes[SHCTIL_SIZE_DATA] == 0) {
                                    sec_node = sec_node->next;
                                }
#endif
                                if (sec_node->kind == SHC_SECTION_G1 &&
                                    sec_node->sizes[SHCTIL_SIZE_DATA] == 0) {
                                    sec_node = sec_node->next;
                                }
#if SHC_RELEASE == 5010
                                if (sec_node->kind == SHC_SECTION_G1_8 &&
                                    sec_node->sizes[SHCTIL_SIZE_DATA] == 0) {
                                    sec_node = sec_node->next;
                                }
#endif
#endif
                            } else if (sec_node != 0 &&
                                       sec_node->kind == SHC_SECTION_G0) {
                                // The other rows skip the $G sections.
#if SHC_RELEASE == 5010
                                while (sec_node != 0 &&
                                       sec_node->kind !=
                                           SHCTIL_SEC_LAST_GBR + 1) {
                                    sec_node = sec_node->next;
                                }
#elif !defined(_MSC_VER)
                                // The original takes "$G1" to follow.
                                sec_node = sec_node->next;
                                if (sec_node != 0) {
                                    sec_node = sec_node->next;
                                }
#else
                                sec_node = sec_node->next->next;
#endif
                            }
                            if (sec_node != 0) {
                                more_sections = 1;
                            } else {
                                more_sections = 0;
                                sec_node = g_til_info->section_list;
                            }
                            if (g_stats_rows[row_idx].suffix != 0) {
                                strcat(g_stat_line_buf,
                                       g_stats_rows[row_idx].suffix);
                            }
                        } else if (row_idx == SHCTIL_STAT_ROW_FATAL &&
                                   g_fatal_reported == 1 &&
                                   g_til_info->message_all != 0) {
                            // row_idx is SHCTIL_STAT_ROW_FATAL here. VC4.1, R10
                            // to R03, builds the original only with row_idx.
                            // With the constant, it reads the row's mid from a
                            // fixed address. It also keeps its pointer into
                            // g_stats_rows 4 bytes further on. VC6, R04 to
                            // R13, builds the original only with the
                            // constant. With row_idx, it compares row_idx
                            // with SHCTIL_STAT_ROW_INFO in memory, where the
                            // original loads it into EAX.
#if SHC_VC4
                            strcpy(g_stat_line_buf, g_stats_rows[row_idx].mid);
#else
                            strcpy(g_stat_line_buf,
                                   g_stats_rows[SHCTIL_STAT_ROW_FATAL].mid);
#endif
                        }
                    }
                    if (g_stats_rows[row_idx].value != 0) {
                        if (row_idx == SHCTIL_STAT_ROW_INFO &&
                            g_til_info->message_all == 0) {
                            if (g_fatal_reported == 1) {
                                strcpy(g_stat_line_buf,
                                       g_stats_rows[SHCTIL_STAT_ROW_FATAL].mid);
                            }
                        } else {
                            // VC4.1 builds R26's original only with the two
                            // subtractions in two statements, and each other
                            // VC4.1 release's only with them in one. With two,
                            // it keeps pad in EBX and the row's value in EDX.
                            // With one, it keeps them in EDX and EDI. VC6 takes
                            // either.
#if SHC_VC4 && SHC_RELEASE == 5026
                            pad = g_stats_rows[row_idx].value_col -
                                  (int)strlen(g_stat_line_buf);
                            pad -= (int)strlen(g_stats_rows[row_idx].value);
#else
                            pad = g_stats_rows[row_idx].value_col -
                                  (int)strlen(g_stat_line_buf) -
                                  (int)strlen(g_stats_rows[row_idx].value);
#endif
                            for (i = 0; i < pad; i++) {
                                strcat(g_stat_line_buf, g_str_space);
                            }
                            strcat(g_stat_line_buf,
                                   g_stats_rows[row_idx].value);
                        }
                    }
                    if ((row_idx >= SHCTIL_STAT_ROW_PROGRAM &&
                         row_idx <= SHCTIL_STAT_ROW_BSS) ||
                        row_idx == SHCTIL_STAT_ROW_TOTAL_SIZE) {
                        for (i = 0; i < SHCTIL_STAT_SIZE_CLEARED; i++) {
                            g_stat_secsize_buf[i] = '\0';
                        }
                        strcat(g_stat_line_buf, g_str_bytes_nl);
                    }
                    for (i = 0; g_stat_line_buf[i] != '\0' &&
                                g_stat_line_buf[i] != '\n';
                         i++) {
                    }
                    if (g_stat_line_buf[i] != '\n') {
                        strcat(g_stat_line_buf, g_str_newline);
                    }
                    has_line = 1;
                    if (no_width_limit == 0 &&
                        strlen(g_stat_line_buf) > (shc_size_t)list_width) {
                        i = 0;
                        for (j = list_width; g_stat_line_buf[j] != '\0'; j++) {
                            g_stat_wrap_buf[i++] = g_stat_line_buf[j];
                        }
                        g_stat_line_buf[list_width] = '\0';
                        g_stat_wrap_buf[i] = '\0';
                        has_wrap = 1;
                    }
                    // A section row repeats for each section it doesn't
                    // pass over. Then the next row starts again at the
                    // list's head.
                    if (more_sections == 0) {
                        row_idx++;
                    }
                } else {
                    if (no_page_limit != 0) {
                        return;
                    }
                    g_stat_line_buf[0] = '\n';
                    g_stat_line_buf[1] = '\0';
                    has_line = 1;
                }
            }
            if (has_line != 0) {
                if (stock_fputs(g_stat_line_buf, g_listing_fp) == -1) {
                    report_error_and_exit(SHC_MSG_WRITE_FAILED);
                }
                for (i = 0; i < SHCTIL_STAT_LINE_CLEARED; i++) {
                    g_stat_line_buf[i] = '\0';
                }
                has_line = 0;
            } else if (has_wrap != 0) {
                if (stock_fputs(g_stat_wrap_buf, g_listing_fp) == -1) {
                    report_error_and_exit(SHC_MSG_WRITE_FAILED);
                }
                for (i = 0; i < SHCTIL_STAT_LINE_CLEARED; i++) {
                    g_stat_wrap_buf[i] = '\0';
                }
                has_wrap = 0;
            }
        }
        if (row_idx <= max_row) {
            page_no++;
            format_listing_title(g_stat_line_buf, page_no);
            has_line = 1;
        }
    }
}

void SHC_CDECL emit_command_parameters(void)
{
    // VC4.1 builds R01's and R03's original only with col declared first, and
    // R26's, R28's and R32's only with list_width first. R01 and R03 compare
    // list_width with col, and the others col with list_width. R10 and VC6 take
    // either.
#if SHC_VC4 && SHC_RELEASE >= 5101
    int col;
    int list_width;
#else
    int list_width;
    int col;
#endif
    int i;
    int j;

    if (g_til_info != 0) {
        list_width = g_til_info->list_width;
    } else {
        list_width = 0;
    }
    for (j = 0; j < SHCTIL_CMD_CLEARED; j++) {
        g_cmd_full_buf[j] = '\0';
    }
    for (i = SHC_FIRST_COMMAND_ARG; g_saved_argv[i] != 0; i++) {
        strcat(g_cmd_full_buf, g_saved_argv[i]);
        strcat(g_cmd_full_buf, g_str_space);
    }
    strcat(g_cmd_full_buf, g_str_newline);
    if (stock_fputs(g_str_cmd_param_hdr, g_listing_fp) == -1) {
        report_error_and_exit(SHC_MSG_WRITE_FAILED);
    }
    for (j = 0; j < SHCTIL_CMD_CLEARED; j++) {
        g_cmd_line_buf[j] = '\0';
    }
    col = 0;
    for (i = 0; g_cmd_full_buf[i] != '\0'; i++) {
        g_cmd_line_buf[col] = g_cmd_full_buf[i];
        col++;
        if (list_width != 0 && col >= list_width) {
            g_cmd_line_buf[col] = '\n';
            g_cmd_line_buf[col + 1] = '\0';
            if (stock_fputs(g_cmd_line_buf, g_listing_fp) == -1) {
                report_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            col = 0;
            for (j = 0; j < SHCTIL_CMD_CLEARED; j++) {
                g_cmd_line_buf[j] = '\0';
            }
        }
    }
    if (strlen(g_cmd_line_buf) != 0) {
        strcat(g_cmd_line_buf, g_str_newline);
        // The original appends "" here.
        strcat(g_cmd_line_buf, g_str_empty);
        if (stock_fputs(g_cmd_line_buf, g_listing_fp) == -1) {
            report_error_and_exit(SHC_MSG_WRITE_FAILED);
        }
    }
}
