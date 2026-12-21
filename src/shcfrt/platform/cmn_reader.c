// Read a .cmn compilation request from disk and rebuild its strings, linked
// lists, optional C++ block, and trailing byte stream.
#include "shc_cmn_records.h"
#include "shcfrt_io.h"
#include "shcfrt_request.h"

// Any positive byte count passes check_cmn_read_status,
// even on a short read.
#define READ_FIELD(fp, field)                                                  \
    check_cmn_read_status(read_cmn_bytes((fp), &(field), sizeof(field)))

void SHC_CDECL check_cmn_read_status(int status)
{
    if (status == 0 || status == -1) {
        report_cmn_message(0, 0, SHC_MSG_READ_FAILED, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
}

void SHC_CDECL read_cmn_header(shc_cmn_info *info, shc_file *fp)
{
    check_cmn_read_status(read_cmn_bytes(fp, info, g_cmn_info_size));
}

void SHC_CDECL read_cmn_body(shc_cmn_info *info, shc_file *fp)
{
    short count;
#if SHC_RELEASE >= 5101
    int result;

    result = read_cmn_bytes(fp, &count, sizeof(count));
    check_cmn_read_status(result);
#else
    READ_FIELD(fp, count);
#endif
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
    // Before R31, the writer's raw cpp_info pointer
    // distinguishes C from C++.
    if (info->cpp_info == 0 &&
        (strcmp(info->banner_title, g_shc_version_str) != 0 ||
         strcmp(info->banner_copyright, g_shc_copyright_str) != 0)) {
        g_cmn_version_mismatch = 1;
    } else {
        g_cmn_version_mismatch = 0;
    }
#endif
    if (count != SHC_CMN_STRING_COUNT) {
        report_cmn_message(info->src_file, 0, SHC_MSG_BAD_STRING_COUNT, 0);
        stock_exit(SHCFRT_EXIT_INTERNAL);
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
    read_cmn_string(&info->temp_id, fp);
#endif
    // From R31 on, C requests created by SHCPRM also carry a C++ block holding
    // the preprocess-only flag; native builds guard a missing block.
    //
    // VC6 builds the originals of R04 and later only with the match tested
    // first: from the mismatch, as before R31, 34 of 794 bytes differ.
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

void SHC_CDECL read_cmn_string(char **out_str, shc_file *fp)
{
    char *str;
    short len;

    READ_FIELD(fp, len);
    if (len != 0) {
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, len));
        *out_str = str;
    } else {
        *out_str = 0;
    }
}

void SHC_CDECL read_cmn_section_list(shc_cmn_section **head, shc_file *fp)
{
    short count;
    int i;
    shc_cmn_section *section;
    shc_cmn_section *tail;
    char *name;
    short len;

    *head = 0;
    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
        section = (shc_cmn_section *)stock_malloc(sizeof(*section));
        if (section == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        check_cmn_read_status(
            read_cmn_bytes(fp, section, SHC_CMN_SECTION_SIZE));
        if (section->name_len != 0) {
            len = (short)(section->name_len + 1);
            name = (char *)stock_malloc(len);
            if (name == 0) {
                report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
                stock_exit(SHCFRT_EXIT_FATAL);
            }
            check_cmn_read_status(read_cmn_bytes(fp, name, len));
        } else {
            name = 0;
        }
        section->name = name;
        section->next = 0;
        section->aux = 0;
        if (*head != 0) {
            tail = *head;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = section;
        } else {
            *head = section;
        }
    }
}

void SHC_CDECL read_cmn_str_list(shc_cmn_str_node **head, shc_file *fp)
{
    short count;
    short len;
    int i;
    char *str;
    shc_cmn_str_node *option;
    shc_cmn_str_node *tail;

    *head = 0;
    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
        READ_FIELD(fp, len);
        if (len == 0) {
            report_cmn_message(0, 0, SHC_MSG_EMPTY_DEFINE, 0);
            stock_exit(SHCFRT_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, len));
        option = (shc_cmn_str_node *)stock_malloc(sizeof(*option));
        if (option == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        option->str = str;
        option->next = 0;
        if (*head != 0) {
            tail = *head;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = option;
        } else {
            *head = option;
        }
    }
}

void SHC_CDECL read_cmn_include_list(shc_cmn_sized_str **head, shc_file *fp)
{
    short count;
    short len;
    int i;
    char *str;
    shc_cmn_sized_str *dir;
    shc_cmn_sized_str *tail;

    *head = 0;
    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
        READ_FIELD(fp, len);
        if (len == 0) {
            report_cmn_message(0, 0, SHC_MSG_EMPTY_PATH, 0);
            stock_exit(SHCFRT_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, len));
        dir = (shc_cmn_sized_str *)stock_malloc(sizeof(*dir));
        if (dir == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        dir->str = str;
        dir->next = 0;
        if (*head != 0) {
            tail = *head;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = dir;
        } else {
            *head = dir;
        }
    }
}

void SHC_CDECL read_cmn_preinclude_list(shc_cmn_sized_str **head, shc_file *fp)
{
    short count;
    short len;
    int i;
    char *name;
    shc_cmn_sized_str *file;
    shc_cmn_sized_str *tail;

    *head = 0;
    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
        READ_FIELD(fp, len);
        if (len == 0) {
            report_cmn_message(0, 0, SHC_MSG_EMPTY_PATH, 0);
            stock_exit(SHCFRT_EXIT_INTERNAL);
        }
        name = (char *)stock_malloc(len);
        if (name == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, name, len));
        file = (shc_cmn_sized_str *)stock_malloc(sizeof(*file));
        if (file == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        file->str = name;
        file->len = (short)(len - 1);
        file->next = 0;
        if (*head != 0) {
            tail = *head;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = file;
        } else {
            *head = file;
        }
    }
}

void SHC_CDECL read_cmn_tagged_str_list(shc_cmn_file_tag **head, shc_file *fp)
{
    short count;
    struct {
        short tag;
        short len;
    } header;
    int i;
    char *name;
    shc_cmn_file_tag *file;
    shc_cmn_file_tag *tail;

    *head = 0;
    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
        READ_FIELD(fp, header);
        if (header.len == 0) {
            report_cmn_message(0, 0, SHC_MSG_EMPTY_FILE_TAG, 0);
            stock_exit(SHCFRT_EXIT_INTERNAL);
        }
        name = (char *)stock_malloc(header.len);
        if (name == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, name, header.len));
        file = (shc_cmn_file_tag *)stock_malloc(sizeof(*file));
        if (file == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        file->name = name;
        file->next = 0;
        file->tag = header.tag;
        file->len = header.len;
        if (*head != 0) {
            tail = *head;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = file;
        } else {
            *head = file;
        }
    }
}

