// Read a .cmn request, the binary record SHCPRM writes for one source file,
// into a shc_cmn_info.
#include "shctil_request.h"

#include "shc_cmn_records.h"

shc_cmn_info *SHC_CDECL read_cmn_file(short phase, const char *path)
{
    short struct_size;
    shc_file *fp;

    fp = stock_fopen(path, g_str_mode_rb);
    if (fp == 0) {
        report_fatal_message(0, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
    check_cmn_read_status(
        read_cmn_bytes(fp, &struct_size, sizeof(struct_size)));
#if !defined(_MSC_VER)
    // The readers fill the record in place. So the file's record must be at
    // least as large as this build's shc_cmn_info.
    if (struct_size < (int)sizeof(shc_cmn_info)) {
        check_cmn_read_status(-1);
    }
#endif
    g_cmn_info_size = struct_size;
    g_pending_cmn_info = (shc_cmn_info *)stock_malloc(struct_size);
    if (g_pending_cmn_info == 0) {
        report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
    read_cmn_header(g_pending_cmn_info, fp);
    read_cmn_body(g_pending_cmn_info, fp);
#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5031
    if (g_pending_cmn_info->cpp_info != 0) {
        select_compiler_env_names(1);
    } else {
        select_compiler_env_names(0);
    }
#endif
    read_cmn_trailing_file(fp, phase);
    if (stock_fclose(fp) == -1) {
        report_fatal_message(g_pending_cmn_info->src_file, 0,
                             SHC_MSG_CLOSE_FAILED, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
    g_cmn_info = g_pending_cmn_info;
    g_pending_cmn_info->phase_mode = phase;
    if (g_cmn_version_mismatch == 1) {
        report_fatal_message(g_pending_cmn_info->src_file, 0,
                             SHC_MSG_VERSION_MISMATCH, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
    if (SHC_RELEASE >= 5026) {
        g_cmn_output_path = (char *)stock_malloc((int)(strlen(path) + 1U));
        strcpy(g_cmn_output_path, path);
    }
    return g_pending_cmn_info;
}

void SHC_CDECL check_cmn_read_status(int status)
{
    if (status == 0 || status == -1) {
        report_fatal_message(0, 0, SHC_MSG_READ_FAILED, 0);
        stock_exit(SHCTIL_EXIT_FATAL);
    }
}

void SHC_CDECL read_cmn_header(shc_cmn_info *info, shc_file *fp)
{
    check_cmn_read_status(read_cmn_bytes(fp, info, g_cmn_info_size));
}

// Whether read_cmn_body checks the request's banner against this
// compiler's, from R31 on. A preprocess-only request skips the check. For
// a request without a C++ block, the original reads the preprocessor field
// through a null cpp_info. The native build checks that request's
// banner.
#if !defined(_MSC_VER)
#define SHCTIL_CHECK_VERSION(info)                                             \
    ((info)->cpp_info == 0 || (info)->cpp_info->preprocessor == 0)
#else
#define SHCTIL_CHECK_VERSION(info) ((info)->cpp_info->preprocessor == 0)
#endif

void SHC_CDECL read_cmn_body(shc_cmn_info *info, shc_file *fp)
{
    short str_count;
    int status;

    // VC4.1 builds the originals of R10, R01 and R03 only with the read's
    // status in a local. With the call nested as the others are, it keeps info
    // in ESI, not EDI. It also keeps R10's fp in EDI, not EBX. No number of
    // names settles the nested call in R01 and R03. VC6 takes either.
    status = read_cmn_bytes(fp, &str_count, sizeof(str_count));
    check_cmn_read_status(status);
    read_cmn_string(&info->src_file, fp);
    read_cmn_string(&info->list_path, fp);
    read_cmn_string(&info->output_path, fp);
    read_cmn_string(&info->sec_program, fp);
    read_cmn_string(&info->sec_const, fp);
    read_cmn_string(&info->sec_data, fp);
    read_cmn_string(&info->sec_bss, fp);
    read_cmn_string(&info->msg_path, fp);
    read_cmn_string(&info->ila_path, fp);
    read_cmn_string(&info->ilb_path, fp);
    read_cmn_string(&info->sym_path, fp);
    read_cmn_string(&info->swi_path, fp);
    read_cmn_string(&info->int_path, fp);
    read_cmn_string(&info->db1_path, fp);
    read_cmn_string(&info->db2_path, fp);
    read_cmn_string(&info->reg_path, fp);
    read_cmn_string(&info->sua_path, fp);
    read_cmn_string(&info->sub_path, fp);
    read_cmn_string(&info->sud_path, fp);
    read_cmn_string(&info->ofa_path, fp);
    read_cmn_string(&info->ofb_path, fp);
    read_cmn_string(&info->asa_path, fp);
    read_cmn_string(&info->asb_path, fp);
    read_cmn_string(&info->asl_path, fp);
    read_cmn_string(&info->lit_path, fp);
    read_cmn_string(&info->log_path, fp);
    read_cmn_string(&info->list_output_path, fp);
    read_cmn_string(&info->err_file, fp);
    read_cmn_string(&info->banner_title, fp);
    read_cmn_string(&info->banner_copyright, fp);
#if SHC_RELEASE < 5031
    if (info->cpp_info == 0) {
        if (strcmp(info->banner_title, g_str_version) != 0 ||
            strcmp(info->banner_copyright, g_str_copyright) != 0) {
            g_cmn_version_mismatch = 1;
        } else {
            g_cmn_version_mismatch = 0;
        }
    } else {
        g_cmn_version_mismatch = 0;
    }
#endif
    if (str_count != SHC_CMN_STRING_COUNT) {
        report_fatal_message(info->src_file, 0, SHC_MSG_BAD_STRING_COUNT, 0);
        stock_exit(SHCTIL_EXIT_INTERNAL);
    }
    info->section_list = 0;
    read_cmn_section_list(&info->section_list, fp);
    info->macro_options = 0;
    read_cmn_str_list(&info->macro_options, fp);
    info->include_dirs = 0;
    read_cmn_include_list(&info->include_dirs, fp);
    info->preincludes = 0;
    read_cmn_preinclude_list(&info->preincludes, fp);
    info->file_tags = 0;
    read_cmn_tagged_str_list(&info->file_tags, fp);
    info->inline_list = 0;
    read_cmn_inline_list(&info->inline_list, fp);
    info->inlasm_list = 0;
    read_cmn_inline_list(&info->inlasm_list, fp);
    info->switch_positions = 0;
    read_cmn_switch_list(&info->switch_positions, fp);
    info->cpp_info = 0;
    read_cmn_cpp_info(&info->cpp_info, fp);
    read_cmn_string(&info->list_bin_path, fp);
#if SHC_RELEASE >= 5031
    read_cmn_string(&info->iop_path, fp);
    read_cmn_string(&info->dwi_path, fp);
    // R01 and later read temp_id before the banner check, and R32 after it.
#if SHC_RELEASE >= 5101
    read_cmn_string(&info->temp_id, fp);
#endif
    if ((strcmp(info->banner_title, g_str_version) == 0 &&
         strcmp(info->banner_copyright, g_str_copyright) == 0) ||
        !SHCTIL_CHECK_VERSION(info)) {
        g_cmn_version_mismatch = 0;
    } else {
        g_cmn_version_mismatch = 1;
    }
#if SHC_RELEASE == 5032
    read_cmn_string(&info->temp_id, fp);
#endif
#endif
}

void SHC_CDECL read_cmn_string(char **str_ptr, shc_file *fp)
{
    short len;
    char *buf;

    check_cmn_read_status(read_cmn_bytes(fp, &len, sizeof(len)));
    if (len != 0) {
        buf = (char *)stock_malloc(len);
        if (buf == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, buf, len));
        *str_ptr = buf;
    } else {
        *str_ptr = 0;
    }
}

void SHC_CDECL read_cmn_section_list(shc_cmn_section **head_ptr, shc_file *fp)
{
    short count;
    int i;
    shc_cmn_section *node;
    shc_cmn_section *tail;
    char *name;
    short name_size;

    *head_ptr = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, sizeof(count)));
    for (i = 0; i < count; i++) {
        node = (shc_cmn_section *)stock_malloc((int)sizeof(shc_cmn_section));
        if (node == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, node, SHC_CMN_SECTION_SIZE));
        if (node->name_len != 0) {
            name_size = (short)(node->name_len + 1);
            name = (char *)stock_malloc(name_size);
            if (name == 0) {
                report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
                stock_exit(SHCTIL_EXIT_FATAL);
            }
            check_cmn_read_status(read_cmn_bytes(fp, name, name_size));
        } else {
            name = 0;
        }
        node->name = name;
        node->next = 0;
        node->aux = 0;
        if (*head_ptr != 0) {
            tail = *head_ptr;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = node;
        } else {
            *head_ptr = node;
        }
    }
}

void SHC_CDECL read_cmn_str_list(shc_cmn_str_node **head_ptr, shc_file *fp)
{
    short count;
    short len;
    int i;
    char *text;
    shc_cmn_str_node *node;
    shc_cmn_str_node *tail;

    *head_ptr = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, sizeof(count)));
    for (i = 0; i < count; i++) {
        check_cmn_read_status(read_cmn_bytes(fp, &len, sizeof(len)));
        if (len == 0) {
            report_fatal_message(0, 0, SHC_MSG_EMPTY_DEFINE, 0);
            stock_exit(SHCTIL_EXIT_INTERNAL);
        }
        text = (char *)stock_malloc(len);
        if (text == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, text, len));
        node = (shc_cmn_str_node *)stock_malloc((int)sizeof(shc_cmn_str_node));
        if (node == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        node->str = text;
        node->next = 0;
        if (*head_ptr != 0) {
            tail = *head_ptr;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = node;
        } else {
            *head_ptr = node;
        }
    }
}

void SHC_CDECL read_cmn_include_list(shc_cmn_sized_str **head_ptr, shc_file *fp)
{
    short count;
    short len;
    int i;
    char *text;
    shc_cmn_sized_str *node;
    shc_cmn_sized_str *tail;

    *head_ptr = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, sizeof(count)));
    for (i = 0; i < count; i++) {
        check_cmn_read_status(read_cmn_bytes(fp, &len, sizeof(len)));
        if (len == 0) {
            report_fatal_message(0, 0, SHC_MSG_EMPTY_PATH, 0);
            stock_exit(SHCTIL_EXIT_INTERNAL);
        }
        text = (char *)stock_malloc(len);
        if (text == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, text, len));
        node =
            (shc_cmn_sized_str *)stock_malloc((int)sizeof(shc_cmn_sized_str));
        if (node == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        node->str = text;
        node->next = 0;
        if (*head_ptr != 0) {
            tail = *head_ptr;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = node;
        } else {
            *head_ptr = node;
        }
    }
}

