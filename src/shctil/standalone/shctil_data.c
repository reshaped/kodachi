// Listing state, diagnostic bindings and temporary files.
#include "shctil_demangle.h"
#include "shctil_driver.h"
#include "shctil_io.h"
#include "shctil_listing.h"
#include "shctil_msg.h"
#include "shctil_request.h"
#include "shctil/messages.inc"

// The size of an array that no code reads the size of. VC6 builds R04 to
// R13. The vc6 sizes place the arrays where those releases' images have
// them. Every other build takes r26, the room R26's image leaves the array.
#if SHC_VC6
#define SHCTIL_ROOM(r26, vc6) (vc6)
#else
#define SHCTIL_ROOM(r26, vc6) (r26)
#endif

// The buffers g_stats_rows points into. Nothing writes s_stat_title_buf, so
// row 0 is an empty line.
#define SHCTIL_STAT_LINE_ROOM SHCTIL_ROOM(144, SHCTIL_STAT_LINE_CLEARED)
#define SHCTIL_STAT_NUMBER_ROOM SHCTIL_ROOM(16, SHCTIL_STAT_COUNT_CLEARED)
static char s_stat_title_buf[SHCTIL_STAT_LINE_ROOM];
char g_stat_totalsize_buf[SHCTIL_STAT_NUMBER_ROOM];
char g_stat_warn_buf[SHCTIL_STAT_NUMBER_ROOM];
char g_stat_secsize_buf[SHCTIL_STAT_NUMBER_ROOM];
char g_stat_extdef_buf[SHCTIL_STAT_NUMBER_ROOM];
char g_stat_intext_buf[SHCTIL_STAT_NUMBER_ROOM];
char g_stat_lines_buf[SHCTIL_STAT_NUMBER_ROOM];
char g_stat_secname_buf[SHCTIL_STAT_SECNAME_CLEARED];
char g_stat_extref_buf[SHCTIL_STAT_NUMBER_ROOM];
char g_stat_err_buf[SHCTIL_STAT_NUMBER_ROOM];
char g_stat_info_buf[SHCTIL_STAT_NUMBER_ROOM];

char g_str_dot_dtb[] = ".dtb";
// The empty string, where g_str_diag_prefix, phase 5's banner and the fatal
// messages' empty fields point. In R26 and R28, make_temp_name takes it for
// the current directory where the variable is unset.
char g_str_none[] = "";
char g_str_two_spaces[] = "  ";

static char s_err_loc[] = "(0) : ";

// The original's table has no last row. There g_internal_error_desc follows
// the table, and its code of 4000 ends a search for a code the table
// lacks.
shctil_error_desc g_fatal_msg_table[SHCTIL_FATAL_MSG_COUNT + 1] = {
    {SHC_MSG_MEMORY_OVERFLOW, g_str_two_spaces, g_str_none, s_err_loc,
     s_err_msg_3021, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_OPEN_FAILED, g_str_two_spaces, g_str_none, s_err_loc,
     s_err_msg_3300, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_CLOSE_FAILED, g_str_two_spaces, g_str_none, s_err_loc,
     s_err_msg_3301, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_READ_FAILED, g_str_two_spaces, g_str_none, s_err_loc,
     s_err_msg_3302, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_WRITE_FAILED, g_str_two_spaces, g_str_none, s_err_loc,
     s_err_msg_3303, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_DELETE_FAILED, g_str_two_spaces, g_str_none, s_err_loc,
     s_err_msg_3304, 0, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_INTERRUPT, g_str_two_spaces, g_str_none, s_err_loc, s_err_msg_3306,
     0, SHC_STAGE_STATUS_INTERRUPT},
    {SHC_MSG_CREATE_FAILED, g_str_two_spaces, g_str_none, s_err_loc,
     s_err_msg_3308, 1, SHC_STAGE_STATUS_FATAL},
    {SHC_MSG_BAD_ENV_VAR, g_str_two_spaces, g_str_none, s_err_loc,
     s_err_msg_3321, 0, SHC_STAGE_STATUS_FATAL},
    {0, g_str_none, g_str_none, g_str_none, g_str_none, 0, 0}};
#if defined(_M_IX86) || defined(__i386__)
// The nine rows fill what R10's image has from 0xd218 to 0xd2f0.
SHC_STATIC_ASSERT(SHCTIL_FATAL_MSG_COUNT * sizeof(shctil_error_desc) ==
                      0xd2f0 - 0xd218,
                  fatal_rows);
#endif

// Only the original reads the 4000, as the code that ends
// g_fatal_msg_table's search.
shctil_error_desc g_internal_error_desc = {
    4000, g_str_two_spaces,         g_str_none, s_err_loc, s_err_msg_4000,
    0,    SHC_STAGE_STATUS_INTERNAL};

