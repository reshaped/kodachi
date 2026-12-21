// Global working storage, buffered output streams, scanner/keyword/operator
// dispatch tables, shared basic-type descriptors, built-in _builtin_* import
// tables, soft-float power-of-ten tables, and diagnostic/banner strings for
// SHCFRT.
#include "shc_release.h"
#include "shcfrt_ast.h"
#include "shcfrt_debug.h"
#include "shcfrt_disc.h"
#include "shcfrt_emit.h"
#include "shcfrt_fp.h"
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"
#include "shcfrt_macro.h"
#include "shcfrt_parser.h"
#include "shcfrt_pragma.h"
#include "shcfrt_request.h"
#include "shcfrt_sema.h"
#include "shcfrt_sym.h"
#include "shcfrt_token.h"
#include "shcfrt_types.h"

// Private 1024-byte buffers backing g_iobuf_ila..g_iobuf_disc and the static
// 100-entry keyword binding pool backing g_kw_pool_cur.
static char s_ila_io_buf[SHCFRT_BUFFER_SIZE];
static char s_sym_io_buf[SHCFRT_BUFFER_SIZE];
static char s_init_io_buf[SHCFRT_BUFFER_SIZE];
static char s_swi_io_buf[SHCFRT_BUFFER_SIZE];
static char s_tmp_io_buf[SHCFRT_BUFFER_SIZE];
static char s_lst_io_buf[SHCFRT_BUFFER_SIZE];
static char s_dbg_io_buf[SHCFRT_BUFFER_SIZE];
static char s_asl_io_buf[SHCFRT_BUFFER_SIZE];
#if SHC_RELEASE >= 5031
static char s_disc_io_buf[SHCFRT_BUFFER_SIZE];
#endif
static shcfrt_keyword s_kw_pool[100];

unsigned int g_bf_accum;
int g_union_pad_size;
shcfrt_init_frame *g_inbt_top;
unsigned char g_bf_type;
int g_inbt_count;
int g_gap_bytes;
short g_str_len_word;
shcfrt_type g_tmp_basic_type;
#if !SHC_VC6
short g_in_addr_of;
#endif
short g_decl_syntax_err;
unsigned char g_dbg_rec_buf[SHCFRT_DB1_REC_MAX];

short g_ast_emit_count;
unsigned char g_fp_enc_f64_out[8];
unsigned char g_fp_enc_f32_out[4];
unsigned char g_fp_work_buf[12];
unsigned char g_fp_ret_buf[12];
unsigned char g_enc_float_buf[4];
unsigned char g_enc_double_buf[8];
unsigned char g_fp_out_f32[4];
unsigned char g_fp_out_f64[8];
char g_ident_trunc_buf[32];
// The originals of R04 and later have shorter slots for these buffers. This
// arm and each like it below give the VC6 builds those sizes.
#if SHC_VC6
char g_diag_str_buf[0x8002];
#else
char g_diag_str_buf[0x8028];
#endif

shcfrt_switch_table *g_switch_stack[SHCFRT_SWITCH_STACK_SIZE];
int g_impl_fn_had_global;
void *g_cur_switch_tbl;
#if SHC_VC6
char g_arg_idx_buf[12];
#else
char g_arg_idx_buf[16];
#endif
int g_paren_ident_flag;
shcfrt_sym *g_impl_fn_local_sym;
shcfrt_sym *g_impl_fn_global_sym;
short g_const_eval_sp;
shcfrt_expr *g_const_eval_stack[SHCFRT_CONST_STACK_DEPTH];

