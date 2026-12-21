// Write a request to a .cmn file, for the driver and the stages to read.
// The file starts with the record's 2-byte size and its bytes. The strings
// and lists it points to follow, each after a 2-byte length or count.
#include "shc_cmn_records.h"
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_request.h"

short SHC_CDECL write_cmn_file(short mode, const char *path)
{
    shc_file *fp;

    fp = stock_fopen(path, g_str_mode_wb);
    if (fp == 0) {
        report_fatal_message(g_prm.cmn_info->src_file, 0, SHC_MSG_OPEN_FAILED,
                             0);
        stock_exit(SHCPRM_EXIT_FATAL);
    }
    check_cmn_io_status(
        write_cmn_bytes(fp, &g_cmn_info_size, sizeof(g_cmn_info_size)));
    write_cmn_header(g_prm.cmn_info, fp);
    write_cmn_body(g_prm.cmn_info, fp, mode);
    if (g_cmn_trailing_fp != 0) {
        write_cmn_trailing_file(fp);
    }
    if (stock_fclose(fp) == -1) {
        report_fatal_message(g_prm.cmn_info->src_file, 0, SHC_MSG_CLOSE_FAILED,
                             0);
        stock_exit(SHCPRM_EXIT_FATAL);
    }
#if SHC_RELEASE >= 5026 || !defined(_MSC_VER)
    // Nothing in SHCPRM sets g_cmn_output_path, so both arms free nothing
    // and leave it null. From R31 on, the originals test it before the free.
    // R26's and R28's free it untested.
#if SHC_RELEASE >= 5031
    if (g_cmn_output_path != 0) {
        stock_free(g_cmn_output_path);
        g_cmn_output_path = 0;
    }
#else
    stock_free(g_cmn_output_path);
    g_cmn_output_path = 0;
#endif
#endif
    return 0;
}

void SHC_CDECL check_cmn_io_status(int status)
{
    if (status == -1) {
        report_fatal_message(g_prm.cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED,
                             0);
        stock_exit(SHCPRM_EXIT_FATAL);
    }
}

void SHC_CDECL write_cmn_header(shc_cmn_info *info, shc_file *fp)
{
    check_cmn_io_status(write_cmn_bytes(fp, info, g_cmn_info_size));
}

void SHC_CDECL write_cmn_body(shc_cmn_info *info, shc_file *fp, int mode)
{
    short str_count;

    (void)mode;
    str_count = SHC_CMN_STRING_COUNT;
    check_cmn_io_status(write_cmn_bytes(fp, &str_count, sizeof(str_count)));
    write_cmn_string(&info->src_file, fp);
    write_cmn_string(&info->list_path, fp);
    write_cmn_string(&info->output_path, fp);
    // -section sets these four base names. The assembler adds each section's
    // suffix from section_list, except where its kind names a $G section.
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
    write_cmn_include_list((shcprm_include_dir **)&info->include_dirs, fp);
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
        check_cmn_io_status(write_cmn_bytes(fp, &len, sizeof(len)));
        check_cmn_io_status(write_cmn_bytes(fp, *str_ptr, len));
    } else {
        len = 0;
        check_cmn_io_status(write_cmn_bytes(fp, &len, sizeof(len)));
    }
}

void SHC_CDECL write_cmn_section_list(shc_cmn_section **head_ptr, shc_file *fp)
{
    shc_cmn_section *cur;
    int n;
    short count;
    short len;

    // The originals count in an int from here to write_cmn_tagged_str_list.
    // With count as the counter, VC4.1 builds each 4 bytes longer, and VC6
    // 10 or 12. Each writer also tests the count, though the loop would end
    // at once for an empty list. Without the test here, VC4.1 is 8 bytes
    // short, and VC6 4.
    n = 0;
    cur = *head_ptr;
    while (cur != 0) {
        cur = cur->next;
        n++;
    }
    count = (short)n;
    check_cmn_io_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (cur = *head_ptr; cur != 0; cur = cur->next) {
            len = (short)(cur->name_len + 1);
            check_cmn_io_status(write_cmn_bytes(fp, cur, SHC_CMN_SECTION_SIZE));
            if (cur->name_len != 0) {
                check_cmn_io_status(write_cmn_bytes(fp, cur->name, len));
            }
        }
    }
}

void SHC_CDECL write_cmn_str_list(shc_cmn_str_node **head_ptr, shc_file *fp)
{
    shc_cmn_str_node *cur;
    int n;
    short count;
    short len;

    n = 0;
    cur = *head_ptr;
    while (cur != 0) {
        cur = cur->next;
        n++;
    }
    count = (short)n;
    check_cmn_io_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (cur = *head_ptr; cur != 0; cur = cur->next) {
            len = (short)(strlen(cur->str) + 1U);
            check_cmn_io_status(write_cmn_bytes(fp, &len, sizeof(len)));
            check_cmn_io_status(write_cmn_bytes(fp, cur->str, len));
        }
    }
}

void SHC_CDECL write_cmn_include_list(shcprm_include_dir **head_ptr,
                                      shc_file *fp)
{
    shcprm_include_dir *cur;
    int n;
    short count;
    short len;

    n = 0;
    cur = *head_ptr;
    while (cur != 0) {
        cur = cur->next;
        n++;
    }
    count = (short)n;
    check_cmn_io_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (cur = *head_ptr; cur != 0; cur = cur->next) {
            len = (short)(strlen(cur->str) + 1U);
            check_cmn_io_status(write_cmn_bytes(fp, &len, sizeof(len)));
            check_cmn_io_status(write_cmn_bytes(fp, cur->str, len));
        }
    }
}

