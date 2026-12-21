// All levels of #include share this state. The imported tables describe
// the scanner, literal conversion, and the text printed by this release.
#include "shc_release.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_expr.h"
#include "shcprep_fp.h"
#include "shcprep_io.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_operators.h"
#include "shcprep_output.h"
#include "shcprep_pragma.h"
#include "shcprep_pragma_output.h"
#include "shcprep_request.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

shc_cmn_info *g_cmn_info;
char **g_saved_argv;
int g_phase_state;
short g_started;
int g_brace_depth;
int g_debug_flags;
shcprep_line_tracker g_line_tracker_obj;
shcprep_line_tracker *g_line_tracker;

shc_cmn_info *g_pending_cmn_info;
shc_cmn_info *g_installed_cmn_info;
char *g_cmn_output_path;
shc_file *g_cmn_trailing_fp;
short g_cmn_info_size;
short g_cpp_info_size;
short g_cmn_version_mismatch;

// From R04 on the Windows build sizes these buffers exactly. Before R04
// the original has more room, as the native build does in every release.
#if SHC_VC6
char g_env_dir_buf[SHCPREP_ENV_LIMIT + 1];
char g_fatal_code_buf[8];
char g_page_num_buf[20];
char g_list_line_buf[SHCPREP_LINE_ROOM];
#else
char g_env_dir_buf[400];
char g_fatal_code_buf[16];
char g_page_num_buf[24];
char g_list_line_buf[0x8008];
#endif
short g_page_num_len;
shc_temp_slot g_temp_files[SHCPREP_TEMP_SLOTS];
int g_temp_file_count;
char *g_temp_path_scratch;

#if SHC_RELEASE < 5031 || !defined(_MSC_VER)
char *g_env_inc_name;
char *g_env_tmp_name;
char *g_env_lib_name_c;
char *g_env_lib_name_d;
char *g_env_lib_name_a;
char *g_env_lib_name_b;
#endif

// The eight buffers have fixed positions even in a build that never
// opens the corresponding file. R32 gives the fifth to the .dwi file.
static char s_tkn_io_buf[SHCPREP_BUFFER_SIZE];
static char s_id_io_buf[SHCPREP_BUFFER_SIZE];
static char s_pp_io_buf[SHCPREP_BUFFER_SIZE];
static char s_xref_io_buf[SHCPREP_BUFFER_SIZE];
static char s_spare4_io_buf[SHCPREP_BUFFER_SIZE];
static char s_list_io_buf[SHCPREP_BUFFER_SIZE];
static char s_spare6_io_buf[SHCPREP_BUFFER_SIZE];
static char s_asm_io_buf[SHCPREP_BUFFER_SIZE];

shcprep_stream g_tkn_stream_obj = {0, 0, s_tkn_io_buf, 0};
shcprep_stream g_id_stream_obj = {0, 0, s_id_io_buf, 0};
shcprep_stream g_pp_stream_obj = {0, 0, s_pp_io_buf, 0};
shcprep_stream g_xref_stream_obj = {0, 0, s_xref_io_buf, 0};
#if SHC_RELEASE >= 5031
shcprep_stream g_disp_stream_obj = {0, 0, s_spare4_io_buf, 0};
shcprep_stream *g_disp_stream;
#else
shcprep_stream g_spare4_stream_obj = {0, 0, s_spare4_io_buf, 0};
#endif
shcprep_stream g_list_stream_obj = {0, 0, s_list_io_buf, 0};
shcprep_stream g_spare6_stream_obj = {0, 0, s_spare6_io_buf, 0};
shcprep_stream g_asm_stream_obj = {0, 0, s_asm_io_buf, 0};

shcprep_stream *g_tkn_stream;
shcprep_stream *g_id_stream;
shcprep_stream *g_pp_stream;
shcprep_stream *g_xref_stream;
shcprep_stream *g_list_stream;
shcprep_stream *g_asm_stream;

