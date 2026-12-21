// Rebuild the pointers in the fixed part of a compilation request.
#include "shc_cmn_records.h"
#include "shcpep_io.h"
#include "shcpep_request.h"

#define READ_FIELD(fp, field)                                                  \
    check_request_read_result(read_file_bytes((fp), &(field), sizeof(field)))

void SHC_CDECL check_request_read_result(int status)
{
    if (status == 0 || status == -1) {
        report_message_by_code(0, 0, SHC_MSG_READ_FAILED, 0);
        stock_exit(SHCPEP_EXIT_FATAL);
    }
}

void SHC_CDECL read_request_fixed_part(shc_cmn_info *info, shc_file *fp)
{
    check_request_read_result(read_file_bytes(fp, info, g_cmn_struct_size));
}

void SHC_CDECL read_request_variable_part(shc_cmn_info *info, shc_file *fp)
{
    short count;
    int result;

    // In R01 and R03 VC4.1 keeps info in EDI. READ_FIELD here moves
    // it to ESI.
    result = read_file_bytes(fp, &count, sizeof(count));
    check_request_read_result(result);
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
    // Here cpp_info still has the writer's pointer value.
    if (info->cpp_info == 0 &&
        (strcmp(info->banner_title, g_shc_version_str) != 0 ||
         strcmp(info->banner_copyright, g_shc_copyright_str) != 0)) {
        g_cmn_version_mismatch = 1;
    } else {
        g_cmn_version_mismatch = 0;
    }
#endif
    if (count != SHC_CMN_STRING_COUNT) {
        report_message_by_code(info->src_file, 0, SHC_MSG_BAD_STRING_COUNT, 0);
        stock_exit(SHCPEP_EXIT_INTERNAL);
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
    read_request_string(&info->temp_id, fp);
#endif
    // From R31 on SHCPRM writes the block even for a C request.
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

void SHC_CDECL read_request_string(char **out_str, shc_file *fp)
{
    char *str;
    short len;

    READ_FIELD(fp, len);
    if (len != 0) {
        str = stock_malloc(len);
        if (str == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, str, len));
        *out_str = str;
    } else {
        *out_str = 0;
    }
}

void SHC_CDECL read_request_section_list(shc_cmn_section **head, shc_file *fp)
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
        section = stock_malloc(sizeof(*section));
        if (section == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
        }
        check_request_read_result(
            read_file_bytes(fp, section, SHC_CMN_SECTION_SIZE));
        if (section->name_len != 0) {
            len = (short)(section->name_len + 1);
            name = stock_malloc(len);
            if (name == 0) {
                report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
                stock_exit(SHCPEP_EXIT_FATAL);
            }
            check_request_read_result(read_file_bytes(fp, name, len));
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

void SHC_CDECL read_request_macro_list(shc_cmn_str_node **head, shc_file *fp)
{
    short count;
    short len;
    int i;
    char *text;
    shc_cmn_str_node *option;
    shc_cmn_str_node *tail;

    *head = 0;
    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
        READ_FIELD(fp, len);
        if (len == 0) {
            report_message_by_code(0, 0, SHC_MSG_EMPTY_DEFINE, 0);
            stock_exit(SHCPEP_EXIT_INTERNAL);
        }
        text = stock_malloc(len);
        if (text == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, text, len));
        option = stock_malloc(sizeof(*option));
        if (option == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
        }
        option->str = text;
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

void SHC_CDECL read_request_include_list(shc_cmn_sized_str **head, shc_file *fp)
{
    short count;
    short len;
    int i;
    char *path;
    shc_cmn_sized_str *dir;
    shc_cmn_sized_str *tail;

    *head = 0;
    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
        READ_FIELD(fp, len);
        if (len == 0) {
            report_message_by_code(0, 0, SHC_MSG_EMPTY_PATH, 0);
            stock_exit(SHCPEP_EXIT_INTERNAL);
        }
        path = stock_malloc(len);
        if (path == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, path, len));
        dir = stock_malloc(sizeof(*dir));
        if (dir == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
        }
        dir->str = path;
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

void SHC_CDECL read_request_preinclude_list(shc_cmn_sized_str **head,
                                            shc_file *fp)
{
    short count;
    short len;
    int i;
    char *path;
    shc_cmn_sized_str *preinclude;
    shc_cmn_sized_str *tail;

    *head = 0;
    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
        READ_FIELD(fp, len);
        if (len == 0) {
            report_message_by_code(0, 0, SHC_MSG_EMPTY_PATH, 0);
            stock_exit(SHCPEP_EXIT_INTERNAL);
        }
        path = stock_malloc(len);
        if (path == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, path, len));
        preinclude = stock_malloc(sizeof(*preinclude));
        if (preinclude == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
        }
        preinclude->str = path;
        preinclude->len = (short)(len - 1);
        preinclude->next = 0;
        if (*head != 0) {
            tail = *head;
            while (tail->next != 0) {
                tail = tail->next;
            }
            tail->next = preinclude;
        } else {
            *head = preinclude;
        }
    }
}

