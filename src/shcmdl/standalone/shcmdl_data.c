// The definitions of SHCMDL's globals, tables and strings, which its headers
// declare. Each table indexed by IL operator has an entry for every code,
// unused ones included.
#include <setjmp.h>

#include "shc_release.h"
#include "shcmdl_driver.h"
#include "shcmdl_fp.h"

#if SHC_RELEASE >= 5026
const double g_node_alloc_decay = 0.9;
#endif

#include "shcmdl/tables.inc"

char g_mode_wb[] = "wb";
char g_mode_rbp[] = "rb+";
char g_mode_rb[] = "rb";
char g_mode_ab[] = "ab";
char g_mode_wbp[] = "wb+";
char g_empty_str[] = "";
char g_fmt_pct_d[] = "%d";
char g_str_space[] = " ";
char g_str_line0_sep[] = "(0) : ";
char g_str_nl_indent[] = "\n  ";
#if SHC_RELEASE < 5031
char g_str_shcpp_tmp[] = "SHCPP_TMP";
char g_str_shcpp_lib[] = "SHCPP_LIB";
char g_str_shcpp_inc[] = "SHCPP_INC";
#endif
char g_str_shc_tmp[] = "SHC_TMP";
#if SHC_RELEASE < 5031
char g_str_shc_lib[] = "SHC_LIB";
char g_str_shc_inc[] = "SHC_INC";
#endif
char g_ext_tmp[] = ".tmp";
#if SHC_RELEASE < 5104
char g_fmt_tmp_name[] = "%s%d.%d";
#if SHC_RELEASE >= 5032
char g_fmt_tmp_id[] = "%s%d%s.%d";
#endif
#endif

index_type_range g_index_type_ranges[INDEX_TYPE_COUNT] = {
    {TY_CHAR, 127, -128},
    {TY_UCHAR, 255, 0},
    {TY_SHORT, 32767, -32768},
    {TY_USHORT, 65535, 0}};

// g_convert_table's rows, one for each class a constant converts from.
static shcmdl_convert_fn s_conv_from_int[6] = {
    0, 0, convert_int_to_float, convert_int_to_double, convert_int_to_ldouble,
    0};

static shcmdl_convert_fn s_conv_from_uint[6] = {0,
                                                0,
                                                convert_uint_to_float,
                                                convert_uint_to_double,
                                                convert_uint_to_ldouble,
                                                0};

static shcmdl_convert_fn s_conv_from_float[6] = {
    convert_float_to_int,    convert_float_to_uint,    0,
    convert_float_to_double, convert_float_to_ldouble, 0};

static shcmdl_convert_fn s_conv_from_double[6] = {
    convert_double_to_int,     convert_double_to_uint,
    convert_double_to_float,   0,
    convert_double_to_ldouble, 0};

static shcmdl_convert_fn s_conv_from_ldouble[6] = {convert_ldouble_to_int,
                                                   convert_ldouble_to_uint,
                                                   convert_ldouble_to_float,
                                                   convert_ldouble_to_double,
                                                   0,
                                                   0};

shcmdl_convert_fn *g_convert_table[5] = {s_conv_from_int, s_conv_from_uint,
                                         s_conv_from_float, s_conv_from_double,
                                         s_conv_from_ldouble};

// g_fold_op_table's rows, one for each operator that folds.
static shcmdl_fold_fn s_fold_neg[6] = {
    (shcmdl_fold_fn)fold_int_neg,     (shcmdl_fold_fn)fold_neg_unsigned,
    (shcmdl_fold_fn)fold_neg_float,   (shcmdl_fold_fn)fold_neg_double,
    (shcmdl_fold_fn)fold_neg_ldouble, 0};

static shcmdl_fold_fn s_fold_not[6] = {
    (shcmdl_fold_fn)fold_int_not,      (shcmdl_fold_fn)fold_lnot_unsigned,
    (shcmdl_fold_fn)fold_lnot_float,   (shcmdl_fold_fn)fold_lnot_double,
    (shcmdl_fold_fn)fold_lnot_ldouble, 0};

static shcmdl_fold_fn s_fold_cmpl[2] = {(shcmdl_fold_fn)fold_int_cmpl,
                                        (shcmdl_fold_fn)fold_bnot_unsigned};

static shcmdl_fold_fn s_fold_add[6] = {
    (shcmdl_fold_fn)fold_int_add,     (shcmdl_fold_fn)fold_add_unsigned,
    (shcmdl_fold_fn)fold_add_float,   (shcmdl_fold_fn)fold_add_double,
    (shcmdl_fold_fn)fold_add_ldouble, 0};

