// Define SHCPRM's buffers, strings, messages and option tables, and the
// template every request starts from. SHC_RELEASE selects each release's
// objects.
#include "shc_release.h"
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_options.h"
#include "shcprm_request.h"

#if SHC_RELEASE >= 5103 && !defined(_MSC_VER)
// The matchers call a value check with three arguments. From R03 on,
// is_valid_c_identifier takes a fourth, allow_dollar. The native build calls
// it through this adapter, which passes 0, so a -define name takes no '$'.
// The Windows build's table points at is_valid_c_identifier itself. Its
// allow_dollar is then the stack word past the third argument.
static int SHC_CDECL check_macro_name(const char *str,
                                      const shcprm_val_opt *spec, int level)
{
    return is_valid_c_identifier(str, spec, level, 0);
}
#define SHCPRM_MACRO_CHECK check_macro_name
#elif SHC_RELEASE >= 5103
#define SHCPRM_MACRO_CHECK                                                     \
    ((int(SHC_CDECL *)(const char *, const shcprm_val_opt *,                   \
                       int))is_valid_c_identifier)
#else
#define SHCPRM_MACRO_CHECK is_valid_c_identifier
#endif

// The original's tables point at is_alnum_char and check_ws_file themselves.
// Neither has the type of the field that holds it, and these two do.
// check_ws_file returns nothing. read_ws_file returns whether it spliced the
// file in, as g_tok.subcmd_end_pos shows.
static int SHC_CDECL is_alnum_int(int ch)
{
    return is_alnum_char((char)ch);
}

static int SHC_CDECL read_ws_file(const char *path, const shcprm_val_opt *spec,
                                  int level)
{
    check_ws_file(path, spec, level);
    return g_tok.subcmd_end_pos != 0;
}

#if SHC_RELEASE >= 5104
// From R04 on, each path buffer holds a path of SHCPRM_PATH_LIMIT bytes,
// its NUL and 32 bytes more.
char g_path_buf[SHCPRM_PATH_LIMIT + 1 + 32];
char g_path_copy[SHCPRM_PATH_LIMIT + 1 + 32];
char g_path_tmp[SHCPRM_PATH_LIMIT + 1 + 32];
#else
char g_path_buf[260];
char g_path_copy[260];
char g_path_tmp[260];
#endif
char g_timestamp_buf[SHCPRM_TIMESTAMP_SIZE];
#if SHC_RELEASE >= 5101
// From R01 on, g_lib_dir_buf holds a path of SHCPRM_PATH_LIMIT bytes and
// its NUL, and no more. That size keeps g_env_inc_cursor, defined after it,
// where the original has it. The Windows builds of R04 and later give
// g_file_name_buf and g_temp_path_buf the same size. Other builds give them
// 256 bytes.
#if SHC_RELEASE >= 5104 && SHC_VC6
char g_file_name_buf[SHCPRM_PATH_LIMIT + 1];
char g_temp_path_buf[SHCPRM_PATH_LIMIT + 1];
#else
char g_file_name_buf[256];
char g_temp_path_buf[256];
#endif
char g_lib_dir_buf[SHCPRM_PATH_LIMIT + 1];
char g_env_dir_buf[256];
#else
char g_file_name_buf[128];
char g_temp_path_buf[152];
char g_lib_dir_buf[128];
char g_env_dir_buf[132];
#endif
shcprm_include_dir *g_env_inc_cursor;
shc_cmn_info g_request_storage;
shc_cmn_info g_default_request_storage;
char g_num_scratch[16];
int g_temp_file_count;
// The Windows builds of R04 and later reserve 10 slots, and other builds 48.
// SHCPRM fills none of them.
#if SHC_RELEASE >= 5104 && SHC_VC6
shc_temp_slot g_temp_files[10];
#else
shc_temp_slot g_temp_files[48];
#endif
shcprm_global_state g_prm;
#if SHC_RELEASE < 5028
char *g_cmdline_buf;
#endif
char *g_cmn_output_path;
char *g_env_lib_name_a;
char *g_env_lib_name_b;
char *g_env_tmp_name;
char *g_list_ext;
char *g_env_lib_name_c;
char *g_env_lib_name_d;
char *g_env_inc_name;
shcprm_opt_bindings g_opt_ptrs;