void SHC_CDECL read_cmn_preinclude_list(shc_cmn_sized_str **head_ptr,
                                        shc_file *fp)
{
    short count;
    short len;
    int i;
    char *text;
    shc_cmn_sized_str *node;
    shc_cmn_sized_str *tail;

    *head_ptr = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, sizeof(count)));
    for (i = 0; i < count; i++) {
        check_cmn_read_status(read_cmn_bytes(fp, &len, sizeof(len)));
        if (len == 0) {
            report_fatal_message(0, 0, SHC_MSG_EMPTY_PATH, 0);
            stock_exit(SHCTIL_EXIT_INTERNAL);
        }
        text = (char *)stock_malloc(len);
        if (text == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, text, len));
        node =
            (shc_cmn_sized_str *)stock_malloc((int)sizeof(shc_cmn_sized_str));
        if (node == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        node->str = text;
        node->len = (short)(len - 1);
        node->next = 0;
        if (*head_ptr != 0) {
            tail = *head_ptr;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = node;
        } else {
            *head_ptr = node;
        }
    }
}

void SHC_CDECL read_cmn_tagged_str_list(shc_cmn_file_tag **head_ptr,
                                        shc_file *fp)
{
    short count;
    struct {
        short tag;
        short len;
    } hdr;
    int i;
    char *text;
    shc_cmn_file_tag *node;
    shc_cmn_file_tag *tail;

    *head_ptr = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, sizeof(count)));
    for (i = 0; i < count; i++) {
        check_cmn_read_status(read_cmn_bytes(fp, &hdr, sizeof(hdr)));
        if (hdr.len == 0) {
            report_fatal_message(0, 0, SHC_MSG_EMPTY_FILE_TAG, 0);
            stock_exit(SHCTIL_EXIT_INTERNAL);
        }
        text = (char *)stock_malloc(hdr.len);
        if (text == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, text, hdr.len));
        node = (shc_cmn_file_tag *)stock_malloc((int)sizeof(shc_cmn_file_tag));
        if (node == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        node->name = text;
        node->next = 0;
        node->tag = hdr.tag;
        node->len = hdr.len;
        if (*head_ptr != 0) {
            tail = *head_ptr;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = node;
        } else {
            *head_ptr = node;
        }
    }
}

