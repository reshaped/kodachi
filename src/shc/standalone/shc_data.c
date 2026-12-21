// The driver's strings, message and stage tables, buffers and global
// state, for every release.
#include "shc_driver.h"
#include "shc_io.h"
#include "shc_request.h"
#include "shc_stage.h"
#include "shc/messages.inc"

char g_fmt_ld[] = "%ld";
char **g_stage_arg_vec = 0;
char g_str_empty_quotes[] = "\"\"";
char g_str_space[] = " ";
char g_str_shcprm_exe[] = "shcprm.exe";
char g_mode_r[] = "r";
char g_str_newline[] = "\n";
char g_mode_w[] = "w";
char g_ext_til[] = ".til";
char g_ext_prm[] = ".prm";
char g_fmt_str[] = "\"%s\"";

static char s_msg_prefix[] = "  ";
// R31 and later make the line-0 separator global, for r32/msg_report.c.
#if SHC_RELEASE >= 5031
char g_str_line0_sep[] = "(0) : ";
#define s_msg_line g_str_line0_sep
#else
static char s_msg_line[] = "(0) : ";
#endif

char g_empty_str[] = "";

shc_error_entry g_error_table[ERROR_TABLE_ENTRIES + 1] = {
    {SHC_MSG_MEMORY_OVERFLOW, s_msg_prefix, g_empty_str, s_msg_line,
     s_msg_memory_overflow, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_OPEN_FAILED, s_msg_prefix, g_empty_str, s_msg_line,
     s_msg_open_failed, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_CLOSE_FAILED, s_msg_prefix, g_empty_str, s_msg_line,
     s_msg_close_failed, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_READ_FAILED, s_msg_prefix, g_empty_str, s_msg_line,
     s_msg_read_failed, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_WRITE_FAILED, s_msg_prefix, g_empty_str, s_msg_line,
     s_msg_write_failed, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_DELETE_FAILED, s_msg_prefix, g_empty_str, s_msg_line,
     s_msg_delete_failed, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_INTERRUPT, s_msg_prefix, g_empty_str, s_msg_line, s_msg_interrupt,
     0, SHC_STAGE_STATUS_INTERRUPT},
    {SHC_MSG_ARGUMENTS_TOO_LONG, s_msg_prefix, g_empty_str, s_msg_line,
     s_msg_arguments_too_long, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_BAD_ENV_VAR, s_msg_prefix, g_empty_str, s_msg_line,
     s_msg_bad_env_var, 0, SHC_STAGE_STATUS_FATAL},
    {0, g_empty_str, g_empty_str, g_empty_str, g_empty_str, 0, 0}};

shc_error_entry g_internal_err = {4000,
                                  s_msg_prefix,
                                  g_empty_str,
                                  s_msg_line,
                                  s_msg_internal_error,
                                  0,
                                  SHC_STAGE_STATUS_INTERNAL};

#if SHC_RELEASE < 5101
char *g_str_obj_not_created_ptr = s_str_obj_not_created;
#endif
int g_first_error_flag = 1;
char g_mode_a[] = "a";

int g_exit_code_table[5] = {0, 0, 1, 1, 1};

char g_str_dot_star[] = ".*";
char g_ext_stk[] = ".stk";
#if SHC_RELEASE == 5010
char g_str_usr_tmp[] = "/usr/tmp/";
#else
char g_str_usr_tmp[] = "/usr/tmp";
#endif
char g_str_dos4gpath[] = "DOS4GPATH=";
char g_str_shchlp_msg[] = "shchlp.msg";

char g_str_fmt_c[] = "%c";
char g_str_tool[] = "tool";
char g_str_dbxsource[] = ".dbxsource";
char g_str_space_dbx[] = " ";
char g_str_dbxfile[] = ".dbxfile";

