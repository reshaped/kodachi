// Build the default request from the template and the include variable.
// Start each pass from a copy of it, and point the options at the request
// being read. Save that request, then free it. Define the option tables'
// pre_hooks as well, which mostly put an option back to its default. One
// ends the run for -help. Before R31, require_cpp_driver refuses a C++
// option to the C driver. From R31 on, require_c_driver refuses -lang to the
// C++ driver.
#include "shc_cmn_phase.h"
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_options.h"
#include "shcprm_request.h"

void SHC_CDECL reset_list_format_defaults(void)
{
    *g_opt_ptrs.list_flags = SHCPRM_DEFAULT_LIST_FLAGS;
    *g_opt_ptrs.list_width = SHCPRM_DEFAULT_LIST_WIDTH;
    *g_opt_ptrs.list_length = SHCPRM_DEFAULT_LIST_LENGTH;
}

void SHC_CDECL clear_defines(void)
{
    free_str_list(g_opt_ptrs.macro_options);
}

void SHC_CDECL clear_command_line_includes(void)
{
    shcprm_include_dir *cur;
    shcprm_include_dir *prev;

    cur = *g_opt_ptrs.include_dirs;
    prev = 0;
    while (cur != 0 && cur->origin == SHCPRM_ORIGIN_COMMAND_LINE) {
        prev = cur;
        cur = cur->next;
    }
    if (prev != 0) {
        prev->next = 0;
        free_include_dirs(g_opt_ptrs.include_dirs);
        *g_opt_ptrs.include_dirs = cur;
    }
}

void SHC_CDECL reset_section_name_defaults(void)
{
    free_and_null_ptr((void **)g_opt_ptrs.sec_program);
    free_and_null_ptr((void **)g_opt_ptrs.sec_const);
    free_and_null_ptr((void **)g_opt_ptrs.sec_data);
    free_and_null_ptr((void **)g_opt_ptrs.sec_bss);
    *g_opt_ptrs.sec_program = dup_string_n(g_str_sec_p, 0);
    *g_opt_ptrs.sec_const = dup_string_n(g_str_sec_c, 0);
    *g_opt_ptrs.sec_data = dup_string_n(g_str_sec_d, 0);
    *g_opt_ptrs.sec_bss = dup_string_n(g_str_sec_b, 0);
}

void SHC_CDECL clear_extra_options(void)
{
    *g_opt_ptrs.driver_flags = 0;
    *g_opt_ptrs.extra_frt = 0;
    *g_opt_ptrs.extra_mdl = 0;
    *g_opt_ptrs.extra_back = 0;
    *g_opt_ptrs.extra_gen = 0;
    *g_opt_ptrs.extra_pep = 0;
    *g_opt_ptrs.extra_assembler = 0;
    free_and_null_ptr((void **)g_opt_ptrs.err_file);
}

void SHC_CDECL free_and_null_ptr(void **pp)
{
    if (*pp != 0) {
        stock_free(*pp);
        *pp = 0;
    }
}

void SHC_CDECL free_str_list(shc_cmn_str_node **head_ptr)
{
    shc_cmn_str_node *cur;
    shc_cmn_str_node *next;

    // The originals free the last node after the loop, here and in
    // free_include_dirs. With one loop until cur is 0, VC4.1 builds 56 bytes
    // and VC6 64, not 87.
    cur = *head_ptr;
    if (cur != 0) {
        next = cur->next;
        while (next != 0) {
            if (cur->str != 0) {
                stock_free(cur->str);
            }
            stock_free(cur);
            cur = next;
            next = next->next;
        }
        if (cur->str != 0) {
            stock_free(cur->str);
        }
        stock_free(cur);
        *head_ptr = 0;
    }
}

void SHC_CDECL free_include_dirs(shcprm_include_dir **head_ptr)
{
    shcprm_include_dir *cur;
    shcprm_include_dir *next;

    cur = *head_ptr;
    if (cur != 0) {
        next = cur->next;
        while (next != 0) {
            if (cur->str != 0) {
                stock_free(cur->str);
            }
            stock_free(cur);
            cur = next;
            next = next->next;
        }
        if (cur->str != 0) {
            stock_free(cur->str);
        }
        stock_free(cur);
        *head_ptr = 0;
    }
}

void SHC_CDECL exit_with_help(void)
{
    finish_and_exit(SHCPRM_STATUS_HELP);
}

