// Load the diagnostics file into its two lists, and build and load the
// message catalogs' index files.
#include "shctil_driver.h"
#include "shctil_io.h"
#include "shctil_msg.h"

// A catalog's message numbers lie below this.
#define SHCTIL_MSG_NUMBER_LIMIT (SHCTIL_CPP_LAST + 1)
// The sizes read_text_line is given for a catalog's number line and its text
// line. A text line that fits the second size but not emit_diagnostic's
// SHCTIL_MSG_TEXT_SIZE still gets an entry. emit_diagnostic writes the part
// that fits, without the line's newline.
#define SHCTIL_CATALOG_NUM_SIZE 10
#define SHCTIL_CATALOG_TEXT_SIZE 180
// The shortest text line: its class letter is the third byte.
#define SHCTIL_CATALOG_TEXT_MIN 3U

int SHC_CDECL load_diagnostics(void)
{
    shc_file *fp;
    int read_len;
    int has_msgs;
    shctil_diag *node;
    shctil_diag *cur;

    has_msgs = 0;
    if (g_til_info->msg_path == 0 ||
        SHCTIL_ACCESS(g_til_info->msg_path, SHC_ACCESS_EXISTS) != 0) {
        return 0;
    }
    fp = stock_fopen(g_til_info->msg_path, g_str_mode_rb);
    if (fp == 0) {
        report_error_and_exit(SHC_MSG_OPEN_FAILED);
    }
    read_len = read_cmn_bytes(fp, &g_diag_record, SHCTIL_DIAG_RECORD_SIZE);
    if (read_len == -1) {
        report_error_and_exit(SHC_MSG_READ_FAILED);
    }
    while (read_len != 0) {
        has_msgs = 1;
        node = (shctil_diag *)alloc_zeroed_or_fatal((int)sizeof(shctil_diag));
        node->code = g_diag_record.code;
        node->line.bytes[0] = g_diag_record.line_bytes[0];
        node->line.bytes[1] = g_diag_record.line_bytes[1];
        node->line.bytes[2] = g_diag_record.line_bytes[2];
        node->line.bytes[3] = g_diag_record.line_bytes[3];
        node->sort_key = g_diag_record.sort_key;
        node->file_tag = g_diag_record.file_tag;
        if (g_diag_record.param_len != 0) {
            if (read_cmn_bytes(fp, g_diag_param_buf, g_diag_record.param_len) ==
                -1) {
                report_error_and_exit(SHC_MSG_READ_FAILED);
            }
            node->param = dup_string_n(g_diag_param_buf, 0);
        }
        if (node->sort_key != 0) {
            if (g_keyed_diags == 0) {
                g_keyed_diags = node;
            } else {
                insert_keyed_diag(node);
            }
        } else {
            if (g_unkeyed_diags == 0) {
                g_unkeyed_diags = node;
            } else {
                for (cur = g_unkeyed_diags; cur->next != 0; cur = cur->next) {
                }
                cur->next = node;
            }
        }
        read_len = read_cmn_bytes(fp, &g_diag_record, SHCTIL_DIAG_RECORD_SIZE);
        if (read_len == -1) {
            report_error_and_exit(SHC_MSG_READ_FAILED);
        }
    }
    if (stock_fclose(fp) != 0) {
        report_error_and_exit(SHC_MSG_CLOSE_FAILED);
    }
    // has_msgs is 0 or 1 already. VC4.1 and VC6 build the original only with
    // the comparison, in every release. Without it, each copies has_msgs to
    // EAX. The original's VC4.1 code makes 0 or 1 of it again with CMP, SBB and
    // INC, and its VC6 code with SETNE.
    return (has_msgs != 0);
}

void SHC_CDECL insert_keyed_diag(shctil_diag *node)
{
    shctil_diag *cur;
    shctil_diag *prev;
    unsigned short key;

    if (g_first_keyed_diag == 0) {
        g_first_keyed_diag = g_keyed_diags;
    }
    key = node->sort_key;
    if (key >= g_first_keyed_diag->sort_key) {
        // node's next is null. So nothing below reaches the list, and node
        // is left off it.
        cur = node->next;
        prev = node;
    } else {
        cur = g_keyed_diags->next;
        prev = g_keyed_diags;
        if (key < g_keyed_diags->sort_key) {
            // cur is the old head's next, so the old head is dropped.
            g_keyed_diags = node;
            node->next = cur;
            return;
        }
    }
    while (cur != 0 && key >= cur->sort_key) {
        prev = cur;
        cur = cur->next;
    }
    prev->next = node;
    node->next = cur;
}