short g_cmn_info_size = (short)sizeof(shc_cmn_info);
short g_cpp_info_size = (short)sizeof(struct shc_cmn_cpp_info);
shc_file *g_cmn_trailing_fp = 0;
#if SHC_RELEASE >= 5026 || !defined(_MSC_VER)
shcprm_subcmd_node *g_subcmd_stack = 0;
#endif
int g_need_newline = 1;
char *g_temp_name_buf = 0;
#if SHC_RELEASE >= 5026
int g_temp_pid_digits = 0;
#endif
int g_temp_pid = 0;
#if SHC_RELEASE >= 5026
int g_temp_seq = 0;
#endif

char g_str_space[] = " ";
char g_str_cpp_tag[] = "_shcplusplus_";
char g_str_mode_w[] = "w";
#if SHC_RELEASE == 5010
char g_str_usr_tmp[] = "/usr/tmp/";
#else
char g_str_usr_tmp[] = "/usr/tmp";
#endif
char g_str_eq[] = "=";
char g_str_rparen[] = ")";
char g_str_comma[] = ",";
char g_str_lparen[] = "(";
char g_str_mode_r[] = "r";
#if SHC_RELEASE >= 5026
char g_str_double_float[] = "double=float";
#endif
char g_str_dot_obj[] = ".obj";
#if SHC_RELEASE == 5010
char g_str_dot_pp[] = ".p";
// The original's "mkdir ", which R10's Windows build passes to the shell.
// build_intermediate_paths spells it as SHCPRM_MKDIR, and no code names
// g_str_mkdir.
char g_str_mkdir[] = "mkdir ";
#else
char g_str_dot_pp[] = ".pp";
#endif
char g_str_mode_wb[] = "wb";
char g_str_cppdtb[] = "cppdtb";
#if SHC_RELEASE >= 5031
char g_str_ext_iop[] = ".iop";
char g_str_ext_dwi[] = ".dwi";
char g_str_shciop[] = "shciop";
char g_str_dwfinf[] = "dwfinf";
char g_str_dot_p[] = ".p";
#endif
char g_str_ext_dtb[] = ".dtb";
char g_str_ext_id[] = ".id";
char g_str_ext_tkn[] = ".tkn";
char g_str_ext_obl[] = ".obl";
char g_str_ext_lit[] = ".lit";
char g_str_ext_asl[] = ".asl";
char g_str_ext_asb[] = ".asb";
char g_str_ext_asa[] = ".asa";
char g_str_ext_ofb[] = ".ofb";
char g_str_ext_ofa[] = ".ofa";
char g_str_ext_sud[] = ".sud";
char g_str_ext_sub[] = ".sub";
char g_str_ext_sua[] = ".sua";
char g_str_ext_reg[] = ".reg";
char g_str_ext_db2[] = ".db2";
char g_str_ext_db1[] = ".db1";
char g_str_ext_int[] = ".int";
char g_str_ext_swi[] = ".swi";
char g_str_ext_sym[] = ".sym";
char g_str_ext_ilb[] = ".ilb";
char g_str_ext_ila[] = ".ila";
char g_str_ext_msg[] = ".msg";
#if SHC_RELEASE >= 5026
char g_str_def_ecpp[] = "__embeddedcplusplus";
#endif
char g_str_def_flt[] = "_FLT";
#if SHC_RELEASE >= 5026
char g_str_def_ron[] = "_RON";
char g_str_def_don[] = "_DON";
char g_str_def_fpd[] = "_FPD";
char g_str_def_fps[] = "_FPS";
#endif
char g_str_def_big[] = "_BIG";
char g_str_def_lit[] = "_LIT";
char g_str_def_pic[] = "_PIC";
char g_str_def_sh4[] = "_SH4";
char g_str_def_sh3[] = "_SH3";
char g_str_def_sh3e[] = "_SH3E";
char g_str_def_sh2[] = "_SH2";
#if SHC_RELEASE >= 5031
char g_str_def_sh2e[] = "_SH2E";
#endif
char g_str_def_sh1[] = "_SH1";
char g_str_env_shcpu[] = "SHCPU";
char g_str_empty[] = "";
char g_str_dquote[] = "\"";
char g_str_newline[] = "\n";
char g_str_mode_a[] = "a";
char g_str_dash[] = "-";
char g_fmt_ld[] = "%ld";
char g_str_sec_b[] = "B";
char g_str_sec_d[] = "D";
char g_str_sec_c[] = "C";
char g_str_sec_p[] = "P";
char g_str_dot_cmn[] = ".cmn";
char g_str_backslash[] = "\\";
// The C++ driver's variable names, which select_compiler_env_names picks
// in R26 and R28. The native build keeps them in every release.
#if (SHC_RELEASE >= 5026 && SHC_RELEASE < 5031) || !defined(_MSC_VER)
char g_str_shcpp_tmp[] = "SHCPP_TMP";
char g_str_shcpp_lib[] = "SHCPP_LIB";
char g_str_shcpp_inc[] = "SHCPP_INC";
#endif
char g_str_shc_tmp[] = "SHC_TMP";
char g_str_shc_lib[] = "SHC_LIB";
char g_str_shc_inc[] = "SHC_INC";
#if SHC_RELEASE >= 5026 || !defined(_MSC_VER)
char g_str_dot_lpp[] = ".lpp";
#endif
char g_str_dot_lst[] = ".lst";
#if SHC_RELEASE >= 5026
#if SHC_RELEASE >= 5032
char g_fmt_temp_stem[] = "%s%d%s.%d";
#endif
char g_fmt_temp_name[] = "%s%d.%d";

