// SHCASM's tables, strings and state: the instructions' forms and encodings,
// the schedulers' tables, the names of registers and runtime routines, the
// demangler's tables, the compiler's banners, and the globals.
#include "shcasm_crt.h"
#include "shcasm_debug.h"
#include "shcasm_demangle.h"
#include "shcasm_driver.h"
#include "shcasm_emit.h"
#include "shcasm_encode.h"
#include "shcasm_expand.h"
#include "shcasm_input.h"
#include "shcasm_iop.h"
#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_request.h"
#include "shcasm_sched.h"
#include "shcasm_state.h"
#include "shcasm_superscalar.h"
#include "shcasm_sysrof.h"

// The size of an array that no code reads the size of. VC6 builds R04 to
// R13. The vc6 sizes place the arrays where those releases' images have
// them. Every other build takes r26, the room R26's image leaves the array.
#if SHC_VC6
#define SHCASM_ROOM(r26, vc6) (vc6)
#else
#define SHCASM_ROOM(r26, vc6) (r26)
#endif

int g_location_counter = 0;
static int s_section_loc_1 = 0;
static int s_section_loc_2 = 0;
static int s_section_loc_3 = 0;

// Each variant list ends at format index 255.
#include "shcasm/variants.inc"

// By opcode, a backend record's SHCASM_PAYLOAD_ number.
short g_backend_record_kind_table[256] = {
#include "shcasm/backend_record_kind_table.inc"
};

// With debug information, a CALL of a routine whose entry is not 0 queues the
// entry on g_debug_sp_list.
int g_runtime_helper_sp_adj[] = {
#include "shcasm/runtime_helper_sp_adj.inc"
};

// Each runtime routine's name, by its symbol ID.
char *g_runtime_routine_names[] = {
#include "shcasm/runtime_routine_names.inc"
};

// The same names, indexed from 0: g_rtlib_names[n] is g_runtime_routine_names[n
// + 1].
char *g_rtlib_names[] = {
#include "shcasm/rtlib_names.inc"
};

// The buffer sizes of g_output_channels. g_register_bit_masks copies the first
// two.
#define SHCASM_SPOOL_SIZE 4096
#define SHCASM_OBJECT_BUFFER_SIZE 255

// The original table ends at entry 31. Explicit special registers index
// the first twelve words of g_output_channels beyond it. FPUL selects
// word 6, the address of the spool's "wb+" string. Of the ten high bits
// the dependency graph inspects, both original addresses set just bit 22.
// Preserve that dependency without using a host pointer. The Windows
// data layout supplies the pointer when the image is linked.
#if !defined(_MSC_VER)
#define SPOOL_MODE_DEPENDENCY 0x00400000U
#else
#define SPOOL_MODE_DEPENDENCY 0
#endif

// Entry n is bit 31 - n. The extra words model the two buffer sizes
// and the spool mode dependency. The remaining pointers stay zero.
unsigned int g_register_bit_masks[0x6c - 0x41 + 1] = {
    0x80000000U, 0x40000000U, 0x20000000U, 0x10000000U, 0x08000000U,
    0x04000000U, 0x02000000U, 0x01000000U, 0x00800000U, 0x00400000U,
    0x00200000U, 0x00100000U, 0x00080000U, 0x00040000U, 0x00020000U,
    0x00010000U, 0x00008000U, 0x00004000U, 0x00002000U, 0x00001000U,
    0x00000800U, 0x00000400U, 0x00000200U, 0x00000100U, 0x00000080U,
    0x00000040U, 0x00000020U, 0x00000010U, 0x00000008U, 0x00000004U,
    0x00000002U, 0x00000001U,
    // 0x61 to 0x6c: SR, GBR, VBR, MACH, MACL, PR, FPUL, FPSCR, SGR, DBR, PC and
    //        FP.
    0, 0, 0, 0, SHCASM_SPOOL_SIZE, 0, SPOOL_MODE_DEPENDENCY, 0, 0, 0, 0,
    SHCASM_OBJECT_BUFFER_SIZE};

// open_output_stream sets the listing's buf_size from the line width.
shcasm_output_channel g_output_channels[SHCASM_CHANNEL_COUNT] = {
    {0, 0, 0, 0, 0, SHCASM_SPOOL_SIZE, 0, 0, "wb+"},
    {0, 0, 0, 0, 0, SHCASM_OBJECT_BUFFER_SIZE, 0, 0, "wb"},
    {0, 0, 0, 0, 0, SHCASM_TEXT_LINE_SIZE, 0, 0, "w"},
    {0, 0, 0, 0, 0, 0, 0, 0, "a"}};

