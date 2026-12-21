// read_cmn_file and the readers it calls. The counted strings and lists after
// the request's fixed record take the place of its pointers.
#include "shc_cmn_records.h"
#include "shcmdl_request.h"

void SHC_CDECL check_cmn_read_status(int status)
{
    if (status == 0 || status == -1) {
        report_cmn_message(0, 0, SHC_MSG_READ_FAILED, 0);
        stock_exit(SHCMDL_EXIT_FATAL);
    }
}

void SHC_CDECL read_cmn_header(shc_cmn_info *info, shc_file *fp)
{
    check_cmn_read_status(read_cmn_bytes(fp, info, g_cmn_info_size));
}

void SHC_CDECL read_cmn_body(shc_cmn_info *info, shc_file *fp)
{
    short str_count;
#if SHC_RELEASE >= 5101
    char **temp_id;
#endif

    check_cmn_read_status(read_cmn_bytes(fp, &str_count, 2));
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
    // Before R31 a request is C++ when the fixed record's cpp_info is
    // nonzero. That is the writer's pointer to its C++ block.
    if (info->cpp_info == 0 &&
        (strcmp(info->banner_title, g_shc_version_str) != 0 ||
         strcmp(info->banner_copyright, g_shc_copyright_str) != 0)) {
        g_cmn_version_mismatch = 1;
    } else {
        g_cmn_version_mismatch = 0;
    }
#endif
    if (str_count != SHC_CMN_STRING_COUNT) {
        report_cmn_message(info->src_file, 0, SHC_MSG_BAD_STRING_COUNT, 0);
        stock_exit(SHCMDL_EXIT_INTERNAL);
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
#if SHC_RELEASE >= 5101
    // From R01 on temp_id is read before the banner check, which doesn't
    // read it. VC4.1 builds R01's and R03's original only with its address in
    // this local: 57 of 902 bytes differ otherwise.
    temp_id = &info->temp_id;
    read_cmn_string(temp_id, fp);
#endif
    // A preprocess-only request skips the banner check. A request without a
    // C++ block has a null cpp_info, and when its banner differs the originals
    // read the preprocessor byte through it. The native build takes that
    // request as a mismatch. VC6 builds R04 to R13's original only with the
    // match tested first: 34 of 794 bytes differ with the mismatch first.
    // VC4.1 builds R32 to R03 either way.
    if ((strcmp(info->banner_title, g_shc_version_str) == 0 &&
         strcmp(info->banner_copyright, g_shc_copyright_str) == 0) ||
#if !defined(_MSC_VER)
        (info->cpp_info != 0 && info->cpp_info->preprocessor != 0)) {
#else
        info->cpp_info->preprocessor != 0) {
#endif
        g_cmn_version_mismatch = 0;
    } else {
        g_cmn_version_mismatch = 1;
    }
#if SHC_RELEASE == 5032
    read_cmn_string(&info->temp_id, fp);
#endif
#endif
}

void SHC_CDECL read_cmn_section_list(shc_cmn_section **head, shc_file *fp)
{
    short count;
    int i;
    shc_cmn_section *node;
    shc_cmn_section *cur;
    char *name;
    short alloc_len;

    *head = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        node = (shc_cmn_section *)stock_malloc(sizeof(shc_cmn_section));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, node, SHC_CMN_SECTION_SIZE));
        if (node->name_len != 0) {
            alloc_len = (short)(node->name_len + 1);
            name = (char *)stock_malloc(alloc_len);
            if (name == 0) {
                report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
                stock_exit(SHCMDL_EXIT_FATAL);
            }
            check_cmn_read_status(read_cmn_bytes(fp, name, alloc_len));
        } else {
            name = 0;
        }
        node->name = name;
        node->next = 0;
        node->aux = 0;
        if (*head != 0) {
            cur = *head;
            while (cur->next != 0) {
                cur = cur->next;
            }
            cur->next = node;
        } else {
            *head = node;
        }
    }
}

void SHC_CDECL read_cmn_string(char **out_str, shc_file *fp)
{
    char *buf;
    short len;

    check_cmn_read_status(read_cmn_bytes(fp, &len, 2));
    if (len != 0) {
        buf = (char *)stock_malloc(len);
        if (buf == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, buf, len));
        *out_str = buf;
    } else {
        *out_str = 0;
    }
}

void SHC_CDECL read_cmn_str_list(shc_cmn_str_node **head, shc_file *fp)
{
    short count;
    short len;
    int i;
    char *str;
    shc_cmn_str_node *node;
    shc_cmn_str_node *cur;

    *head = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        check_cmn_read_status(read_cmn_bytes(fp, &len, 2));
        if (len == 0) {
            report_cmn_message(0, 0, SHC_MSG_EMPTY_DEFINE, 0);
            stock_exit(SHCMDL_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, len));
        node = (shc_cmn_str_node *)stock_malloc(sizeof(shc_cmn_str_node));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        node->str = str;
        node->next = 0;
        if (*head != 0) {
            cur = *head;
            while (cur->next != 0) {
                cur = cur->next;
            }
            cur->next = node;
        } else {
            *head = node;
        }
    }
}