static shcmdl_fold_fn s_fold_sub[6] = {
    (shcmdl_fold_fn)fold_int_sub,     (shcmdl_fold_fn)fold_sub_unsigned,
    (shcmdl_fold_fn)fold_sub_float,   (shcmdl_fold_fn)fold_sub_double,
    (shcmdl_fold_fn)fold_sub_ldouble, 0};

static shcmdl_fold_fn s_fold_mul[6] = {
    (shcmdl_fold_fn)fold_int_mul,     (shcmdl_fold_fn)fold_mul_unsigned,
    (shcmdl_fold_fn)fold_mul_float,   (shcmdl_fold_fn)fold_mul_double,
    (shcmdl_fold_fn)fold_mul_ldouble, 0};

static shcmdl_fold_fn s_fold_div[6] = {
    (shcmdl_fold_fn)fold_int_div,     (shcmdl_fold_fn)fold_div_unsigned,
    (shcmdl_fold_fn)fold_div_float,   (shcmdl_fold_fn)fold_div_double,
    (shcmdl_fold_fn)fold_div_ldouble, 0};

static shcmdl_fold_fn s_fold_mod[2] = {(shcmdl_fold_fn)fold_int_mod,
                                       (shcmdl_fold_fn)fold_mod_unsigned};

static shcmdl_fold_fn s_fold_shl[2] = {(shcmdl_fold_fn)fold_shl_signed,
                                       (shcmdl_fold_fn)fold_shl_unsigned};

static shcmdl_fold_fn s_fold_shr[2] = {(shcmdl_fold_fn)fold_shr_signed,
                                       (shcmdl_fold_fn)fold_shr_unsigned};

static shcmdl_fold_fn s_fold_and[2] = {(shcmdl_fold_fn)fold_and_signed,
                                       (shcmdl_fold_fn)fold_and_unsigned};

static shcmdl_fold_fn s_fold_xor[2] = {(shcmdl_fold_fn)fold_xor_signed,
                                       (shcmdl_fold_fn)fold_xor_unsigned};

static shcmdl_fold_fn s_fold_or[2] = {(shcmdl_fold_fn)fold_or_signed,
                                      (shcmdl_fold_fn)fold_or_unsigned};

static shcmdl_fold_fn s_fold_eq[6] = {
    (shcmdl_fold_fn)fold_int_eq,         (shcmdl_fold_fn)fold_eq_unsigned,
    (shcmdl_fold_fn)fold_float_eq,       (shcmdl_fold_fn)fold_double_eq,
    (shcmdl_fold_fn)fold_long_double_eq, 0};

static shcmdl_fold_fn s_fold_ne[6] = {
    (shcmdl_fold_fn)fold_int_ne,         (shcmdl_fold_fn)fold_ne_unsigned,
    (shcmdl_fold_fn)fold_float_ne,       (shcmdl_fold_fn)fold_double_ne,
    (shcmdl_fold_fn)fold_long_double_ne, 0};

static shcmdl_fold_fn s_fold_lt[6] = {
    (shcmdl_fold_fn)fold_int_lt,         (shcmdl_fold_fn)fold_lt_unsigned,
    (shcmdl_fold_fn)fold_float_lt,       (shcmdl_fold_fn)fold_double_lt,
    (shcmdl_fold_fn)fold_long_double_lt, 0};

static shcmdl_fold_fn s_fold_le[6] = {
    (shcmdl_fold_fn)fold_int_le,         (shcmdl_fold_fn)fold_le_unsigned,
    (shcmdl_fold_fn)fold_float_le,       (shcmdl_fold_fn)fold_double_le,
    (shcmdl_fold_fn)fold_long_double_le, 0};

static shcmdl_fold_fn s_fold_gt[6] = {
    (shcmdl_fold_fn)fold_int_gt,         (shcmdl_fold_fn)fold_gt_unsigned,
    (shcmdl_fold_fn)fold_float_gt,       (shcmdl_fold_fn)fold_double_gt,
    (shcmdl_fold_fn)fold_long_double_gt, 0};

static shcmdl_fold_fn s_fold_ge[6] = {
    (shcmdl_fold_fn)fold_ge_signed,      (shcmdl_fold_fn)fold_ge_unsigned,
    (shcmdl_fold_fn)fold_float_ge,       (shcmdl_fold_fn)fold_double_ge,
    (shcmdl_fold_fn)fold_long_double_ge, 0};