void SHC_CDECL read_request_source_file_list(shc_cmn_file_tag **head,
                                             shc_file *fp)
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
            report_message_by_code(0, 0, SHC_MSG_EMPTY_FILE_TAG, 0);
            stock_exit(SHCPEP_EXIT_INTERNAL);
        }
        name = stock_malloc(header.len);
        if (name == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, name, header.len));
        file = stock_malloc(sizeof(*file));
        if (file == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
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

void SHC_CDECL read_request_inline_list(shc_cmn_inline **head, shc_file *fp)
{
    short count;
    shc_cmn_inline_record record;
    shc_cmn_inline *entry;
    shc_cmn_inline *tail;
    int i;
    int result;

    // The caller clears *head. The first iteration sets tail before
    // the second can follow it. VC4.1 and VC6 would otherwise clear a
    // register before reading the count.
#if !defined(_MSC_VER)
    tail = 0;
#endif
    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
        // Here and in the switch reader, VC6 in R04 to R13 keeps fp in ESI.
        // READ_FIELD for the record moves it to EBX.
        result = read_file_bytes(fp, &record, sizeof(record));
        check_request_read_result(result);
        entry = stock_malloc(sizeof(*entry));
        if (entry == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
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

void SHC_CDECL read_request_switch_list(shc_cmn_switch **head, shc_file *fp)
{
    short count;
    shc_cmn_switch_record record;
    shc_cmn_switch *entry;
    shc_cmn_switch *tail;
    int i;
    int result;

#if !defined(_MSC_VER)
    tail = 0;
#endif
    READ_FIELD(fp, count);
    for (i = 0; i < count; i++) {
        result = read_file_bytes(fp, &record, sizeof(record));
        check_request_read_result(result);
        entry = stock_malloc(sizeof(*entry));
        if (entry == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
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

void SHC_CDECL read_request_cpp_block(struct shc_cmn_cpp_info **out_cpp,
                                      shc_file *fp)
{
    short size;
    short count;
    struct shc_cmn_cpp_info *cpp;

    READ_FIELD(fp, size);
    if (size != 0) {
#if !defined(_MSC_VER)
        // The strings below would run past the end of a shorter block.
        // The native build refuses one, and the originals trust the size.
        if (size < (int)sizeof(*cpp)) {
            check_request_read_result(-1);
        }
#endif
        g_cmn_cpp_ext_size = size;
        cpp = stock_malloc(size);
        if (cpp == 0) {
            report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(SHCPEP_EXIT_FATAL);
        }
        check_request_read_result(read_file_bytes(fp, cpp, size));
        READ_FIELD(fp, count);
        read_request_string(&cpp->tkn_path, fp);
        read_request_string(&cpp->id_path, fp);
        read_request_string(&cpp->preprocessor_path, fp);
        read_request_string(&cpp->dtb_path, fp);
        read_request_string(&cpp->path_14, fp);
        *out_cpp = cpp;
    }
}

void SHC_CDECL save_request_trailer_to_temp(shc_file *fp, short phase_mode)
{
    char byte;
    int status;

    status = read_file_bytes(fp, &byte, sizeof(byte));
    if (status != 0 && phase_mode != SHC_CMN_CONTROL) {
        g_cmn_extra_fp = open_temp_file();
        while (status != 0) {
            if (status == -1) {
                check_request_read_result(status);
            }
            check_request_read_result(
                write_file_bytes(g_cmn_extra_fp, &byte, sizeof(byte)));
            status = read_file_bytes(fp, &byte, sizeof(byte));
        }
    } else {
        g_cmn_extra_fp = 0;
    }
}

shc_cmn_info *SHC_CDECL load_request_record_file(short phase_mode,
                                                 const char *path)
{
    shc_file *fp;
    short size;
    int phase;

    fp = stock_fopen(path, g_mode_rb);
    if (fp == 0) {
        report_message_by_code(0, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(SHCPEP_EXIT_FATAL);
    }
    READ_FIELD(fp, size);
#if !defined(_MSC_VER)
    // The strings and lists below would run past the end of a shorter record.
    // The native build refuses one, and the originals trust the size.
    if (size < (int)sizeof(*g_common_info_loaded)) {
        check_request_read_result(-1);
    }
#endif
    g_cmn_struct_size = size;
    g_common_info_loaded = stock_malloc(size);
    if (g_common_info_loaded == 0) {
        report_message_by_code(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(SHCPEP_EXIT_FATAL);
    }
    read_request_fixed_part(g_common_info_loaded, fp);
    read_request_variable_part(g_common_info_loaded, fp);
#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
    // VC4.1 in R26 and R28 pushes a constant on each path. Passing
    // the test as an argument gives SBB and INC.
    if (SHC_CMN_IS_CPP(g_common_info_loaded)) {
        select_env_variable_names(1);
    } else {
        select_env_variable_names(0);
    }
#endif
    // In every release the compiler sign-extends the phase before
    // the call. Passing phase_mode directly delays the extension
    // until the store.
    phase = phase_mode;
    save_request_trailer_to_temp(fp, (short)phase);
    if (stock_fclose(fp) == -1) {
        report_message_by_code(g_common_info_loaded->src_file, 0,
                               SHC_MSG_CLOSE_FAILED, 0);
        stock_exit(SHCPEP_EXIT_FATAL);
    }

    g_common_info = g_common_info_loaded;
    g_common_info_loaded->phase_mode = phase;
    if (g_cmn_version_mismatch == 1) {
        report_message_by_code(g_common_info_loaded->src_file, 0,
                               SHC_MSG_VERSION_MISMATCH, 0);
        stock_exit(SHCPEP_EXIT_FATAL);
    }
#if SHC_RELEASE >= 5026
    g_cmn_file_path = stock_malloc(strlen(path) + 1);
    strcpy(g_cmn_file_path, path);
#endif
    return g_common_info_loaded;
}