char *g_str_obj_not_created = s_str_obj_not_created;
char g_str_mode_a[] = "a";
char g_str_quote_nl[] = "\"\n";
char g_str_quote[] = "\"";

static char s_diag_lparen[] = "(";
static char s_diag_rparen_colon[] = ") : ";

char *g_str_diag_prefix = g_str_none;
char *g_str_diag_lparen = s_diag_lparen;
char *g_str_diag_rparen_colon = s_diag_rparen_colon;

char g_str_mode_rb[] = "rb";
char g_str_shcpperr_off[] = "shcpperr.off";
char g_str_shcerr_off[] = "shcerr.off";
char g_str_shcpperr_msg[] = "shcpperr.msg";
char g_str_mode_r[] = "r";
char g_str_shcerr_msg[] = "shcerr.msg";
#if SHC_RELEASE >= 5026
char g_str_omitted_prefix[] = "__D";
#endif

char g_str_mode_wb[] = "wb";
char g_hex_digits[16] = {'0', '1', '2', '3', '4', '5', '6', '7',
                         '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
char g_fmt_ld[] = "%ld";

char g_str_newline[] = "\n";
char g_str_space[] = " ";
char g_str_sec_g1[] = "$G1";
char g_str_sec_g0[] = "$G0";
char g_str_empty[] = "";

#include "shctil/statistics.inc"

#if SHC_RELEASE >= 5026
#include "shctil/demangle.inc"
char g_str_operator_sp[] = "operator ";
char g_str_lparen[] = "(";
char g_str_rparen[] = ")";
char g_str_scope_sep[] = "::";
char g_str_memptr_sep[] = "::*";
char g_str_comma[] = ",";
char g_str_const[] = "const";
char g_str_volatile[] = "volatile";
char g_str_space_dm[] = " ";
char g_str_enum_sp[] = "enum ";
char g_str_saved_fmt[] = "$$%03d";
#endif

// make_temp_name's state and formats, and open_temp_file's extension and
// mode. In R04, make_temp_name spells its formats in its own code. From R08
// on, it reads neither these formats nor this state.
char *g_temp_name_buf = 0;
#if SHC_RELEASE >= 5026
int g_temp_pid_digits = 0;
#endif
int g_temp_pid = 0;
#if SHC_RELEASE >= 5026
int g_temp_seq = 0;
#endif
char g_str_mode_wb_plus[] = "wb+";
char g_str_dot_tmp[] = ".tmp";
#if SHC_RELEASE >= 5026
#if SHC_RELEASE >= 5032
char g_fmt_temp_stem[] = "%s%d%s.%d";
#endif
char g_fmt_temp_name[] = "%s%d.%d";
#endif

#if SHC_RELEASE < 5101
// The compiler's phase banners, by phase number. SHCTIL writes only its
// own, phase 7's. Phase 5's is empty.
#if SHC_RELEASE == 5010
char *g_phase_banners[8] = {s_phase_0, s_phase_1,  s_phase_2, s_phase_3,
                            s_phase_4, g_str_none, s_phase_6, s_phase_7};
#else
char *g_phase_banners[10] = {s_phase_0, s_phase_1,  s_phase_2, s_phase_3,
                             s_phase_4, g_str_none, s_phase_6, s_phase_7,
                             s_phase_8, 0};
#endif
#endif

// The listing titles and banners. g_page_label_buf holds a title's "PAGE ",
// to which format_listing_title adds the spaces that right-align the page
// number.
#if SHC_RELEASE == 5010
char g_page_label_buf[10] = "PAGE ";
#else
char g_page_label_buf[16] = "PAGE ";
#endif

#if SHC_RELEASE > 5010 && SHC_RELEASE < 5031
// The environment variables select_compiler_env_names chooses between.
char g_str_shcpp_tmp[] = "SHCPP_TMP";
char g_str_shcpp_lib[] = "SHCPP_LIB";
char g_str_shcpp_inc[] = "SHCPP_INC";
char g_str_shc_tmp[] = "SHC_TMP";
char g_str_shc_lib[] = "SHC_LIB";
char g_str_shc_inc[] = "SHC_INC";
#endif

static char s_language_c[] = "C_SH";
static char s_language_cpp[] = "CPP_SH";
static char s_source_suffix[] = ".src";
static char s_arch_tag[] = "SH";

// Of these pointers, SHCTIL reads only g_c_title_str and g_cpp_title_str.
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

// The buffers and state SHCTIL fills.
char g_msg_text_buf[SHCTIL_MSG_TEXT_SIZE];
shctil_diag_record g_diag_record;
char g_code_tmp_buf[8];
char g_diag_param_buf[SHCTIL_ROOM(264, 260)];
char g_catalog_line_buf[SHCTIL_ROOM(184, 180)];
char g_catalog_num_buf[SHCTIL_ROOM(16, 12)];
char g_code_str_buf[8];
char g_line_str_buf[SHCTIL_ROOM(40, 8)];
// R04's image alone leaves the next array 252 bytes.
#if SHC_RELEASE == 5104
char g_file_name_buf[252];
#else
char g_file_name_buf[280];
#endif
char g_cmd_line_buf[SHCTIL_ROOM(264, 260)];
char g_stat_wrap_buf[SHCTIL_STAT_LINE_ROOM];
char g_stat_line_buf[SHCTIL_STAT_LINE_ROOM];
char g_cmd_full_buf[SHCTIL_ROOM(264, 260)];

char g_dm_cls_part_buf[512];
char g_dm_arr_buf[SHCTIL_ROOM(2048, 1024)];
char g_dm_fmt_out[1024];
char g_dm_qual_str_buf[1024];
char g_dm_qual_part_buf[SHCTIL_ROOM(512, 1536)];
char g_dm_fmt_tok[1024];
char g_dm_scope_str_buf[1024];
char g_dm_expr_buf[SHCTIL_ROOM(2048, 1024)];
char g_dm_memptr_buf[512];
char g_dm_tok_buf[SHCTIL_ROOM(2048, 3072)];

shc_cmn_info *g_pending_cmn_info;
int g_temp_file_count;
// Every image leaves room for two slots more than open_temp_file fills.
shc_temp_slot g_temp_files[SHC_TEMP_FILE_SLOTS + 2];
char *g_temp_path_scratch;
// From R01 on, the room is get_env_dir's longest directory and its NUL.
// Earlier releases leave more than theirs.
#if SHC_RELEASE >= 5101
char g_env_dir_buf[SHCTIL_ENV_LIMIT + 1];
#else
char g_env_dir_buf[128];
#endif
short g_page_num_len;
char g_page_num_buf[SHCTIL_ROOM(316, 20)];
int g_saved_argc;
char **g_saved_argv;
char *g_fatal_file_path;
shc_file *g_error_log_fp;
shctil_diag *g_keyed_diags;
shc_file *g_listing_fp;
int g_cpp_msg_count;
int g_fatal_reported;
int g_error_reported;
shctil_catalog_entry *g_cpp_msg_offsets;
shc_cmn_info *g_til_info;
shc_file *g_c_msg_fp;
shc_file *g_cpp_msg_fp;
int g_all_stages_ran;
shctil_diag *g_first_keyed_diag;
char *g_lib_dir_path;
int g_c_msg_count;
shctil_diag *g_unkeyed_diags;
shctil_catalog_entry *g_c_msg_offsets;
char g_lst_dst_path[SHCTIL_ROOM(144, 260)];
char g_lst_src_path[SHCTIL_ROOM(140, 260)];
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
const char g_env_lib_name_a[] = "SHC_LIB";
#else
const char *g_env_lib_name_a;
#endif
const char *g_env_lib_name_b;
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
const char g_env_tmp_name[] = "SHC_TMP";
#else
const char *g_env_tmp_name;
#endif
const char *g_env_lib_name_c;
const char *g_env_lib_name_d;
const char *g_env_inc_name;
char *g_cmn_output_path;
shc_file *g_cmn_trailing_fp;
shc_cmn_info *g_cmn_info;
short g_cmn_version_mismatch;
short g_cpp_info_size;
short g_cmn_info_size;

// The demangler's string pools, token stacks and output buffers.
char g_parse_str_buf[1024];
shctil_demangle_slot g_parse_stack[SHCTIL_DM_SLOT_COUNT];
shctil_demangle_slot g_saved_types[SHCTIL_DM_SLOT_COUNT];
shctil_demangle_pool_block *g_pool1_head;
shctil_demangle_pool_block *SHCTIL_VC4_VOLATILE g_pool1_cur;
shctil_demangle_pool_block *g_pool2_head;
shctil_demangle_pool_block *SHCTIL_VC4_VOLATILE g_pool2_cur;
int g_tag_str_pos;
shctil_demangle_slot g_fmt_stack[SHCTIL_DM_SLOT_COUNT];
int g_arg_type_count;
int g_parse_str_pos;
shctil_demangle_pool3_block *g_pool3_head;
shctil_demangle_pool3_block *g_pool3_cur;
int g_pool3_used;
shctil_demangle_buf g_dm_name_buf;
shctil_demangle_buf g_dm_types_buf;
shctil_demangle_buf g_dm_func_part_buf;
char g_tag_str_buf[1024];
shctil_demangle_slot g_arg_types[SHCTIL_DM_SLOT_COUNT];
int g_saved_type_count;