void SHC_CDECL read_cmn_inline_list(shc_cmn_inline **head, shc_file *fp)
{
    short count;
    shc_cmn_inline_record record;
    shc_cmn_inline *entry;
    // Without SHCFRT_NATIVE_INIT, VC4 and VC6 load *head before reading the
    // list count.
    shc_cmn_inline *tail SHCFRT_NATIVE_INIT(*head);
    int i;
    // VC6 builds the originals of R04 and later only with the status held in
    // result. Passed straight to check_cmn_read_status, fp is in EBX, i in
    // EDI and tail in ESI, where the original has ESI, EBX and EDI.
#if SHC_VC6
    int result;
#endif

    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
#if SHC_VC6
        result = read_cmn_bytes(fp, &record, sizeof(record));
        check_cmn_read_status(result);
#else
        READ_FIELD(fp, record);
#endif
        entry = (shc_cmn_inline *)stock_malloc(sizeof(*entry));
        if (entry == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        entry->next = 0;
        SHC_CMN_COPY_WORD((char *)&entry->body_offset, record.body_offset);
        entry->automatic = record.automatic;
        ((char *)&entry->sym_id)[0] = record.sym_id[0];
        ((char *)&entry->sym_id)[1] = record.sym_id[1];
        SHC_CMN_COPY_WORD((char *)&entry->asm_size, record.asm_size);
        if (*head != 0) {
            tail->next = entry;
        } else {
            *head = entry;
        }
        tail = entry;
    }
}