#if SHC_RELEASE < 5031
void SHC_CDECL require_cpp_driver(void)
{
    if (g_prm.cpp_driver == 0) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
}
#else
void SHC_CDECL require_c_driver(void)
{
    if (g_prm.cpp_driver == 1) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
}
#endif

void SHC_CDECL init_request_pointers(void)
{
    g_prm.default_request = &g_default_request_storage;
    g_prm.request = &g_request_storage;
}

void SHC_CDECL begin_defaults(void)
{
    init_default_request(&g_default_request_storage);
    bind_option_pointers(&g_default_request_storage);
}

void SHC_CDECL init_default_request(shc_cmn_info *dst)
{
    strcpy(g_lib_dir_buf, g_prm.lib_dir);
    g_env_inc_cursor = parse_env_include_paths();
    if (g_env_inc_cursor != 0) {
        g_template_cmn.include_dirs = (shc_cmn_sized_str *)g_env_inc_cursor;
        while (g_env_inc_cursor->next != 0) {
            g_env_inc_cursor = g_env_inc_cursor->next;
        }
        g_env_inc_cursor->next = &g_default_inc_node;
    }
    g_template_cmn.banner_title = dup_string_n(g_prm.banner_title, 0);
    g_template_cmn.banner_copyright = dup_string_n(g_prm.banner_copyright, 0);
    g_template_cmn.cpp_info = &g_template_cpp_info;
#if SHC_RELEASE < 5031
    if (g_prm.cpp_driver != 1) {
        g_template_cmn.cpp_info = 0;
    }
#endif
    g_template_cmn.double_as_float = 0;
    g_template_cmn.extra_reg = SHCPRM_DEFAULT_EXTRA_REG;
    g_template_cmn.message_all = 0;
    g_template_cmn.align16 = 0;
    g_template_cmn.nestinline = SHCPRM_DEFAULT_NESTINLINE;
    g_template_cmn.output_encoding = SHCPRM_OUTCODE_UNSET;
    g_template_cmn.abs16 = 0;
    g_template_cmn.loop = SHCPRM_LOOP_UNSET;
    g_template_cmn.rtnext = 0;
    g_template_cmn.global_reg_mask = 0;
    g_template_cmn.search_src_dir = 0;
    g_template_cmn.errorpath = 0;
#if SHC_RELEASE >= 5026
    g_template_cmn.fpu_precision = 0;
    g_template_cmn.denormalize = 0;
    g_template_cmn.round_nearest = 0;
#endif
#if SHC_RELEASE >= 5031
    g_template_cmn.iop_enabled = 0;
    g_template_cmn.dwi_enabled = 0;
    g_template_cmn.iop_path = 0;
    if (g_prm.cpp_driver == 1) {
        g_template_cmn.cpp_mode = 1;
    } else {
        g_template_cmn.cpp_mode = 0;
    }
    g_template_cmn.language = SHCPRM_LANGUAGE_UNSET;
#if SHC_RELEASE >= 5032
    g_template_cmn.temp_id = g_prm.temp_id;
    g_prm.cmn_info = &g_template_cmn;
#endif
#if SHC_RELEASE >= 5108
    // From R08 on, make_temp_name puts this phase in each temporary file's
    // name.
    g_template_cmn.phase_mode = SHC_CMN_PRM;
#endif
#if SHC_RELEASE >= 5101
    g_template_cmn.structreg = 0;
#if SHC_RELEASE >= 5103
    g_template_cmn.case_mode = 0;
#endif
#endif
#endif
    copy_request(dst, &g_template_cmn);
}