void SHC_CDECL read_cmn_include_list(shc_cmn_sized_str **head, shc_file *fp)
{
    short count;
    short len;
    int i;
    char *str;
    shc_cmn_sized_str *node;
    shc_cmn_sized_str *cur;

    *head = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        check_cmn_read_status(read_cmn_bytes(fp, &len, 2));
        if (len == 0) {
            report_cmn_message(0, 0, SHC_MSG_EMPTY_PATH, 0);
            stock_exit(SHCMDL_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, len));
        node = (shc_cmn_sized_str *)stock_malloc(sizeof(shc_cmn_sized_str));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        node->str = str;
        node->next = 0;
        if (*head != 0) {
            cur = *head;
            while (cur->next != 0) {
                cur = cur->next;
            }
            cur->next = node;
        } else {
            *head = node;
        }
    }
}

void SHC_CDECL read_cmn_preinclude_list(shc_cmn_sized_str **head, shc_file *fp)
{
    short count;
    short len;
    int i;
    char *str;
    shc_cmn_sized_str *node;
    shc_cmn_sized_str *cur;

    *head = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        check_cmn_read_status(read_cmn_bytes(fp, &len, 2));
        if (len == 0) {
            report_cmn_message(0, 0, SHC_MSG_EMPTY_PATH, 0);
            stock_exit(SHCMDL_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, len));
        node = (shc_cmn_sized_str *)stock_malloc(sizeof(shc_cmn_sized_str));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        node->str = str;
        node->len = (short)(len - 1);
        node->next = 0;
        if (*head != 0) {
            cur = *head;
            while (cur->next != 0) {
                cur = cur->next;
            }
            cur->next = node;
        } else {
            *head = node;
        }
    }
}

void SHC_CDECL read_cmn_tagged_str_list(shc_cmn_file_tag **head, shc_file *fp)
{
    short count;
    struct {
        short tag;
        short len;
    } hdr;
    int i;
    char *str;
    shc_cmn_file_tag *node;
    shc_cmn_file_tag *cur;

    *head = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        check_cmn_read_status(read_cmn_bytes(fp, &hdr, 4));
        if (hdr.len == 0) {
            report_cmn_message(0, 0, SHC_MSG_EMPTY_FILE_TAG, 0);
            stock_exit(SHCMDL_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(hdr.len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, hdr.len));
        node = (shc_cmn_file_tag *)stock_malloc(sizeof(shc_cmn_file_tag));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        node->name = str;
        node->next = 0;
        node->tag = hdr.tag;
        node->len = hdr.len;
        if (*head != 0) {
            cur = *head;
            while (cur->next != 0) {
                cur = cur->next;
            }
            cur->next = node;
        } else {
            *head = node;
        }
    }
}

void SHC_CDECL read_cmn_inline_list(shc_cmn_inline **head, shc_file *fp)
{
    short count;
    shc_cmn_inline_record raw;
    shc_cmn_inline *node;
    // The original leaves prev unset until the first node. An initializer
    // makes VC4.1's function 248 bytes, not 250, and changes 213 of VC6's 234
    // bytes, so only the native build has one.
    shc_cmn_inline *prev SHCMDL_NATIVE_INIT(*head);
    int i;
    // VC6 builds R04 to R13's original only with the result in status.
    // Without it fp is in EBX, not ESI, and i in EDI, not EBX, and 15 of 234
    // bytes differ. VC4.1 builds this function either way, but declaring
    // status for it moves the registers of the readers below.
#if SHC_VC6
    int status;
#endif

    check_cmn_read_status(read_cmn_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
#if SHC_VC6
        status = read_cmn_bytes(fp, &raw, sizeof(raw));
        check_cmn_read_status(status);
#else
        check_cmn_read_status(read_cmn_bytes(fp, &raw, sizeof(raw)));
#endif
        node = (shc_cmn_inline *)stock_malloc(sizeof(shc_cmn_inline));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        node->next = 0;
        SHC_CMN_COPY_WORD((char *)&node->body_offset, raw.body_offset);
        node->automatic = raw.automatic;
        ((char *)&node->sym_id)[0] = raw.sym_id[0];
        ((char *)&node->sym_id)[1] = raw.sym_id[1];
        SHC_CMN_COPY_WORD((char *)&node->asm_size, raw.asm_size);
        if (*head != 0) {
            prev->next = node;
        } else {
            *head = node;
        }
        prev = node;
    }
}

void SHC_CDECL read_cmn_switch_list(shc_cmn_switch **head, shc_file *fp)
{
    short count;
    shc_cmn_switch_record raw;
    shc_cmn_switch *node;
    shc_cmn_switch *prev SHCMDL_NATIVE_INIT(*head);
    int i;
    // As in read_cmn_inline_list.
#if SHC_VC6
    int status;
#endif

    check_cmn_read_status(read_cmn_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
#if SHC_VC6
        status = read_cmn_bytes(fp, &raw, sizeof(raw));
        check_cmn_read_status(status);
#else
        check_cmn_read_status(read_cmn_bytes(fp, &raw, sizeof(raw)));
#endif
        node = (shc_cmn_switch *)stock_malloc(sizeof(shc_cmn_switch));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        node->next = 0;
        SHC_CMN_COPY_WORD((char *)&node->file_offset, raw.file_offset);
        SHC_CMN_COPY_WORD((char *)&node->switch_id, raw.switch_id);
        SHC_CMN_COPY_WORD((char *)&node->label_id, raw.label_id);
        if (*head != 0) {
            prev->next = node;
        } else {
            *head = node;
        }
        prev = node;
    }
}