shcmdl_fold_fn *g_fold_op_table[IL_OP_CODES] = {
    0,          0,          0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    0,          s_fold_neg, 0,          0,           0,          0,
    0,          0,          s_fold_not, s_fold_cmpl, 0,          0,
    0,          0,          0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    0,          0,          0,          0,           s_fold_add, s_fold_sub,
    0,          0,          s_fold_mul, 0,           s_fold_div, s_fold_mod,
    s_fold_shl, s_fold_shr, 0,          0,           s_fold_and, s_fold_xor,
    s_fold_or,  0,          0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    s_fold_eq,  s_fold_ne,  0,          0,           s_fold_lt,  s_fold_le,
    s_fold_gt,  s_fold_ge,  0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    0,          0,          0,          0,           0,          0,
    0,          0};

shcmdl_pattern_rule g_pattern_rules[IL_OP_CODES] = {0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    simplify_cast,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    simplify_negate,
                                                    0,
                                                    0,
                                                    simplify_deref_address,
                                                    simplify_deref_address,
                                                    0,
                                                    0,
                                                    simplify_not,
                                                    simplify_negate,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    postfix_to_prefix_incdec,
                                                    postfix_to_prefix_incdec,
                                                    0,
                                                    0,
                                                    simplify_add,
                                                    simplify_sub,
                                                    0,
                                                    0,
                                                    simplify_mul,
                                                    0,
                                                    simplify_div,
                                                    simplify_mod,
                                                    simplify_shift,
                                                    simplify_shift,
                                                    0,
                                                    0,
                                                    simplify_bitand_bitor,
                                                    simplify_bitxor,
                                                    simplify_bitand_bitor,
                                                    0,
                                                    simplify_add_sub_assign,
                                                    simplify_add_sub_assign,
                                                    0,
                                                    0,
                                                    simplify_mul_assign,
                                                    0,
                                                    simplify_div_assign,
                                                    simplify_mod_assign,
                                                    simplify_shift_assign,
                                                    simplify_shift_assign,
                                                    0,
                                                    0,
                                                    simplify_and_or_assign,
                                                    simplify_xor_assign,
                                                    simplify_and_or_assign,
                                                    simplify_self_assign,
                                                    simplify_equality,
                                                    simplify_equality,
                                                    0,
                                                    0,
                                                    simplify_relational,
                                                    simplify_relational,
                                                    simplify_relational,
                                                    simplify_relational,
                                                    simplify_logical_and_or,
                                                    simplify_logical_and_or,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    0,
                                                    simplify_conditional};

unsigned int g_pow2_table[32] = {
    0x00000001U, 0x00000002U, 0x00000004U, 0x00000008U, 0x00000010U,
    0x00000020U, 0x00000040U, 0x00000080U, 0x00000100U, 0x00000200U,
    0x00000400U, 0x00000800U, 0x00001000U, 0x00002000U, 0x00004000U,
    0x00008000U, 0x00010000U, 0x00020000U, 0x00040000U, 0x00080000U,
    0x00100000U, 0x00200000U, 0x00400000U, 0x00800000U, 0x01000000U,
    0x02000000U, 0x04000000U, 0x08000000U, 0x10000000U, 0x20000000U,
    0x40000000U, 0x80000000U};

struct shcmdl_pool_bucket *g_pool_size_list = 0;
int g_iv_reduced_count = 0;
int g_iv_tested_count = 0;
node_list *g_iv_copy_list = 0;

#if SHC_RELEASE <= 5104
char *g_temp_name_buf = 0;
int g_temp_pid_digits = 0;
int g_temp_pid = 0;
#endif
int g_temp_seq = 0;

int g_leaf_cond_depth = 0;
node_cell *g_call_list_tail = 0;
short g_tree_dump_more[SHCMDL_TREE_DUMP_DEPTH];

int g_node_pool_count = 0;
void *g_node_pool_ptrs[SHCMDL_NODE_POOL_MAX_BLOCKS];

