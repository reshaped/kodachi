// Read a .cmn request, the binary record SHCPRM writes for one source file,
// back into a shc_cmn_info.
#include "shc_cmn_phase.h"
#include "shc_cmn_records.h"
#include "shc_io.h"
#include "shc_request.h"

void SHC_CDECL check_cmn_read_status(int status)
{
    if (status == 0 || status == -1) {
        report_cmn_message(0, 0, SHC_MSG_READ_FAILED, 0);
        stock_exit(STAGE_EXIT_FATAL);
    }
}

#if !defined(_MSC_VER)
// End the run over a malformed request, as a failed read does.
static void reject_request(void)
{
    check_cmn_read_status(-1);
}
#endif

void SHC_CDECL read_cmn_header(shc_cmn_info *info, shc_file *fp)
{
#if SHC_RELEASE >= 5031 && !defined(_MSC_VER)
    // The Windows record interleaves runs of scalars with 32-bit
    // pointers. Each copy starts at a named host field and stops before
    // the next pointer. read_cmn_body rebuilds the strings and lists.
    // This copy leaves phase_mode 0. read_cmn_file stores it after the
    // read.
    if (g_cmn_info_size == SHC_CMN_HEADER_SIZE &&
        sizeof(*info) != SHC_CMN_HEADER_SIZE) {
        unsigned char wire[SHC_CMN_HEADER_SIZE];
        unsigned char *dst = (unsigned char *)info;

        check_cmn_read_status(read_cmn_bytes(fp, wire, sizeof(wire)));
        memset(info, 0, sizeof(*info));
        memcpy(dst + SHC_OFFSETOF(shc_cmn_info, optimize), wire + 0x004,
               0x024 - 0x004);
        memcpy(dst + SHC_OFFSETOF(shc_cmn_info, input_encoding), wire + 0x028,
               0x038 - 0x028);
        memcpy(&info->max_symbols, wire + 0x044, sizeof(info->max_symbols));
        memcpy(dst + SHC_OFFSETOF(shc_cmn_info, label_count), wire + 0x0ac,
               0x0b8 - 0x0ac);
        memcpy(dst + SHC_OFFSETOF(shc_cmn_info, reserved_0c4), wire + 0x0c4,
               0x0ec - 0x0c4);
        memcpy(dst + SHC_OFFSETOF(shc_cmn_info, timestamp), wire + 0x0f0,
               0x114 - 0x0f0);
        memcpy(dst + SHC_OFFSETOF(shc_cmn_info, driver_flags), wire + 0x124,
               0x140 - 0x124);
        memcpy(dst + SHC_OFFSETOF(shc_cmn_info, double_as_float), wire + 0x148,
               0x15c - 0x148);
        memcpy(dst + SHC_OFFSETOF(shc_cmn_info, info_count), wire + 0x160,
               0x16c - 0x160);
#if SHC_RELEASE >= 5101
        info->structreg = wire[0x178];
        info->case_mode = wire[0x179];
#endif
        return;
    }
#endif
    check_cmn_read_status(read_cmn_bytes(fp, info, g_cmn_info_size));
}

void SHC_CDECL read_cmn_body(shc_cmn_info *info, shc_file *fp)
{
    short str_count;
    int status;

    // Most of the file's reads are nested in check_cmn_read_status. VC4.1
    // builds R01 and R03 only with this one in a statement of its own. With
    // this read nested, VC4.1 keeps info in ESI. Both originals use EDI. For
    // R26, VC4.1 builds the nested form only if status stays declared. It
    // builds R10, R28 and R32 either way. VC6 builds R04 to R13 either way.
    status = read_cmn_bytes(fp, &str_count, 2);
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
#if !defined(_MSC_VER)
    // The originals use these without a test. optimize picks a column of
    // g_stage_table.
    if (info->src_file == 0 || info->optimize < 0 || info->optimize > 1) {
        reject_request();
    }
#if SHC_RELEASE < 5031
    if (info->cpp_info == 0)
#endif
    {
        if (info->banner_title == 0 || info->banner_copyright == 0) {
            reject_request();
        }
    }
#endif
#if SHC_RELEASE < 5031
    // cpp_info still holds the pointer SHCPRM wrote in the header, which
    // read_cmn_cpp_info replaces below. SHCPRM sets that pointer only for a
    // C++ request, whose banner it takes from its command line.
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
        stock_exit(STAGE_EXIT_INTERNAL);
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
    // SHCPRM in R31 and later writes a C++ block for every request. So the
    // original reads cpp_info->preprocessor without testing cpp_info.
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
    // R32 reads temp_id after the banner check instead. No result depends on
    // the order.
    read_cmn_string(&info->temp_id, fp);
#endif
#if SHC_RELEASE >= 5032 && !defined(_MSC_VER)
    if (info->temp_id == 0) {
        reject_request();
    }
#endif
#endif
}