void SHC_CDECL read_cmn_cpp_info(struct shc_cmn_cpp_info **out_cpp,
                                 shc_file *fp)
{
    short cpp_size;
    short str_count;
    struct shc_cmn_cpp_info *cpp;

    check_cmn_read_status(read_cmn_bytes(fp, &cpp_size, 2));
    if (cpp_size != 0) {
        // A smaller block would put the string pointers past the allocation.
        // The native build takes it as a failed read, as read_cmn_file takes
        // a short record.
#if !defined(_MSC_VER)
        if (cpp_size < (int)sizeof(struct shc_cmn_cpp_info)) {
            check_cmn_read_status(-1);
        }
#endif
        g_cpp_info_size = cpp_size;
        cpp = (struct shc_cmn_cpp_info *)stock_malloc(cpp_size);
        if (cpp == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCMDL_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, cpp, cpp_size));
        check_cmn_read_status(read_cmn_bytes(fp, &str_count, 2));
        read_cmn_string(&cpp->tkn_path, fp);
        read_cmn_string(&cpp->id_path, fp);
        read_cmn_string(&cpp->preprocessor_path, fp);
        read_cmn_string(&cpp->dtb_path, fp);
        read_cmn_string(&cpp->path_14, fp);
        *out_cpp = cpp;
    }
}

void SHC_CDECL read_cmn_trailing_file(shc_file *fp, short phase_mode)
{
    char ch;
    int status;

    status = read_cmn_bytes(fp, &ch, 1);
    if (status != 0 && phase_mode != SHC_CMN_CONTROL) {
        g_cmn_trailing_fp = open_temp_file();
        while (status != 0) {
            if (status == -1) {
                check_cmn_read_status(status);
            }
            check_cmn_read_status(write_cmn_bytes(g_cmn_trailing_fp, &ch, 1));
            status = read_cmn_bytes(fp, &ch, 1);
        }
    } else {
        g_cmn_trailing_fp = 0;
    }
}

shc_cmn_info *SHC_CDECL read_cmn_file(short phase_mode, const char *path)
{
    shc_file *fp;
    short info_size;
    int mode;

    fp = stock_fopen(path, g_mode_rb);
    if (fp == 0) {
        report_cmn_message(0, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCMDL_EXIT_FATAL);
    }
    check_cmn_read_status(read_cmn_bytes(fp, &info_size, 2));
#if !defined(_MSC_VER)
    // The last pointer the reader fills is list_bin_path, dwi_path in R31,
    // or temp_id from R32 on. A short record can overrun the allocation
    // in the original. The native build takes any record smaller than
    // shc_cmn_info as a failed read.
    if (info_size < (int)sizeof(shc_cmn_info)) {
        check_cmn_read_status(-1);
    }
#endif
    g_cmn_info_size = info_size;
    g_pending_cmn_info = (shc_cmn_info *)stock_malloc(info_size);
    if (g_pending_cmn_info == 0) {
        report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCMDL_EXIT_FATAL);
    }
    read_cmn_header(g_pending_cmn_info, fp);
    read_cmn_body(g_pending_cmn_info, fp);
#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5031
    // R26 and R28 read SHCPP_TMP, not SHC_TMP, for a C++ request. R10, and
    // R31 on, always read SHC_TMP.
    if (g_pending_cmn_info->cpp_info != 0) {
        select_compiler_env_names(1);
    } else {
        select_compiler_env_names(0);
    }
#endif
    // VC4.1 and VC6 sign-extend phase_mode once, into this int, for the call
    // and the store. Without it the function is 3 bytes longer in VC4.1's R10
    // to R03 and 1 byte longer in VC6's R04 to R13.
    mode = phase_mode;
    read_cmn_trailing_file(fp, (short)mode);
    if (stock_fclose(fp) == -1) {
        report_cmn_message(g_pending_cmn_info->src_file, 0,
                           SHC_MSG_CLOSE_FAILED, 0);
        stock_exit(SHCMDL_EXIT_FATAL);
    }
    // report_cmn_message records messages from here on.
    g_installed_cmn_info = g_pending_cmn_info;
    g_pending_cmn_info->phase_mode = mode;
    if (g_cmn_version_mismatch == 1) {
        report_cmn_message(g_pending_cmn_info->src_file, 0,
                           SHC_MSG_VERSION_MISMATCH, 0);
        stock_exit(SHCMDL_EXIT_FATAL);
    }
#if SHC_RELEASE >= 5026
    g_cmn_path = (char *)stock_malloc((int)strlen(path) + 1);
    strcpy(g_cmn_path, path);
#endif
    return g_pending_cmn_info;
}