#if SHC_RELEASE >= 5103
char g_str_dollar[] = "$";
char g_str_dollar_g1[] = "$G1";
char g_str_dollar_g0[] = "$G0";
#endif
#endif

static char s_ext_cpp[] = ".cpp";
static char s_ext_cc[] = ".cc";
static char s_ext_upper_c[] = ".C";
static char s_ext_cp[] = ".cp";
static char s_ext_c[] = ".c";
static char s_ext_src[] = ".src";
static char s_str_slash[] = "/";
#if SHC_RELEASE >= 5031
static char s_ext_upper_cc[] = ".CC";
char *g_default_exts[SHCPRM_DEFAULT_EXT_COUNT] = {
    s_ext_cpp, s_ext_cc, s_ext_upper_c, s_ext_cp, s_ext_c};
char *g_cpp_source_exts[SHCPRM_CPP_SOURCE_EXT_COUNT] = {
    s_ext_cpp, s_ext_cc, s_ext_cp, s_ext_upper_cc};
#if SHC_RELEASE >= 5101
int g_logo_shown = 0;
#endif
#else
char *g_default_exts[SHCPRM_DEFAULT_EXT_COUNT] = {s_ext_cpp, s_ext_cc,
                                                  s_ext_upper_c, s_ext_cp};
char *g_c_ext = s_ext_c;
#endif
char *g_asm_src_ext = s_ext_src;

static char s_language_c[] = "C_SH";
static char s_language_cpp[] = "CPP_SH";
static char s_arch_tag[] = "SH";

char *g_object_language_tag_c = s_language_c;
char *g_arch_tag_sh = s_arch_tag;
char *g_object_language_tag_cpp = s_language_cpp;

unsigned short g_show_bitmasks[10] = {
    SHC_LIST_SOURCE,     0xffffU ^ SHC_LIST_SOURCE,
    SHC_LIST_INCLUDE,    0xffffU ^ SHC_LIST_INCLUDE,
    SHC_LIST_EXPANSION,  0xffffU ^ SHC_LIST_EXPANSION,
    SHC_LIST_OBJECT,     0xffffU ^ SHC_LIST_OBJECT,
    SHC_LIST_STATISTICS, 0xffffU ^ SHC_LIST_STATISTICS};

shcprm_include_dir g_default_inc_node = {
    0, g_lib_dir_buf, SHCPRM_ORIGIN_LIBRARY, {0, 0, 0}};
// The default sections, a list in kind order that g_template_cmn's
// section_list points at. Only R10's SHC_SECTION_DEFAULT_8 has a name here, its
// suffix. The later stages name the $G sections by their kind. s_default_def_N
// is the Nth node from the list's tail, counted from 0. The same N names a
// different kind in R10.
#if SHC_RELEASE == 5010
static char s_dollar_eight[] = "$8";
static shc_cmn_section s_default_def_0 = {SHC_SECTION_G1_8, 0, 0,
                                          {0, 0, 0, 0},     0, 0};
