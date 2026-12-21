// Write the updated request back to its .cmn file, for SHCTIL. The section
// records keep their file size even on hosts with wider pointers.
#include "shc_cmn_records.h"
#include "shcasm_crt.h"
#include "shcasm_platform.h"
#include "shcasm_request.h"

#define WRITE_FIELD(fp, field)                                                 \
    check_request_write_result(write_file_bytes((fp), &(field), sizeof(field)))

short SHC_CDECL store_request_record_file(short mode, const char *path)
{
    shc_file *fp;

    fp = stock_fopen(path, g_str_mode_wb);
    if (fp == 0) {
        report_message_by_code(g_common_info->src_file, 0, SHC_MSG_OPEN_FAILED,
                               0);
        stock_exit(SHCASM_EXIT_FATAL);
    }
    WRITE_FIELD(fp, g_cmn_struct_size);
    write_request_fixed_part(g_common_info, fp);
    write_request_variable_part(g_common_info, fp, mode);
    if (g_cmn_extra_fp != 0) {
        copy_request_trailer_from_temp(fp);
    }
    if (stock_fclose(fp) == -1) {
        report_message_by_code(g_common_info->src_file, 0, SHC_MSG_CLOSE_FAILED,
                               0);
        stock_exit(SHCASM_EXIT_FATAL);
    }
#if SHC_RELEASE >= 5031
    if (g_cmn_file_path != 0) {
        stock_free(g_cmn_file_path);
        g_cmn_file_path = 0;
    }
#elif SHC_RELEASE >= 5026
    stock_free(g_cmn_file_path);
    g_cmn_file_path = 0;
#endif
    return 0;
}

void SHC_CDECL check_request_write_result(int res)
{
    if (res == -1) {
        report_message_by_code(g_common_info->src_file, 0, SHC_MSG_WRITE_FAILED,
                               0);
        stock_exit(SHCASM_EXIT_FATAL);
    }
}

void SHC_CDECL write_request_fixed_part(const shc_cmn_info *info, shc_file *fp)
{
    check_request_write_result(write_file_bytes(fp, info, g_cmn_struct_size));
}

void SHC_CDECL write_request_variable_part(shc_cmn_info *info, shc_file *fp,
                                           int mode)
{
    short count;

    (void)mode;
    count = SHC_CMN_STRING_COUNT;
    WRITE_FIELD(fp, count);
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

void SHC_CDECL write_request_string(char **str_ptr, shc_file *fp)
{
    short len;

    if (*str_ptr != 0) {
        len = (short)(strlen(*str_ptr) + 1);
        WRITE_FIELD(fp, len);
        check_request_write_result(write_file_bytes(fp, *str_ptr, len));
    } else {
        len = 0;
        WRITE_FIELD(fp, len);
    }
}

// Each list writer below tests count before its loop, which tests the list
// again. Without the count test, VC4's code is 8 bytes shorter and VC6's
// differs.
void SHC_CDECL write_request_section_list(shc_cmn_section **head_ptr,
                                          shc_file *fp)
{
    short count;
    shc_cmn_section *section;
    int entries;
    short len;

    section = *head_ptr;
    entries = 0;
    while (section != 0) {
        section = section->next;
        entries++;
    }
    count = (short)entries;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (section = *head_ptr; section != 0; section = section->next) {
            len = (short)(section->name_len + 1);
            check_request_write_result(
                write_file_bytes(fp, section, SHC_CMN_SECTION_SIZE));
            if (section->name_len != 0) {
                check_request_write_result(
                    write_file_bytes(fp, section->name, len));
            }
        }
    }
}

void SHC_CDECL write_request_macro_list(shc_cmn_str_node **head_ptr,
                                        shc_file *fp)
{
    short count;
    shc_cmn_str_node *option;
    int entries;
    short len;

    option = *head_ptr;
    entries = 0;
    while (option != 0) {
        option = option->next;
        entries++;
    }
    count = (short)entries;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (option = *head_ptr; option != 0; option = option->next) {
            len = (short)(strlen(option->str) + 1);
            WRITE_FIELD(fp, len);
            check_request_write_result(write_file_bytes(fp, option->str, len));
        }
    }
}

