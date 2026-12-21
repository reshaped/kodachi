// Serialize the updated .cmn compilation request back to disk and format
// signed decimal listing page numbers.
#include "shc_cmn_records.h"
#include "shcfrt_io.h"
#include "shcfrt_request.h"

#define PAGE_NUM_LIMIT 19

#define WRITE_FIELD(fp, field)                                                 \
    check_cmn_write_status(write_cmn_bytes((fp), &(field), sizeof(field)))

short SHC_CDECL format_decimal_recursive(int val)
{
    int quot;

    g_page_num_len = 0;
    quot = val / 10;
    if (quot != 0) {
        format_decimal_recursive(quot);
    }
    if (val < 0) {
        val = -val;
        if (quot == 0) {
            g_page_num_buf[g_page_num_len++] = '-';
        }
    }
    g_page_num_buf[g_page_num_len++] = (char)(val % 10 + '0');
    g_page_num_buf[g_page_num_len] = '\0';
    if (g_page_num_len < PAGE_NUM_LIMIT) {
        return g_page_num_len;
    }
    return -1;
}

short SHC_CDECL write_cmn_file(short mode, const char *path)
{
    shc_file *fp;

    fp = stock_fopen(path, g_str_mode_wb);
    if (fp == 0) {
        report_cmn_message(g_installed_cmn_info->src_file, 0,
                           SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
    WRITE_FIELD(fp, g_cmn_info_size);
    write_cmn_header(g_installed_cmn_info, fp);
    write_cmn_body(g_installed_cmn_info, fp, mode);
    if (g_cmn_trailing_fp != 0) {
        write_cmn_trailing_file(fp);
    }
    if (stock_fclose(fp) == -1) {
        report_cmn_message(g_installed_cmn_info->src_file, 0,
                           SHC_MSG_CLOSE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
#if SHC_RELEASE >= 5031
    if (g_cmn_path != 0) {
        stock_free(g_cmn_path);
        g_cmn_path = 0;
    }
#elif SHC_RELEASE >= 5026
    stock_free(g_cmn_path);
    g_cmn_path = 0;
#endif
    return 0;
}

void SHC_CDECL check_cmn_write_status(int res)
{
    if (res == -1) {
        report_cmn_message(g_installed_cmn_info->src_file, 0,
                           SHC_MSG_WRITE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
}

void SHC_CDECL write_cmn_header(const shc_cmn_info *info, shc_file *fp)
{
    check_cmn_write_status(write_cmn_bytes(fp, info, g_cmn_info_size));
}

void SHC_CDECL write_cmn_body(shc_cmn_info *info, shc_file *fp, int mode)
{
    short count;

    (void)mode;
    count = SHC_CMN_STRING_COUNT;
    WRITE_FIELD(fp, count);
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
        WRITE_FIELD(fp, len);
        check_cmn_write_status(write_cmn_bytes(fp, *str_ptr, len));
    } else {
        len = 0;
        WRITE_FIELD(fp, len);
    }
}

void SHC_CDECL write_cmn_section_list(shc_cmn_section **head_ptr, shc_file *fp)
{
    short count;
    shc_cmn_section *section;
    int n;
    short len;

    section = *head_ptr;
    n = 0;
    while (section != 0) {
        section = section->next;
        n++;
    }
    count = (short)n;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (section = *head_ptr; section != 0; section = section->next) {
            len = (short)(section->name_len + 1);
            check_cmn_write_status(
                write_cmn_bytes(fp, section, SHC_CMN_SECTION_SIZE));
            if (section->name_len != 0) {
                check_cmn_write_status(write_cmn_bytes(fp, section->name, len));
            }
        }
    }
}

void SHC_CDECL write_cmn_str_list(shc_cmn_str_node **head_ptr, shc_file *fp)
{
    short count;
    shc_cmn_str_node *option;
    int n;
    short len;

    option = *head_ptr;
    n = 0;
    while (option != 0) {
        option = option->next;
        n++;
    }
    count = (short)n;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (option = *head_ptr; option != 0; option = option->next) {
            len = (short)(strlen(option->str) + 1U);
            WRITE_FIELD(fp, len);
            check_cmn_write_status(write_cmn_bytes(fp, option->str, len));
        }
    }
}

void SHC_CDECL write_cmn_include_list(shc_cmn_sized_str **head_ptr,
                                      shc_file *fp)
{
    short count;
    shc_cmn_sized_str *dir;
    int n;
    short len;

    dir = *head_ptr;
    n = 0;
    while (dir != 0) {
        dir = dir->next;
        n++;
    }
    count = (short)n;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (dir = *head_ptr; dir != 0; dir = dir->next) {
            len = (short)(strlen(dir->str) + 1U);
            WRITE_FIELD(fp, len);
            check_cmn_write_status(write_cmn_bytes(fp, dir->str, len));
        }
    }
}

void SHC_CDECL write_cmn_preinclude_list(shc_cmn_sized_str **head_ptr,
                                         shc_file *fp)
{
    short count;
    shc_cmn_sized_str *file;
    int n;
    short len;

    file = *head_ptr;
    n = 0;
    while (file != 0) {
        file = file->next;
        n++;
    }
    count = (short)n;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (file = *head_ptr; file != 0; file = file->next) {
            len = (short)(file->len + 1);
            WRITE_FIELD(fp, len);
            check_cmn_write_status(write_cmn_bytes(fp, file->str, len));
        }
    }
}

void SHC_CDECL write_cmn_tagged_str_list(shc_cmn_file_tag **head_ptr,
                                         shc_file *fp)
{
    short count;
    shc_cmn_file_tag *file;
    int n;
    struct {
        short tag;
        short len;
    } header;

    file = *head_ptr;
    n = 0;
    while (file != 0) {
        file = file->next;
        n++;
    }
    count = (short)n;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (file = *head_ptr; file != 0; file = file->next) {
            header.tag = file->tag;
            header.len = (short)(strlen(file->name) + 1U);
            WRITE_FIELD(fp, header);
            check_cmn_write_status(write_cmn_bytes(fp, file->name, header.len));
        }
    }
}

