// SHCPEP's buffers, working state and lookup tables. The Windows builds
// bind the data symbols individually, including the unused slots.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_copy.h"
#include "shcpep_debug.h"
#include "shcpep_delay.h"
#include "shcpep_driver.h"
#include "shcpep_flow.h"
#include "shcpep_input.h"
#include "shcpep_io.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_moves.h"
#include "shcpep_output.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_reorder.h"
#include "shcpep_request.h"
#include "shcpep_state.h"
#include "shcpep_tail.h"

shc_file *g_sua_read_fp;
int g_symbol_sequence_counter;
unsigned char g_asa_read_buffer[256];
shc_file *g_asa_fp;
#if SHC_RELEASE < 5104
// From R04 on, the .asa reader owns its string buffer pointers and
// the .sub writer owns the source position for its diagnostics.
char *g_asa_str_cur;
char *g_asa_str_end;
char *g_asa_str_base;
#endif
shc_file *g_ofb_cur_fp;
#if SHC_RELEASE < 5104
short g_sub_err_filno;
unsigned short g_sub_err_linno;
short g_sub_err_extra;
#endif

shc_cmn_info *g_common_info_loaded;
int g_temp_file_count;
shc_temp_slot g_temp_files[SHCPEP_TEMP_SLOTS];
char *g_cur_temp_path;
// The originals from R04 on, which VC6 builds, reserve 8 and 228 bytes for
// these two buffers. The earlier originals and the native build reserve 16
// and 408.
#if SHC_VC6
char g_fatal_code_buf[8];
char g_env_dir_buf[SHCPEP_ENV_LIMIT + 1];
#else
char g_fatal_code_buf[16];
char g_env_dir_buf[408];
#endif

shcpep_pool_table g_word_pool_table;
shcpep_pool_table g_long_pool_table;
shcpep_pool_table g_disp_pool_table;
unsigned int g_branch_use_mask[2];
unsigned int g_branch_def_mask[2];
shcpep_psd *g_common_tail_a;
shcpep_psd *g_common_tail_b;
int g_common_tail_count;
shcpep_node *g_cur_block_head;
shcpep_node *g_last_node_in_block;
#if SHC_RELEASE >= 5113
shcpep_node *g_previous_loaded_node;
#endif
shcpep_psd *g_cur_sua_rec;
shcpep_psd *g_pending_sua_rec;
shcpep_node *g_last_block;
shcpep_psd g_zero_psd;
short g_max_label_no;
int g_flushed_flag;
shc_cmn_info *g_driver_info;
int g_aux_record_count;
int g_label_limit_hit;
shc_file *g_sub_fp;
shc_file *g_sua_fp;
shcpep_node *g_switch_clean_cursor;
short g_node_state_9c08;
unsigned char g_asb_trailer_block[SHC_AS_TRAILER_BYTES];
int g_switch_marker_dir;
int g_sp_travel;
shcpep_node *g_active_block;
unsigned int g_common_use_mask[2];
shcpep_sw_marker_pair g_switch_markers[SHCPEP_SWITCH_DEPTH];
int g_node_block_end;
int g_node_psd_count;
shc_file *g_ofb_fp;
int g_remap_func_idx;
short g_asb_trailer_field1;
int g_cur_func_idx;
int g_hold_sua_rec;
shc_cmn_section *g_cur_section;
shcpep_symbol *g_symbol_records;
int g_in_program_section;
shcpep_label_ref g_label_ref_template;
shc_file *g_asb_fp;
int g_in_switch_clean;
shcpep_symbol *g_last_symbol_record;
shcpep_symbol *g_label_hash_table[SHCPEP_LABEL_BUCKETS];
int g_sua_eof;
shcpep_ea g_ea_template;
short g_seen_switch_end;
int g_func_end_flag;
void *g_last_allocation;
short g_asb_trailer_field2;
shcpep_symbol *g_current_symbol;
shcpep_func_aux *g_func_aux_table;
unsigned int g_common_def_mask[2];
int g_switch_marker_count;
int g_stage_flags;
int g_branch_rewrite_pass;
int g_pending_r0_arg_copy;
shcpep_node *g_current_node_list;
signed char g_reg_remap_table[128];
int g_reg_remap_expno;
int g_copy_rest_verbatim;
shc_file *g_lit_fp;
int g_location_counter;
int g_total_code_bytes;
shc_cmn_info *g_driver_info_dup;
shcpep_flow_block *g_flow_blocks;
int g_block_code_bytes;
shcpep_symbol *g_symbol_record_base;

char *g_env_lib_name3;
char *g_env_lib_name4;
#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
char *g_env_tmp_name;
#endif
char *g_env_lib_name;
char *g_env_lib_name2;
char *g_env_inc_name;
char *g_cmn_file_path;
shc_file *g_cmn_extra_fp;
shc_cmn_info *g_common_info;
short g_cmn_version_mismatch;
short g_cmn_cpp_ext_size;
short g_cmn_struct_size;

// The explicit zeros occupy space in the initialized data section.
shcpep_pool_dir *g_pool_dir_head = 0;
shcpep_sym_block *g_sym_block_head = 0;
unsigned char g_in_volatile_region = 0;
short g_cur_filno = 0;
unsigned short g_cur_linno = 0;
int g_in_unreachable_code = 0;
#if SHC_RELEASE < 5104
short g_pool_reloc_seq = (short)-32768;
#endif
int g_pool_prev_lit_bytes = 0;
int g_pool_prev_code_bytes = 0;
char g_pool_prev_has_word = 0;
char g_pool_cur_has_word = 0;
int g_pool_skip_merge = 0;