shcfrt_binding *g_last_sym;
shcfrt_symbol_bucket *g_cur_bucket;
shcfrt_binding *g_found_sym;
shcfrt_binding *g_cur_sym;
shcfrt_token g_exp_tok_b;
char *g_macro_arg_out;
char *g_macro_arg_src;
int g_exp_if_mode;
int g_arg_eof_abort_flag;
#if SHC_VC6
char g_exp_tok_copy_buf[0x10004];
char g_macro_arg_buf[0x10004];
#else
char g_exp_tok_copy_buf[0x10008];
char g_macro_arg_buf[0x10008];
#endif
char g_exp_work_buf[0x10004];
shcfrt_token *g_exp_cur_tok;
shcfrt_token g_exp_tok_a;
char *g_exp_saved_line_ptr;
#if !SHC_VC6
#if SHC_RELEASE == 5010
short g_inline_node_cnt;
#else
unsigned short g_inline_node_cnt;
#endif
#endif
int g_inline_func_offset;
shcfrt_inline_pragma *g_cur_inline_pragma;
// The originals of R04 and later place g_list_line_no with listing_output.c's
// data, so the VC6 builds define it there.
#if !SHC_VC6
short g_list_line_no;
#endif
#if SHC_VC6
char g_lst_line_buf[0x8002];
char g_fatal_code_buf[12];
#else
char g_lst_line_buf[0x8008];
char g_fatal_code_buf[16];
#endif
shcfrt_expr *g_ast_free_tail;
shcfrt_expr *g_ast_pool_head;
int g_ast_node_size;
int g_temp_file_count;
shc_temp_slot g_temp_files[SHCFRT_TEMP_SLOTS];
char *g_cur_temp_path;
shc_cmn_info *g_pending_cmn_info;
short g_page_num_len;
#if SHC_VC6
char g_page_num_buf[20];
#else
char g_page_num_buf[24];
#endif
#if SHC_VC6
// This holds SHCFRT_TMP_DIR_LIMIT bytes of directory and a NUL.
char g_env_dir_buf[0xe4];
#else
char g_env_dir_buf[456];
#endif
shcfrt_line_node g_line_node_head;
int g_tok_file_id;
int g_tok_line_no;
int g_tok_list_no;
char g_exp_pool_buf[0x10004];
int g_arg_multiline_flag;
shcfrt_hide_entry g_hide_stack[SHCFRT_HIDE_LIMIT];
int g_fp_err_code;
int g_line_read_status;
short g_cond_stack[SHCFRT_COND_LIMIT];
shcfrt_sym *g_cur_dbg_sym;
unsigned char g_in_macro_expansion;
unsigned char g_kw_suppress_flag;
shcfrt_sym *g_cur_func_sym;
signed char g_scan_macro_mode;
short g_unused_init_flag;
short g_min_dbg_sym_no;
int g_block_level;
shc_cmn_info *g_cmn_info;
shcfrt_stream *g_buf_tmp;
char *g_str_lit_buf;
short g_hide_marker_cnt;
char *g_str_lit_ptr;
int g_total_lines_read;
signed char g_cur_char_class;
int g_phase_stage;
shcfrt_inline_asm *g_inlasm_list;
shcfrt_stream *g_buf_sym;
// The native build and the VC6 builds define the DISC state here. The other
// builds of R31 and later use the original's uninitialized storage for it.
#if SHC_RELEASE >= 5031 && (!defined(_MSC_VER) || SHC_VC6)
shcfrt_stream *g_disc_stream;
shcfrt_disc_tag *g_disc_pending_tags;
shcfrt_include_entry *g_include_log_head;
shcfrt_include_entry *g_include_log_tail;
short g_include_log_count;
short g_disc_symbol_count;
long g_disc_flags_offset;
long g_disc_count_offset;
#endif
shcfrt_file_context *g_cur_file_ctx;
shcfrt_global_register *g_pragma_greg_list;
short g_builtin_asm_sym_no;
int g_neg_sym_id;
int g_asmb_count;
unsigned char g_inlasm_capturing;
signed char g_eof_flag;
short g_str_file_no;
shcfrt_asm_block *g_asmb_tail;
shcfrt_stream *g_db1_stream;
shcfrt_stream *g_asm_out_buf;
short g_func_count;
shcfrt_inline_pragma *g_pragma_func_inline_list;
shcfrt_stream *g_init_stream;
int g_debug_flags;
int g_asmb_body_len;
shcfrt_token g_tok_buf_0;
shcfrt_token g_tok_buf_1;
signed char g_dps_file_emitted;
short g_trapa_svc_sym_no;
char **g_drv_argv;
unsigned char g_float_flags;
char *g_lex_ptr;
int g_asmb_size_pos;
unsigned char g_expr_err_flags;
shcfrt_token *g_macro_tok;
char g_ident_buf[260];
short g_switch_id_seq;
int g_str_col_no;
shcfrt_token *g_scan_tok;
shcfrt_token *g_peek_tok;
short g_ident_len;
int g_comment_depth;
shcfrt_asm_block *g_asmb_head;
shcfrt_token *g_cur_tok;
shcfrt_token g_saved_tok;
shcfrt_pragma_interrupt *g_pragma_intr_list;
shcfrt_pragma_name *g_pragma_abs16_list;
unsigned char g_has_saved_tok;
signed char g_dps_end_emitted;
int g_asmb_active;
unsigned char g_leaf_func_flag;
shcfrt_pragma_name *g_pragma_align8_list;
#if SHC_RELEASE >= 5101
shcfrt_pragma_name *g_pragma_align32_list;
#if SHC_RELEASE >= 5103
unsigned char g_section_allow_dollar;
#endif
#endif
unsigned char g_lex_mode;
char g_tok_buf[0x10004];
char *g_line_ptr;
unsigned short g_str_line_no;
shcfrt_pragma_gbr *g_pragma_gbr_list;
shcfrt_pragma_attr *g_pragma_attr_list;
unsigned char g_rescan_flag;
unsigned char g_num_kind;
char *g_num_end;
shcfrt_stream *g_buf_swi;
unsigned char g_macro_origin_flag;
unsigned char g_cur_func_flags;
shc_cmn_sized_str *g_preinc_cur;
short g_cur_secno;
char *g_cur_line_buf;
char *g_inlasm_end_ptr;
#if SHC_RELEASE >= 5101
int g_str_lit_len;
#else
short g_str_lit_len;
#endif
unsigned char g_scan_sub_mode;
shcfrt_stream *g_buf_ila;
int g_scope_sym_heads[SHCFRT_SCOPE_HEAD_SLOTS];
int g_inlasm_skip_cnt;
char *g_inc_hdr_end;
short g_inc_hdr_kind;
char *g_tok_buf_ptr;
shcfrt_type *g_intr_func_type;
int g_reopen_flag;
char g_input_line_buf[0x8004];
char *g_inc_hdr_start;
char *g_char_esc_dst;
char *g_num_start;
shcfrt_stream *g_lst_stream;
shcfrt_inline_asm *g_cur_inlasm;
shcfrt_reopen_entry *g_cur_reopen;
shcfrt_if_entry g_if_expr_stack[SHCFRT_IF_LIMIT];
shcfrt_if_entry *g_if_expr_sp;
unsigned char g_if_expr_ovf;
int g_if_expr_top_op;
unsigned char g_if_expr_err;
short g_include_depth;
shcfrt_scope_frame g_scope_pool[SHCFRT_SCOPE_POOL_SIZE];
shcfrt_file_context g_root_file_ctx[SHCFRT_INCLUDE_STACK_SIZE];
short g_block_child_pool[SHCFRT_BLOCK_CHILD_SLOTS];
shcfrt_reopen_entry g_reopen_stack[SHCFRT_REOPEN_STACK_SIZE];
shcfrt_symbol_bucket *g_sym_hash_tbl[SHCFRT_SYM_BUCKETS];
shcfrt_string_node *g_str_hash_tbl[SHCFRT_STRING_BUCKETS];
shcfrt_token g_macro_tok_storage;
signed char g_for_nest_depth;
signed char g_continue_nest_depth;
short g_switch_count;
signed char g_ctrl_nest_depth;
signed char g_break_nest_depth;
shcfrt_type *g_bf_type_blk;
#if SHC_RELEASE >= 5026
char *g_env_lib_name3;
char *g_env_lib_name4;
#if SHC_RELEASE < 5031 || !defined(_MSC_VER)
char *g_env_tmp_name;
#endif
char *g_env_lib_name;
char *g_env_lib_name2;
char *g_env_inc_name;
#endif
char *g_cmn_path;
shc_file *g_cmn_trailing_fp;
shc_cmn_info *g_installed_cmn_info;
short g_cmn_version_mismatch;
short g_cpp_info_size;
short g_cmn_info_size;
shcfrt_expr *g_ast_cursor;
shcfrt_ast_oom_fn g_ast_oom_cb;
int g_ast_depth;
shcfrt_expr *g_ast_tmp_parent;
shcfrt_expr **g_ast_cursor_stack;