void SHC_CDECL write_cmn_preinclude_list(shc_cmn_sized_str **head_ptr,
                                         shc_file *fp)
{
    shc_cmn_sized_str *cur;
    int n;
    short count;
    short len;

    n = 0;
    cur = *head_ptr;
    while (cur != 0) {
        cur = cur->next;
        n++;
    }
    count = (short)n;
    check_cmn_io_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (cur = *head_ptr; cur != 0; cur = cur->next) {
            len = (short)(cur->len + 1);
            check_cmn_io_status(write_cmn_bytes(fp, &len, sizeof(len)));
            check_cmn_io_status(write_cmn_bytes(fp, cur->str, len));
        }
    }
}

void SHC_CDECL write_cmn_tagged_str_list(shc_cmn_file_tag **head_ptr,
                                         shc_file *fp)
{
    shc_cmn_file_tag *cur;
    int n;
    short count;
    short header[2];

    n = 0;
    cur = *head_ptr;
    while (cur != 0) {
        cur = cur->next;
        n++;
    }
    count = (short)n;
    check_cmn_io_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (cur = *head_ptr; cur != 0; cur = cur->next) {
            header[0] = cur->tag;
            header[1] = (short)(strlen(cur->name) + 1U);
            check_cmn_io_status(write_cmn_bytes(fp, header, sizeof(header)));
            check_cmn_io_status(write_cmn_bytes(fp, cur->name, header[1]));
        }
    }
}

void SHC_CDECL write_cmn_inline_list(shc_cmn_inline **head_ptr, shc_file *fp)
{
    short count;
    shc_cmn_inline_record record;
    shc_cmn_inline *cur;

    cur = *head_ptr;
    count = 0;
    while (cur != 0) {
        cur = cur->next;
        count++;
    }
    check_cmn_io_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (cur = *head_ptr; cur != 0; cur = cur->next) {
            SHC_CMN_COPY_WORD(record.body_offset, (char *)&cur->body_offset);
            record.automatic = cur->automatic;
            record.sym_id[0] = ((char *)&cur->sym_id)[0];
            record.sym_id[1] = ((char *)&cur->sym_id)[1];
            SHC_CMN_COPY_WORD(record.asm_size, (char *)&cur->asm_size);
            check_cmn_io_status(write_cmn_bytes(fp, &record, sizeof(record)));
        }
    }
}

void SHC_CDECL write_cmn_switch_list(shc_cmn_switch **head_ptr, shc_file *fp)
{
    shc_cmn_switch *cur;
    short count;
    shc_cmn_switch_record record;

    cur = *head_ptr;
    count = 0;
    while (cur != 0) {
        cur = cur->next;
        count++;
    }
    check_cmn_io_status(write_cmn_bytes(fp, &count, sizeof(count)));
    if (count != 0) {
        for (cur = *head_ptr; cur != 0; cur = cur->next) {
            SHC_CMN_COPY_WORD(record.file_offset, (char *)&cur->file_offset);
            SHC_CMN_COPY_WORD(record.switch_id, (char *)&cur->switch_id);
            SHC_CMN_COPY_WORD(record.label_id, (char *)&cur->label_id);
            check_cmn_io_status(write_cmn_bytes(fp, &record, sizeof(record)));
        }
    }
}

void SHC_CDECL write_cmn_cpp_info(struct shc_cmn_cpp_info **cpp_ptr,
                                  shc_file *fp)
{
    short path_count;

    check_cmn_io_status(
        write_cmn_bytes(fp, &g_cpp_info_size, sizeof(g_cpp_info_size)));
    if (g_cpp_info_size != 0) {
        check_cmn_io_status(write_cmn_bytes(fp, *cpp_ptr, g_cpp_info_size));
        path_count = SHC_CMN_CPP_STRING_COUNT;
        check_cmn_io_status(
            write_cmn_bytes(fp, &path_count, sizeof(path_count)));
        write_cmn_string(&(*cpp_ptr)->tkn_path, fp);
        write_cmn_string(&(*cpp_ptr)->id_path, fp);
        write_cmn_string(&(*cpp_ptr)->preprocessor_path, fp);
        write_cmn_string(&(*cpp_ptr)->dtb_path, fp);
        write_cmn_string(&(*cpp_ptr)->path_14, fp);
    }
}

void SHC_CDECL write_cmn_trailing_file(shc_file *fp)
{
    char ch;
    int status;

    stock_rewind(g_cmn_trailing_fp);
    // The first read's status goes unchecked. When it fails, the loop writes
    // ch unread, and only the next read's failure ends the run.
    status = read_cmn_bytes(g_cmn_trailing_fp, &ch, 1);
    while (status != 0) {
        check_cmn_io_status(write_cmn_bytes(fp, &ch, 1));
        status = read_cmn_bytes(g_cmn_trailing_fp, &ch, 1);
        check_cmn_io_status(status);
    }
    g_cmn_trailing_fp = 0;
    close_and_delete_temp_files();
}

int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf, int len)
{
    if (buf == 0 || fp == 0) {
        return -1;
    }
    if (len > 0) {
        return stock_fwrite(buf, (unsigned int)len, 1U, fp) != 0U ? len : -1;
    }
    return -1;
}

int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf, unsigned int size)
{
    int count;

    if (buf == 0 || fp == 0) {
        return -1;
    }
    if ((int)size > 0) {
        count = stock_fread(buf, 1, (int)size, fp);
        if (count != 0) {
            return count;
        }
        if ((fp->flag & SHC_IOEOF) != 0) {
            return (fp->flag & SHC_IOERR) ? -1 : 0;
        }
        // VC4.1 builds R10 to R03 only with a return of -1 here too. Sharing
        // the final return leaves VC4.1 7 bytes short. VC6 builds either.
        return -1;
    }
    return -1;
}
