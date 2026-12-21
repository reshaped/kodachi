// Source line accumulation, multibyte-aware column wrapping, and row emission
// for paginated .lst text listings and 6-byte binary-prefixed .obl object
// listings.
#include "shcfrt_io.h"
#include "shcfrt_macro.h"

#define LIST_MARK_COLUMN 22

void SHC_CDECL emit_source_listing_line(const char *buf, int len, int line_no,
                                        int mode, int list_no)
{
    short overflow_flag;
    int saved_debug;
    short cont_flag;
    short tab_rem;
    char field_buf[12];
    short i;
    short col;
    int ch_w;

    i = 0;
    cont_flag = 0;
    overflow_flag = 0;
    if (mode > 0) {
        g_lst_mark_mode = mode;
    }
    if (g_lst_phys_line == 0) {
        g_lst_phys_line = line_no;
    }
    saved_debug = g_debug_flags;
    g_debug_flags = 0;
    if (len > 0) {
        while (i < len) {
            if (g_lst_buf_ptr - g_lst_line_buf > SHCFRT_LINE_END) {
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_lst_phys_line, SHCFRT_MSG_LINE_TOO_LONG,
                                   0);
                overflow_flag = 1;
                *(g_lst_buf_ptr - 1) = '\n';
                break;
            }
            *g_lst_buf_ptr = buf[i];
            g_lst_buf_ptr++;
            i++;
        }
        if (*(g_lst_buf_ptr - 1) == '\n') {
            if (g_cmn_info->list_enabled == 1 &&
                ((g_cmn_info->list_flags & SHC_LIST_INCLUDE) != 0 ||
                 (g_cmn_info->list_flags & SHC_LIST_OBJECT) != 0 ||
                 g_cur_file_ctx == &g_root_file_ctx[0])) {
                g_lst_buf_ptr--;
                buf = g_lst_line_buf;
                tab_rem = 0;
                // Under SHC_LIST_OBJECT, prefix every physical row (including
                // wrapped continuation rows) with the 2-byte file tag and
                // 4-byte line number for SHCASM, and suppress page headers.
                do {
                    if ((g_cmn_info->list_flags & SHC_LIST_OBJECT) != 0) {
                        if (write_cmn_bytes(g_lst_stream->fp,
                                            &g_cur_file_ctx->file_rec->tag,
                                            2) == -1) {
                            report_cmn_message(g_cmn_info->src_file, 0,
                                               SHC_MSG_WRITE_FAILED, 0);
                            fatal_exit(SHC_STAGE_STATUS_FATAL);
                        }
                        if (write_cmn_bytes(g_lst_stream->fp, &g_lst_phys_line,
                                            4) == -1) {
                            report_cmn_message(g_cmn_info->src_file, 0,
                                               SHC_MSG_WRITE_FAILED, 0);
                            fatal_exit(SHC_STAGE_STATUS_FATAL);
                        }
                    }
                    if ((g_list_page_no == 0 ||
                         (g_cmn_info->list_length != 0 &&
                          g_list_line_no > g_cmn_info->list_length - 4)) &&
                        (g_cmn_info->list_flags & SHC_LIST_OBJECT) == 0) {
                        start_listing_page();
                    }
                    if (cont_flag == 0) {
                        int wret;

                        cont_flag = 1;
                        if ((g_cmn_info->list_flags & SHC_LIST_OBJECT) != 0) {
                            wret =
                                write_cmn_bytes(g_lst_stream->fp, "     ", 5);
                        } else {
                            format_uint_padded_trunc((unsigned int)list_no,
                                                     field_buf, 5);
                            wret =
                                write_cmn_bytes(g_lst_stream->fp, field_buf, 5);
                        }
                        if (wret == -1) {
                            report_cmn_message(g_cmn_info->src_file, 0,
                                               SHC_MSG_WRITE_FAILED, 0);
                            fatal_exit(SHC_STAGE_STATUS_FATAL);
                        }
                        field_buf[0] = ' ';
                        format_padded_filename(g_cur_file_ctx->file_rec->name,
                                               &field_buf[1], 10);
                        if (write_cmn_bytes(g_lst_stream->fp, field_buf, 11) ==
                            -1) {
                            report_cmn_message(g_cmn_info->src_file, 0,
                                               SHC_MSG_WRITE_FAILED, 0);
                            fatal_exit(SHC_STAGE_STATUS_FATAL);
                        }
                        format_int_padded(g_lst_phys_line, field_buf, 6);
                        if (write_cmn_bytes(g_lst_stream->fp, field_buf, 6) ==
                            -1) {
                            report_cmn_message(g_cmn_info->src_file, 0,
                                               SHC_MSG_WRITE_FAILED, 0);
                            fatal_exit(SHC_STAGE_STATUS_FATAL);
                        }
                        if (g_lst_mark_mode == 2) {
                            ch_w = 4;
                            if (write_cmn_bytes(g_lst_stream->fp, " X  ",
                                                ch_w) == -1) {
                                report_cmn_message(g_cmn_info->src_file, 0,
                                                   SHC_MSG_WRITE_FAILED, 0);
                                fatal_exit(SHC_STAGE_STATUS_FATAL);
                            }
                        } else if (g_lst_mark_mode == 1) {
                            ch_w = 4;
                            if (write_cmn_bytes(g_lst_stream->fp, "  E ",
                                                ch_w) == -1) {
                                report_cmn_message(g_cmn_info->src_file, 0,
                                                   SHC_MSG_WRITE_FAILED, 0);
                                fatal_exit(SHC_STAGE_STATUS_FATAL);
                            }
                        } else {
                            ch_w = 4;
                            if (write_cmn_bytes(g_lst_stream->fp, "    ",
                                                ch_w) == -1) {
                                report_cmn_message(g_cmn_info->src_file, 0,
                                                   SHC_MSG_WRITE_FAILED, 0);
                                fatal_exit(SHC_STAGE_STATUS_FATAL);
                            }
                        }
                        col = (short)(ch_w + LIST_MARK_COLUMN);
                    } else {
                        if (write_cmn_bytes(g_lst_stream->fp,
                                            "                         +",
                                            SHCFRT_LIST_TEXT_COLUMN) == -1) {
                            report_cmn_message(g_cmn_info->src_file, 0,
                                               SHC_MSG_WRITE_FAILED, 0);
                            fatal_exit(SHC_STAGE_STATUS_FATAL);
                        }
                        col = SHCFRT_LIST_TEXT_COLUMN;
                        // A tab split across a row wrap leaves its remaining
                        // spaces in tab_rem without clearing tab_rem here, so
                        // further continuation rows repeat those spaces until
                        // another tab appears on the same source line.
                        if (tab_rem != 0) {
                            ch_w = tab_rem;
                            if (write_cmn_bytes(g_lst_stream->fp, g_lst_spaces,
                                                ch_w) == -1) {
                                report_cmn_message(g_cmn_info->src_file, 0,
                                                   SHC_MSG_WRITE_FAILED, 0);
                                fatal_exit(SHC_STAGE_STATUS_FATAL);
                            }
                            col = (short)(col + ch_w);
                        }
                    }
                    while (buf < g_lst_buf_ptr &&
                           (g_cmn_info->list_width == 0 ||
                            col < g_cmn_info->list_width)) {
                        if (is_mb_lead_char((int)*buf) != 0) {
                            ch_w = get_mb_char_columns(buf);
                            if (g_cmn_info->list_width != 0 &&
                                col + ch_w > g_cmn_info->list_width) {
                                break;
                            }
                            if (write_cmn_bytes(g_lst_stream->fp, buf,
                                                get_mb_char_bytes((int)*buf)) ==
                                -1) {
                                report_cmn_message(g_cmn_info->src_file, 0,
                                                   SHC_MSG_WRITE_FAILED, 0);
                                fatal_exit(SHC_STAGE_STATUS_FATAL);
                            }
                            col = (short)(col + ch_w);
                            buf += get_mb_char_bytes((int)*buf);
                        } else {
                            if (*buf == '\t') {
                                tab_rem = (short)calc_tab_spaces((int)col);
                                if (g_cmn_info->list_width != 0) {
                                    // Both arms take the smaller of tab_rem
                                    // and the columns left. VC4.1 builds its
                                    // originals only from the first: from the
                                    // second, it has 1750 bytes for 1767. VC6
                                    // builds the originals of R04 and later
                                    // only from the second: from the first,
                                    // 1694 for 1692.
#if SHC_VC4
                                    ch_w = g_cmn_info->list_width - col;
                                    if (ch_w >= tab_rem) {
                                        ch_w = tab_rem;
                                    }
#else
                                    if (tab_rem <
                                        g_cmn_info->list_width - col) {
                                        ch_w = tab_rem;
                                    } else {
                                        ch_w = g_cmn_info->list_width - col;
                                    }
#endif
                                } else {
                                    ch_w = tab_rem;
                                }
                                if (write_cmn_bytes(g_lst_stream->fp,
                                                    g_lst_spaces, ch_w) == -1) {
                                    report_cmn_message(g_cmn_info->src_file, 0,
                                                       SHC_MSG_WRITE_FAILED, 0);
                                    fatal_exit(SHC_STAGE_STATUS_FATAL);
                                }
                                tab_rem = (short)(tab_rem - ch_w);
                            } else if (*buf == '\v' || *buf == '\f') {
                                ch_w = 1;
                                if (write_cmn_bytes(g_lst_stream->fp,
                                                    g_lst_spaces, 1) == -1) {
                                    report_cmn_message(g_cmn_info->src_file, 0,
                                                       SHC_MSG_WRITE_FAILED, 0);
                                    fatal_exit(SHC_STAGE_STATUS_FATAL);
                                }
                            } else {
                                ch_w = 1;
                                if (write_cmn_bytes(g_lst_stream->fp, buf, 1) ==
                                    -1) {
                                    report_cmn_message(g_cmn_info->src_file, 0,
                                                       SHC_MSG_WRITE_FAILED, 0);
                                    fatal_exit(SHC_STAGE_STATUS_FATAL);
                                }
                            }
                            buf++;
                            col = (short)(col + ch_w);
                        }
                    }
                    if (write_cmn_bytes(g_lst_stream->fp, "\n", 1) == -1) {
                        report_cmn_message(g_cmn_info->src_file, 0,
                                           SHC_MSG_WRITE_FAILED, 0);
                        fatal_exit(SHC_STAGE_STATUS_FATAL);
                    }
                    g_list_line_no++;
                } while (buf < g_lst_buf_ptr);
            }
            g_lst_buf_ptr = g_lst_line_buf;
            g_lst_mark_mode = 0;
            g_lst_phys_line = 0;
        }
    }
    g_debug_flags = saved_debug;
    if (overflow_flag != 0) {
        // Advance g_cur_line_buf to its NUL so fatal_exit does not re-emit the
        // overflowing remainder under SHC_LIST_EXPANSION.
        g_cur_line_buf += c_strlen_local(g_cur_line_buf);
        fatal_exit(SHC_STAGE_STATUS_FATAL);
    }
}
