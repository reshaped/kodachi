// One run handles one request. The streams and symbol table span the
// run. Each function gets a new list of blocks.
#ifndef SHCPEP_STATE_H
#define SHCPEP_STATE_H

#include "shcpep_types.h"

// The literal and size passes read the same request through a second
// pointer. The driver takes a copy of extra_pep before opening .sua.
extern shc_cmn_info *g_driver_info;
extern shc_cmn_info *g_driver_info_dup;
extern int g_stage_flags;

#define SHCPEP_TRACE_SCAN 0x02
#ifndef SHCPEP_TRACE_OPERANDS
#define SHCPEP_TRACE_OPERANDS 0x04
#endif
#define SHCPEP_TRACE_LABELS 0x08
#define SHCPEP_TRACE_REGISTERS 0x10
#define SHCPEP_TRACE_COMMON_CODE 0x20
#define SHCPEP_TRACE_BLOCKS 0x40
#define SHCPEP_TRACE_DELAY 0x80
#define SHCPEP_TRACE_REMAP 0x100
#define SHCPEP_SKIP_FLOW_GRAPH 0x400
#define SHCPEP_SKIP_BLOCK_PASSES 0x800
#define SHCPEP_TRACE_NODES 0x2000
#define SHCPEP_FIXED_INPUT_NAMES 0x10000

// These extra_assembler bits affect the reach of a literal load.
// Outside a delay slot SHCASM can insert a NOP after a register MOV
// to R0. In R10 it can also put one before SHAD or SHLD.
#define SHCPEP_NOP_AFTER_R0_COPY 0x0400
#define SHCPEP_NOP_BEFORE_DYNAMIC_SHIFT 0x0200
#define SHCPEP_EXPAND_FLOAT_OPS 0x40
#define SHCPEP_SYNTHESIZE_IMMEDIATE 0x1000

extern shc_file *g_sua_fp;
extern shc_file *g_sub_fp;
extern shc_file *g_asb_fp;
extern shc_file *g_ofb_fp;
extern shc_file *g_lit_fp;

extern short g_asb_trailer_field1;
extern short g_asb_trailer_field2;
extern unsigned char g_asb_trailer_block[SHC_AS_TRAILER_BYTES];

// g_current_symbol is scratch space for a lookup or a walk. The
// label number is a hash key, never an index into g_symbol_records.
extern shcpep_symbol *g_symbol_records;
extern shcpep_symbol *g_last_symbol_record;
extern shcpep_symbol *g_current_symbol;
extern shcpep_symbol *g_label_hash_table[SHCPEP_LABEL_BUCKETS];
extern short g_max_label_no;

// Each index selects a function's auxiliary record. The stack travel
// of a runtime call instead comes from its label number.
extern shcpep_func_aux *g_func_aux_table;
extern int g_cur_func_idx;
extern int g_remap_func_idx;
extern int g_pending_r0_arg_copy;
extern int g_sp_travel;
extern int g_helper_sptravel_table[];

// Holding the current record lets the next block consume it without
// reading again. An inserted record can also displace one into the
// pending slot. That record precedes the next one on disk.
extern shcpep_psd g_zero_psd;
extern shcpep_psd *g_cur_sua_rec;
extern shcpep_psd *g_pending_sua_rec;
extern int g_hold_sua_rec;
extern int g_sua_eof;
extern int g_func_end_flag;
extern int g_copy_rest_verbatim;
extern shc_cmn_section *g_cur_section;
extern int g_in_program_section;

// Allocation pressure can force a flush while a function is still
// being read. Only the unflushed blocks remain available to a pass.
extern shcpep_node *g_current_node_list;
extern shcpep_node *g_last_block;
extern shcpep_node *g_active_block;
extern int g_flushed_flag;
extern int g_branch_rewrite_pass;

#define SHCPEP_SWITCH_DEPTH 20
extern shcpep_sw_marker_pair g_switch_markers[SHCPEP_SWITCH_DEPTH];
extern int g_switch_marker_count;
extern short g_seen_switch_end;
extern shcpep_node *g_switch_clean_cursor;
extern int g_in_switch_clean;

#endif // SHCPEP_STATE_H