const char *g_hex_digits = "0123456789ABCDEF";

int *g_section_location_counters[SHCASM_SECTION_KINDS] = {
    &g_location_counter, &s_section_loc_1, &s_section_loc_2, &s_section_loc_3};

shcasm_opcode_dispatch_entry g_opcode_format_index[256] = {
#include "shcasm/opcode_format_index.inc"
};

// By format index, each instruction's encoding. Only R10 fills issue_group,
// with the SH-4 issue group, for its scheduler and assembly text. FTST/NAN,
// FSCA and FSRRA hold 0 there too, MT's number, though none of them is MT.
shcasm_inst_format_entry g_instruction_format_table[] = {
#include "shcasm/instruction_format_table.inc"
};

// By opcode, the operand an instruction writes.
char g_pipeline_op_written_operand[256] = {
#include "shcasm/pipeline_op_written_operand.inc"
};

// By opcode, the operands an instruction reads.
char g_pipeline_op_read_operands[256] = {
#include "shcasm/pipeline_op_read_operands.inc"
};

// By opcode, the instruction's use of the T bit, SHCASM_PIPELINE_WRITES_T and
// SHCASM_PIPELINE_READS_T.
char g_pipeline_op_t_bit_use[256] = {
#include "shcasm/pipeline_op_t_bit_use.inc"
};

// By opcode, SHCASM_PIPELINE_WRITES_FPUL for an FPU instruction whose
// def_mask[1] takes g_register_bit_masks[6], and in R10 [7] too. Every release
// marks FADD, FSUB, FMUL, FDIV, FCMP/EQ, FCMP/GT, FTST, FMAC, FNEG, FABS,
// FSQRT, FLOAT and FTRC. R31 and later also mark FCNVDS, FCNVSD, FIPR, FTRV,
// FSCA, FSRRA and FRCHG.
char g_pipeline_op_fpu_flags[256] = {
#include "shcasm/pipeline_op_fpu_flags.inc"
};

#if SHC_RELEASE >= 5026
// The SH-4 scheduler's names of registers, opcodes, execution groups and
// pipeline patterns. R10 has none: its pipeline scheduler orders SH-4 code.
char *g_ss_reg_names[116] = {
#include "shcasm/ss_reg_names.inc"
};

char *g_ss_opcode_names[256] = {
#include "shcasm/ss_opcode_names.inc"
};

char *g_ss_group_names[22] = {
#include "shcasm/ss_group_names.inc"
};

char *g_ss_pipe_names[22] = {
#include "shcasm/ss_pipe_names.inc"
};

// The SH-4 scheduler's copy of the first 32 g_register_bit_masks.
unsigned int g_ss_bit_mask[32] = {
    0x80000000U, 0x40000000U, 0x20000000U, 0x10000000U, 0x08000000U,
    0x04000000U, 0x02000000U, 0x01000000U, 0x00800000U, 0x00400000U,
    0x00200000U, 0x00100000U, 0x00080000U, 0x00040000U, 0x00020000U,
    0x00010000U, 0x00008000U, 0x00004000U, 0x00002000U, 0x00001000U,
    0x00000800U, 0x00000400U, 0x00000200U, 0x00000100U, 0x00000080U,
    0x00000040U, 0x00000020U, 0x00000010U, 0x00000008U, 0x00000004U,
    0x00000002U, 0x00000001U};
#endif

// The kind table record takes the first 30 bytes of either.
char g_record_kind_table_dbg[32] = {
#include "shcasm/record_kind_table_dbg.inc"
};

char g_record_kind_table_nodbg[32] = {
#include "shcasm/record_kind_table_nodbg.inc"
};

// By opcode, a record's name in the pipeline scheduler's table dump.
const char *g_pipeline_opcode_name_table[240] = {
#include "shcasm/pipeline_opcode_name_table.inc"
};

// A MOV_LOC record's base size in bytes. The row comes from its displacement
// and scratch register, and the column from its operand. relax_ops.c reads
// this copy, and code_size.c the next, and each may then adjust the size.
char g_relax_mv_loc_size_table[8][8] = {
#include "shcasm/relax_mv_loc_size_table.inc"
};

