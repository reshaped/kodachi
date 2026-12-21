// Write the request to a .cmn file again, as cmn_reader.c reads it.
#include "shctil_request.h"

#include "shc_cmn_records.h"

short SHC_CDECL write_cmn_file(short mode, const char *path)
{
    shc_file *fp;

    fp = stock_fopen(path, g_str_mode_wb);
    if (fp == 0) {
        report_fatal_message(g_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
    check_cmn_write_status(
        write_cmn_bytes(fp, &g_cmn_info_size, sizeof(g_cmn_info_size)));
    write_cmn_header(g_cmn_info, fp);
    write_cmn_body(g_cmn_info, fp, mode);
    if (g_cmn_trailing_fp != 0) {
        write_cmn_trailing_file(fp);
    }
    if (stock_fclose(fp) == -1) {
        report_fatal_message(g_cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
    if (SHC_RELEASE < 5031 || g_cmn_output_path != 0) {
        stock_free(g_cmn_output_path);
        g_cmn_output_path = 0;
    }
    return 0;
}

void SHC_CDECL check_cmn_write_status(int status)
{
    if (status == -1) {
        report_fatal_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
}

void SHC_CDECL write_cmn_header(const shc_cmn_info *info, shc_file *fp)
{
    check_cmn_write_status(write_cmn_bytes(fp, info, g_cmn_info_size));
}

void SHC_CDECL write_cmn_body(shc_cmn_info *info, shc_file *fp, int mode)
{
    short str_count;

    (void)mode;
    str_count = SHC_CMN_STRING_COUNT;
    check_cmn_write_status(write_cmn_bytes(fp, &str_count, sizeof(str_count)));
    write_cmn_string(&info->src_file, fp);
    write_cmn_string(&info->list_path, fp);
    write_cmn_string(&info->output_path, fp);
    write_cmn_string(&info->sec_program, fp);
    write_cmn_string(&info->sec_const, fp);
    write_cmn_string(&info->sec_data, fp);
    write_cmn_string(&info->sec_bss, fp);
    write_cmn_string(&info->msg_path, fp);
    write_cmn_string(&info->ila_path, fp);
    write_cmn_string(&info->ilb_path, fp);
    write_cmn_string(&info->sym_path, fp);
    write_cmn_string(&info->swi_path, fp);
    write_cmn_string(&info->int_path, fp);
    write_cmn_string(&info->db1_path, fp);
    write_cmn_string(&info->db2_path, fp);
    write_cmn_string(&info->reg_path, fp);
    write_cmn_string(&info->sua_path, fp);
    write_cmn_string(&info->sub_path, fp);
    write_cmn_string(&info->sud_path, fp);
    write_cmn_string(&info->ofa_path, fp);
    write_cmn_string(&info->ofb_path, fp);
    write_cmn_string(&info->asa_path, fp);
    write_cmn_string(&info->asb_path, fp);
    write_cmn_string(&info->asl_path, fp);
    write_cmn_string(&info->lit_path, fp);
    write_cmn_string(&info->log_path, fp);
    write_cmn_string(&info->list_output_path, fp);
    write_cmn_string(&info->err_file, fp);
    write_cmn_string(&info->banner_title, fp);
    write_cmn_string(&info->banner_copyright, fp);
    write_cmn_section_list(&info->section_list, fp);
    write_cmn_str_list(&info->macro_options, fp);
    write_cmn_include_list(&info->include_dirs, fp);
    write_cmn_preinclude_list(&info->preincludes, fp);
    write_cmn_tagged_str_list(&info->file_tags, fp);
    write_cmn_inline_list(&info->inline_list, fp);
    write_cmn_inline_list(&info->inlasm_list, fp);
    write_cmn_switch_list(&info->switch_positions, fp);
    write_cmn_cpp_info(&info->cpp_info, fp);
    write_cmn_string(&info->list_bin_path, fp);
#if SHC_RELEASE >= 5031
    write_cmn_string(&info->iop_path, fp);
    write_cmn_string(&info->dwi_path, fp);
#endif
#if SHC_RELEASE >= 5032
    write_cmn_string(&info->temp_id, fp);
#endif
}

void SHC_CDECL write_cmn_string(char **str_ptr, shc_file *fp)
{
    short len;

    if (*str_ptr != 0) {
        len = (short)(strlen(*str_ptr) + 1U);
        check_cmn_write_status(write_cmn_bytes(fp, &len, sizeof(len)));
        check_cmn_write_status(write_cmn_bytes(fp, *str_ptr, len));
    } else {
        len = 0;
        check_cmn_write_status(write_cmn_bytes(fp, &len, sizeof(len)));
    }
}

void SHC_CDECL write_cmn_section_list(shc_cmn_section **head_ptr, shc_file *fp)
{
    short count;
    shc_cmn_section *node;
    int n;
    short len;

    // The original counts in an int from here to write_cmn_tagged_str_list.
    // With the nodes counted in a short, VC4.1 makes each function 4 bytes
    // longer in R26 to R03. VC6 makes each 8 or 10 bytes longer in R04 to
    // R13.
    node = *head_ptr;
    n = 0;
    while (node != 0) {
        node = node->next;
        n++;
    }
    count = (short)n;
    check_cmn_write_status(write_cmn_bytes(fp, &count, sizeof(count)));
    // The original tests the count in each list writer, though an empty list
    // ends the loop at once.
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(node->name_len + 1);
            check_cmn_write_status(
                write_cmn_bytes(fp, node, SHC_CMN_SECTION_SIZE));
            if (node->name_len != 0) {
                check_cmn_write_status(write_cmn_bytes(fp, node->name, len));
            }
        }
    }
}

void SHC_CDECL write_cmn_str_list(shc_cmn_str_node **head_ptr, shc_file *fp)
{
    short count;
    shc_cmn_str_node *node;
    int n;
    short len;

    node = *head_ptr;
    n = 0;
    while (node != 0) {
        node = node->next;
        n++;
    }
    count = (short)n;
    check_cmn_write_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(strlen(node->str) + 1U);
            check_cmn_write_status(write_cmn_bytes(fp, &len, sizeof(len)));
            check_cmn_write_status(write_cmn_bytes(fp, node->str, len));
        }
    }
}

void SHC_CDECL write_cmn_include_list(shc_cmn_sized_str **head_ptr,
                                      shc_file *fp)
{
    short count;
    shc_cmn_sized_str *node;
    int n;
    short len;

    node = *head_ptr;
    n = 0;
    while (node != 0) {
        node = node->next;
        n++;
    }
    count = (short)n;
    check_cmn_write_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(strlen(node->str) + 1U);
            check_cmn_write_status(write_cmn_bytes(fp, &len, sizeof(len)));
            check_cmn_write_status(write_cmn_bytes(fp, node->str, len));
        }
    }
}