#if SHC_RELEASE < 5108
char *g_temp_name_buf = 0;
#if SHC_RELEASE >= 5026
int g_temp_pid_digits = 0;
#endif
int g_temp_pid = 0;
#if SHC_RELEASE >= 5026
int g_temp_seq = 0;
#endif
#endif
shcpep_ea g_sub_static_ea = {SHC_EA_IMMEDIATE, -1, -1, 0, 0, 0};

// Each opcode selects a reader for the body of a .sua record. Zero means
// the opcode has no reader.
short g_sua_op_class_table[256] = {
#include "shcpep/sua_op_class_table.inc"
};

// The destination is operand one or two. A zero can still mean a
// write. Macros have their own rules, and LDC and LDS use the mode
// of operand two. Two entries disagree with the SH instruction.
// DIV1 has zero here though it writes Rn. CMP/PL has two though it
// writes only T.
short g_op_dest_operand[256] = {
#include "shcpep/op_dest_operand.inc"
};

// A one sends both the read and write queries to the macro handlers.
short g_op_is_macro[256] = {
#include "shcpep/op_is_macro.inc"
};

// The next four tables take a CALL label as their index. Slot zero
// is unused. Label one names the first helper.
unsigned char g_runtime_call_reads_r0[] = {
#include "shcpep/runtime_call_reads_r0.inc"
};

unsigned char g_runtime_call_reads_r1[] = {
#include "shcpep/runtime_call_reads_r1.inc"
};

unsigned char g_runtime_call_changes_r0[] = {
#include "shcpep/runtime_call_changes_r0.inc"
};

// A helper that pops its arguments has a negative stack change in bytes.
int g_helper_sptravel_table[] = {
#include "shcpep/helper_sptravel_table.inc"
};

// SHCPEP_HIGH_REG divides the two mask words. DRn covers FRn and FRn+1.
// FVn covers four registers starting at FRn. Odd DRs and unaligned FVs have
// no bits.
unsigned int g_reg_mask_table[128] = {
#include "shcpep/reg_mask_table.inc"
};

// The .sua reader selects the record by type before it looks up
// the body. It rejects a zero type.
short g_sua_rec_type_table[256] = {
#include "shcpep/sua_rec_type_table.inc"
};

// Only records marked one keep a slot in the node under construction.
short g_sua_keep_op_table[256] = {
#include "shcpep/sua_keep_op_table.inc"
};

// The search tries left shifts before right shifts.
unsigned char g_shift_op_for_value_ratio[6] = {SHC_OP_SHLL2,  SHC_OP_SHLL8,
                                               SHC_OP_SHLL16, SHC_OP_SHLR2,
                                               SHC_OP_SHLR8,  SHC_OP_SHLR16};

// Width code 3 has no byte count. From R31 on fold_single_slot_pop
// reads its own copy of the table.
#if SHC_RELEASE >= 5031
signed char g_aux_access_size_bytes[4] = {1, 2, 4, 0};
#endif
signed char g_access_size_bytes[4] = {1, 2, 4, 0};

// A jump or return (3) cuts off the code up to a label (2).
// Class 1 survives there. Zero reports 4844 and exits with status 11.
signed char g_op_reachability_class[256] = {
#include "shcpep/op_reachability_class.inc"
};

// Sizes in bytes before compute_record_code_size accounts for
// operands. Inline assembly of unknown size reserves 4096 bytes.
short g_op_code_size_table[256] = {
#include "shcpep/op_code_size_table.inc"
};

// The SP displacement selects a row within each group of four.
// MOV_LOC with a nonzero tmp takes the second group. The column
// depends on the access. Each cell gives a byte count.
signed char g_mov_loc_size_table[8][8] = {
#include "shcpep/mov_loc_size_table.inc"
};

// The .sub writer checks both the layout and the operand count.
// Only opcodes below 0xf2 reach this table.
shcpep_sub_op_info g_sub_op_table[244] = {
#include "shcpep/sub_op_table.inc"
};

// The dump uses NON even for some valid opcodes. INPORT is the
// spelling in the original trace.
const char *g_psd_op_names[256] = {
#include "shcpep/psd_op_names.inc"
};

#if SHC_RELEASE < 5101
// R10 preprocesses in SHCFRT. From R26 to R32, the last banner belongs to the
// separate SHCPREP stage.
const char *g_phase_banner_table[] = {
#include "shcpep/phase_banner_table.inc"
};
#endif

// The message number minus 3000 indexes the table. The original stores
// only the four pointers for messages 3300 through 3303.
const char *g_fatal_msg_table[304] = {
#include "shcpep/fatal_msg_table.inc"
};

// Each trace format has its own address, even when the text repeats.
#include "shcpep/strings.inc"

char g_mode_rb[] = "rb";

#if SHC_RELEASE < 5101
char g_empty_str[] = "";
#endif
char g_mode_wbp[] = "wb+";
char g_ext_tmp[] = ".tmp";
#if SHC_RELEASE >= 5032 && SHC_RELEASE < 5104
char g_fmt_tmp_id[] = "%s%d%s.%d";
#endif
#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5104
char g_fmt_tmp_name[] = "%s%d.%d";
#endif
char g_str_mode_ab[] = "ab";
char g_str_space[] = " ";
char g_str_line0_sep[] = "(0) : ";
char g_str_nl_indent[] = "\n  ";
char g_fmt_pct_d[] = "%d";

#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
char g_str_shcpp_tmp[] = "SHCPP_TMP";
char g_str_shcpp_lib[] = "SHCPP_LIB";
char g_str_shcpp_inc[] = "SHCPP_INC";
char g_str_shc_tmp[] = "SHC_TMP";
char g_str_shc_lib[] = "SHC_LIB";
char g_str_shc_inc[] = "SHC_INC";
#else
char g_env_tmp_name[] = "SHC_TMP";
#endif
