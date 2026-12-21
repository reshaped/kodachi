// load_request_record_file and the readers it calls. The counted strings and
// lists after the request's fixed record take the place of its pointers.
#include "shcgen_crt.h"
#include "shcgen_request.h"

#include "shc_cmn_records.h"
#include "shc_cmn_wire.h"

// shcgen_cmn_info and its nodes are laid out as shc_cmn_info and its nodes.
SHC_STATIC_ASSERT(sizeof(shcgen_cmn_section) == sizeof(shc_cmn_section) &&
                      SHC_OFFSETOF(shcgen_cmn_section, next) ==
                          SHC_OFFSETOF(shc_cmn_section, next) &&
                      sizeof(shcgen_cmn_str_node) == sizeof(shc_cmn_str_node) &&
                      sizeof(shcgen_cmn_sized_str) ==
                          sizeof(shc_cmn_sized_str) &&
                      sizeof(shcgen_cmn_file_tag) == sizeof(shc_cmn_file_tag) &&
                      sizeof(shcgen_cmn_info) == sizeof(shc_cmn_info) &&
                      SHC_OFFSETOF(shcgen_cmn_info, fpu_flags) ==
                          SHC_OFFSETOF(shc_cmn_info, fpu_flags) &&
                      SHC_OFFSETOF(shcgen_cmn_info, sec_program) ==
                          SHC_OFFSETOF(shc_cmn_info, sec_program) &&
                      SHC_OFFSETOF(shcgen_cmn_info, label_count) ==
                          SHC_OFFSETOF(shc_cmn_info, label_count) &&
                      SHC_OFFSETOF(shcgen_cmn_info, file_tags) ==
                          SHC_OFFSETOF(shc_cmn_info, file_tags) &&
                      SHC_OFFSETOF(shcgen_cmn_info, extra_assembler) ==
                          SHC_OFFSETOF(shc_cmn_info, extra_assembler) &&
                      SHC_OFFSETOF(shcgen_cmn_info, cpp_info) ==
                          SHC_OFFSETOF(shc_cmn_info, cpp_info) &&
                      SHC_OFFSETOF(shcgen_cmn_info, rtnext) ==
                          SHC_OFFSETOF(shc_cmn_info, rtnext) &&
                      SHC_OFFSETOF(shcgen_cmn_info, list_bin_path) ==
                          SHC_OFFSETOF(shc_cmn_info, list_bin_path) &&
                      SHC_OFFSETOF(shcgen_cmn_info, errorpath) ==
                          SHC_OFFSETOF(shc_cmn_info, errorpath),
                  request_is_shc_cmn_info);