static shc_cmn_section s_default_def_1 = {SHC_SECTION_G1, 0, 0,
                                          {0, 0, 0, 0},   0, &s_default_def_0};
static shc_cmn_section s_default_def_2 = {
    SHC_SECTION_G0_8, 0, 0, {0, 0, 0, 0}, 0, &s_default_def_1};
static shc_cmn_section s_default_def_3 = {SHC_SECTION_G0, 0, 0,
                                          {0, 0, 0, 0},   0, &s_default_def_2};
static shc_cmn_section s_default_def_4 = {
    SHC_SECTION_DEFAULT_8, 2, s_dollar_eight,
    {0, 0, 0, 0},          0, &s_default_def_3};
static shc_cmn_section s_default_def_5 = {
    SHC_SECTION_DEFAULT, 0, 0, {0, 0, 0, 0}, 0, &s_default_def_4};
#elif SHC_RELEASE >= 5101
static shc_cmn_section s_default_def_0 = {SHC_SECTION_G1, 0, 0, {0, 0, 0, 0},
                                          {0, 0, 0, 0},   0, 0};
static shc_cmn_section s_default_def_1 = {
    SHC_SECTION_G0, 0, 0, {0, 0, 0, 0}, {0, 0, 0, 0}, 0, &s_default_def_0};
static shc_cmn_section s_default_def_2 = {
    SHC_SECTION_DEFAULT, 0, 0, {0, 0, 0, 0}, {0, 0, 0, 0}, 0, &s_default_def_1};
#else
static shc_cmn_section s_default_def_0 = {SHC_SECTION_G1, 0, 0,
                                          {0, 0, 0, 0},   0, 0};
static shc_cmn_section s_default_def_1 = {SHC_SECTION_G0, 0, 0,
                                          {0, 0, 0, 0},   0, &s_default_def_0};
static shc_cmn_section s_default_def_2 = {
    SHC_SECTION_DEFAULT, 0, 0, {0, 0, 0, 0}, 0, &s_default_def_1};
#endif
struct shc_cmn_cpp_info g_template_cpp_info = {0};