void SHC_CDECL read_cmn_inline_list(shc_cmn_inline **head_ptr, shc_file *fp)
{
    short count;
    shc_cmn_inline *tail;
    shc_cmn_inline *node;
    shc_cmn_inline_record buf;
    int i;
    int status;

    check_cmn_read_status(read_cmn_bytes(fp, &count, sizeof(count)));
    for (i = 0; i < count; i++) {
        // VC6, R04 to R13, builds the original only with the status in a local,
        // here and in read_cmn_switch_list. With the call nested, it keeps fp
        // in EBX, i in EDI and tail in ESI. The original keeps them in ESI, EBX
        // and EDI. VC4.1 takes either.
        status = read_cmn_bytes(fp, &buf, sizeof(buf));
        check_cmn_read_status(status);
        node = (shc_cmn_inline *)stock_malloc((int)sizeof(shc_cmn_inline));
        if (node == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        node->next = 0;
        SHC_CMN_COPY_WORD((char *)&node->body_offset, buf.body_offset);
        node->automatic = buf.automatic;
        ((char *)&node->sym_id)[0] = buf.sym_id[0];
        ((char *)&node->sym_id)[1] = buf.sym_id[1];
        SHC_CMN_COPY_WORD((char *)&node->asm_size, buf.asm_size);
        if (*head_ptr != 0) {
            tail->next = node;
        } else {
            *head_ptr = node;
        }
        tail = node;
    }
}

void SHC_CDECL read_cmn_switch_list(shc_cmn_switch **head_ptr, shc_file *fp)
{
    short count;
    shc_cmn_switch_record buf;
    shc_cmn_switch *node;
    shc_cmn_switch *tail;
    int i;
    int status;

    check_cmn_read_status(read_cmn_bytes(fp, &count, sizeof(count)));
    for (i = 0; i < count; i++) {
        status = read_cmn_bytes(fp, &buf, sizeof(buf));
        check_cmn_read_status(status);
        node = (shc_cmn_switch *)stock_malloc((int)sizeof(shc_cmn_switch));
        if (node == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        node->next = 0;
        SHC_CMN_COPY_WORD((char *)&node->file_offset, buf.file_offset);
        SHC_CMN_COPY_WORD((char *)&node->switch_id, buf.switch_id);
        SHC_CMN_COPY_WORD((char *)&node->label_id, buf.label_id);
        if (*head_ptr != 0) {
            tail->next = node;
        } else {
            *head_ptr = node;
        }
        tail = node;
    }
}

void SHC_CDECL read_cmn_cpp_info(struct shc_cmn_cpp_info **cpp_ptr,
                                 shc_file *fp)
{
    short cpp_size;
    short str_count;
    struct shc_cmn_cpp_info *cpp_info;

    check_cmn_read_status(read_cmn_bytes(fp, &cpp_size, sizeof(cpp_size)));
    if (cpp_size != 0) {
#if !defined(_MSC_VER)
        if (cpp_size < (int)sizeof(struct shc_cmn_cpp_info)) {
            check_cmn_read_status(-1);
        }
#endif
        g_cpp_info_size = cpp_size;
        cpp_info = (struct shc_cmn_cpp_info *)stock_malloc(cpp_size);
        if (cpp_info == 0) {
            report_fatal_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCTIL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, cpp_info, cpp_size));
        check_cmn_read_status(
            read_cmn_bytes(fp, &str_count, sizeof(str_count)));
        read_cmn_string(&cpp_info->tkn_path, fp);
        read_cmn_string(&cpp_info->id_path, fp);
        read_cmn_string(&cpp_info->preprocessor_path, fp);
        read_cmn_string(&cpp_info->dtb_path, fp);
        read_cmn_string(&cpp_info->path_14, fp);
        *cpp_ptr = cpp_info;
    }
}

void SHC_CDECL read_cmn_trailing_file(shc_file *src_fp, short phase)
{
    char ch;
    int nread;

    nread = read_cmn_bytes(src_fp, &ch, 1);
    if (nread != 0 && phase != SHC_CMN_CONTROL) {
        g_cmn_trailing_fp = open_temp_file();
        while (nread != 0) {
            // The original tests for -1, though check_cmn_read_status
            // ignores every other count the loop lets through.
            if (nread == -1) {
                check_cmn_read_status(nread);
            }
            check_cmn_read_status(write_cmn_bytes(g_cmn_trailing_fp, &ch, 1));
            nread = read_cmn_bytes(src_fp, &ch, 1);
        }
    } else {
        g_cmn_trailing_fp = 0;
    }
}