void SHC_CDECL load_catalog_indexes(void)
{
    shctil_catalog_entry rec;
    char *path;
    shc_file *fp;
    int read_len;
    int i;
    int dir_len;

    // VC6, R04 to R13, builds the original only with this first length in a
    // local. Without it, VC6 keeps fp in EBX and read_len in EDI, the reverse
    // of the original. VC4.1 takes either.
    dir_len = (int)strlen(g_lib_dir_path);
    path = dup_string_n(g_lib_dir_path, dir_len + SHCTIL_C_CATALOG_NAME_SIZE);
    strcat(path, g_str_shcerr_off);
    fp = stock_fopen(path, g_str_mode_rb);
    if (fp == 0) {
        report_error_and_exit(SHC_MSG_OPEN_FAILED);
    }
    if (read_cmn_bytes(fp, &g_c_msg_count, SHCTIL_CATALOG_FIELD_SIZE) == -1) {
        report_error_and_exit(SHC_MSG_READ_FAILED);
    }
    if (g_c_msg_count != 0) {
        g_c_msg_offsets = (shctil_catalog_entry *)alloc_zeroed_or_fatal(
            g_c_msg_count * (int)sizeof(shctil_catalog_entry));
    }
    read_len = read_cmn_bytes(fp, &rec, sizeof(rec));
    if (read_len == -1) {
        report_error_and_exit(SHC_MSG_READ_FAILED);
    }
    for (i = 0; read_len != 0; i++) {
        g_c_msg_offsets[i].code = rec.code;
        g_c_msg_offsets[i].file_offset = rec.file_offset;
        read_len = read_cmn_bytes(fp, &rec, sizeof(rec));
        if (read_len == -1) {
            report_error_and_exit(SHC_MSG_READ_FAILED);
        }
    }
    if (stock_fclose(fp) != 0) {
        report_error_and_exit(SHC_MSG_CLOSE_FAILED);
    }
    stock_free(path);
    if (SHC_CMN_IS_CPP(g_til_info)) {
        path = dup_string_n(g_lib_dir_path, (int)strlen(g_lib_dir_path) +
                                                SHCTIL_CPP_CATALOG_NAME_SIZE);
        strcat(path, g_str_shcpperr_off);
        fp = stock_fopen(path, g_str_mode_rb);
        if (fp == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
        if (read_cmn_bytes(fp, &g_cpp_msg_count, SHCTIL_CATALOG_FIELD_SIZE) ==
            -1) {
            report_error_and_exit(SHC_MSG_READ_FAILED);
        }
        if (g_cpp_msg_count != 0) {
            g_cpp_msg_offsets = (shctil_catalog_entry *)alloc_zeroed_or_fatal(
                g_cpp_msg_count * (int)sizeof(shctil_catalog_entry));
        }
        read_len = read_cmn_bytes(fp, &rec, sizeof(rec));
        if (read_len == -1) {
            report_error_and_exit(SHC_MSG_READ_FAILED);
        }
        for (i = 0; read_len != 0; i++) {
            g_cpp_msg_offsets[i].code = rec.code;
            g_cpp_msg_offsets[i].file_offset = rec.file_offset;
            read_len = read_cmn_bytes(fp, &rec, sizeof(rec));
            if (read_len == -1) {
                report_error_and_exit(SHC_MSG_READ_FAILED);
            }
        }
        if (stock_fclose(fp) != 0) {
            report_error_and_exit(SHC_MSG_CLOSE_FAILED);
        }
        stock_free(path);
    }
}

void SHC_CDECL build_catalog_indexes(void)
{
    int pass;
    long file_off;
    char *off_path;
    char *msg_path;
    int count;
    int total;
    long msg_num;
    shc_file *msg_fp;
    shc_file *off_fp;
    int read_len;

    msg_path = dup_string_n(g_lib_dir_path, (int)strlen(g_lib_dir_path) +
                                                SHCTIL_C_CATALOG_NAME_SIZE);
    strcat(msg_path, g_str_shcerr_msg);
    off_path = dup_string_n(g_lib_dir_path, (int)strlen(g_lib_dir_path) +
                                                SHCTIL_C_CATALOG_NAME_SIZE);
    strcat(off_path, g_str_shcerr_off);
    pass = 1;
    for (;;) {
        msg_fp = stock_fopen(msg_path, g_str_mode_r);
        if (msg_fp == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
        off_fp = stock_fopen(off_path, g_str_mode_wb);
        if (off_fp == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
        if (read_text_line(g_catalog_num_buf, SHCTIL_CATALOG_NUM_SIZE,
                           msg_fp) == -1) {
            report_error_and_exit(SHC_MSG_READ_FAILED);
        }
        read_len = read_text_line(g_catalog_line_buf, SHCTIL_CATALOG_TEXT_SIZE,
                                  msg_fp);
        if (read_len == -1) {
            report_error_and_exit(SHC_MSG_READ_FAILED);
        }
        count = 0;
        while (read_len != 0) {
            msg_num = 0;
            parse_long_decimal(g_catalog_num_buf, &msg_num);
            if (msg_num < 0 || msg_num >= SHCTIL_MSG_NUMBER_LIMIT) {
                report_error_and_exit(SHCTIL_MSG_BAD_CATALOG_NUMBER);
            } else if (msg_num == 0) {
                break;
            }
            if (strlen(g_catalog_line_buf) < SHCTIL_CATALOG_TEXT_MIN) {
                report_error_and_exit(SHCTIL_MSG_SHORT_CATALOG_TEXT);
            }
            if (read_text_line(g_catalog_num_buf, SHCTIL_CATALOG_NUM_SIZE,
                               msg_fp) == -1) {
                report_error_and_exit(SHC_MSG_READ_FAILED);
            }
            read_len = read_text_line(g_catalog_line_buf,
                                      SHCTIL_CATALOG_TEXT_SIZE, msg_fp);
            if (read_len == -1) {
                report_error_and_exit(SHC_MSG_READ_FAILED);
            }
            count++;
        }
        stock_rewind(msg_fp);
        if (write_cmn_bytes(off_fp, &count, SHCTIL_CATALOG_FIELD_SIZE) == -1) {
            report_error_and_exit(SHC_MSG_WRITE_FAILED);
        }
        if (read_text_line(g_catalog_num_buf, SHCTIL_CATALOG_NUM_SIZE,
                           msg_fp) == -1) {
            report_error_and_exit(SHC_MSG_READ_FAILED);
        }
        file_off = stock_ftell(msg_fp);
        total = count;
        if (read_text_line(g_catalog_line_buf, SHCTIL_CATALOG_TEXT_SIZE,
                           msg_fp) == -1) {
            report_error_and_exit(SHC_MSG_READ_FAILED);
        }
        for (count = 0; count < total; count++) {
            parse_long_decimal(g_catalog_num_buf, &msg_num);
            if (write_cmn_bytes(off_fp, &msg_num, SHCTIL_CATALOG_FIELD_SIZE) ==
                -1) {
                report_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            if (write_cmn_bytes(off_fp, &file_off, SHCTIL_CATALOG_FIELD_SIZE) ==
                -1) {
                report_error_and_exit(SHC_MSG_WRITE_FAILED);
            }
            if (read_text_line(g_catalog_num_buf, SHCTIL_CATALOG_NUM_SIZE,
                               msg_fp) == -1) {
                report_error_and_exit(SHC_MSG_READ_FAILED);
            }
            file_off = stock_ftell(msg_fp);
            if (read_text_line(g_catalog_line_buf, SHCTIL_CATALOG_TEXT_SIZE,
                               msg_fp) == -1) {
                report_error_and_exit(SHC_MSG_READ_FAILED);
            }
        }
        if (stock_fclose(msg_fp) != 0) {
            report_error_and_exit(SHC_MSG_CLOSE_FAILED);
        }
        if (stock_fclose(off_fp) != 0) {
            report_error_and_exit(SHC_MSG_CLOSE_FAILED);
        }
        stock_free(msg_path);
        stock_free(off_path);
        if (!SHC_CMN_IS_CPP(g_til_info) || pass != 1) {
            break;
        }
        pass = 2;
        msg_path =
            dup_string_n(g_lib_dir_path, (int)strlen(g_lib_dir_path) +
                                             SHCTIL_CPP_CATALOG_NAME_SIZE);
        strcat(msg_path, g_str_shcpperr_msg);
        off_path =
            dup_string_n(g_lib_dir_path, (int)strlen(g_lib_dir_path) +
                                             SHCTIL_CPP_CATALOG_NAME_SIZE);
        strcat(off_path, g_str_shcpperr_off);
    }
}