void SHC_CDECL read_cmn_string(char **out_str, shc_file *fp)
{
    char *buf;
    short len;

    check_cmn_read_status(read_cmn_bytes(fp, &len, 2));
#if SHC_RELEASE >= 5031 && !defined(_MSC_VER)
    if (len < 0) {
        reject_request();
    }
#endif
    if (len != 0) {
        buf = (char *)stock_malloc(len);
        if (buf == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, buf, len));
#if SHC_RELEASE >= 5031 && !defined(_MSC_VER)
        if (buf[len - 1] != '\0') {
            reject_request();
        }
#endif
        *out_str = buf;
    } else {
        *out_str = 0;
    }
}

void SHC_CDECL read_cmn_section_list(shc_cmn_section **head, shc_file *fp)
{
    short count;
    int i;
    shc_cmn_section *node;
    shc_cmn_section *cur;
    char *suffix;
    short suffix_size;

    *head = 0;
    check_cmn_read_status(read_cmn_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        node = (shc_cmn_section *)stock_malloc(sizeof(shc_cmn_section));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
        }
        // The fixed record has the Windows size on every host. Its
        // suffix length excludes the NUL. A zero length omits even
        // the NUL, so the next record starts immediately.
        check_cmn_read_status(read_cmn_bytes(fp, node, SHC_CMN_SECTION_SIZE));
#if !defined(_MSC_VER)
        // A Windows request has a narrower header than the native
        // request on a 64-bit host. Its section sizes start at byte 8,
        // after the ID, length and 32-bit suffix pointer. Move the sizes
        // and any alignments before replacing that pointer. The last
        // eight bytes are the assembler's object and next pointers.
        if (g_cmn_info_size < (short)sizeof(shc_cmn_info)) {
            memmove((char *)node + SHC_OFFSETOF(shc_cmn_section, sizes),
                    (char *)node + 8, SHC_CMN_SECTION_SIZE - 16);
        }
#endif
        if (node->name_len != 0) {
            suffix_size = (short)(node->name_len + 1);
            suffix = (char *)stock_malloc(suffix_size);
            if (suffix == 0) {
                report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
                stock_exit(STAGE_EXIT_FATAL);
            }
            check_cmn_read_status(read_cmn_bytes(fp, suffix, suffix_size));
        } else {
            suffix = 0;
        }
        node->name = suffix;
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
            stock_exit(STAGE_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, len));
        node = (shc_cmn_str_node *)stock_malloc(sizeof(shc_cmn_str_node));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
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
            stock_exit(STAGE_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, len));
        node = (shc_cmn_sized_str *)stock_malloc(sizeof(shc_cmn_sized_str));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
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
            stock_exit(STAGE_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, len));
        node = (shc_cmn_sized_str *)stock_malloc(sizeof(shc_cmn_sized_str));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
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
            stock_exit(STAGE_EXIT_INTERNAL);
        }
        str = (char *)stock_malloc(hdr.len);
        if (str == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, str, hdr.len));
        node = (shc_cmn_file_tag *)stock_malloc(sizeof(shc_cmn_file_tag));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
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

