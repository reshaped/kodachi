// Write one diagnostic from its catalog text.

// shctil_msg.h stands first, apart from the sorted block. The headers' order
// moves VC4.1's ties as a count of names does. With all four in one sorted
// block, R32's emit_diagnostic compares c_idx with g_c_msg_count, where the
// original compares the count with c_idx. No count settles it in that order.
#include "shctil_msg.h"

#include "shctil_demangle.h"
#include "shctil_driver.h"
#include "shctil_io.h"

// The byte of a catalog text that gives its class, as the W of " (W)".
#define SHCTIL_MSG_CLASS_AT 2
// The digits a message's number is written in.
#define SHCTIL_CODE_DIGITS 4
// The length of g_str_omitted_prefix.
#define SHCTIL_OMITTED_PREFIX_LEN 3U

void SHC_CDECL emit_diagnostic(shctil_diag *node)
{
    // get_full_path writes at most SHCTIL_FULL_PATH_SIZE bytes here. Each
    // release's larger size only reproduces the original's stack frame.
#if SHC_RELEASE >= 5101
    char full_path_buf[504];
#else
    char full_path_buf[260];
#endif
#if SHC_RELEASE >= 5026
    char mangled_buf[SHCTIL_DM_NAME_SIZE];
    char *demangled_ptr;
    int param_dropped;
    int missing_param_err;
#endif
    long num_tmp;
    shc_cmn_file_tag *file_entry;
    int c_idx;
    int cpp_idx;
    shc_file *msg_fp;
    shctil_catalog_entry *offsets;
    int i;
    int len;
    int pad;
    shc_file *out_fp;
    int j;

    if (g_til_info != 0 && g_til_info->err_file != 0) {
        out_fp = stock_fopen(g_til_info->err_file, g_str_mode_a);
        if (out_fp == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
    } else {
        out_fp = &g_stdout_file;
    }
    num_tmp = node->line.line_no;
    format_long_decimal(&num_tmp, g_line_str_buf);
    if (g_til_info != 0) {
        file_entry = g_til_info->file_tags;
        while (file_entry != 0 && file_entry->tag != node->file_tag) {
            file_entry = file_entry->next;
        }
    } else {
        file_entry = 0;
    }
    cpp_idx = -1;
    c_idx = -1;
    if (node->code < SHCTIL_CPP_FIRST) {
        for (c_idx = 0; c_idx < g_c_msg_count; c_idx++) {
            if (g_c_msg_offsets[c_idx].code == node->code) {
                break;
            }
        }
    } else {
        for (cpp_idx = 0; cpp_idx < g_cpp_msg_count; cpp_idx++) {
            if (g_cpp_msg_offsets[cpp_idx].code == node->code) {
                break;
            }
        }
    }
    if (cpp_idx == -1 && c_idx < g_c_msg_count) {
        msg_fp = g_c_msg_fp;
        offsets = g_c_msg_offsets;
    } else if (c_idx == -1 && cpp_idx < g_cpp_msg_count) {
        msg_fp = g_cpp_msg_fp;
        offsets = g_cpp_msg_offsets;
        c_idx = cpp_idx;
    } else {
        int msg_class;

        msg_class = node->code / SHCTIL_MSG_CLASS_SPAN;
        if (msg_class == SHCTIL_C_INTERNAL_CLASS ||
            msg_class == SHCTIL_CPP_INTERNAL_CLASS) {
            report_error_and_exit(node->code);
        } else if (node->code == 0) {
            report_error_and_exit(-1);
        } else {
            report_error_and_exit(SHCTIL_MSG_UNKNOWN_NUMBER);
        }
#if !defined(_MSC_VER)
        // report_error_and_exit never returns. The native build returns
        // here too, so its compiler sees msg_fp and offsets set where they
        // are read.
        return;
#endif
    }
    stock_fseek(msg_fp, offsets[c_idx].file_offset, SHCTIL_SEEK_SET);
    if (read_text_line(g_msg_text_buf, SHCTIL_MSG_TEXT_SIZE, msg_fp) == -1) {
        report_error_and_exit(SHC_MSG_READ_FAILED);
    }
    num_tmp = offsets[c_idx].code;
    format_long_decimal(&num_tmp, g_code_str_buf);
    len = (int)strlen(g_code_str_buf);
    if (len < SHCTIL_CODE_DIGITS) {
        memcpy(g_code_tmp_buf, g_code_str_buf, (shc_size_t)SHCTIL_CODE_DIGITS);
        for (i = 0, pad = SHCTIL_CODE_DIGITS - len; i < pad; i++) {
            g_code_str_buf[i] = '0';
        }
        for (j = 0; g_code_tmp_buf[j] != '\0'; j++, i++) {
            g_code_str_buf[i] = g_code_tmp_buf[j];
        }
        g_code_str_buf[SHCTIL_CODE_DIGITS] = '\0';
    }
#if SHC_RELEASE >= 5026
    param_dropped = 0;
    missing_param_err = 0;
#endif
    if (node->param != 0) {
        for (i = 0; g_msg_text_buf[i] != '\0' && g_msg_text_buf[i] != '@';
             i++) {
        }
        if (g_msg_text_buf[i] == '\0') {
            node->param = 0;
        }
#if SHC_RELEASE >= 5026
        else if (stock_strncmp(g_str_omitted_prefix, node->param,
                               SHCTIL_OMITTED_PREFIX_LEN) == 0 &&
                 SHC_CMN_IS_CPP(g_til_info)) {
            node->param = 0;
            g_msg_text_buf[i - 1] = '\0';
            i++;
            param_dropped = 1;
            if (g_msg_text_buf[i + 1] == ' ') {
                i++;
            }
        }
#endif
        // VC6, R04 to R13, builds the original only with the text ended here
        // and again in the other branch. With one end after both, VC6 keeps
        // zero in EBX and 1 in EDI, where the original keeps zero in EDI.
        // VC4.1 takes either.
        g_msg_text_buf[i] = '\0';
        i++;
    } else {
        for (i = 0; g_msg_text_buf[i] != '\0'; i++) {
            if (g_msg_text_buf[i] == '@') {
#if SHC_RELEASE == 5010
                report_error_and_exit(SHCTIL_MSG_MISSING_PARAM);
#else
                if (node->code == SHCTIL_MSG_OPTIONAL_PARAM) {
                    g_msg_text_buf[i - 1] = '\n';
                    break;
                }
                missing_param_err = 1;
#endif
            }
        }
        g_msg_text_buf[i] = '\0';
        i++;
    }
    if ((g_msg_text_buf[SHCTIL_MSG_CLASS_AT] == 'X' ||
         g_msg_text_buf[SHCTIL_MSG_CLASS_AT] == 'x') &&
        node->code < SHCTIL_C_ERROR_FIRST) {
        if (node->code < SHCTIL_C_WARNING_FIRST) {
            g_til_info->info_count--;
        } else {
            g_til_info->warn_count--;
        }
        goto close_out;
    }
    write_diag_string(g_str_diag_prefix, out_fp);
    if (file_entry != 0) {
        if (g_til_info->errorpath != 0 &&
            strcmp(g_til_info->src_file, file_entry->name) != 0) {
            get_full_path(file_entry->name, full_path_buf);
            if (strlen(full_path_buf) != 0) {
                write_diag_string(full_path_buf, out_fp);
            } else {
                write_diag_string(file_entry->name, out_fp);
            }
        } else {
            write_diag_string(file_entry->name, out_fp);
        }
    } else if (g_til_info != 0 && g_til_info->src_file != 0) {
        write_diag_string(g_til_info->src_file, out_fp);
    }
    write_diag_string(g_str_diag_lparen, out_fp);
    write_diag_string(g_line_str_buf, out_fp);
    write_diag_string(g_str_diag_rparen_colon, out_fp);
    write_diag_string(g_code_str_buf, out_fp);
    write_diag_string(g_msg_text_buf, out_fp);
#if SHC_RELEASE >= 5026
    demangled_ptr = 0;
#endif
    if (node->param != 0) {
#if SHC_RELEASE == 5010
        write_diag_string(node->param, out_fp);
#else
        if ((node->code == SHCTIL_MSG_SYMBOL_WARNING ||
             node->code == SHCTIL_MSG_SYMBOL_INFO) &&
            g_til_info != 0 && SHC_CMN_IS_CPP(g_til_info)) {
            mangled_buf[0] = '_';
            strcpy(&mangled_buf[1], node->param);
            if (demangle_cpp_symbol(mangled_buf, &demangled_ptr) == 0) {
                write_diag_string(demangled_ptr, out_fp);
            } else {
                write_diag_string(mangled_buf, out_fp);
            }
        } else {
            write_diag_string(node->param, out_fp);
        }
#endif
        write_diag_string(&g_msg_text_buf[i], out_fp);
    }
#if SHC_RELEASE >= 5026
    else if (param_dropped == 1) {
        write_diag_string(&g_msg_text_buf[i], out_fp);
    }
#endif
close_out:
    if (g_til_info != 0 && g_til_info->err_file != 0) {
        if (stock_fclose(out_fp) != 0) {
            report_error_and_exit(SHC_MSG_CLOSE_FAILED);
        }
    }
#if SHC_RELEASE >= 5026
    if (missing_param_err == 1) {
        report_error_and_exit(SHCTIL_MSG_MISSING_PARAM);
    }
#endif
}