bblock *g_iv_cur_block = 0;
int g_test_replace_ok = 0;
char g_file_name_buf[SHCMDL_FILE_NAME_BUF_SIZE];
int g_switch_depth = 0;
short g_switch_number_stack[INLINE_SWITCH_STACK_SIZE];
shc_cmn_info *g_pending_cmn_info = 0;
#if SHC_RELEASE >= 5104
// In the originals of R04 on, g_temp_file_count follows these 12 bytes. They
// hold any int in decimal.
char g_fatal_code_buf[12];
#else
char g_fatal_code_buf[16];
#endif
#if SHC_RELEASE >= 5101
char g_env_dir_buf[SHCMDL_DIR_LIMIT + 1];
#else
// Every earlier SHCMDL_DIR_LIMIT and its NUL fit in 132 bytes.
char g_env_dir_buf[132];
#endif
int g_temp_file_count = 0;
#if SHC_RELEASE >= 5104
// The originals of R04 on keep ten slots, of which open_temp_file fills
// SHC_TEMP_FILE_SLOTS at most.
shc_temp_slot g_temp_files[10];
#else
shc_temp_slot g_temp_files[16];
#endif
char *g_cur_temp_path = 0;

short g_inline_continue_label = 0;
il_node *g_inline_loop = 0;
struct inline_map_entry *g_inline_block_map[INLINE_MAP_BUCKETS];
int g_inline_new_symbols = 0;
struct inline_group *g_inline_call_list = 0;
int g_inline_new_labels = 0;
union inline_flags g_inline_flags = {0};
unsigned char g_inline_scopes_changed = 0;
short g_symbol_limit = 0;
short g_saved_symbol_count = 0;
short g_saved_label_count = 0;
#if SHC_RELEASE >= 5104
struct shcmdl_saved_inline g_saved_inline = {0, 0};
#else
struct inline_group *g_inline_groups = 0;
short g_saved_switch_count = 0;
#endif
struct inline_map_entry *g_inline_symbol_map[INLINE_MAP_BUCKETS];
int g_inline_pass = 0;
struct inline_call *g_inline_candidates_tail = 0;
int g_inline_cond_depth = 0;

iv_entry g_iv_table[IV_TABLE_SIZE];
short g_iv_negated_count = 0;
int g_merge_match_depth = 0;
int g_merge_pair_count = 0;
ident_block_rec *g_identical_block_buckets[MERGE_BUCKETS];
succ_group *g_successor_groups[MERGE_BUCKETS];
char g_merge_whole_blocks = 0;
short g_merge_id = 0;
common_tail_rec *g_common_tail_buckets[MERGE_BUCKETS];
short g_spec_sym1 = 0;
short g_spec_sym2 = 0;
short g_spec_index_sym = 0;
int g_dump_line_info = 0;

const_data *g_mem_object_lists[MEMORY_BUCKETS];
lreg *g_lreg_table[LREG_TABLE_SLOTS];
lreg *g_lreg_list = 0;
int g_float_reg_count = 0;
lreg *g_candidate_list_tail = 0;
const_data *g_cmnexp_hash[CMNEXP_BUCKETS];
int g_float_arg_reg_limit = 0;
int g_mem_lreg_count = 0;
int g_next_pp = 0;
int g_next_expp = 0;
#if SHC_RELEASE >= 5026
unsigned char *g_preg_map_double = 0;
#endif
unsigned char *g_preg_map_general = 0;
noalloc_leaf *g_noalloc_leaf_regs = 0;
bblock *g_regalloc_block = 0;
int g_next_lregno = 0;
int g_int_reg_count = 0;
const_data *g_const_data_list = 0;
int g_float_arg_regs = 0;
mem_freq *g_mem_freq_list = 0;
int g_regalloc_phase = 0;
unsigned char *g_preg_map_float = 0;
int g_lreg_count = 0;
node_cell *g_call_list = 0;
lifetbl *g_lifehash_buckets[LIFE_BUCKETS];

