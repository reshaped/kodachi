// Run SHCPRM: read the driver's response file, make a pass over its
// arguments for each source name, and end the run with its status.
#include "shc_cmn_phase.h"
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_options.h"
#include "shcprm_request.h"

// The size of g_str_cpp_tag, "_shcplusplus_" and its NUL.
#define SHCPRM_CPP_TAG_SIZE 14U

void SHC_CDECL shcprm_main(int argc, char **argv)
{
#if SHC_RELEASE < 5101
    print_banner(SHC_CMN_PRM);
#endif
    parse_command_line(argv, argc);
    run_option_passes();
    finish_and_exit(0);
}

void SHC_CDECL parse_command_line(char **argv, int argc)
{
    int i;
    int code;
    int total_len;
    int pos;
    char *version;
    char *copyright;
    int j;
    shcprm_arg_offset *map;

    install_signal_handlers(0);
    code = read_response_argv_file(&argv, &argc);
    if (code != 0) {
        report_message(code);
    }
    if (argc < SHC_FIRST_COMMAND_ARG) {
        report_message(SHCPRM_MSG_MISSING_ARGUMENTS);
    }
    g_prm.stk_fp = stock_fopen(argv[1], g_str_mode_w);
    if (g_prm.stk_fp == 0) {
        report_message(SHC_MSG_OPEN_FAILED);
    }
    i = 0;
    version = argv[3];
    while (version[i] != '\0') {
        if (version[i] == '_') {
            version[i] = ' ';
        }
        i++;
    }
    i = 0;
    copyright = argv[4];
    while (copyright[i] != '\0') {
        if (copyright[i] == '_') {
            copyright[i] = ' ';
        }
        i++;
    }
    if (argv[2] != 0 &&
        SHCPRM_IS_TEXT(argv[2], g_str_cpp_tag, SHCPRM_CPP_TAG_SIZE)) {
        g_prm.cpp_driver = 1;
#if SHC_RELEASE >= 5031
    } else {
        g_prm.cpp_driver = 0;
    }
    if (strcmp(argv[3], g_str_default_ver) == 0 &&
        strcmp(argv[4], g_str_default_copyright) == 0) {
        g_prm.banner_title = g_str_default_ver;
        g_prm.banner_copyright = g_str_default_copyright;
    } else {
        report_message(SHC_MSG_VERSION_MISMATCH);
#else
        // Before R31, the C++ driver's banner stands as passed. Except in
        // R10, the driver's language also picks the environment variables
        // and the listing extension.
        g_prm.banner_title = argv[3];
        g_prm.banner_copyright = argv[4];
#if SHC_RELEASE >= 5026
        select_compiler_env_names(1);
        select_listing_extension(1);
#endif
    } else {
        g_prm.cpp_driver = 0;
        if (strcmp(argv[3], g_str_default_ver) == 0 &&
            strcmp(argv[4], g_str_default_copyright) == 0) {
            g_prm.banner_title = g_str_default_ver;
            g_prm.banner_copyright = g_str_default_copyright;
#if SHC_RELEASE >= 5026
            select_compiler_env_names(0);
            select_listing_extension(0);
#endif
        } else {
            report_message(SHC_MSG_VERSION_MISMATCH);
        }
        g_cpp_info_size = 0;
#endif
    }
    i = SHC_FIRST_COMMAND_ARG;
    total_len = 1;
    while (argv[i] != 0) {
        total_len += (int)strlen(argv[i]);
        i++;
        total_len++;
    }
    // An entry for each argument from argv[5] on, and the terminator.
    map = (shcprm_arg_offset *)alloc_zeroed_or_fatal(
        (i - SHC_FIRST_COMMAND_ARG + 1) * (int)sizeof(shcprm_arg_offset));
    map[0].arg_index = SHC_FIRST_COMMAND_ARG;
    map[0].offset = 0;
    i = SHC_FIRST_COMMAND_ARG + 1;
    j = 1;
    pos = 1;
    while (argv[i] != 0) {
        map[j].arg_index = (short)i;
        map[j].offset = (short)pos;
        pos += (int)strlen(argv[i]);
        i++;
        j++;
        pos++;
    }
    map[j].arg_index = 0;
    map[j].offset = 0;
    g_prm.cmdline_map = map;
    g_cmdline_buf = (char *)alloc_zeroed_or_fatal(total_len + 1);
    g_cmdline_buf[0] = ' ';
    g_cmdline_buf[1] = '\0';
    for (i = SHC_FIRST_COMMAND_ARG; argv[i] != 0; i++) {
        strcat(g_cmdline_buf, argv[i]);
        strcat(g_cmdline_buf, g_str_space);
    }
#if SHC_RELEASE >= 5026 || !defined(_MSC_VER)
    g_subcmd_stack = 0;
#endif
    g_prm.parsed_count = 0;
#if SHC_RELEASE >= 5032
    g_prm.temp_id =
        (char *)alloc_zeroed_or_fatal((int)strlen(file_name_of(argv[1])) + 1);
    strcpy(g_prm.temp_id, file_name_of(argv[1]));
    i = 0;
    while (g_prm.temp_id[i] != '\0' && g_prm.temp_id[i] != '.') {
        i++;
    }
    g_prm.temp_id[i] = '\0';
#endif
}