char g_mv_loc_size_table[8][8] = {
#include "shcasm/mv_loc_size_table.inc"
};

// A vacant number, such as an odd DR, has a null pointer in R10 and an
// empty name in later releases.
const char *g_register_names[] = {
#include "shcasm/register_names.inc"
};

const char *g_size_suffixes[3] = {
#include "shcasm/size_suffixes.inc"
};

char *g_section_type_names[SHCASM_SECTION_KINDS] = {
#include "shcasm/section_type_names.inc"
};

char *g_label_comment_prefixes[6] = {
#include "shcasm/label_comment_prefixes.inc"
};

char *g_stmt_comment_names[14] = {
#include "shcasm/stmt_comment_names.inc"
};

// By opcode, the base of a record's code size in bytes, for
// compute_record_code_size.
short g_op_code_size_table[256] = {
#include "shcasm/op_code_size_table.inc"
};

#if SHCASM_HAS_DEMANGLER
// The C++ demangler's tables and strings.
shcasm_demangle_code g_dm_code_table[SHCASM_DM_TYPE_COUNT] = {
#include "shcasm/dm_code_table.inc"
};

shcasm_demangle_pair g_dm_qual_table[SHCASM_DM_QUAL_COUNT] = {
#include "shcasm/dm_qual_table.inc"
};

shcasm_demangle_pair g_dm_builtin_table[SHCASM_DM_BUILTIN_COUNT] = {
#include "shcasm/dm_builtin_table.inc"
};

shcasm_demangle_pair g_dm_decl_table[SHCASM_DM_DECL_COUNT] = {
#include "shcasm/dm_decl_table.inc"
};

shcasm_demangle_pair g_dm_op_table[SHCASM_DM_OP_COUNT] = {
#include "shcasm/dm_op_table.inc"
};

shcasm_demangle_pair g_dm_special_op_table[SHCASM_DM_SPECIAL_OP_COUNT] = {
#include "shcasm/dm_special_op_table.inc"
};
#endif

// The texts are at the entries of messages 3300 to 3303.
char *g_fatal_msg_table[SHCASM_FATAL_MSG_COUNT] = {
#include "shcasm/fatal_msg_table.inc"
};

#if SHC_RELEASE < 5101
char *g_phase_banner_table[] = {
#include "shcasm/phase_banner_table.inc"
};
#endif

#include "shcasm/strings.inc"

char *g_object_language_tag_c = "C_SH";
char *g_arch_tag_sh = "SH";
char *g_object_language_tag_cpp = "CPP_SH";
const char g_assembly_suffix[] = ".src";
const char *g_default_source_suffix = g_assembly_suffix;

#if SHC_RELEASE >= 5103
// The IOP writer writes through g_iop_stream. The other eight are shcfrt's
// streams, which the assembler never opens.
static char s_ila_io_buf[SHCASM_IOP_BUFFER_BYTES];
static char s_sym_io_buf[1024];
static char s_init_io_buf[1024];
static char s_str_io_buf[1024];
static char s_tmp_io_buf[1024];
static char s_lst_io_buf[1024];
static char s_dbg_io_buf[1024];
static char s_opt12_io_buf[1024];
static char s_disc_io_buf[1024];
shcasm_output_stream g_iop_stream = {0, 0, s_ila_io_buf, 0};
shcasm_output_stream g_iobuf_sym = {0, 0, s_sym_io_buf, 0};
shcasm_output_stream g_iobuf_init = {0, 0, s_init_io_buf, 0};
shcasm_output_stream g_iobuf_str = {0, 0, s_str_io_buf, 0};
shcasm_output_stream g_iobuf_tmp = {0, 0, s_tmp_io_buf, 0};
shcasm_output_stream g_iobuf_lst = {0, 0, s_lst_io_buf, 0};
shcasm_output_stream g_iobuf_dbg = {0, 0, s_dbg_io_buf, 0};
shcasm_output_stream g_iobuf_opt12 = {0, 0, s_opt12_io_buf, 0};
shcasm_output_stream g_iobuf_disc = {0, 0, s_disc_io_buf, 0};
shcasm_output_stream *g_iop_out;
#endif