void SHC_CDECL write_cmn_inline_list(shc_cmn_inline **head_ptr, shc_file *fp)
{
    shc_cmn_inline *entry;
    shc_cmn_inline_record record;
    short count;

    entry = *head_ptr;
    count = 0;
    while (entry != 0) {
        entry = entry->next;
        count++;
    }
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (entry = *head_ptr; entry != 0; entry = entry->next) {
            SHC_CMN_COPY_WORD(record.body_offset, (char *)&entry->body_offset);
            record.automatic = entry->automatic;
            record.sym_id[0] = ((char *)&entry->sym_id)[0];
            record.sym_id[1] = ((char *)&entry->sym_id)[1];
            SHC_CMN_COPY_WORD(record.asm_size, (char *)&entry->asm_size);
            WRITE_FIELD(fp, record);
        }
    }
}

void SHC_CDECL write_cmn_switch_list(shc_cmn_switch **head_ptr, shc_file *fp)
{
    short count;
    shc_cmn_switch_record record;
    shc_cmn_switch *entry;

    entry = *head_ptr;
    count = 0;
    while (entry != 0) {
        entry = entry->next;
        count++;
    }
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (entry = *head_ptr; entry != 0; entry = entry->next) {
            SHC_CMN_COPY_WORD(record.file_offset, (char *)&entry->file_offset);
            SHC_CMN_COPY_WORD(record.switch_id, (char *)&entry->switch_id);
            SHC_CMN_COPY_WORD(record.label_id, (char *)&entry->label_id);
            WRITE_FIELD(fp, record);
        }
    }
}

void SHC_CDECL write_cmn_cpp_info(struct shc_cmn_cpp_info **ext_ptr,
                                  shc_file *fp)
{
    short paths;

    WRITE_FIELD(fp, g_cpp_info_size);
    if (g_cpp_info_size != 0) {
        check_cmn_write_status(write_cmn_bytes(fp, *ext_ptr, g_cpp_info_size));
        paths = SHC_CMN_CPP_STRING_COUNT;
        WRITE_FIELD(fp, paths);
        write_cmn_string(&(*ext_ptr)->tkn_path, fp);
        write_cmn_string(&(*ext_ptr)->id_path, fp);
        write_cmn_string(&(*ext_ptr)->preprocessor_path, fp);
        write_cmn_string(&(*ext_ptr)->dtb_path, fp);
        write_cmn_string(&(*ext_ptr)->path_14, fp);
    }
}

void SHC_CDECL write_cmn_trailing_file(shc_file *dst_fp)
{
    char byte SHCFRT_NATIVE_INIT(0);
    int nread;

    stock_rewind(g_cmn_trailing_fp);
    // The initial probe read is left unchecked; if g_cmn_trailing_fp was
    // already closed by close_and_delete_temp_files, nread is -1 and the loop
    // writes one byte before failing on the second read.
    nread = read_cmn_bytes(g_cmn_trailing_fp, &byte, 1);
    while (nread != 0) {
        WRITE_FIELD(dst_fp, byte);
        nread = read_cmn_bytes(g_cmn_trailing_fp, &byte, 1);
        check_cmn_write_status(nread);
    }
    g_cmn_trailing_fp = 0;
    close_and_delete_temp_files();
}