unsigned char g_il_tag_init_start = 0xe8;
unsigned char g_il_tag_init_end = 0xf0;
unsigned char g_il_tag_zero_pad = 0xe0;
unsigned char g_bf_cont_flag = 0;
unsigned char g_union_pad_flag = 0;
unsigned char g_il_tag_str_lit = 0x98;
#if SHC_RELEASE >= 5031
int g_after_zero_pad = 1;
#endif
int g_dummy_sym_seq = 0;

unsigned char g_preinc_first_flag = 1;
#if SHC_RELEASE >= 5103
char g_open_mode_r[] = "rb";
#else
char g_open_mode_r[] = "r";
#endif
char g_empty_str[] = "";
signed char g_arr_dim_hdr1 = 0;
signed char g_arr_dim_hdr2 = 0;
signed char g_arr_dim_hdr3 = 0;
unsigned char *g_dbg_rec_ptr = g_dbg_rec_buf;

shcfrt_file_context *g_file_stack_base = &g_root_file_ctx[0];
// The reopen table starts at the entry for include depth 2. R04 and later
// index it by depth - 2, the earlier releases by depth.
#if SHC_RELEASE >= 5104
shcfrt_reopen_entry *g_reopen_stack_base = &g_reopen_stack[0];
#else
shcfrt_reopen_entry *g_reopen_stack_base = &g_reopen_stack[2];
#endif
shcfrt_symbol_bucket *g_bucket_free_list = 0;
shcfrt_macro *g_macro_free = 0;
shcfrt_keyword *g_kw_pool_cur = &s_kw_pool[0];
shcfrt_sym *g_local_sym_free = 0;
shcfrt_sym *g_local_tail = 0;
shcfrt_sym *g_local_sym_head = 0;
shcfrt_sym *g_local_sym_pool = 0;
shcfrt_sym *g_global_free = 0;
shcfrt_sym *g_global_tail = 0;
shcfrt_sym *g_gbl_sym_head = 0;
shcfrt_sym *g_gbl_sym_pool = 0;
shcfrt_label_sym *g_label_free = 0;
shcfrt_label_sym *g_label_list = 0;
short g_label_cnt = 0;
shcfrt_scope_frame *g_block_cur = &g_scope_pool[0];
shcfrt_scope_frame *g_scope_pool_ref = &g_scope_pool[0];
short *g_scope_saved_ptr = &g_block_child_pool[0];