void SHC_CDECL write_cmn_preinclude_list(shc_cmn_sized_str **head_ptr,
                                         shc_file *fp)
{
    short count;
    shc_cmn_sized_str *node;
    int n;
    short len;

    node = *head_ptr;
    n = 0;
    while (node != 0) {
        node = node->next;
        n++;
    }
    count = (short)n;
    check_cmn_write_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(node->len + 1);
            check_cmn_write_status(write_cmn_bytes(fp, &len, sizeof(len)));
            check_cmn_write_status(write_cmn_bytes(fp, node->str, len));
        }
    }
}

void SHC_CDECL write_cmn_tagged_str_list(shc_cmn_file_tag **head_ptr,
                                         shc_file *fp)
{
    short count;
    // VC4.1 builds R28's original only with n declared first, and each other
    // VC4.1 release's only with node first. R28 counts n in EAX and walks node
    // in ECX, and the others the reverse. VC6 takes either.
#if SHC_VC4 && SHC_RELEASE == 5028
    int n;
    shc_cmn_file_tag *node;
#else
    shc_cmn_file_tag *node;
    int n;
#endif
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
    check_cmn_write_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            hdr.tag = node->tag;
            hdr.len = (short)(strlen(node->name) + 1U);
            check_cmn_write_status(write_cmn_bytes(fp, &hdr, sizeof(hdr)));
            check_cmn_write_status(write_cmn_bytes(fp, node->name, hdr.len));
        }
    }
}

void SHC_CDECL write_cmn_inline_list(shc_cmn_inline **head_ptr, shc_file *fp)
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
    check_cmn_write_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            SHC_CMN_COPY_WORD(buf.body_offset, (char *)&node->body_offset);
            buf.automatic = node->automatic;
            buf.sym_id[0] = ((char *)&node->sym_id)[0];
            buf.sym_id[1] = ((char *)&node->sym_id)[1];
            SHC_CMN_COPY_WORD(buf.asm_size, (char *)&node->asm_size);
            check_cmn_write_status(write_cmn_bytes(fp, &buf, sizeof(buf)));
        }
    }
}

void SHC_CDECL write_cmn_switch_list(shc_cmn_switch **head_ptr, shc_file *fp)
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
    check_cmn_write_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            SHC_CMN_COPY_WORD(buf.file_offset, (char *)&node->file_offset);
            SHC_CMN_COPY_WORD(buf.switch_id, (char *)&node->switch_id);
            SHC_CMN_COPY_WORD(buf.label_id, (char *)&node->label_id);
            check_cmn_write_status(write_cmn_bytes(fp, &buf, sizeof(buf)));
        }
    }
}

void SHC_CDECL write_cmn_cpp_info(struct shc_cmn_cpp_info **cpp_ptr,
                                  shc_file *fp)
{
    short str_count;

    check_cmn_write_status(
        write_cmn_bytes(fp, &g_cpp_info_size, sizeof(g_cpp_info_size)));
    if (g_cpp_info_size != 0) {
        check_cmn_write_status(write_cmn_bytes(fp, *cpp_ptr, g_cpp_info_size));
        str_count = SHC_CMN_CPP_STRING_COUNT;
        check_cmn_write_status(
            write_cmn_bytes(fp, &str_count, sizeof(str_count)));
        write_cmn_string(&(*cpp_ptr)->tkn_path, fp);
        write_cmn_string(&(*cpp_ptr)->id_path, fp);
        write_cmn_string(&(*cpp_ptr)->preprocessor_path, fp);
        write_cmn_string(&(*cpp_ptr)->dtb_path, fp);
        write_cmn_string(&(*cpp_ptr)->path_14, fp);
    }
}

void SHC_CDECL write_cmn_trailing_file(shc_file *dst_fp)
{
    char ch;
    int nread;

    stock_rewind(g_cmn_trailing_fp);
    nread = read_cmn_bytes(g_cmn_trailing_fp, &ch, 1);
    while (nread != 0) {
        check_cmn_write_status(write_cmn_bytes(dst_fp, &ch, 1));
        nread = read_cmn_bytes(g_cmn_trailing_fp, &ch, 1);
        check_cmn_write_status(nread);
    }
    g_cmn_trailing_fp = 0;
    close_and_delete_temp_files();
}
