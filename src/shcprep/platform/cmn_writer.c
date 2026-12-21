// The request, written back to its .cmn file for the next stage.
#include "shc_cmn_records.h"
#include "shcprep_io.h"
#include "shcprep_request.h"

// Each fixed field goes to the file in one write.
#define WRITE_FIELD(fp, field)                                                 \
    check_cmn_write_status(write_cmn_bytes((fp), &(field), sizeof(field)))

short SHC_CDECL write_cmn_file(short mode, const char *path)
{
    shc_file *fp;

    fp = stock_fopen(path, g_str_mode_wb);
    if (fp == 0) {
        append_message(g_installed_cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED,
                       0);
        stock_exit(SHCPREP_EXIT_FATAL);
    }
    WRITE_FIELD(fp, g_cmn_info_size);
    write_cmn_header(g_installed_cmn_info, fp);
    write_cmn_body(g_installed_cmn_info, fp, mode);
    if (g_cmn_trailing_fp != 0) {
        write_cmn_trailing_file(fp);
    }
    if (stock_fclose(fp) == -1) {
        append_message(g_installed_cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED,
                       0);
        stock_exit(SHCPREP_EXIT_FATAL);
    }
#if SHC_RELEASE >= 5031
    if (g_cmn_output_path != 0) {
        stock_free(g_cmn_output_path);
        g_cmn_output_path = 0;
    }
#else
    stock_free(g_cmn_output_path);
    g_cmn_output_path = 0;
#endif
    return 0;
}

void SHC_CDECL check_cmn_write_status(int result)
{
    if (result == -1) {
        append_message(g_installed_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED,
                       0);
        stock_exit(SHCPREP_EXIT_FATAL);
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

    // The initial string count stops at banner_copyright.
    write_cmn_string(&info->list_bin_path, fp);
#if SHC_RELEASE >= 5031
    write_cmn_string(&info->iop_path, fp);
    write_cmn_string(&info->dwi_path, fp);
#endif
#if SHC_RELEASE >= 5032
    write_cmn_string(&info->temp_id, fp);
#endif
}

void SHC_CDECL write_cmn_string(char **str, shc_file *fp)
{
    short len;

    if (*str != 0) {
        len = (short)(strlen(*str) + 1);
        WRITE_FIELD(fp, len);
        check_cmn_write_status(write_cmn_bytes(fp, *str, len));
    } else {
        len = 0;
        WRITE_FIELD(fp, len);
    }
}

void SHC_CDECL write_cmn_section_list(shc_cmn_section **head, shc_file *fp)
{
    short count;
    shc_cmn_section *section;
    int n;
    short len;

    // From here to write_cmn_tagged_str_list, the originals count the nodes
    // in an int. With the nodes counted in the short count, VC4.1 builds each
    // function 4 bytes longer. VC6 builds each 10 or 12 bytes longer.
    //
    // Each writer also tests the count, though the loop would end at once
    // for an empty list. Without the test here, VC4.1 is 8 bytes short, and
    // VC6 is 4 bytes short.
    n = 0;
    section = *head;
    while (section != 0) {
        section = section->next;
        ++n;
    }
    count = (short)n;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (section = *head; section != 0; section = section->next) {
            len = (short)(section->name_len + 1);
            check_cmn_write_status(
                write_cmn_bytes(fp, section, SHC_CMN_SECTION_SIZE));
            if (section->name_len != 0) {
                check_cmn_write_status(write_cmn_bytes(fp, section->name, len));
            }
        }
    }
}

void SHC_CDECL write_cmn_str_list(shc_cmn_str_node **head, shc_file *fp)
{
    short count;
    shc_cmn_str_node *option;
    int n;
    short len;

    n = 0;
    option = *head;
    while (option != 0) {
        option = option->next;
        ++n;
    }
    count = (short)n;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (option = *head; option != 0; option = option->next) {
            len = (short)(strlen(option->str) + 1);
            WRITE_FIELD(fp, len);
            check_cmn_write_status(write_cmn_bytes(fp, option->str, len));
        }
    }
}

void SHC_CDECL write_cmn_include_list(shc_cmn_sized_str **head, shc_file *fp)
{
    short count;
    shc_cmn_sized_str *dir;
    int n;
    short len;

    n = 0;
    dir = *head;
    while (dir != 0) {
        dir = dir->next;
        ++n;
    }
    count = (short)n;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (dir = *head; dir != 0; dir = dir->next) {
            len = (short)(strlen(dir->str) + 1);
            WRITE_FIELD(fp, len);
            check_cmn_write_status(write_cmn_bytes(fp, dir->str, len));
        }
    }
}