void SHC_CDECL bind_option_pointers(shc_cmn_info *req)
{
    g_opt_ptrs.src_file = &req->src_file;
    g_opt_ptrs.optimize = &req->optimize;
    g_opt_ptrs.list_flags = &req->list_flags;
    g_opt_ptrs.list_width = &req->list_width;
    g_opt_ptrs.list_length = &req->list_length;
    g_opt_ptrs.list_enabled = &req->list_enabled;
    g_opt_ptrs.code_mode = &req->code_mode;
    g_opt_ptrs.reserved_014 = &req->reserved_014;
    g_opt_ptrs.debug_enabled = &req->debug_enabled;
    g_opt_ptrs.list_output_path = &req->list_output_path;
    g_opt_ptrs.output_path = &req->output_path;
    g_opt_ptrs.macro_options = &req->macro_options;
    g_opt_ptrs.include_dirs = (shcprm_include_dir **)&req->include_dirs;
    g_opt_ptrs.sec_program = &req->sec_program;
    g_opt_ptrs.sec_const = &req->sec_const;
    g_opt_ptrs.sec_data = &req->sec_data;
    g_opt_ptrs.sec_bss = &req->sec_bss;
    g_opt_ptrs.driver_flags = &req->driver_flags;
    g_opt_ptrs.extra_frt = &req->extra_frt;
    g_opt_ptrs.extra_mdl = &req->extra_mdl;
    g_opt_ptrs.extra_back = &req->extra_back;
    g_opt_ptrs.extra_gen = &req->extra_gen;
    g_opt_ptrs.extra_pep = &req->extra_pep;
    g_opt_ptrs.extra_assembler = &req->extra_assembler;
    g_opt_ptrs.err_file = &req->err_file;
    g_opt_ptrs.warn_count = &req->warn_count;
    g_opt_ptrs.cpu = &req->cpu;
    g_opt_ptrs.pic = &req->pic;
    g_opt_ptrs.strings_in_data = &req->strings_in_data;
    g_opt_ptrs.nested_comments = &req->nested_comments;
    g_opt_ptrs.speed = &req->speed;
    g_opt_ptrs.input_encoding = &req->input_encoding;
    g_opt_ptrs.log_path = &req->log_path;
    g_opt_ptrs.little_endian = &req->little_endian;
    g_opt_ptrs.division = &req->division;
    g_opt_ptrs.aggressive = &req->aggressive;
    g_opt_ptrs.inline_mode = &req->inline_mode;
    g_opt_ptrs.inline_limit = &req->inline_limit;
    g_opt_ptrs.preincludes = &req->preincludes;
    g_opt_ptrs.macsave = &req->macsave;
#if SHC_RELEASE >= 5031
    // From R31 on, every request has a C++ block.
    g_opt_ptrs.preprocessor = &req->cpp_info->preprocessor;
    g_opt_ptrs.browser = &req->cpp_info->browser;
#else
    if (g_prm.cpp_driver == 1) {
        g_opt_ptrs.preprocessor = &req->cpp_info->preprocessor;
        g_opt_ptrs.browser = &req->cpp_info->browser;
#if SHC_RELEASE >= 5026
        g_opt_ptrs.ecpp = &req->cpp_info->ecpp;
#endif
    } else {
#if SHC_RELEASE >= 5026
        g_opt_ptrs.ecpp = 0;
#endif
        g_opt_ptrs.browser = 0;
        g_opt_ptrs.preprocessor = 0;
    }
#endif
    g_opt_ptrs.double_as_float = &req->double_as_float;
    g_opt_ptrs.extra_reg = &req->extra_reg;
    g_opt_ptrs.message_all = &req->message_all;
    g_opt_ptrs.align16 = &req->align16;
    g_opt_ptrs.nestinline = &req->nestinline;
    g_opt_ptrs.output_encoding = &req->output_encoding;
    g_opt_ptrs.abs16 = &req->abs16;
    g_opt_ptrs.loop = &req->loop;
    g_opt_ptrs.rtnext = &req->rtnext;
#if SHC_RELEASE >= 5031
    g_opt_ptrs.ecpp = &req->cpp_info->ecpp;
#endif
    g_opt_ptrs.search_src_dir = &req->search_src_dir;
    g_opt_ptrs.errorpath = &req->errorpath;
#if SHC_RELEASE >= 5026
    g_opt_ptrs.fpu_precision = &req->fpu_precision;
    g_opt_ptrs.denormalize = &req->denormalize;
    g_opt_ptrs.round_nearest = &req->round_nearest;
#endif
#if SHC_RELEASE >= 5031
    g_opt_ptrs.iop_enabled = &req->iop_enabled;
    g_opt_ptrs.language = &req->language;
    g_opt_ptrs.preprocessor_path = &req->cpp_info->preprocessor_path;
#endif
#if SHC_RELEASE >= 5101
    g_opt_ptrs.structreg = &req->structreg;
    g_opt_ptrs.logo = &req->logo;
#endif
#if SHC_RELEASE >= 5103
    g_opt_ptrs.case_mode = &req->case_mode;
#endif
    g_opt_ptrs.reserved_tail = 0;
}