shcprep_file_context g_file_stack[SHCPREP_MAX_DEPTH + 1];
shcprep_file_context *g_file_stack_base = g_file_stack;
shcprep_file_context *g_cur_file_ctx;
short g_include_depth;
shcprep_reopen_entry g_reopen_stack[SHCPREP_REOPEN_COUNT];
shcprep_reopen_entry *g_reopen_stack_base =
    &g_reopen_stack[SHCPREP_REOPEN_INDEX(SHCPREP_FIRST_SAVED_DEPTH)];
shcprep_reopen_entry *g_cur_reopen;
int g_reopen_depth;
shc_cmn_sized_str *g_preinc_cur;
unsigned char g_preinc_first_flag = 1;

char g_input_line_buf[0x8004];
short g_cur_line_len;
char *g_line_ptr;
char *g_cur_line_buf;
shcprep_line_node g_line_node_head;
int g_total_lines_read;
signed char g_eof_flag;
int g_line_read_status;
shcprep_trigraph_node *g_trigraph_list;
int g_tok_file_id;
int g_tok_line_no;
int g_tok_list_no;

shcprep_token g_tok_buf_a;
shcprep_token g_tok_buf_b;
shcprep_token *g_cur_tok;
shcprep_token *g_prev_tok;
shcprep_token g_saved_tok;
unsigned char g_has_saved_tok;
char *g_inc_hdr_start;
char *g_inc_hdr_end;
short g_inc_hdr_kind;
shcprep_token *g_scan_tok;
char *g_lex_ptr;
unsigned short g_last_tok_attr;
signed char g_cur_char_class;
unsigned char g_lex_mode;
unsigned char g_scan_sub_mode;
signed char g_scan_lookup;
unsigned char g_scan_form;
unsigned char g_rescan_flag;
int g_comment_depth;
int g_comment_newline_flag;
char g_ident_buf[260];
short g_ident_len;
shcprep_symbol *g_lookup_sym;

char *g_num_start;
char *g_num_end;
unsigned char g_num_kind;
unsigned char g_float_flags;
unsigned char g_str_concat_open;
char *g_str_concat_buf;
char *g_str_lit_ptr;
#if SHC_RELEASE >= 5103
int g_str_concat_len;
#else
short g_str_concat_len;
#endif
short g_str_concat_file_no;
unsigned short g_str_concat_line_no;
int g_str_concat_list_no;
unsigned short g_str_concat_attr;
char *g_char_esc_dst;

int g_fp_err_code;
unsigned char g_fp_raw_buf[SHCPREP_FP_LITERAL_BYTES];
char g_fp_endian_buf[SHCPREP_FP_LITERAL_BYTES];
unsigned char g_fp_out_f32[4];
unsigned char g_fp_out_f64[8];
unsigned char g_fp_pack_f32[4];
unsigned char g_fp_pack_f64[8];
unsigned char g_fp_enc_f32[4];
unsigned char g_fp_enc_f64[8];

short g_cond_stack[SHCPREP_COND_LIMIT];
shcprep_if_entry g_if_expr_stack[SHCPREP_IF_LIMIT];
shcprep_if_entry *g_if_expr_sp;
int g_if_expr_top_op;
unsigned char g_if_expr_err;
unsigned char g_if_expr_ovf;

static shcprep_keyword_slot s_kw_pool[100];
shcprep_keyword_slot *g_kw_pool_ptr = s_kw_pool;
shcprep_symbol_bucket *g_sym_hash_table[SHCPREP_HASH_SLOTS];
shcprep_symbol_bucket *g_cur_bucket;
shcprep_symbol *g_cur_sym;
shcprep_symbol *g_found_sym;