// The inline and switch readers take each record's status in a statement of
// its own. VC6 builds R04 to R13 only that way. With the read nested in
// check_cmn_read_status, as the file's other reads are, VC6 holds fp in EBX,
// i in EDI and prev in ESI. The originals hold them in ESI, EBX and EDI.
// VC4.1 builds R10 to R03 either way.
void SHC_CDECL read_cmn_inline_list(shc_cmn_inline **head, shc_file *fp)
{
    short count;
    shc_cmn_inline_record raw;
    shc_cmn_inline *node;
    shc_cmn_inline *prev;
    int i;
    int status;

    check_cmn_read_status(read_cmn_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        status = read_cmn_bytes(fp, &raw, sizeof(raw));
        check_cmn_read_status(status);
        node = (shc_cmn_inline *)stock_malloc(sizeof(shc_cmn_inline));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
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
    shc_cmn_switch *prev;
    int i;
    int status;

    check_cmn_read_status(read_cmn_bytes(fp, &count, 2));
    for (i = 0; i < count; i++) {
        status = read_cmn_bytes(fp, &raw, sizeof(raw));
        check_cmn_read_status(status);
        node = (shc_cmn_switch *)stock_malloc(sizeof(shc_cmn_switch));
        if (node == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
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
    short path_count;
    struct shc_cmn_cpp_info *cpp;

    check_cmn_read_status(read_cmn_bytes(fp, &cpp_size, 2));
    if (cpp_size != 0) {
#if SHC_RELEASE < 5031 && !defined(_MSC_VER)
        if (cpp_size < (int)sizeof(struct shc_cmn_cpp_info)) {
            reject_request();
        }
#endif
        g_cpp_info_size = cpp_size;
#if SHC_RELEASE >= 5031 && !defined(_MSC_VER)
        // A Windows SHCPRM writes its 32-bit struct, and a native one its own.
        // The five strings that follow replace the saved pointers.
        if (cpp_size != SHC_CMN_CPP_INFO_SIZE &&
            cpp_size != (short)sizeof(*cpp)) {
            reject_request();
        }
        cpp = (struct shc_cmn_cpp_info *)stock_malloc(sizeof(*cpp));
#else
        cpp = (struct shc_cmn_cpp_info *)stock_malloc(cpp_size);
#endif
        if (cpp == 0) {
            report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
            stock_exit(STAGE_EXIT_FATAL);
        }
        check_cmn_read_status(read_cmn_bytes(fp, cpp, cpp_size));
        check_cmn_read_status(read_cmn_bytes(fp, &path_count, 2));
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
            // check_cmn_read_status would return for any other status that the
            // loop lets through. The originals test for -1 here as well.
            // Without the test, VC4.1 and VC6 drop its CMP and JNE.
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

// R31 and later build the request in g_pending_cmn_info and publish it in
// g_cmn_info after fclose. So make_temp_name, which reads g_cmn_info, never
// sees a half-read request. Nor does report_cmn_message in R31 to
// R04, where it reads g_cmn_info too. Earlier releases build the
// request in g_cmn_info itself and publish it in g_closed_cmn_info.
#if SHC_RELEASE < 5031
#define g_pending_cmn_info g_cmn_info
#endif

shc_cmn_info *SHC_CDECL read_cmn_file(short phase_mode, const char *path)
{
    shc_file *fp;
    short info_size;

    fp = stock_fopen(path, g_mode_rb);
    if (fp == 0) {
        report_cmn_message(0, 0, SHC_MSG_OPEN_FAILED, 0);
        stock_exit(STAGE_EXIT_FATAL);
    }
    check_cmn_read_status(read_cmn_bytes(fp, &info_size, 2));
#if SHC_RELEASE < 5031 && !defined(_MSC_VER)
    // The header is read raw over the native struct, in a block allocated
    // at the header's size. A header shorter than the struct would leave
    // fields past the end of the block.
    if (info_size < (int)sizeof(shc_cmn_info)) {
        reject_request();
    }
#endif
    g_cmn_info_size = info_size;
#if SHC_RELEASE >= 5031 && !defined(_MSC_VER)
    if (info_size != SHC_CMN_HEADER_SIZE &&
        info_size != (short)sizeof(*g_pending_cmn_info)) {
        reject_request();
    }
    g_pending_cmn_info =
        (shc_cmn_info *)stock_malloc(sizeof(*g_pending_cmn_info));
#else
    g_pending_cmn_info = (shc_cmn_info *)stock_malloc(info_size);
#endif
    if (g_pending_cmn_info == 0) {
        report_cmn_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0);
        stock_exit(STAGE_EXIT_FATAL);
    }
    read_cmn_header(g_pending_cmn_info, fp);
    read_cmn_body(g_pending_cmn_info, fp);
#if SHC_RELEASE > 5010 && SHC_RELEASE < 5031
    if (g_pending_cmn_info->cpp_info != 0) {
        select_compiler_env_names(1);
    } else {
        select_compiler_env_names(0);
    }
#endif
    read_cmn_trailing_file(fp, phase_mode);
    if (stock_fclose(fp) == -1) {
        report_cmn_message(g_pending_cmn_info->src_file, 0,
                           SHC_MSG_CLOSE_FAILED, 0);
        stock_exit(STAGE_EXIT_FATAL);
    }
#if SHC_RELEASE >= 5031
    g_cmn_info = g_pending_cmn_info;
#else
    g_closed_cmn_info = g_pending_cmn_info;
#endif
    g_pending_cmn_info->phase_mode = phase_mode;
    // R31 to R04 record SHC_MSG_VERSION_MISMATCH in the request's
    // .msg file. They find the file through the g_cmn_info set just above. A
    // failure above on the first request finds g_cmn_info 0, so those
    // releases record nothing for it. Other releases pass the code to
    // report_error_and_exit, and g_error_table has no text for it.
    if (g_cmn_version_mismatch == 1) {
        report_cmn_message(g_pending_cmn_info->src_file, 0,
                           SHC_MSG_VERSION_MISMATCH, 0);
        stock_exit(STAGE_EXIT_FATAL);
    }
#if SHC_RELEASE > 5010
    g_cmn_path = (char *)stock_malloc((int)strlen(path) + 1);
    strcpy(g_cmn_path, path);
#endif
    return g_pending_cmn_info;
}