void SHC_CDECL begin_pass(void)
{
#if !defined(_MSC_VER)
    struct shc_cmn_cpp_info *cpp;
#endif

    clear_request(g_prm.request);
    copy_request(g_prm.request, g_prm.default_request);
#if !defined(_MSC_VER)
    // In the original, each pass's C++ block shares the path that a
    // -preprocessor among the defaults set. The next pass's clear_request
    // frees it, and each pass after that reads and frees it again. The
    // native build gives each pass its own copy.
    cpp = g_prm.request->cpp_info;
    if (cpp != 0 && cpp->preprocessor_path != 0) {
        cpp->preprocessor_path = dup_string_n(cpp->preprocessor_path, 0);
    }
#endif
    bind_option_pointers(g_prm.request);
}

void SHC_CDECL copy_request(shc_cmn_info *dst, shc_cmn_info *src)
{
    shc_cmn_section *dst_sec;
    shc_cmn_section *src_sec;
    shc_cmn_str_node *src_macro;
    shc_cmn_str_node *dst_macro;
    shcprm_include_dir *src_dir;
    shcprm_include_dir *dst_dir;
    shc_cmn_sized_str *src_preinclude;
    shc_cmn_sized_str *dst_preinclude;
    struct shc_cmn_cpp_info *src_cpp;

    if (dst == 0 || src == 0) {
        return;
    }
    *dst = *src;
    src_sec = src->section_list;
    if (src_sec != 0) {
        dst_sec = (shc_cmn_section *)alloc_zeroed_or_fatal(
            (int)sizeof(shc_cmn_section));
        dst->section_list = dst_sec;
        // alloc_zeroed_or_fatal ends the run in place of returning null, so
        // none of this function's reports runs.
        if (dst_sec == 0) {
            report_message(SHC_MSG_MEMORY_OVERFLOW);
        }
        *dst_sec = *src_sec;
        src_sec = src_sec->next;
        while (src_sec != 0) {
            dst_sec->next = (shc_cmn_section *)alloc_zeroed_or_fatal(
                (int)sizeof(shc_cmn_section));
            dst_sec = dst_sec->next;
            if (dst_sec == 0) {
                report_message(SHC_MSG_MEMORY_OVERFLOW);
            }
            *dst_sec = *src_sec;
            src_sec = src_sec->next;
        }
    }
    src_macro = src->macro_options;
    if (src_macro != 0) {
        dst_macro = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
            (int)sizeof(shc_cmn_str_node));
        dst->macro_options = dst_macro;
        if (dst_macro == 0) {
            report_message(SHC_MSG_MEMORY_OVERFLOW);
        }
        dst_macro->str = dup_string_n(src_macro->str, 0);
        dst_macro->next = 0;
        src_macro = src_macro->next;
        while (src_macro != 0) {
            dst_macro->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
                (int)sizeof(shc_cmn_str_node));
            if (dst_macro->next == 0) {
                report_message(SHC_MSG_MEMORY_OVERFLOW);
            }
            dst_macro = dst_macro->next;
            dst_macro->str = dup_string_n(src_macro->str, 0);
            dst_macro->next = 0;
            src_macro = src_macro->next;
        }
    }
    src_dir = (shcprm_include_dir *)src->include_dirs;
    if (src_dir != 0) {
        dst_dir = (shcprm_include_dir *)alloc_zeroed_or_fatal(
            (int)sizeof(shcprm_include_dir));
        dst->include_dirs = (shc_cmn_sized_str *)dst_dir;
        if (dst_dir == 0) {
            report_message(SHC_MSG_MEMORY_OVERFLOW);
        }
        dst_dir->str = dup_string_n(src_dir->str, 0);
        dst_dir->origin = src_dir->origin;
        dst_dir->next = 0;
        src_dir = src_dir->next;
        while (src_dir != 0) {
            dst_dir->next = (shcprm_include_dir *)alloc_zeroed_or_fatal(
                (int)sizeof(shcprm_include_dir));
            if (dst_dir->next == 0) {
                report_message(SHC_MSG_MEMORY_OVERFLOW);
            }
            dst_dir = dst_dir->next;
            dst_dir->str = dup_string_n(src_dir->str, 0);
            dst_dir->origin = src_dir->origin;
            dst_dir->next = 0;
            src_dir = src_dir->next;
        }
    }
    src_preinclude = src->preincludes;
    if (src_preinclude != 0) {
        dst_preinclude = (shc_cmn_sized_str *)alloc_zeroed_or_fatal(
            (int)sizeof(shc_cmn_sized_str));
        dst->preincludes = dst_preinclude;
        if (dst_preinclude == 0) {
            report_message(SHC_MSG_MEMORY_OVERFLOW);
        }
        dst_preinclude->str = dup_string_n(src_preinclude->str, 0);
        dst_preinclude->len = src_preinclude->len;
        dst_preinclude->next = 0;
        src_preinclude = src_preinclude->next;
        while (src_preinclude != 0) {
            dst_preinclude->next = (shc_cmn_sized_str *)alloc_zeroed_or_fatal(
                (int)sizeof(shc_cmn_sized_str));
            if (dst_preinclude->next == 0) {
                report_message(SHC_MSG_MEMORY_OVERFLOW);
            }
            dst_preinclude = dst_preinclude->next;
            dst_preinclude->str = dup_string_n(src_preinclude->str, 0);
            dst_preinclude->len = src_preinclude->len;
            dst_preinclude->next = 0;
            src_preinclude = src_preinclude->next;
        }
    }
    if (src->list_output_path != 0) {
        dst->list_output_path = dup_string_n(src->list_output_path, 0);
    }
    if (src->output_path != 0) {
        dst->output_path = dup_string_n(src->output_path, 0);
    }
    if (src->log_path != 0) {
        dst->log_path = dup_string_n(src->log_path, 0);
    }
    if (src->err_file != 0) {
        dst->err_file = dup_string_n(src->err_file, 0);
    }
    dst->sec_program = dup_string_n(src->sec_program, 0);
    dst->sec_const = dup_string_n(src->sec_const, 0);
    dst->sec_data = dup_string_n(src->sec_data, 0);
    dst->sec_bss = dup_string_n(src->sec_bss, 0);
    dst->banner_title = dup_string_n(src->banner_title, 0);
    dst->banner_copyright = dup_string_n(src->banner_copyright, 0);
    src_cpp = src->cpp_info;
    if (src_cpp != 0) {
        dst->cpp_info = (struct shc_cmn_cpp_info *)alloc_zeroed_or_fatal(
            (int)sizeof(struct shc_cmn_cpp_info));
        *dst->cpp_info = *src_cpp;
    }
}

