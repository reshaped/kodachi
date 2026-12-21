// store_request_record_file and the writers it calls. They write the request
// in the form cmn_reader.c reads, for the next stage.
#include "shcgen_crt.h"
#include "shcgen_request.h"

#include "shc_cmn_records.h"
#include "shc_cmn_wire.h"

short SHC_CDECL store_request_record_file(short mode, const char *path)
{
    shcgen_file *fp;

    fp = stock_fopen(path, g_str_mode_wb);
    if (fp == 0) {
        report_message_by_code(g_installed_cmn_info->src_file, 0,
                               SHCGEN_MSG_OPEN_FAILED, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
    check_request_write_result(write_file_bytes(fp, &g_cmn_info_size, 2));
    write_request_fixed_part(g_installed_cmn_info, fp);
    write_request_variable_part(g_installed_cmn_info, fp, mode);
    if (g_cmn_trailing_fp != 0) {
        copy_request_trailer_from_temp(fp);
    }
    if (stock_fclose(fp) == -1) {
        report_message_by_code(g_installed_cmn_info->src_file, 0,
                               SHCGEN_MSG_CLOSE_FAILED, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
#if SHC_RELEASE >= 5031
    if (g_cmn_path != 0) {
        stock_free(g_cmn_path);
        g_cmn_path = 0;
    }
#elif SHC_RELEASE != 5010
    stock_free(g_cmn_path);
    g_cmn_path = 0;
#endif
    return 0;
}

void SHC_CDECL check_request_write_result(int res)
{
    if (res == -1) {
        report_message_by_code(g_installed_cmn_info->src_file, 0,
                               SHCGEN_MSG_WRITE_FAILED, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
}

void SHC_CDECL write_request_fixed_part(const shcgen_cmn_info *info,
                                        shcgen_file *fp)
{
    check_request_write_result(write_file_bytes(fp, info, g_cmn_info_size));
}

void SHC_CDECL write_request_variable_part(shcgen_cmn_info *info,
                                           shcgen_file *fp, int mode)
{
    short str_count;

    (void)mode;
    str_count = SHC_CMN_STRING_COUNT;
    check_request_write_result(write_file_bytes(fp, &str_count, 2));
    write_request_string(&info->src_file, fp);
    write_request_string(&info->list_path, fp);
    write_request_string(&info->output_path, fp);
    write_request_string(&info->sec_program, fp);
    write_request_string(&info->sec_const, fp);
    write_request_string(&info->sec_data, fp);
    write_request_string(&info->sec_bss, fp);
    write_request_string(&info->msg_path, fp);
    write_request_string(&info->ila_path, fp);
    write_request_string(&info->ilb_path, fp);
    write_request_string(&info->sym_path, fp);
    write_request_string(&info->swi_path, fp);
    write_request_string(&info->int_path, fp);
    write_request_string(&info->db1_path, fp);
    write_request_string(&info->db2_path, fp);
    write_request_string(&info->reg_path, fp);
    write_request_string(&info->sua_path, fp);
    write_request_string(&info->sub_path, fp);
    write_request_string(&info->sud_path, fp);
    write_request_string(&info->ofa_path, fp);
    write_request_string(&info->ofb_path, fp);
    write_request_string(&info->asa_path, fp);
    write_request_string(&info->asb_path, fp);
    write_request_string(&info->asl_path, fp);
    write_request_string(&info->lit_path, fp);
    write_request_string(&info->log_path, fp);
    write_request_string(&info->list_output_path, fp);
    write_request_string(&info->err_file, fp);
    write_request_string(&info->banner_title, fp);
    write_request_string(&info->banner_copyright, fp);
    write_request_section_list(&info->section_list, fp);
    write_request_macro_list(&info->macro_options, fp);
    write_request_include_list(&info->include_dirs, fp);
    write_request_preinclude_list(&info->preincludes, fp);
    write_request_source_file_list(&info->file_tags, fp);
    write_request_inline_list(&info->inline_list, fp);
    write_request_inline_list(&info->inlasm_list, fp);
    write_request_switch_list(&info->switch_positions, fp);
    write_request_cpp_block(&info->cpp_info, fp);
    write_request_string(&info->list_bin_path, fp);
#if SHC_RELEASE >= 5031
    write_request_string(&info->iop_path, fp);
    write_request_string(&info->dwi_path, fp);
#endif
#if SHC_RELEASE >= 5032
    write_request_string(&info->temp_id, fp);
#endif
}

void SHC_CDECL write_request_string(char **str_ptr, shcgen_file *fp)
{
    short len;

    if (*str_ptr != 0) {
        len = (short)(strlen(*str_ptr) + 1U);
        check_request_write_result(write_file_bytes(fp, &len, 2));
        check_request_write_result(write_file_bytes(fp, *str_ptr, len));
    } else {
        len = 0;
        check_request_write_result(write_file_bytes(fp, &len, 2));
    }
}

void SHC_CDECL write_request_section_list(shcgen_cmn_section **head_ptr,
                                          shcgen_file *fp)
{
    short count;
    shcgen_cmn_section *node;
    int n;
    short len;

    // The count is the list's own length, not sec_count. Each list's writer
    // tests count before its loop, as the originals do. The loop alone would
    // stop at once on an empty list. Without the test, VC4.1's function has
    // 140 bytes, not 148. VC6's function has 128, not 132.
    node = *head_ptr;
    n = 0;
    while (node != 0) {
        node = node->next;
        n++;
    }
    count = (short)n;
    check_request_write_result(write_file_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(node->name_len + 1);
            check_request_write_result(
                write_file_bytes(fp, node, SHC_CMN_SECTION_SIZE));
            if (node->name_len != 0) {
                check_request_write_result(
                    write_file_bytes(fp, node->name, len));
            }
        }
    }
}

void SHC_CDECL write_request_macro_list(shcgen_cmn_str_node **head_ptr,
                                        shcgen_file *fp)
{
    short count;
    shcgen_cmn_str_node *node;
    int n;
    short len;

    node = *head_ptr;
    n = 0;
    while (node != 0) {
        node = node->next;
        n++;
    }
    count = (short)n;
    check_request_write_result(write_file_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(strlen(node->str) + 1U);
            check_request_write_result(write_file_bytes(fp, &len, 2));
            check_request_write_result(write_file_bytes(fp, node->str, len));
        }
    }
}

void SHC_CDECL write_request_include_list(shcgen_cmn_sized_str **head_ptr,
                                          shcgen_file *fp)
{
    short count;
    shcgen_cmn_sized_str *node;
    int n;
    short len;

    node = *head_ptr;
    n = 0;
    while (node != 0) {
        node = node->next;
        n++;
    }
    count = (short)n;
    check_request_write_result(write_file_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(strlen(node->str) + 1U);
            check_request_write_result(write_file_bytes(fp, &len, 2));
            check_request_write_result(write_file_bytes(fp, node->str, len));
        }
    }
}

void SHC_CDECL write_request_preinclude_list(shcgen_cmn_sized_str **head_ptr,
                                             shcgen_file *fp)
{
    short count;
    shcgen_cmn_sized_str *node;
    int n;
    short len;

    node = *head_ptr;
    n = 0;
    while (node != 0) {
        node = node->next;
        n++;
    }
    count = (short)n;
    check_request_write_result(write_file_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(node->len + 1);
            check_request_write_result(write_file_bytes(fp, &len, 2));
            check_request_write_result(write_file_bytes(fp, node->str, len));
        }
    }
}

void SHC_CDECL write_request_source_file_list(shcgen_cmn_file_tag **head_ptr,
                                              shcgen_file *fp)
{
    short count;
    shcgen_cmn_file_tag *node;
    int n;
    struct {
        short tag;
        short len;
    } hdr;

    node = *head_ptr;
    n = 0;
    while (node != 0) {
        node = node->next;
        n++;
    }
    count = (short)n;
    check_request_write_result(write_file_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            hdr.tag = node->tag;
            hdr.len = (short)(strlen(node->name) + 1U);
            check_request_write_result(write_file_bytes(fp, &hdr, 4));
            check_request_write_result(
                write_file_bytes(fp, node->name, hdr.len));
        }
    }
}

void SHC_CDECL write_request_inline_list(shc_cmn_inline **head_ptr,
                                         shcgen_file *fp)
{
    shc_cmn_inline *node;
    shc_cmn_inline_record buf;
    short count;

    node = *head_ptr;
    count = 0;
    while (node != 0) {
        node = node->next;
        count++;
    }
    check_request_write_result(write_file_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            SHC_CMN_COPY_WORD(buf.body_offset, (char *)&node->body_offset);
            buf.automatic = node->automatic;
            buf.sym_id[0] = ((char *)&node->sym_id)[0];
            buf.sym_id[1] = ((char *)&node->sym_id)[1];
            SHC_CMN_COPY_WORD(buf.asm_size, (char *)&node->asm_size);
            check_request_write_result(write_file_bytes(fp, &buf, sizeof(buf)));
        }
    }
}