char g_str_import_dir[] = ".IMPORT";
char g_str_export_dir[] = ".EXPORT";
#if SHC_RELEASE >= 5031
#if SHC_RELEASE < 5103
char g_str_data_end_prefix[] = "D_END_";
char g_str_data_init_prefix[] = "D_INIT_";
#endif
char g_str_mode_abp[] = "ab+";
// The SH-4 scheduler indexes these to spell a displacement, so no NUL ends
// them.
char g_dbg_hex_digits[16] = {'0', '1', '2', '3', '4', '5', '6', '7',
                             '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
#endif

#if SHC_RELEASE >= 5026
char g_str_ss_op2_8[] = "";
#endif
shcasm_pool_class_block *g_pool_size_classes = 0;
const char g_str_semi_sp[] = "; ";
const char g_str_enc_hex_1[] = "H'";
const char g_str_enc_hex_2[] = "H'";
const char g_str_at_minus[] = "@-";
int g_zero_const_value = 0;
short g_dbg_const_1001 = 0x1001;
int g_dbg_skip_emit = 0;
int g_dbg_skip_func = 0;
int g_dbg_nesting_depth = 0;
#if SHC_RELEASE >= 5031
short g_dwi_symbol_count = 0;
#endif
short g_dbg_const_0 = 0;
char g_str_rb_dbg_rec[] = "rb";
char g_str_rb_dbg_sym[] = "rb";
char g_str_fmt_d_0[] = "%d";
char g_str_fmt_d_1[] = "%d";
char g_str_fmt_d_2[] = "%d";
char g_str_fmt_d_3[] = "%d";
char g_str_fmt_d_4[] = "%d";
char g_str_fmt_d_5[] = "%d";
char g_str_fmt_d_6[] = "%d";
char g_str_fmt_d_7[] = "%d";
char g_str_rb_backend[] = "rb";
char g_str_rb_lit[] = "rb";
char g_str_rb_text[] = "rb";
char g_str_rb_src[] = "rb";
char g_str_dot_end[] = ".END";
char g_str_mode_rb[] = "rb";
int g_pipeline_window_ended_at_c_jmp = 0;
int g_pipeline_lookahead_valid = 0;
shcasm_sym_chunk *g_created_symbol_chunks = 0;
char g_str_dot_data[] = ".DATA";
char g_str_dot_res[] = ".RES";
#if SHC_RELEASE == 5028
// R28's switch table writer has a copy of g_str_dot_res of its own.
char g_str_switch_res[] = ".RES";
#endif
unsigned char g_dbg_prev_opcode = 0U;
unsigned char g_dbg_prev_directive_opcode = 0U;
char g_str_rb_dbg_opt[] = "rb";
const char g_str_colon[] = ":";
const char g_str_startof[] = "(STARTOF ";
const char g_str_g0_label[] = "$G0";
const char g_str_rparen_label[] = ")";
const char g_str_disp_8[] = ":8";
const char g_str_disp_16[] = ":16";
const char g_str_disp_32[] = ":32";
const char g_str_disp_4[] = ":4";
const char g_str_int_min[] = "-2147483648";
int g_expand_read_idx = 0;
int g_sched_active = 0;
int g_prev_was_branch = 0;
char g_str_datab[] = ".DATAB";
char g_str_data[] = ".DATA";
char g_str_res[] = ".RES";
char g_str_sdata[] = ".SDATA";
char g_str_align4[] = ",ALIGN=4";
char g_str_align8[] = ",ALIGN=8";
char g_str_align16[] = ",ALIGN=16";
char g_str_align32[] = ",ALIGN=32";
char g_str_section[] = ".SECTION";
char g_str_line_dir[] = ".LINE";
short g_listing_last_source_file = 0;
unsigned short g_listing_last_source_line = 0U;
char g_str_end[] = ".END";
char g_str_rb[] = "rb";
char g_str_comma_zero[] = ",0";
char g_str_hex_0[] = "H'";
char g_str_hex_1[] = "H'";
char g_str_hex_2[] = "H'";
char g_str_hex_3[] = "H'";
char g_str_hex_4[] = "H'";
char g_str_hex_5[] = "H'";
char g_str_hex_6[] = "H'";
char g_str_hex_7[] = "H'";
char g_str_hex_8[] = "H'";
char g_str_hex_9[] = "H'";
char g_str_data_b_0[] = ".DATA.B";
char g_str_hex_10[] = "H'";
char g_str_data_b_1[] = ".DATA.B";
char g_str_hex_11[] = "H'";
char g_str_space_underscore[] = " _";
char g_str_align_0[] = ".ALIGN";
char g_str_comma_space[] = ", ";
char g_str_align_1[] = ".ALIGN";
const char g_str_pcdb[] = "PCDB";
const char g_str_sec_g0[] = "$G0";
const char g_str_sec_g1[] = "$G1";
const char g_str_pool_sp[] = " ";
const char g_str_dot_data_obj[] = ".DATA";
const char g_str_hex_prefix_1[] = "H'";
const char g_str_hex_prefix_2[] = "H'";
const char g_str_dot_data_src[] = ".DATA";
const char g_str_hex_prefix_3[] = "H'";
const char g_str_hex_prefix_4[] = "H'";
char g_str_mode_rb_ofb[] = "rb";
char g_str_mode_rb_lit[] = "rb";
short g_literal_label_serial = -32768;
int g_lit_pool_bytes = 0;
int g_lit_code_bytes = 0;
int g_lit_prev_pool_bytes = 0;
int g_lit_prev_code_bytes = 0;
char g_lit_prev_has_word = 0;
char g_lit_curr_has_word = 0;
int g_lit_force_split = 0;
char *g_temp_name_buf = 0;
int g_temp_pid_digits = 0;
int g_temp_pid = 0;
int g_temp_seq = 0;
char g_mode_wbp[] = "wb+";
char g_ext_tmp[] = ".tmp";
#if SHC_RELEASE >= 5032
char g_fmt_tmp_id[] = "%s%d%s.%d";
#endif
char g_fmt_tmp_name[] = "%s%d.%d";
char g_empty_str[] = "";
char g_mode_rb[] = "rb";
char g_str_mode_wb[] = "wb";
char g_str_mode_ab[] = "ab";
char g_str_space[] = " ";
char g_str_line0_sep[] = "(0) : ";
char g_str_nl_indent[] = "\n  ";
char g_fmt_pct_d[] = "%d";
char g_str_newline[] = "\n";
char g_str_two_spaces[] = "  ";
char g_str_shcpp_tmp[] = "SHCPP_TMP";
char g_str_shcpp_lib[] = "SHCPP_LIB";
char g_str_shcpp_inc[] = "SHCPP_INC";
char g_str_shc_tmp[] = "SHC_TMP";
char g_str_shc_lib[] = "SHC_LIB";
char g_str_shc_inc[] = "SHC_INC";
shc_file *g_backend_stream = 0;
#if SHC_RELEASE >= 5026
char g_ss_op2_bank = 0;
char g_ss_has_pending_rec = 0;
shcasm_inst_record g_ss_pending_rec = {0};
char g_ss_op1_bank = 0;
char g_ss_fmt_buf[SHCASM_SS_FMT_BYTES] = {0};
#endif
char g_module_header_record[0x1c];
char g_section_record[0x10];
char g_unit_record[8];
int g_sym_order_counter;
char g_sym_read_buf[8];
shc_file *g_sym_file;
char *g_sym_str_ptr;
char *g_sym_str_end;
char *g_sym_str_buf;
shcasm_dt_live_node *g_dbg_live_cur;
shcasm_dt_live_node *g_dbg_live_prev;
shcasm_dbg_scope *g_dbg_saved_scope;
char g_label_name_buffer[256];
int g_debug_sp_delta;
shcasm_inst_record g_deferred_section_rec;
short g_last_stmt_file;
unsigned short g_last_stmt_line;
char g_listing_blank_line[256];
char g_listing_header_buffer[SHCASM_ROOM(260, 256)];
int g_temp_file_count;
shc_temp_slot g_temp_files[SHCASM_TEMP_SLOTS];
char *g_cur_temp_path;
shc_cmn_info *g_common_info_loaded;
char g_fatal_code_buf[SHCASM_ROOM(16, 8)];
short g_page_num_len;
char g_page_num_buf[SHCASM_ROOM(24, 20)];
char g_env_dir_buf[SHCASM_ROOM(400, SHCASM_ENV_PATH_LIMIT + 1)];
shcasm_literal_table g_word_literal_table;
shcasm_literal_table g_long_literal_table;
shcasm_literal_table g_disp_literal_table;
char *g_listing_location_field;
shc_cmn_section *g_layout_section_pass0;
#if SHC_RELEASE >= 5026
int g_ss_drain_index;
#endif
shc_cmn_section *g_layout_section_pass1;
shcasm_relax_record *g_leading_inline_asm_head;
shcasm_sym_entry *g_layout_symbol_pass1;
#if SHC_RELEASE >= 5026
int g_sched_drain_mode;
#endif
int g_dbg_tables_loaded;
short g_last_label_number;
int g_ofb_eof;
shcasm_inst_record g_delay_slot_next;
short g_object_need_section_select;
int g_next_export_index;
unsigned short g_source_listing_file;
shcasm_sym_entry *g_layout_symbol_pass0;
short g_layout_symbol_labno_pass1;
shcasm_debug_sym *g_debug_symbol_hash[SHCASM_DEBUG_HASH_SIZE];
shc_file *g_dbg_prolog_stream;
#if SHC_RELEASE >= 5026
int g_ss_drain_limit;
#endif
int g_program_size;
int g_aux_record_index;
shc_cmn_info *g_request;
char *g_column_starts[4];
shc_file *g_dbg_rec_input;
shc_file *g_debug_symbol_input;
shcasm_sp_adjustment *g_debug_sp_list;
short g_current_section_kind;
shcasm_debug_loc *g_debug_location_hash[SHCASM_DEBUG_HASH_SIZE];
shc_file *g_ofb_input;
char g_dbg_out_buf[0x200];
short g_listing_code_row_next;
char g_listing_code_rows[SHCASM_CODE_ROWS][SHCASM_CODE_ROW_WIDTH];
char g_runtime_routine_imported[SHCASM_RUNTIME_BITMAP_BYTES];
short g_ofb_current_label;
shcasm_inst_record g_delay_slot_rec;
shcasm_pipeline_entry g_pipeline_window[SHCASM_PIPELINE_WINDOW_SIZE];
char g_runtime_routines_used[SHCASM_RUNTIME_BITMAP_BYTES];
shcasm_inst_record g_expand_queue[SHCASM_EXPAND_QUEUE_SIZE];
char g_source_listing_at_end;
int g_pipeline_last_scheduled;
unsigned int g_pipeline_load_result_regs[2];
short g_function_label_pass2;
short g_dbg_block_index;
shc_file *g_source_listing_input;
int g_max_error_severity;
shcasm_pipeline_edge g_pipeline_edges[SHCASM_PIPELINE_EDGE_COUNT];
int g_inline_consecutive;
shc_file *g_backend_record_input;
int g_next_import_index;
short g_new_symbol_count;
shcasm_literal_table g_word_literal_table_pass1;
#if SHC_RELEASE >= 5026
signed char g_ss_cur_index;
#endif
short g_export_symbol_count;
int g_current_aux_index;
shc_file *g_text_aux_input;
shcasm_sym_entry *g_symbol_table_head;
shcasm_dt_live_merge *g_dbg_live_merge_list;
shcasm_literal_table g_long_literal_table_pass1;
int g_backend_stream_stage;
int g_pipeline_hold;
int g_pipeline_input_exhausted;
char g_pipeline_mac_busy;
char g_needs_empty_g0;
char *g_string_pool_end;
shcasm_sym_entry *g_symbol_last_named;
int g_dbg_sp_offset;
shcasm_sym_entry *g_symbol_hash[SHCASM_SYMBOL_HASH_SIZE];
int g_pipeline_drained_count;
short g_listing_code_column_pos;
shc_cmn_section *g_current_section;
shcasm_dbg_scope *g_debug_scope_stack[SHCASM_DEBUG_SCOPE_SLOTS];
int g_sched_block_state;
int g_pipeline_first_scheduled;
int g_debug_scope_depth;
short g_listing_code_row_last;
char *g_object_data_cursor;
short g_import_symbol_count;
char *g_object_data_end;
shcasm_dt_line_entry *g_dbg_line_list;
short g_import_symbol_header_count;
int g_pipeline_window_ends_block;
shcasm_sym_entry *g_symbol_cur;
shcasm_aux_rec *g_aux_record_table;
#if SHC_RELEASE >= 5026
int g_sched_init_flag;
#endif
char *g_object_data_buffer;
shcasm_dt_live_ref *g_dbg_live_block_refs;
shc_file *g_lit_input;
shcasm_inst_record g_pipeline_lookahead_record;
char *g_object_expr_cursor;
#if SHC_RELEASE >= 5026
shcasm_ss_entry g_ss_entries[SHCASM_SS_WINDOW_ENTRIES];
#endif
char *g_object_expr_end;
int g_pipeline_end_of_stream;
unsigned int g_source_listing_line;
shc_file *g_dbg_line_stream;
shc_file *g_dbg_reg_stream;
int g_pipeline_edge_count;
int g_pipeline_reload_pending;
char *g_object_expr_buffer;
int g_layout_shrink_pass0;
int g_layout_shrink_pass1;
short g_listing_page_line_count;
shcasm_str_block *g_string_pool_blocks;
char *g_listing_continuation_mark;
unsigned short g_dbg_line_entry_count;
#if SHC_RELEASE >= 5026
int g_ss_pipe_kinds[SHCASM_SS_WINDOW_ENTRIES];
#endif
char g_pipeline_fsqrt_busy;
char g_pipeline_fdiv_busy;
int g_line_wrap_disabled;
short g_literal_pool_label;
int g_object_record_break;
short g_listing_page_number;
int g_pipeline_window_last_index;
short g_section_count;
#if SHC_RELEASE >= 5026
shc_file *g_ss_trace_fp;
#endif
int g_section_object_offsets[SHCASM_SECTION_KINDS];
short g_function_label_pass0;
int g_expand_write_cnt;
shc_cmn_info *g_request_copy;
int g_runtime_routine_import_index[SHCASM_RUNTIME_INDEX_SLOTS];
shcasm_inst_record g_zero_record;
shcasm_inst_record g_initial_backend_record;
shcasm_dt_live_node **g_dbg_live_table;
short g_section_data_bytes;
int g_object_record_tag;
short g_function_label_pass1;
shcasm_relax_record *g_layout_record_pass1;
char g_pipeline_code_offset;
shc_file *g_dbg_live_stream;
#if SHC_RELEASE >= 5026
int g_superscalar_eof;
#endif
short g_section_numbers[SHCASM_SECTION_KINDS];
char *g_dbg_in_ptr;
char g_dbg_in_buf[0x100];
char *g_listing_section_field;
char *g_string_pool_pos;
short g_debug_function_label;
shcasm_sym_entry *g_symbol_base;
char *g_listing_code_field;
char *g_dbg_out_ptr;
shcasm_relax_record *g_layout_record_tail;
#if SHC_RELEASE >= 5026
shcasm_ss_order g_ss_orders[SHCASM_SS_WINDOW_ENTRIES];
char g_ss_sort_scratch[SHCASM_SS_REGISTER_SLOTS];
#endif
char *g_env_lib_name3;
char *g_env_lib_name4;
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
const char g_env_tmp_name[] = "SHC_TMP";
#else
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
#if SHCASM_HAS_DEMANGLER
// The demangler's string pools, token stacks and output buffers.
char g_dm_cls_part_buf[512];
char g_dm_arr_buf[SHCASM_ROOM(2048, 1024)];
char g_dm_fmt_out[1024];
char g_dm_qual_str_buf[1024];
char g_dm_qual_part_buf[SHCASM_ROOM(512, 1536)];
char g_dm_fmt_tok[1024];
char g_dm_scope_str_buf[1024];
char g_dm_expr_buf[SHCASM_ROOM(2048, 1024)];
char g_dm_memptr_buf[512];
char g_dm_tok_buf[SHCASM_ROOM(2048, 3072)];
char g_parse_str_buf[1024];
shcasm_demangle_slot g_parse_stack[SHCASM_DM_SLOT_COUNT];
shcasm_demangle_slot g_saved_types[SHCASM_DM_SLOT_COUNT];
shcasm_demangle_pool_block *g_pool1_head;
shcasm_demangle_pool_block *SHCASM_VC4_VOLATILE g_pool1_cur;
shcasm_demangle_pool_block *g_pool2_head;
shcasm_demangle_pool_block *SHCASM_VC4_VOLATILE g_pool2_cur;
int g_tag_str_pos;
shcasm_demangle_slot g_fmt_stack[SHCASM_DM_SLOT_COUNT];
int g_arg_type_count;
int g_parse_str_pos;
shcasm_demangle_pool3_block *g_pool3_head;
shcasm_demangle_pool3_block *g_pool3_cur;
int g_pool3_used;
shcasm_demangle_buf g_dm_name_buf;
shcasm_demangle_buf g_dm_types_buf;
shcasm_demangle_buf g_dm_func_part_buf;
char g_tag_str_buf[1024];
shcasm_demangle_slot g_arg_types[SHCASM_DM_SLOT_COUNT];
int g_saved_type_count;
#endif