void SHC_CDECL run_option_passes(void)
{
    init_driver_state();
    begin_defaults();
    parse_option_switches();
    do {
        begin_pass();
        parse_source_filename();
        parse_option_switches();
        update_more_sources();
        resolve_output_and_mode_options();
        add_default_defines();
        build_intermediate_paths();
        save_pass_request();
        end_pass();
    } while (g_prm.more_sources != 0);
}

void SHC_CDECL finish_and_exit(int driver_action)
{
    short severity;
    int status;
#if SHC_RELEASE >= 5026 || !defined(_MSC_VER)
    shcprm_subcmd_node *subcommand;
    shcprm_subcmd_node *next_subcommand;
#endif

    stock_fclose(g_prm.stk_fp);
    severity = g_prm.exit_severity;
    if (severity == 0 && **g_prm.warning_count_slot != 0) {
        severity = SHC_STAGE_STATUS_WARNING;
    }
    if (severity >= 0 && severity <= SHC_STAGE_STATUS_WARNING &&
        driver_action != 0) {
        status = driver_action;
    } else {
        status = (int)severity;
    }
#if SHC_RELEASE >= 5026 || !defined(_MSC_VER)
    subcommand = g_subcmd_stack;
    while (subcommand != 0) {
        next_subcommand = subcommand->next;
        if (subcommand->file_path != 0) {
            stock_free(subcommand->file_path);
        }
        stock_free(subcommand);
        subcommand = next_subcommand;
    }
    g_subcmd_stack = 0;
#endif
    clear_request(g_prm.request);
    if (g_cmdline_buf != 0) {
        stock_free(g_cmdline_buf);
    }
    if (g_prm.cmdline_map != 0) {
        stock_free(g_prm.cmdline_map);
    }
    // The original leaves temp_id and the response file's arguments to the
    // exit. The native build frees them.
#if !defined(_MSC_VER)
#if SHC_RELEASE >= 5032
    stock_free(g_prm.temp_id);
#endif
    release_response_args();
#endif
    stock_exit(SHC_STAGE_EXIT_CODE(status));
}

void SHC_CDECL init_driver_state(void)
{
    int ok;
    const char *lib_dir;
    unsigned int i;

    g_prm.more_sources = 0;
    g_prm.exit_severity = 0;
    g_prm.active_flags = 0;
    g_prm.warning_count_slot = &g_opt_ptrs.warn_count;
    g_prm.default_tmp_dir = dup_string_n(g_str_usr_tmp, 0);
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
    lib_dir = get_env_dir("SHC_LIB", &ok);
#else
    lib_dir = get_env_dir(g_env_lib_name_d, &ok);
#endif
    if (lib_dir == 0) {
        report_message(SHC_MSG_BAD_ENV_VAR);
    }
    // The next environment lookup reuses get_env_dir's buffer.
    g_prm.lib_dir = dup_string_n(lib_dir, 0);
    init_request_pointers();
    for (i = 0; i < (unsigned int)sizeof(shc_cmn_info); i++) {
        ((char *)g_prm.request)[i] = 0;
        ((char *)g_prm.default_request)[i] = 0;
    }
}

void SHC_CDECL end_pass(void)
{
    if (g_prm.request != 0 && g_prm.request->driver_flags != 0) {
        g_prm.active_flags = (unsigned int)g_prm.request->driver_flags;
    }
    if ((g_prm.active_flags & SHC_CMN_TRAILER_ONLY) != 0U) {
        finish_and_exit(SHCPRM_STATUS_TRAILER);
    }
}

void SHC_CDECL update_more_sources(void)
{
#if SHC_RELEASE >= 5101
    if (g_prm.request->logo == 1 && g_logo_shown == 0) {
        print_banner();
        g_logo_shown = 1;
    }
#endif
    if (g_tok.kind == SHCPRM_TOKEN_END) {
        g_prm.more_sources = 0;
        return;
    }
    g_prm.more_sources = 1;
}