shcprep_token g_macro_exp_tok_buf;
shcprep_token *g_macro_tok;
unsigned char g_in_macro_expansion;
int g_exp_one_line;
int g_exp_list_mark;
int g_arg_eof_abort_flag;
short g_func_macro_unexpanded;
unsigned char g_line_overflow_flag;
char g_exp_pool_buf[0x10004];
shcprep_macro_span g_macro_span_obj;
shcprep_macro_span *g_macro_span;
char *g_exp_end_ptr;
shcprep_token g_exp_tok_a;
shcprep_token g_exp_tok_b;
shcprep_token *g_exp_prev_tok;
shcprep_token *g_exp_cur_tok;
char g_exp_work_buf[SHCPREP_EXP_WORK_SIZE];
char g_exp_tok_copy_buf[SHCPREP_EXP_WORK_SIZE];
short g_hide_marker_cnt;
short g_end_markers_enabled;
shcprep_hide_entry g_hide_stack[SHCPREP_HIDE_LIMIT];
char g_macro_arg_buf[SHCPREP_EXP_WORK_SIZE];
char *g_macro_arg_src;
char *g_macro_arg_out;
char *g_comment_newline_ptr;

short g_pragma_section_err;
shcprep_id_node *g_pragma_sym_buckets[SHCPREP_HASH_SLOTS];
shcprep_id_node *g_id_list_head;
shcprep_pragma_name *g_pragma_inline_list;
shcprep_pragma_name *g_pragma_abs16_list;
shcprep_pragma_gbr *g_pragma_gbr_list;
shcprep_pragma_attr *g_pragma_attr_list;
shcprep_pragma_interrupt *g_pragma_interrupt_list;
shcprep_pragma_name *g_pragma_aligndata8_list;
#if SHC_RELEASE >= 5101 && !defined(_MSC_VER)
// The Windows recipes supply the address of this list separately.
shcprep_pragma_name *g_pragma_aligndata32_list;
#endif
shcprep_asm_block *g_asmb_head;
shcprep_asm_block *g_asmb_tail;
int g_asmb_active;
int g_asmb_count;
int g_asmb_size_pos;
int g_asmb_body_len;
shcprep_inline_asm *g_inlasm_list;
shcprep_inline_asm *g_cur_inlasm;
unsigned char g_inlasm_capturing;
int g_inlasm_col_offset;
char *g_inlasm_end_ptr;

shcprep_xref_header g_xref_hdr;
int g_xref_size_pos;
shcprep_xref_node *g_xref_tail;
#if SHC_RELEASE >= 5031
shcprep_disp_header g_disp_hdr;
#endif

char g_pp_line_buf[SHCPREP_LINE_ROOM];
char *g_pp_line_ptr = g_pp_line_buf;
char *g_list_buf_ptr = g_list_line_buf;
char *g_list_spaces = "        ";
#if SHC_RELEASE >= 5104
shcprep_listing_slot g_list_line_no;
#else
short g_list_line_no;
#endif

// The zero initializers keep these globals in VC4's initialized data.
// VC6 puts them in .bss all the same.
short *g_cond_sp = 0;
unsigned char g_cond_skip_state = 0;
shcprep_id_node *g_pragma_sym_tail = 0;
shcprep_id_node *g_pragma_sym_free = 0;
short g_pragma_sym_count = 0;
int g_deferred_nl_cnt = 0;
shcprep_hide_entry *g_hide_sp = 0;
char *g_exp_buf_ptr = 0;
int g_macro_depth = 0;
int g_exp_space_flag = 0;
shcprep_xref_node *g_xref_head = 0;
short g_arg_unexpanded = 0;
shcprep_line_node *g_line_map_cur = 0;
short g_list_page_no = 0;
int g_list_mark_mode = 0;
int g_list_phys_line = 0;
shcprep_symbol_bucket *g_bucket_free_list = 0;
shcprep_symbol *g_macro_free_list = 0;
unsigned char g_unget_tok_flag = 0;
int g_xref_body_bytes = 0;
#if SHC_RELEASE < 5108
char *g_temp_name_buf = 0;
int g_temp_pid_digits = 0;
int g_temp_pid = 0;
int g_temp_seq = 0;
#endif
char g_str_empty[] = "";