void SHC_CDECL write_request_include_list(shc_cmn_sized_str **head_ptr,
                                          shc_file *fp)
{
    short count;
    shc_cmn_sized_str *dir;
    int entries;
    short len;

    dir = *head_ptr;
    entries = 0;
    while (dir != 0) {
        dir = dir->next;
        entries++;
    }
    count = (short)entries;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (dir = *head_ptr; dir != 0; dir = dir->next) {
            len = (short)(strlen(dir->str) + 1);
            WRITE_FIELD(fp, len);
            check_request_write_result(write_file_bytes(fp, dir->str, len));
        }
    }
}

void SHC_CDECL write_request_preinclude_list(shc_cmn_sized_str **head_ptr,
                                             shc_file *fp)
{
    short count;
    shc_cmn_sized_str *preinclude;
    int entries;
    short len;

    preinclude = *head_ptr;
    entries = 0;
    while (preinclude != 0) {
        preinclude = preinclude->next;
        entries++;
    }
    count = (short)entries;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (preinclude = *head_ptr; preinclude != 0;
             preinclude = preinclude->next) {
            len = (short)(preinclude->len + 1);
            WRITE_FIELD(fp, len);
            check_request_write_result(
                write_file_bytes(fp, preinclude->str, len));
        }
    }
}

void SHC_CDECL write_request_source_file_list(shc_cmn_file_tag **head_ptr,
                                              shc_file *fp)
{
    short count;
#if SHC_VC4 && SHC_RELEASE == 5028
    // VC4.1 in R28 counts in EAX and follows the list in ECX.
    // Declaring file first exchanges those registers.
    int entries;
    shc_cmn_file_tag *file;
#else
    shc_cmn_file_tag *file;
    int entries;
#endif
    struct {
        short tag;
        short len;
    } header;

    file = *head_ptr;
    entries = 0;
    while (file != 0) {
        file = file->next;
        entries++;
    }
    count = (short)entries;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (file = *head_ptr; file != 0; file = file->next) {
            header.tag = file->tag;
            header.len = (short)(strlen(file->name) + 1);
            WRITE_FIELD(fp, header);
            check_request_write_result(
                write_file_bytes(fp, file->name, header.len));
        }
    }
}

void SHC_CDECL write_request_inline_list(shc_cmn_inline **head_ptr,
                                         shc_file *fp)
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

void SHC_CDECL write_request_switch_list(shc_cmn_switch **head_ptr,
                                         shc_file *fp)
{
    short count;
    shc_cmn_switch *entry;
    shc_cmn_switch_record record;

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

void SHC_CDECL write_request_cpp_block(struct shc_cmn_cpp_info **ext_ptr,
                                       shc_file *fp)
{
    short count;

    WRITE_FIELD(fp, g_cmn_cpp_ext_size);
    if (g_cmn_cpp_ext_size != 0) {
        check_request_write_result(
            write_file_bytes(fp, *ext_ptr, g_cmn_cpp_ext_size));
        count = SHC_CMN_CPP_STRING_COUNT;
        WRITE_FIELD(fp, count);
        write_request_string(&(*ext_ptr)->tkn_path, fp);
        write_request_string(&(*ext_ptr)->id_path, fp);
        write_request_string(&(*ext_ptr)->preprocessor_path, fp);
        write_request_string(&(*ext_ptr)->dtb_path, fp);
        write_request_string(&(*ext_ptr)->path_14, fp);
    }
}

void SHC_CDECL copy_request_trailer_from_temp(shc_file *dst_fp)
{
    char byte;
    int status;

    stock_rewind(g_cmn_extra_fp);
    status = read_file_bytes(g_cmn_extra_fp, &byte, sizeof(byte));
    while (status != 0) {
        WRITE_FIELD(dst_fp, byte);
        status = read_file_bytes(g_cmn_extra_fp, &byte, sizeof(byte));
        check_request_write_result(status);
    }
    g_cmn_extra_fp = 0;
    close_and_delete_temp_files();
}