void SHC_CDECL save_pass_request(void)
{
    char *path;

    g_prm.cmn_info = g_prm.request;
    path = dup_string_n(make_temp_path_with_ext(g_str_dot_cmn), 0);
    stock_fputs(path, g_prm.stk_fp);
    stock_fputs(g_str_newline, g_prm.stk_fp);
    write_cmn_file(SHC_CMN_CONTROL, path);
    stock_free(path);
}

void SHC_CDECL clear_request(shc_cmn_info *req)
{
    shc_cmn_section *sec_cur;
    shc_cmn_section *sec_next;
    shc_cmn_str_node *macro_cur;
    shc_cmn_str_node *macro_next;
    shcprm_include_dir *dir_cur;
    shcprm_include_dir *dir_next;
    shc_cmn_sized_str *preinclude_cur;
    shc_cmn_sized_str *preinclude_next;
    struct shc_cmn_cpp_info *cpp;

    if (req == 0) {
        return;
    }
    if (req->src_file != 0) {
        stock_free(req->src_file);
    }
    if (req->list_path != 0) {
        stock_free(req->list_path);
    }
    if (req->output_path != 0) {
        stock_free(req->output_path);
    }
    if (req->sec_program != 0) {
        stock_free(req->sec_program);
    }
    if (req->sec_const != 0) {
        stock_free(req->sec_const);
    }
    if (req->sec_data != 0) {
        stock_free(req->sec_data);
    }
    if (req->sec_bss != 0) {
        stock_free(req->sec_bss);
    }
    if (req->msg_path != 0) {
        stock_free(req->msg_path);
    }
    if (req->ila_path != 0) {
        stock_free(req->ila_path);
    }
    if (req->ilb_path != 0) {
        stock_free(req->ilb_path);
    }
    if (req->sym_path != 0) {
        stock_free(req->sym_path);
    }
    if (req->swi_path != 0) {
        stock_free(req->swi_path);
    }
    if (req->int_path != 0) {
        stock_free(req->int_path);
    }
    if (req->db1_path != 0) {
        stock_free(req->db1_path);
    }
    if (req->db2_path != 0) {
        stock_free(req->db2_path);
    }
    if (req->reg_path != 0) {
        stock_free(req->reg_path);
    }
    if (req->sua_path != 0) {
        stock_free(req->sua_path);
    }
    if (req->sub_path != 0) {
        stock_free(req->sub_path);
    }
    if (req->sud_path != 0) {
        stock_free(req->sud_path);
    }
    if (req->ofa_path != 0) {
        stock_free(req->ofa_path);
    }
    if (req->ofb_path != 0) {
        stock_free(req->ofb_path);
    }
    if (req->asa_path != 0) {
        stock_free(req->asa_path);
    }
    if (req->asb_path != 0) {
        stock_free(req->asb_path);
    }
    if (req->asl_path != 0) {
        stock_free(req->asl_path);
    }
    if (req->lit_path != 0) {
        stock_free(req->lit_path);
    }
    if (req->list_output_path != 0) {
        stock_free(req->list_output_path);
    }
    if (req->banner_title != 0) {
        stock_free(req->banner_title);
    }
    if (req->banner_copyright != 0) {
        stock_free(req->banner_copyright);
    }
    if (req->list_bin_path != 0) {
        stock_free(req->list_bin_path);
    }
    sec_cur = req->section_list;
    while (sec_cur != 0) {
        sec_next = sec_cur->next;
        stock_free(sec_cur);
        sec_cur = sec_next;
    }
    if (req->log_path != 0) {
        stock_free(req->log_path);
    }
    macro_cur = req->macro_options;
    while (macro_cur != 0) {
        macro_next = macro_cur->next;
        stock_free(macro_cur->str);
        stock_free(macro_cur);
        macro_cur = macro_next;
    }
    dir_cur = (shcprm_include_dir *)req->include_dirs;
    while (dir_cur != 0) {
        dir_next = dir_cur->next;
        stock_free(dir_cur->str);
        stock_free(dir_cur);
        dir_cur = dir_next;
    }
    preinclude_cur = req->preincludes;
    while (preinclude_cur != 0) {
        preinclude_next = preinclude_cur->next;
        stock_free(preinclude_cur->str);
        stock_free(preinclude_cur);
        preinclude_cur = preinclude_next;
    }
    cpp = req->cpp_info;
    if (cpp != 0) {
        if (cpp->tkn_path != 0) {
            stock_free(cpp->tkn_path);
        }
        if (cpp->id_path != 0) {
            stock_free(cpp->id_path);
        }
        if (cpp->preprocessor_path != 0) {
            stock_free(cpp->preprocessor_path);
        }
        if (cpp->dtb_path != 0) {
            stock_free(cpp->dtb_path);
        }
        if (cpp->path_14 != 0) {
            stock_free(cpp->path_14);
        }
        stock_free(cpp);
    }
    memset(req, 0, sizeof(shc_cmn_info));
}