char g_fp_trunc_f32[4] = {0x7f, (char)0x80};
char g_fp_trunc_f64[8] = {0x7f, (char)0xf0};
unsigned char g_fp_trunc_ext[12] = {0x7f, 0xff};
unsigned char g_fp_inf_f32[4] = {0x7f, 0x80};
unsigned char g_fp_inf_f64[8] = {0x7f, 0xf0};
unsigned char g_fp_inf_ext[12] = {0x7f, 0xff};

shcfrt_stream g_iobuf_ila = {0, 0, s_ila_io_buf, 0};
shcfrt_stream g_iobuf_sym = {0, 0, s_sym_io_buf, 0};
shcfrt_stream g_iobuf_init = {0, 0, s_init_io_buf, 0};
shcfrt_stream g_iobuf_swi = {0, 0, s_swi_io_buf, 0};
shcfrt_stream g_iobuf_tmp = {0, 0, s_tmp_io_buf, 0};
shcfrt_stream g_iobuf_lst = {0, 0, s_lst_io_buf, 0};
shcfrt_stream g_iobuf_dbg = {0, 0, s_dbg_io_buf, 0};
shcfrt_stream g_iobuf_asl = {0, 0, s_asl_io_buf, 0};
#if SHC_RELEASE >= 5031
shcfrt_stream g_iobuf_disc = {0, 0, s_disc_io_buf, 0};
#endif
char g_str_newline[] = "\n";
char g_str_mode_wbp[] = "wb+";
char g_str_mode_wb[] = "wb";
char g_hex_digits[16] = {'0', '1', '2', '3', '4', '5', '6', '7',
                         '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
int g_expr_dump_depth = 1;
int g_expr_dump_sibling[SHCFRT_EXPR_DUMP_DEPTHS] = {1, 1, 1, 1, 1, 1,
                                                    1, 1, 1, 1, 1};
unsigned char g_unget_tok_flag = 0;
short g_db1_magic_1001 = 4097;
short g_db1_zero_word = 0;
char g_hex_alpha[6] = {'A', 'B', 'C', 'D', 'E', 'F'};

short g_switch_stack_sp = 0;
short *g_cond_sp = 0;
unsigned char g_cond_skip_state = 0;
char g_tn_kw_str[] = "tn";
char g_sp_kw_str[] = "sp";

// From R31 on, g_static_btyp_pool includes a second descriptor for char, short,
// int, and long spelled explicitly signed.
#if SHC_VC4 || SHC_VC6
#define BASIC_TYPE_TAIL 0
#else
#define BASIC_TYPE_TAIL {0}, {0}, {0}, 0, {0, 0, 0}
#endif
#if SHC_RELEASE >= 5031
#define STATIC_TYPE(flags, code) {flags, code, -1, 0, BASIC_TYPE_TAIL}
#else
#define STATIC_TYPE(flags, code) {flags, code, -1, BASIC_TYPE_TAIL}
#endif

#include "shcfrt/tables.inc"

shcfrt_static_btyp g_dummy_type_blk = STATIC_TYPE(0, 0x10);
#undef STATIC_TYPE
#undef BASIC_TYPE_TAIL

char g_hide_marker_copy[] = "\xff\x7f";
shcfrt_hide_entry *g_hide_sp = 0;
char *g_exp_buf_ptr = 0;
int g_macro_depth = 0;
int g_exp_space_flag = 0;
char g_str_space[] = " ";
int g_inline_track_state = 0;
shcfrt_expr *g_cur_func_ast = 0;
char g_size_kw_str[] = "size";
shcfrt_line_node *g_line_map_cur = 0;

short g_list_page_no = 0;
char *g_lst_buf_ptr = g_lst_line_buf;
int g_lst_mark_mode = 0;
int g_lst_phys_line = 0;
char *g_lst_spaces = "        ";
char g_list_indent_spaces[] = "           ";
char g_str_line0_sep[] = "(0) : ";
char g_str_nl_indent[] = "\n  ";
char g_fmt_pct_d[] = "%d";

#if SHC_RELEASE <= 5104
char *g_temp_name_buf = 0;
int g_temp_pid = 0;
#endif
char g_ext_tmp[] = ".tmp";
// R10 holds the variable's name in an array. Later releases point
// g_env_tmp_name at it.
#if SHC_RELEASE == 5010
char g_env_tmp_name[] = "SHC_TMP";
#else
char g_str_shc_tmp[] = "SHC_TMP";
#endif
char g_mode_rb[] = "rb";
#if SHC_RELEASE >= 5031
char g_page_prefix[12] = "PAGE ";
#if SHC_RELEASE >= 5032 && SHC_RELEASE < 5104
char g_fmt_tmp_id[] = "%s%d%s.%d";
#endif
#else
char g_page_prefix[] = "PAGE ";
#endif
char g_str_two_spaces[] = "  ";

#if SHC_RELEASE >= 5026
#if SHC_RELEASE <= 5104
int g_temp_pid_digits = 0;
#endif
int g_temp_seq = 0;
#if SHC_RELEASE < 5104
char g_fmt_tmp_name[] = "%s%d.%d";
#endif
#if SHC_RELEASE < 5031 || !defined(_MSC_VER)
char g_str_shcpp_tmp[] = "SHCPP_TMP";
char g_str_shcpp_lib[] = "SHCPP_LIB";
char g_str_shcpp_inc[] = "SHCPP_INC";
char g_str_shc_lib[] = "SHC_LIB";
char g_str_shc_inc[] = "SHC_INC";
#endif
#endif

static char s_language_c[] = "C_SH";
static char s_language_cpp[] = "CPP_SH";
static char s_source_suffix[] = ".src";
static char s_arch_tag[] = "SH";

char *g_object_language_tag_c = s_language_c;
char *g_source_suffix = s_source_suffix;
char *g_arch_tag_sh = s_arch_tag;
char *g_object_language_tag_cpp = s_language_cpp;