void SHC_CDECL read_cmn_switch_list(shc_cmn_switch **head, shc_file *fp)
{
    short count;
    shc_cmn_switch_record record;
    shc_cmn_switch *entry;
    shc_cmn_switch *tail SHCFRT_NATIVE_INIT(*head);
    int i;
    // VC6 needs the status held in result here too: passed straight, 15 of
    // 245 bytes differ.
#if SHC_VC6
    int result;
#endif

    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
#if SHC_VC6
        result = read_cmn_bytes(fp, &record, sizeof(record));
        check_cmn_read_status(result);
#else
        READ_FIELD(fp, record);
#endif
        entry = (shc_cmn_switch *)stock_malloc(sizeof(*entry));
        if (entry == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        entry->next = 0;
        SHC_CMN_COPY_WORD((char *)&entry->file_offset, record.file_offset);
        SHC_CMN_COPY_WORD((char *)&entry->switch_id, record.switch_id);
        SHC_CMN_COPY_WORD((char *)&entry->label_id, record.label_id);
        if (*head != 0) {
            tail->next = entry;
        } else {
            *head = entry;
        }
        tail = entry;
    }
}

void SHC_CDECL read_cmn_cpp_info(struct shc_cmn_cpp_info **out_cpp,
                                 shc_file *fp)
{
    short size;
    short paths;
    struct shc_cmn_cpp_info *cpp;

    READ_FIELD(fp, size);
    if (size != 0) {
#if !defined(_MSC_VER)
        if (size < (int)sizeof(*cpp)) {
            check_cmn_read_status(-1);
        }
#endif
        g_cpp_info_size = size;
        cpp = (struct shc_cmn_cpp_info *)stock_malloc(size);
        if (cpp == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCFRT_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, cpp, size));
        READ_FIELD(fp, paths);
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
    char byte;
    int result;

    result = read_cmn_bytes(fp, &byte, 1);
    if (result != 0 && phase_mode != SHC_CMN_CONTROL) {
        g_cmn_trailing_fp = open_temp_file();
        while (result != 0) {
            if (result == -1) {
                check_cmn_read_status(result);
            }
            check_cmn_read_status(write_cmn_bytes(g_cmn_trailing_fp, &byte, 1));
            result = read_cmn_bytes(fp, &byte, 1);
        }
    } else {
        g_cmn_trailing_fp = 0;
    }
}

shc_cmn_info *SHC_CDECL read_cmn_file(short phase_mode, const char *path)
{
    shc_file *fp;
    short size;
    int phase;

    fp = stock_fopen(path, g_mode_rb);
    if (fp == 0) {
        report_cmn_message(0, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
    READ_FIELD(fp, size);
#if !defined(_MSC_VER)
    // The native record must hold enough bytes for host-width pointers.
    if (size < (int)sizeof(shc_cmn_info)) {
        check_cmn_read_status(-1);
    }
#endif
    g_cmn_info_size = size;
    g_pending_cmn_info = (shc_cmn_info *)stock_malloc(size);
    if (g_pending_cmn_info == 0) {
        report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
    read_cmn_header(g_pending_cmn_info, fp);
    read_cmn_body(g_pending_cmn_info, fp);
#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5031
    if (SHC_CMN_IS_CPP(g_pending_cmn_info)) {
        select_compiler_env_names(1);
    } else {
        select_compiler_env_names(0);
    }
#endif
    // Every VC4 and VC6 release sign-extends phase_mode before calling
    // read_cmn_trailing_file rather than deferring the extension to the
    // phase_mode store.
    phase = phase_mode;
    read_cmn_trailing_file(fp, (short)phase);
    if (stock_fclose(fp) == -1) {
        report_cmn_message(g_pending_cmn_info->src_file, 0,
                           SHC_MSG_CLOSE_FAILED, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
    g_installed_cmn_info = g_pending_cmn_info;
    g_pending_cmn_info->phase_mode = phase;
    if (g_cmn_version_mismatch == 1) {
        report_cmn_message(g_pending_cmn_info->src_file, 0,
                           SHC_MSG_VERSION_MISMATCH, 0);
        stock_exit(SHCFRT_EXIT_FATAL);
    }
#if SHC_RELEASE >= 5026
    g_cmn_path = (char *)stock_malloc(strlen(path) + 1);
    strcpy(g_cmn_path, path);
#endif
    return g_pending_cmn_info;
}