shcprm_include_dir *SHC_CDECL parse_env_include_paths(void)
{
    shcprm_include_dir *head;
    shcprm_include_dir *tail;
    char *seg_start;
    char *env;
    char *copy;
    char *dir_buf;
    int total_len;
    int seg_len;
    shcprm_include_dir *node;
    int i;

    // Only R26 and R28 read SHCPP_INC for the C++ driver.
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
    env = stock_getenv("SHC_INC");
#else
    env = stock_getenv(g_env_inc_name);
#endif
    head = 0;
    if (env != 0) {
        total_len = (int)strlen(env);
        if (total_len != 0) {
            copy = dup_string_n(env, 0);
            for (i = 0; i < total_len; i++) {
                seg_len = 0;
                seg_start = &copy[i];
                while (copy[i] != '\0' && copy[i] != ',' && copy[i] != ';') {
                    i++;
                    seg_len++;
                }
                dir_buf = (char *)alloc_zeroed_or_fatal(seg_len + 2);
                if (seg_len != 0) {
                    stock_strncpy(dir_buf, seg_start, (unsigned int)seg_len);
                    if (dir_buf[seg_len - 1] != '\\') {
                        dir_buf[seg_len] = '\\';
                        dir_buf[seg_len + 1] = '\0';
                    }
                }
                node = (shcprm_include_dir *)alloc_zeroed_or_fatal(
                    (int)sizeof(shcprm_include_dir));
                node->str = dir_buf;
                node->origin = SHCPRM_ORIGIN_ENVIRONMENT;
                if (head != 0) {
                    tail->next = node;
                } else {
                    head = node;
                }
                tail = node;
            }
            if (copy != 0) {
                stock_free(copy);
            }
        }
    }
    return head;
}