void SHC_CDECL write_cmn_preinclude_list(shc_cmn_sized_str **head, shc_file *fp)
{
    short count;
    shc_cmn_sized_str *file;
    int n;
    short len;

    n = 0;
    file = *head;
    while (file != 0) {
        file = file->next;
        ++n;
    }
    count = (short)n;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (file = *head; file != 0; file = file->next) {
            len = (short)(file->len + 1);
            WRITE_FIELD(fp, len);
            check_cmn_write_status(write_cmn_bytes(fp, file->str, len));
        }
    }
}

void SHC_CDECL write_cmn_tagged_str_list(shc_cmn_file_tag **head, shc_file *fp)
{
    short count;
    shc_cmn_file_tag *file;
    int n;
    struct {
        short tag;
        short len;
    } header;

    n = 0;
    file = *head;
    while (file != 0) {
        file = file->next;
        ++n;
    }
    count = (short)n;
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (file = *head; file != 0; file = file->next) {
            header.tag = file->tag;
            header.len = (short)(strlen(file->name) + 1);
            WRITE_FIELD(fp, header);
            check_cmn_write_status(write_cmn_bytes(fp, file->name, header.len));
        }
    }
}

void SHC_CDECL write_cmn_inline_list(shc_cmn_inline **head, shc_file *fp)
{
    shc_cmn_inline *entry;
    shc_cmn_inline_record record;
    short count;

    entry = *head;
    count = 0;
    while (entry != 0) {
        entry = entry->next;
        ++count;
    }
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (entry = *head; entry != 0; entry = entry->next) {
            SHC_CMN_COPY_WORD(record.body_offset, (char *)&entry->body_offset);
            record.automatic = entry->automatic;
            record.sym_id[0] = ((char *)&entry->sym_id)[0];
            record.sym_id[1] = ((char *)&entry->sym_id)[1];
            SHC_CMN_COPY_WORD(record.asm_size, (char *)&entry->asm_size);
            WRITE_FIELD(fp, record);
        }
    }
}

void SHC_CDECL write_cmn_switch_list(shc_cmn_switch **head, shc_file *fp)
{
    short count;
    shc_cmn_switch_record record;
    shc_cmn_switch *entry;

    entry = *head;
    count = 0;
    while (entry != 0) {
        entry = entry->next;
        ++count;
    }
    WRITE_FIELD(fp, count);
    if (count != 0) {
        for (entry = *head; entry != 0; entry = entry->next) {
            SHC_CMN_COPY_WORD(record.file_offset, (char *)&entry->file_offset);
            SHC_CMN_COPY_WORD(record.switch_id, (char *)&entry->switch_id);
            SHC_CMN_COPY_WORD(record.label_id, (char *)&entry->label_id);
            WRITE_FIELD(fp, record);
        }
    }
}

void SHC_CDECL write_cmn_cpp_info(struct shc_cmn_cpp_info **cpp, shc_file *fp)
{
    short paths;

    WRITE_FIELD(fp, g_cpp_info_size);
    if (g_cpp_info_size != 0) {
        check_cmn_write_status(write_cmn_bytes(fp, *cpp, g_cpp_info_size));
        paths = SHC_CMN_CPP_STRING_COUNT;
        WRITE_FIELD(fp, paths);
        write_cmn_string(&(*cpp)->tkn_path, fp);
        write_cmn_string(&(*cpp)->id_path, fp);
        write_cmn_string(&(*cpp)->preprocessor_path, fp);
        write_cmn_string(&(*cpp)->dtb_path, fp);
        write_cmn_string(&(*cpp)->path_14, fp);
    }
}

void SHC_CDECL write_cmn_trailing_file(shc_file *dst)
{
    char byte;
    int result;

    stock_rewind(g_cmn_trailing_fp);
    // The first read alone can pass -1 to the loop, leaving byte unset.
    result = read_cmn_bytes(g_cmn_trailing_fp, &byte, 1);
    while (result != 0) {
        WRITE_FIELD(dst, byte);
        result = read_cmn_bytes(g_cmn_trailing_fp, &byte, 1);
        check_cmn_write_status(result);
    }
    g_cmn_trailing_fp = 0;
    close_and_delete_temp_files();
}