char g_str_newline[] = "\n";
char g_str_directive_newline[] = "\n";
char g_str_pp_newline[] = "\n";
#if SHC_RELEASE >= 5031
char g_str_splice_newline[] = "\n";
char g_line_directive[] = "#line ";
char g_include_open[] = "#include \"";
char g_include_close[] = "\"\n";
#endif
char g_str_unknown_file[] = "*******";
char g_str_comment_open[] = "/*";
char g_str_comment_close[] = "*/";
char g_pragma_rec_tag[] = {SHCPREP_PRAGMA_REC_TAG, 0};
char g_str_tn[] = "tn";
char g_str_sp[] = "sp";
char g_str_size[] = "size";
char g_hex_alpha[] = "ABCDEF";
char g_hex_digits[] = "0123456789ABCDEF";

char g_hide_marker[SHCPREP_MARK_LEN + 1] = {(char)SHCPREP_HIDE_MARK_LEAD,
                                            SHCPREP_MARK_TRAIL, 0};
char g_hide_marker_copy[SHCPREP_MARK_LEN + 1] = {(char)SHCPREP_HIDE_MARK_LEAD,
                                                 SHCPREP_MARK_TRAIL, 0};
char g_macro_end_marker[SHCPREP_MARK_LEN + 1] = {(char)SHCPREP_END_MARK_LEAD,
                                                 SHCPREP_MARK_TRAIL, 0};

char g_str_mode_rb[] = "rb";
char g_str_mode_wb[] = "wb";
char g_str_mode_wb_plus[] = "wb+";
char g_str_mode_a[] = "a";
#if SHC_RELEASE >= 5028
char g_str_mode_ab[] = "ab";
#endif
#if SHC_RELEASE >= 5103
char g_str_mode_reopen[] = "rb";
#else
char g_str_mode_reopen[] = "r";
#endif
char g_str_dot_tmp[] = ".tmp";
#if SHC_RELEASE < 5104
char g_fmt_temp_name[] = "%s%d.%d";
#if SHC_RELEASE >= 5032
char g_fmt_temp_stem[] = "%s%d%s.%d";
#endif
#endif
char g_str_shc_tmp[] = "SHC_TMP";
#if SHC_RELEASE < 5031 || !defined(_MSC_VER)
char g_str_shc_inc[] = "SHC_INC";
char g_str_shc_lib[] = "SHC_LIB";
char g_str_shcpp_inc[] = "SHCPP_INC";
char g_str_shcpp_tmp[] = "SHCPP_TMP";
char g_str_shcpp_lib[] = "SHCPP_LIB";
#endif

char g_list_indent_spaces[] = "           ";
#if SHC_RELEASE >= 5031
char g_list_plus[] = "                         +";
char g_list_blank[] = "    ";
char g_list_expanded[] = "  E ";
char g_list_excluded[] = " X  ";
char g_list_pad[] = "     ";
#endif
#if SHC_RELEASE < 5031 && SHC_VC4
char g_page_prefix[] = "PAGE ";
#else
char g_page_prefix[16] = "PAGE ";
#endif
char g_str_two_spaces[] = "  ";
char g_str_space[] = " ";
char g_str_nl_indent[] = "\n  ";
char g_str_line0_sep[] = "(0) : ";
char g_fmt_pct_d[] = "%d";

static char s_language_c[] = "C_SH";
static char s_language_cpp[] = "CPP_SH";
static char s_source_suffix[] = ".src";
static char s_arch_tag[] = "SH";
char *g_object_language_tag_c = s_language_c;
char *g_object_language_tag_cpp = s_language_cpp;
char *g_source_suffix = s_source_suffix;
char *g_arch_tag_sh = s_arch_tag;

// Earlier versions use the final row of g_op_table for '#'.
#if SHC_RELEASE >= 5104
shcprep_op_desc g_hash_op;
#endif

// The literal reader and the converters each have all three infinity
// patterns in big-endian order. Neither uses the 12-byte one.
char g_fp_lit_inf_f32[4] = "\x7f\x80";
char g_fp_lit_inf_f64[8] = "\x7f\xf0";
unsigned char g_fp_lit_inf_ext[12] = {0x7f, 0xff};
unsigned char g_fp_inf_f32[4] = {0x7f, 0x80};
unsigned char g_fp_inf_f64[8] = {0x7f, 0xf0};
unsigned char g_fp_inf_ext[12] = {0x7f, 0xff};

#include "shcprep/tables.inc"