// Built by a Microsoft compiler, every release but R26 gives each buffer the
// original's size. R26 and the native build give each 260 bytes, though R26's
// original has 128.
#if SHC_RELEASE >= 5104 && defined(_MSC_VER)
#define STAGE_PATH_SIZE 252
#elif SHC_RELEASE >= 5101 && defined(_MSC_VER)
#define STAGE_PATH_SIZE 256
#elif (SHC_RELEASE == 5010 || SHC_RELEASE == 5028 || SHC_RELEASE == 5031 ||    \
       SHC_RELEASE == 5032) && defined(_MSC_VER)
#define STAGE_PATH_SIZE 128
#else
#define STAGE_PATH_SIZE 260
#endif
char g_path_shctil[STAGE_PATH_SIZE];
char g_path_shcgen[STAGE_PATH_SIZE];
char g_path_shcpep[STAGE_PATH_SIZE];
char g_path_shcfrt[STAGE_PATH_SIZE];
char g_path_shcmdl[STAGE_PATH_SIZE];
char g_path_shcasm[STAGE_PATH_SIZE];
char g_path_shcprep[STAGE_PATH_SIZE];
#undef STAGE_PATH_SIZE

#if SHC_RELEASE >= 5031
char *g_stage_table[7][2] = {{g_path_shcprep, g_path_shcprep},
#else
char *g_stage_table[6][2] = {
#endif
                             {g_path_shcfrt, g_path_shcfrt},
                             {g_path_shcmdl, g_path_shcmdl},
                             {g_path_shcgen, g_path_shcgen},
                             {g_path_shcasm, g_path_shcpep},
                             {0, g_path_shcasm},
                             {0, 0}};

char *g_spawn_argv[3] = {0, 0, 0};

#if SHC_RELEASE >= 5031
int g_prm_cmd_pending = 1;
#endif
char g_str_shcasm_exe[] = "shcasm.exe";
char g_str_shcpep_exe[] = "shcpep.exe";
char g_str_shcgen_exe[] = "shcgen.exe";
char g_str_shcmdl_exe[] = "shcmdl.exe";
char g_str_shcfrt_exe[] = "shcfrt.exe";
#if SHC_RELEASE >= 5031
char g_str_shcppfrt_exe[] = "shcppfrt.exe";
char g_str_shcprep_exe[] = "shcprep.exe";
#endif
char g_str_shctil_exe[] = "shctil.exe";
char g_ext_cmn[] = ".cmn";
char g_mode_wb[] = "wb";
char g_str_ext_cmn_nl[] = ".cmn\n";
char g_str_status_1[] = "status=1\n";
char g_str_status_0[] = "status=0\n";

char *g_temp_name_buf = 0;
#if SHC_RELEASE > 5010
int g_temp_pid_digits = 0;
#endif
int g_temp_pid = 0;
#if SHC_RELEASE > 5010
int g_temp_seq = 0;
#endif
char g_mode_wbp[] = "wb+";
char g_ext_tmp[] = ".tmp";
#if SHC_RELEASE > 5010
char g_fmt_tmp_name[] = "%s%d.%d";
#endif

#if SHC_RELEASE >= 5032
char g_fmt_tmp_id[] = "%s%d%s.%d";
#endif
#if SHC_RELEASE >= 5031
char g_str_mode_ab[] = "ab";
char g_str_nl_indent[] = "\n  ";
char g_fmt_pct_d[] = "%d";
char g_fatal_code_buf[16];

char *g_fatal_msg_table[4] = {s_fatal_open, s_fatal_close, s_fatal_input,
                              s_fatal_output};
char *g_fatal_internal_msg = s_fatal_internal;
#endif

static char s_language_c[] = "C_SH";
static char s_language_cpp[] = "CPP_SH";
static char s_source_suffix[] = ".src";
static char s_arch_tag[] = "SH";

char *g_c_banner_table[4] = {s_c_banner_0, s_c_banner_1, s_banner_license, 0};
char *g_c_title_str = s_c_title_str;
char *g_object_language_tag_c = s_language_c;
char *g_source_suffix = s_source_suffix;
char *g_arch_tag_sh = s_arch_tag;
#if SHC_RELEASE < 5031
char *g_cpp_banner_table[4] = {s_cpp_banner_0, s_cpp_banner_1, s_banner_license,
                               0};
char *g_cpp_title_str = s_cpp_title_str;
#endif
char *g_object_language_tag_cpp = s_language_cpp;

#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
char g_env_tmp_name[] = "SHC_TMP";
char g_env_lib_name[] = "SHC_LIB";
#else
char g_str_shcpp_tmp[] = "SHCPP_TMP";
char g_str_shcpp_lib[] = "SHCPP_LIB";
char g_str_shcpp_inc[] = "SHCPP_INC";
char g_str_shc_tmp[] = "SHC_TMP";
char g_str_shc_lib[] = "SHC_LIB";
char g_str_shc_inc[] = "SHC_INC";
#endif
char g_mode_rb[] = "rb";

// DRIVER_BUFFER_SIZE sizes the driver's path, command and argument
// buffers. Built by a Microsoft compiler, R04 and later give each the
// original's size, SHC_DRIVER_PATH_SIZE bytes and a NUL. Every other build
// gives each 260 bytes.
#if SHC_RELEASE >= 5104 && defined(_MSC_VER)
#define DRIVER_BUFFER_SIZE (SHC_DRIVER_PATH_SIZE + 1)
#else
#define DRIVER_BUFFER_SIZE 260
#endif
char g_tmp_path_buf[DRIVER_BUFFER_SIZE];
char g_prm_cmd_buf[DRIVER_BUFFER_SIZE];
char g_arg_buf_a[DRIVER_BUFFER_SIZE];
char g_arg_buf_b[DRIVER_BUFFER_SIZE];
char g_til_cmd_buf[DRIVER_BUFFER_SIZE];
char g_path_shcprm[DRIVER_BUFFER_SIZE];
char *g_dos4gpath_buf;
shc_stage_timer g_stage_timer;
int g_frt_time_flag;
#if SHC_RELEASE >= 5104 && defined(_MSC_VER)
char g_til_flag_buf[12]; // A sign, ten digits and a NUL.
#else
char g_til_flag_buf[16];
#endif
int g_temp_file_count;
shc_temp_slot g_temp_files[SHC_TEMP_FILE_SLOTS];
char *g_cur_temp_path;
char g_env_dir_buf[DRIVER_BUFFER_SIZE];
#undef DRIVER_BUFFER_SIZE
shc_cmn_info *g_cmn_info;
int g_argc;
char **g_argv;
int g_stage_message_printed;
char *g_prm_cmd_path;
char *g_til_cmd_path;
int g_til_flags;
// R04 and later hold these as fields of g_drv. shc_driver_state.h maps
// each name to its field.
#if SHC_RELEASE >= 5104
shc_driver_state g_drv;
#else
short g_cur_stage;
short g_unit_status;
shc_cmn_info *g_cur_cmn_info;
shc_file *g_log_fp;
shc_request_node *g_request_queue;
short g_compile_mode;
short g_overall_status;
char *g_stk_path;
char *g_exec_dir;
char *g_help_dir;
char *g_tmp_dir;
int g_driver_flags;
short g_other_status_a;
short g_other_status_b;
#endif
char *g_cmn_path;
shc_file *g_cmn_trailing_fp;
#if SHC_RELEASE >= 5031
shc_cmn_info *g_pending_cmn_info;
#else
shc_cmn_info *g_closed_cmn_info;
#endif
short g_cmn_version_mismatch;
short g_cpp_info_size;
short g_cmn_info_size;
#if SHC_RELEASE > 5010 && SHC_RELEASE < 5031
char *g_env_lib_name3;
char *g_env_lib_name4;
char *g_env_tmp_name;
char *g_env_lib_name;
char *g_env_lib_name2;
char *g_env_inc_name;
#endif