lreg *g_current_lreg = 0;
reassoc_term *g_term_list = 0;
unsigned int g_reassoc_side_effect = 0;
il_node *g_released_nodes = 0;
int g_negation_count = 0;
char g_at_first_web_record = 0;
shcmdl_leafed_symbol *g_leafed_symbols = 0;
int g_max_error_level = 0;
int g_function_file_pos = 0;
bblock *g_switch_block = 0;
il_node *(SHC_CDECL *g_alloc_node_fn)(void) = 0;
char g_cse_cond_depth = 0;
int g_il_node_pool_count = 0;
il_node *g_loop_test_copy = 0;
int g_dag_reserved_0 = 0;
il_node *g_il_node_pool = 0;
int g_pool_bytes_in_use = 0;
char g_symbol_table_modified = 0;
#if SHC_RELEASE >= 5103
char g_symbol_flags_modified = 0;
char g_cfg_pending_label = 0;
#endif
struct leaf_def_cell *g_leaf_def_hash[LEAF_DEF_HASH_BUCKETS];
int g_dag_reserved_1 = 0;
shc_cmn_info *g_cmn_info = 0;
block_list *g_cfg_pending_jumps = 0;
int g_initial_symbol_count = 0;
short g_temp_symx = 0;
bblock *g_dag_block = 0;
loop_rec *g_cfg_last_loop = 0;
shc_file *g_reg_file = 0;
short g_value_number = 0;
void *g_switch_file = 0;
il_node *g_func_node = 0;
node_cell *g_const_hash[CONST_HASH_BUCKETS];
node_list *g_memory_refs = 0;
il_node *g_inline_node_free_list = 0;
dutbl *g_du_tables = 0;
leaf_rec g_leaf_table[SHCMDL_LEAF_TABLE_SIZE];

char g_unroll_label_added = 0;
char g_cse_changed = 0;
#if SHC_RELEASE >= 5101
int g_aggregate_pass_done = 0;
#endif
node_list *g_cse_variables = 0;
struct leaf_id_cell *g_defined_leaves = 0;
short g_def_count = 0;
char g_in_builtin_call = 0;
short g_switch_has_default = 0;
struct switch_table *g_switch_tables = 0;
block_list *g_cfg_break_jumps = 0;
int g_loop_limit = 0;
unsigned int g_debug_flags = 0;
void *g_sym_file = 0;
short g_use_count = 0;
bblock *g_exit_block = 0;
char g_do_test_changed = 0;
il_node *g_cse_split_first = 0;
char g_loops_flattened = 0;
int g_iv_count = 0;
int g_loop_init = 0;
short g_leaf_count = 0;
unsigned short g_last_warned_line = 0;
short g_loop_count = 0;
node_list *g_cfg_last_stmt = 0;
loop_rec *g_loop_tree = 0;
short g_last_loop_number = 0;
char g_cse_has_goto_or_label = 0;
bblock *g_b_chain = 0;
node_cell *g_cse_const_hash[CONST_HASH_BUCKETS];
unsigned char g_has_goto = 0;
loop_rec *g_dt_loop = 0;
int g_licm_pass = 0;
loop_rec *g_cfg_cur_loop = 0;
char g_make_du = 0;
char g_single_iv_use = 0;
il_node *g_loop_test = 0;
char g_cse_stmt_depth = 0;
int g_memory_clobbered = 0;
// Only the native build defines these two here.
#if SHC_RELEASE >= 5101 && !defined(_MSC_VER)
field_entry *g_aggregate_fields[FIELD_BUCKETS];
int g_in_address_expression;
#endif
shc_file *g_tree_out_file = 0;
il_node *g_node_free_list = 0;
bblock *g_cfg_cur_block = 0;
int g_function_aborted = 0;
node_list *g_expr_hash[EXPR_HASH_BUCKETS];
bblock *g_cfg_next_block = 0;
jmp_buf g_error_jmp_buf;
int g_block_count = 0;
il_node *g_iv_update_stmt = 0;
loop_rec *g_cur_loop = 0;
int g_dt_opt_changed = 0;
bblock *g_f_chain = 0;
unsigned char g_code_merged = 0;
label_rec *g_label_hash[CFG_LABEL_BUCKETS];
block_list *g_return_preds = 0;
char g_suppress_no_effect_warning = 0;
void *g_tree_in_file = 0;
int g_opt_exp_pass = 0;
short g_fold_warnings = 0;
bblock *g_bn_chain = 0;
symbol_rec *g_symtab = 0;
int g_tree_changed = 0;
il_node *g_cse_split_head = 0;
int g_opt_exp_identical_only = 0;
block_list *g_cfg_continue_jumps = 0;
il_node *g_def_nodes[MAX_DEFINITIONS];

char *g_env_lib_alt2 = 0;
char *g_env_lib_alt3 = 0;
char *g_env_tmp_name = 0;
char *g_env_lib_name = 0;
char *g_env_lib_alt1 = 0;
char *g_env_inc_name = 0;
char *g_cmn_path = 0;
shc_file *g_cmn_trailing_fp = 0;
shc_cmn_info *g_installed_cmn_info = 0;
short g_cmn_version_mismatch = 0;
short g_cpp_info_size = 0;
short g_cmn_info_size = 0;