void SHC_CDECL check_request_read_result(int status)
{
    if (status == 0 || status == -1) {
        report_message_by_code(0, 0, SHCGEN_MSG_READ_FAILED, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
}

void SHC_CDECL read_request_fixed_part(shcgen_cmn_info *info, shcgen_file *fp)
{
    check_request_read_result(read_file_bytes(fp, info, g_cmn_info_size));
}

void SHC_CDECL read_request_variable_part(shcgen_cmn_info *info,
                                          shcgen_file *fp)
{
#if SHC_RELEASE >= 5101
    char **temp_id;
#endif
    short str_count;

    check_request_read_result(read_file_bytes(fp, &str_count, 2));
    read_request_string(&info->src_file, fp);
    read_request_string(&info->list_path, fp);
    read_request_string(&info->output_path, fp);
    read_request_string(&info->sec_program, fp);
    read_request_string(&info->sec_const, fp);
    read_request_string(&info->sec_data, fp);
    read_request_string(&info->sec_bss, fp);
    read_request_string(&info->msg_path, fp);
    read_request_string(&info->ila_path, fp);
    read_request_string(&info->ilb_path, fp);
    read_request_string(&info->sym_path, fp);
    read_request_string(&info->swi_path, fp);
    read_request_string(&info->int_path, fp);
    read_request_string(&info->db1_path, fp);
    read_request_string(&info->db2_path, fp);
    read_request_string(&info->reg_path, fp);
    read_request_string(&info->sua_path, fp);
    read_request_string(&info->sub_path, fp);
    read_request_string(&info->sud_path, fp);
    read_request_string(&info->ofa_path, fp);
    read_request_string(&info->ofb_path, fp);
    read_request_string(&info->asa_path, fp);
    read_request_string(&info->asb_path, fp);
    read_request_string(&info->asl_path, fp);
    read_request_string(&info->lit_path, fp);
    read_request_string(&info->log_path, fp);
    read_request_string(&info->list_output_path, fp);
    read_request_string(&info->err_file, fp);
    read_request_string(&info->banner_title, fp);
    read_request_string(&info->banner_copyright, fp);
#if SHC_RELEASE < 5031
    // Before R31 a request is C++ when the fixed record's cpp_info is nonzero.
    // That is the writing stage's pointer to its C++ block.
    if (info->cpp_info == 0 &&
        (strcmp(info->banner_title, g_shc_version_str) != 0 ||
         strcmp(info->banner_copyright, g_shc_copyright_str) != 0)) {
        g_cmn_version_mismatch = 1;
    } else {
        g_cmn_version_mismatch = 0;
    }
#endif
    if (str_count != SHC_CMN_STRING_COUNT) {
        report_message_by_code(info->src_file, 0, SHCGEN_MSG_BAD_STRING_COUNT,
                               0);
        stock_exit(SHCGEN_EXIT_INTERNAL);
    }
    info->section_list = 0;
    read_request_section_list(&info->section_list, fp);
    info->macro_options = 0;
    read_request_macro_list(&info->macro_options, fp);
    info->include_dirs = 0;
    read_request_include_list(&info->include_dirs, fp);
    info->preincludes = 0;
    read_request_preinclude_list(&info->preincludes, fp);
    info->file_tags = 0;
    read_request_source_file_list(&info->file_tags, fp);
    info->inline_list = 0;
    read_request_inline_list(&info->inline_list, fp);
    info->inlasm_list = 0;
    read_request_inline_list(&info->inlasm_list, fp);
    info->switch_positions = 0;
    read_request_switch_list(&info->switch_positions, fp);
    info->cpp_info = 0;
    read_request_cpp_block(&info->cpp_info, fp);
    read_request_string(&info->list_bin_path, fp);
#if SHC_RELEASE >= 5031
    read_request_string(&info->iop_path, fp);
    read_request_string(&info->dwi_path, fp);
#if SHC_RELEASE >= 5101
    // From R01 on temp_id is read before the banner check, which doesn't read
    // it. VC4.1 builds R01's and R03's original only with its address in this
    // local: 57 of 902 bytes differ otherwise.
    temp_id = &info->temp_id;
    read_request_string(temp_id, fp);
#endif
    // A preprocess-only request skips the banner check. A request without a C++
    // block has a null cpp_info, and when its banner differs the originals read
    // the preprocessor byte through it. The native build takes that request as
    // a mismatch. VC6 builds R04 to R13's original only with the match tested
    // first: 34 of 794 bytes differ with the mismatch first. VC4.1 builds R32
    // to R03's either way.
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
    read_request_string(&info->temp_id, fp);
#endif
#endif
}

void SHC_CDECL read_request_string(char **out_str, shcgen_file *fp)
{
    char *buf;
    short len;

    check_request_read_result(read_file_bytes(fp, &len, 2));
    if (len != 0) {
        buf = (char *)stock_malloc(len);
        if (buf == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, buf, len));
        *out_str = buf;
    } else {
        *out_str = 0;
    }
}

void SHC_CDECL read_request_section_list(shcgen_cmn_section **head,
                                         shcgen_file *fp)
{
    short count;
    int i;
    shcgen_cmn_section *node;
    shcgen_cmn_section *cur;
    char *name;
    short alloc_len;

    *head = 0;
    check_request_read_result(read_file_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        node = (shcgen_cmn_section *)stock_malloc(sizeof(shcgen_cmn_section));
        if (node == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
        }
        check_request_read_result(
            read_file_bytes(fp, node, SHC_CMN_SECTION_SIZE));
        if (node->name_len != 0) {
            alloc_len = (short)(node->name_len + 1);
            name = (char *)stock_malloc(alloc_len);
            if (name == 0) {
                report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
                stock_exit(SHCGEN_EXIT_FATAL);
            }
            check_request_read_result(read_file_bytes(fp, name, alloc_len));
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

void SHC_CDECL read_request_macro_list(shcgen_cmn_str_node **head,
                                       shcgen_file *fp)
{
    short count;
    short len;
    int i;
    char *str;
    shcgen_cmn_str_node *node;
    shcgen_cmn_str_node *cur;

    *head = 0;
    check_request_read_result(read_file_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        check_request_read_result(read_file_bytes(fp, &len, 2));
        if (len == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_MISSING_MACRO_OPTION, 0);
            stock_exit(SHCGEN_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, str, len));
        node = (shcgen_cmn_str_node *)stock_malloc(sizeof(shcgen_cmn_str_node));
        if (node == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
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

void SHC_CDECL read_request_include_list(shcgen_cmn_sized_str **head,
                                         shcgen_file *fp)
{
    short count;
    short len;
    int i;
    char *str;
    shcgen_cmn_sized_str *node;
    shcgen_cmn_sized_str *cur;

    *head = 0;
    check_request_read_result(read_file_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        check_request_read_result(read_file_bytes(fp, &len, 2));
        if (len == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_MISSING_INCLUDE_PATH, 0);
            stock_exit(SHCGEN_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, str, len));
        node =
            (shcgen_cmn_sized_str *)stock_malloc(sizeof(shcgen_cmn_sized_str));
        if (node == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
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

void SHC_CDECL read_request_preinclude_list(shcgen_cmn_sized_str **head,
                                            shcgen_file *fp)
{
    short count;
    short len;
    int i;
    char *str;
    shcgen_cmn_sized_str *node;
    shcgen_cmn_sized_str *cur;

    *head = 0;
    check_request_read_result(read_file_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        check_request_read_result(read_file_bytes(fp, &len, 2));
        if (len == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_MISSING_INCLUDE_PATH, 0);
            stock_exit(SHCGEN_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, str, len));
        node =
            (shcgen_cmn_sized_str *)stock_malloc(sizeof(shcgen_cmn_sized_str));
        if (node == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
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

void SHC_CDECL read_request_source_file_list(shcgen_cmn_file_tag **head,
                                             shcgen_file *fp)
{
    short count;
    struct {
        short tag;
        short len;
    } hdr;
    int i;
    char *str;
    shcgen_cmn_file_tag *node;
    shcgen_cmn_file_tag *cur;

    *head = 0;
    check_request_read_result(read_file_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        check_request_read_result(read_file_bytes(fp, &hdr, 4));
        if (hdr.len == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_MISSING_SOURCE_FILE, 0);
            stock_exit(SHCGEN_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(hdr.len);
        if (str == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, str, hdr.len));
        node = (shcgen_cmn_file_tag *)stock_malloc(sizeof(shcgen_cmn_file_tag));
        if (node == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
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

void SHC_CDECL read_request_inline_list(shc_cmn_inline **head, shcgen_file *fp)
{
    short count;
    shc_cmn_inline_record raw;
    shc_cmn_inline *node;
    shc_cmn_inline *prev;
    int i;
    int status;

    // The original leaves prev unset until the first node. VC6 builds R04 and
    // later only with the read's status in a local. With the status passed
    // straight to the check, 15 of the function's 234 bytes differ. The next
    // function keeps its status in a local too.
    SHCGEN_HOST_INIT(prev, *head);
    check_request_read_result(read_file_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        status = read_file_bytes(fp, &raw, sizeof(raw));
        check_request_read_result(status);
        node = (shc_cmn_inline *)stock_malloc(sizeof(shc_cmn_inline));
        if (node == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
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

void SHC_CDECL read_request_switch_list(shc_cmn_switch **head, shcgen_file *fp)
{
    short count;
    shc_cmn_switch_record raw;
    shc_cmn_switch *node;
    shc_cmn_switch *prev;
    int i;
    int status;

    SHCGEN_HOST_INIT(prev, *head);
    check_request_read_result(read_file_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        status = read_file_bytes(fp, &raw, sizeof(raw));
        check_request_read_result(status);
        node = (shc_cmn_switch *)stock_malloc(sizeof(shc_cmn_switch));
        if (node == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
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

void SHC_CDECL read_request_cpp_block(struct shc_cmn_cpp_info **out_cpp,
                                      shcgen_file *fp)
{
    short cpp_size;
    short str_count;
    struct shc_cmn_cpp_info *cpp;

    check_request_read_result(read_file_bytes(fp, &cpp_size, 2));
    if (cpp_size != 0) {
        // A smaller block would put the string pointers past the allocation.
        // The native build takes it as a failed read, as
        // load_request_record_file takes a short record.
#if !defined(_MSC_VER)
        if (cpp_size < (int)sizeof(struct shc_cmn_cpp_info)) {
            check_request_read_result(-1);
        }
#endif
        g_cpp_info_size = cpp_size;
        cpp = (struct shc_cmn_cpp_info *)stock_malloc(cpp_size);
        if (cpp == 0) {
            report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
            stock_exit(SHCGEN_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, cpp, cpp_size));
        check_request_read_result(read_file_bytes(fp, &str_count, 2));
        read_request_string(&cpp->tkn_path, fp);
        read_request_string(&cpp->id_path, fp);
        read_request_string(&cpp->preprocessor_path, fp);
        read_request_string(&cpp->dtb_path, fp);
        read_request_string(&cpp->path_14, fp);
        *out_cpp = cpp;
    }
}

void SHC_CDECL save_request_trailer_to_temp(shcgen_file *fp, short phase_mode)
{
    char ch;
    int status;

    status = read_file_bytes(fp, &ch, 1);
    if (status != 0 && phase_mode != SHC_CMN_CONTROL) {
        g_cmn_trailing_fp = open_temp_file();
        while (status != 0) {
            if (status == -1) {
                check_request_read_result(status);
            }
            check_request_read_result(
                write_file_bytes(g_cmn_trailing_fp, &ch, 1));
            status = read_file_bytes(fp, &ch, 1);
        }
    } else {
        g_cmn_trailing_fp = 0;
    }
}

shcgen_cmn_info *SHC_CDECL load_request_record_file(short phase_mode,
                                                    const char *path)
{
    shcgen_file *fp;
    short info_size;
    int mode;

    fp = stock_fopen(path, g_mode_rb);
    if (fp == 0) {
        report_message_by_code(0, 0, SHCGEN_MSG_OPEN_FAILED, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
    check_request_read_result(read_file_bytes(fp, &info_size, 2));
#if !defined(_MSC_VER)
    // The readers write through list_bin_path, dwi_path in R31 and temp_id
    // from R32 on. A short record takes their writes past the allocation in
    // the original. The native build rejects any record smaller than
    // shcgen_cmn_info.
    if (info_size < (int)sizeof(shcgen_cmn_info)) {
        check_request_read_result(-1);
    }
#endif
    g_cmn_info_size = info_size;
    g_pending_cmn_info = (shcgen_cmn_info *)stock_malloc(info_size);
    if (g_pending_cmn_info == 0) {
        report_message_by_code(0, 0, SHCGEN_MSG_NO_MEMORY, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
    read_request_fixed_part(g_pending_cmn_info, fp);
    read_request_variable_part(g_pending_cmn_info, fp);
#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5031
    // R26 and R28 read SHCPP_TMP, not SHC_TMP, for a C++ request. R10, and
    // R31 on, always read SHC_TMP.
    if (g_pending_cmn_info->cpp_info != 0) {
        select_env_variable_names(1);
    } else {
        select_env_variable_names(0);
    }
#endif
    // VC4.1 and VC6 sign-extend phase_mode once, into this int, for the call
    // and the store. Without it the function is 3 bytes longer in VC4.1's R10
    // to R03 and 1 byte longer in VC6's R04 to R13.
    mode = phase_mode;
    save_request_trailer_to_temp(fp, (short)mode);
    if (stock_fclose(fp) == -1) {
        report_message_by_code(g_pending_cmn_info->src_file, 0,
                               SHCGEN_MSG_CLOSE_FAILED, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
    // report_message_by_code records messages from here on.
    g_installed_cmn_info = g_pending_cmn_info;
    g_pending_cmn_info->phase_mode = mode;
    if (g_cmn_version_mismatch == 1) {
        report_message_by_code(g_pending_cmn_info->src_file, 0,
                               SHCGEN_MSG_VERSION_MISMATCH, 0);
        stock_exit(SHCGEN_EXIT_FATAL);
    }
#if SHC_RELEASE != 5010
    g_cmn_path = (char *)stock_malloc((int)strlen(path) + 1);
    strcpy(g_cmn_path, path);
#endif
    return g_pending_cmn_info;
}
