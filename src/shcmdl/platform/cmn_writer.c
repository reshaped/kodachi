// write_cmn_file and the writers it calls, the signal handlers, and
// read_cmn_bytes and write_cmn_bytes, which every .cmn reader and writer
// calls.
#include "shc_cmn_records.h"
#include "shcmdl_request.h"

void SHC_CDECL install_signal_handlers(int disable)
{
    if (disable != 1) {
        stock_signal(SHC_SIGINT, handle_interrupt_signal);
        stock_signal(SHC_SIGBREAK, handle_crash_signal);
        stock_signal(SHC_SIGILL, handle_crash_signal);
        stock_signal(SHC_SIGABRT, handle_crash_signal);
        stock_signal(SHC_SIGSEGV, handle_crash_signal);
    }
}

void SHC_CDECL handle_interrupt_signal(int sig)
{
    (void)sig;
    remove_temp_files();
    stock_exit(SHCMDL_EXIT_INTERRUPT);
}

void SHC_CDECL handle_crash_signal(int sig)
{
    (void)sig;
    remove_temp_files();
#if SHC_RELEASE >= 5026
    if (g_installed_cmn_info != 0 && SHC_CMN_IS_CPP(g_installed_cmn_info) &&
        g_installed_cmn_info->phase_mode == SHC_CMN_FRT &&
        g_installed_cmn_info->err_count > 0 &&
        (g_installed_cmn_info->driver_flags & SHC_CMN_STAGE_TIMES) == 0) {
        write_cmn_file(SHC_CMN_FRT, g_cmn_path);
        stock_exit(SHCMDL_EXIT_ERROR);
    }
#endif
    stock_exit(SHCMDL_EXIT_FATAL_SIGNAL);
}

short SHC_CDECL write_cmn_file(short mode, const char *path)
{
    shc_file *fp;

    fp = stock_fopen(path, g_mode_wb);
    if (fp == 0) {
        report_cmn_message(g_installed_cmn_info->src_file, 0,
                           SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCMDL_EXIT_FATAL);
    }
    check_cmn_write_status(write_cmn_bytes(fp, &g_cmn_info_size, 2));
    write_cmn_header(g_installed_cmn_info, fp);
    write_cmn_body(g_installed_cmn_info, fp, mode);
    if (g_cmn_trailing_fp != 0) {
        write_cmn_trailing_file(fp);
    }
    if (stock_fclose(fp) == -1) {
        report_cmn_message(g_installed_cmn_info->src_file, 0,
                           SHC_MSG_CLOSE_FAILED, 0);
        stock_exit(SHCMDL_EXIT_FATAL);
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
        stock_exit(SHCMDL_EXIT_FATAL);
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
    check_cmn_write_status(write_cmn_bytes(fp, &str_count, 2));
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
        check_cmn_write_status(write_cmn_bytes(fp, &len, 2));
        check_cmn_write_status(write_cmn_bytes(fp, *str_ptr, len));
    } else {
        len = 0;
        check_cmn_write_status(write_cmn_bytes(fp, &len, 2));
    }
}