void SHC_CDECL write_request_switch_list(shc_cmn_switch **head_ptr,
                                         shcgen_file *fp)
{
    short count;
    shc_cmn_switch_record buf;
    shc_cmn_switch *node;

    node = *head_ptr;
    count = 0;
    while (node != 0) {
        node = node->next;
        count++;
    }
    check_request_write_result(write_file_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            SHC_CMN_COPY_WORD(buf.file_offset, (char *)&node->file_offset);
            SHC_CMN_COPY_WORD(buf.switch_id, (char *)&node->switch_id);
            SHC_CMN_COPY_WORD(buf.label_id, (char *)&node->label_id);
            check_request_write_result(write_file_bytes(fp, &buf, sizeof(buf)));
        }
    }
}

void SHC_CDECL write_request_cpp_block(struct shc_cmn_cpp_info **ext_ptr,
                                       shcgen_file *fp)
{
    short str_count;

    check_request_write_result(write_file_bytes(fp, &g_cpp_info_size, 2));
    if (g_cpp_info_size != 0) {
        check_request_write_result(
            write_file_bytes(fp, *ext_ptr, g_cpp_info_size));
        str_count = SHC_CMN_CPP_STRING_COUNT;
        check_request_write_result(write_file_bytes(fp, &str_count, 2));
        write_request_string(&(*ext_ptr)->tkn_path, fp);
        write_request_string(&(*ext_ptr)->id_path, fp);
        write_request_string(&(*ext_ptr)->preprocessor_path, fp);
        write_request_string(&(*ext_ptr)->dtb_path, fp);
        write_request_string(&(*ext_ptr)->path_14, fp);
    }
}

void SHC_CDECL copy_request_trailer_from_temp(shcgen_file *dst_fp)
{
    char ch;
    int nread;

    SHCGEN_HOST_INIT(ch, 0);
    stock_rewind(g_cmn_trailing_fp);
    // A failed first read goes unchecked: the loop writes ch, still unset,
    // before it reads again.
    nread = read_file_bytes(g_cmn_trailing_fp, &ch, 1);
    while (nread != 0) {
        check_request_write_result(write_file_bytes(dst_fp, &ch, 1));
        nread = read_file_bytes(g_cmn_trailing_fp, &ch, 1);
        check_request_write_result(nread);
    }
    g_cmn_trailing_fp = 0;
    close_and_delete_temp_files();
}