// The compiler's defaults.
shc_cmn_info g_template_cmn = {
    0,                          // src_file
    1,                          // optimize
    SHCPRM_DEFAULT_LIST_FLAGS,  // list_flags, as -show=object,statistics
    SHCPRM_DEFAULT_LIST_WIDTH,  // list_width
    SHCPRM_DEFAULT_LIST_LENGTH, // list_length
    0,                          // list_enabled
    SHCPRM_CODE_OBJECT,         // code_mode, as -code=machinecode
    1,                          // reserved_014
    0,                          // debug_enabled
    SHCPRM_CPU_UNSET,           // cpu
    0,                          // pic
    0,                          // strings_in_data
    0,                          // nested_comments
    0,                          // speed
#if SHC_RELEASE == 5010
    6,                // sec_count
    &s_default_def_5, // section_list
#else
    3,                // sec_count
    &s_default_def_2, // section_list
#endif
    SHC_ENCODING_SHIFT_JIS, // input_encoding
    0,                      // little_endian
    0,                      // division
    0,                      // aggressive
    0,                      // inline_mode
#if SHC_RELEASE >= 5026
    0, // logo
#endif
    SHCPRM_DEFAULT_INLINE_LIMIT,              // inline_limit
    0,                                        // asm_line_directives
    0,                                        // size_flag
    1,                                        // macsave
    0,                                        // fpu_flags
    0,                                        // list_path
    0,                                        // output_path
    0,                                        // macro_options
    0,                                        // max_symbols
    (shc_cmn_sized_str *)&g_default_inc_node, // include_dirs
    0,                                        // preincludes
    g_str_sec_p,                              // sec_program ("P")
    g_str_sec_c,                              // sec_const ("C")
    g_str_sec_d,                              // sec_data ("D")
    g_str_sec_b,                              // sec_bss ("B")
    0,                                        // msg_path
    0,                                        // ila_path
    0,                                        // ilb_path
    0,                                        // sym_path
    0,                                        // swi_path
    0,                                        // int_path
    0,                                        // db1_path
    0,                                        // db2_path
    0,                                        // reg_path
    0,                                        // sua_path
    0,                                        // sub_path
    0,                                        // sud_path
    0,                                        // ofa_path
    0,                                        // ofb_path
    0,                                        // asa_path
    0,                                        // asb_path
    0,                                        // asl_path
    0,                                        // lit_path
    0,                                        // log_path
    0,                                        // label_count
    0,                                        // symbol_count
    0,                                        // initial_symbol_count
    0,                                        // inline_list
    0,                                        // inlasm_list
    0,                                        // switch_positions
    0,                                        // reserved_0c4
    0,                                        // warn_count
    0,                                        // err_count
    0,                                        // source_lines
    0,                                        // total_code_bytes
    {0, 0, 0},                                // reserved_0d8
    0,                                        // extref_count
    0,                                        // extdef_count
    0,                                        // file_tags
    {0},                                      // timestamp
    0,                                        // aux_count
    0,                                        // list_output_path
    0,                                        // phase_mode
    0,                                        // banner_title
    0,                                        // banner_copyright
    0,                                        // driver_flags
    0,                                        // extra_frt
    0,                                        // extra_mdl
    0,                                        // extra_back
    0,                                        // extra_gen
    0,                                        // extra_pep
    0,                                        // extra_assembler
    0,                                        // err_file
    0,                                        // cpp_info
    0,                                        // double_as_float
    0,                                        // extra_reg
    0,                                        // message_all
    0,                                        // align16
    0,                                        // nestinline
    0,                                        // output_encoding
    0,                                        // next_switch_table
    0,                                        // global_reg_mask
    0,                                        // abs16
    0,                                        // loop
    0,                                        // rtnext
#if SHC_RELEASE == 5010
    0, // reserved_157
#elif SHC_RELEASE >= 5031
    0, // fpu_precision
    0, // denormalize
    0, // round_nearest
    0, // cpp_mode
    0, // language
#else
    0,      // fpu_precision
    0,      // denormalize
    0,      // round_nearest
    {0, 0}, // reserved_15a
#endif
    0, // list_bin_path
    0, // info_count
#if SHC_RELEASE >= 5026
    0, // total_inline_nodes
#endif
    0, // search_src_dir
    0, // errorpath
#if SHC_RELEASE >= 5031
    0, // iop_enabled
    0, // dwi_enabled
    0, // iop_path
    0, // dwi_path
#if SHC_RELEASE >= 5032
    0, // temp_id
#endif
#if SHC_RELEASE >= 5101
    0,      // structreg
    0,      // case_mode
    {0, 0}, // pad_17a
#endif
#else
    {0, 0}, // pad_tail
#endif
};

// The delimiters, which g_tok holds with their count. A word ends at any of
// them but '/' and '-'.
#define SHCPRM_DELIMITERS " /=,()-"

// The lexer's state at the start of the line. shcprm_tok_info says what
// each field holds.
shcprm_tok_info g_tok = {
    0,                                      // cur
    0,                                      // len
    0,                                      // lower
    0,                                      // prev
    0,                                      // prev2
    SHCPRM_TOKEN_TEXT,                      // kind
    SHCPRM_SCAN_WORD,                       // mode
    0L,                                     // parsed_num
    s_str_slash,                            // delim_slash ("/")
    g_str_dash,                             // delim_dash ("-")
    0,                                      // subcmd_end_pos
    (short)(sizeof(SHCPRM_DELIMITERS) - 1), // delim_count
    SHCPRM_DELIMITERS,                      // delim_chars
    0,                                      // leading_spaces
    advance_lexer_token,                    // advance_fn
    0,                                      // tok_start_pos
    0,                                      // lex_pos
    0,                                      // token_count
    0,                                      // lex_eof
    0,                                      // was_quoted
    {0, 0, 0}                               // pad_41
};

// The rows' seen flags, two words to a flag. Rows that share a flag count as
// one option. A -size after -speed reports SHCPRM_MSG_SPECIFIED_TWICE, as a
// second -speed would. A flag's second word is 1 inside a list's parentheses.
//
// The PE actions point into a struct made entirely of pointers. Scale the
// index by the host pointer width so each action keeps its target field.
#define SHCPRM_SLOT(i) ((void **)((char *)&g_opt_ptrs + (i) * sizeof(void *)))
#include "shcprm/tables.inc"
#undef SHCPRM_SLOT