// Each of the seven list writers below tests count before its loop. The loop
// would stop at once on an empty list, but the originals make both tests.
// Without the if, VC4.1 makes each writer 8 bytes shorter. VC6 makes three of
// them 4 bytes shorter and changes most bytes of the other four.
void SHC_CDECL write_cmn_section_list(shc_cmn_section **head_ptr, shc_file *fp)
{
    short count;
    shc_cmn_section *node;
    int n;
    short len;

    node = *head_ptr;
    n = 0;
    while (node != 0) {
        node = node->next;
        n++;
    }
    count = (short)n;
    check_cmn_write_status(write_cmn_bytes(fp, &count, 2));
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
    check_cmn_write_status(write_cmn_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(strlen(node->str) + 1U);
            check_cmn_write_status(write_cmn_bytes(fp, &len, 2));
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
    check_cmn_write_status(write_cmn_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(strlen(node->str) + 1U);
            check_cmn_write_status(write_cmn_bytes(fp, &len, 2));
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
    check_cmn_write_status(write_cmn_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            len = (short)(node->len + 1);
            check_cmn_write_status(write_cmn_bytes(fp, &len, 2));
            check_cmn_write_status(write_cmn_bytes(fp, node->str, len));
        }
    }
}

void SHC_CDECL write_cmn_tagged_str_list(shc_cmn_file_tag **head_ptr,
                                         shc_file *fp)
{
    short count;
    shc_cmn_file_tag *node;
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
    check_cmn_write_status(write_cmn_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            hdr.tag = node->tag;
            hdr.len = (short)(strlen(node->name) + 1U);
            check_cmn_write_status(write_cmn_bytes(fp, &hdr, 4));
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
    check_cmn_write_status(write_cmn_bytes(fp, &count, 2));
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
    check_cmn_write_status(write_cmn_bytes(fp, &count, 2));
    if (count != 0) {
        for (node = *head_ptr; node != 0; node = node->next) {
            SHC_CMN_COPY_WORD(buf.file_offset, (char *)&node->file_offset);
            SHC_CMN_COPY_WORD(buf.switch_id, (char *)&node->switch_id);
            SHC_CMN_COPY_WORD(buf.label_id, (char *)&node->label_id);
            check_cmn_write_status(write_cmn_bytes(fp, &buf, sizeof(buf)));
        }
    }
}

void SHC_CDECL write_cmn_cpp_info(struct shc_cmn_cpp_info **ext_ptr,
                                  shc_file *fp)
{
    short str_count;

    check_cmn_write_status(write_cmn_bytes(fp, &g_cpp_info_size, 2));
    if (g_cpp_info_size != 0) {
        check_cmn_write_status(write_cmn_bytes(fp, *ext_ptr, g_cpp_info_size));
        str_count = SHC_CMN_CPP_STRING_COUNT;
        check_cmn_write_status(write_cmn_bytes(fp, &str_count, 2));
        write_cmn_string(&(*ext_ptr)->tkn_path, fp);
        write_cmn_string(&(*ext_ptr)->id_path, fp);
        write_cmn_string(&(*ext_ptr)->preprocessor_path, fp);
        write_cmn_string(&(*ext_ptr)->dtb_path, fp);
        write_cmn_string(&(*ext_ptr)->path_14, fp);
    }
}

void SHC_CDECL write_cmn_trailing_file(shc_file *dst_fp)
{
    char ch SHCMDL_NATIVE_INIT(0);
    int nread;

    stock_rewind(g_cmn_trailing_fp);
    // A failed first read goes unchecked: the loop writes ch, still unset,
    // before it reads again.
    nread = read_cmn_bytes(g_cmn_trailing_fp, &ch, 1);
    while (nread != 0) {
        check_cmn_write_status(write_cmn_bytes(dst_fp, &ch, 1));
        nread = read_cmn_bytes(g_cmn_trailing_fp, &ch, 1);
        check_cmn_write_status(nread);
    }
    g_cmn_trailing_fp = 0;
    remove_temp_files();
}

int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf, unsigned int size)
{
    int ret;

    if (buf != 0 && fp != 0) {
        if ((int)size > 0) {
            ret = stock_fread(buf, 1, (int)size, fp);
            if (ret != 0) {
                return ret;
            }
            if ((fp->flag & SHC_IOEOF) != 0) {
                return (fp->flag & SHC_IOERR) ? -1 : 0;
            }
            // VC4.1 builds R10 to R03's original only with a return of -1 in
            // each branch: sharing one makes the function 72 bytes, not 86.
            // VC6 builds R04 to R13 either way.
            return -1;
        }
        return -1;
    }
    return -1;
}

int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf, int size)
{
    if (buf == 0 || fp == 0) {
        return -1;
    }
    if (size > 0) {
        if (stock_fwrite(buf, size, 1, fp) == 0) {
            // VC6 builds R04 to R13's original only with the return here:
            // through size the function is 54 bytes, not 51. VC4.1 builds R10
            // to R03 only through size: 5 of 65 bytes differ otherwise.
#if SHC_VC6
            return -1;
#else
            size = -1;
#endif
        }
        return size;
    }
    return -1;
}
