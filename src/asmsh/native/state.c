// The native build's variables, those the tables leave undefined. Where a
// header leaves an array's size open, the array holds at least what the
// original's does.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_dsp.h"
#include "asmsh_elf.h"
#include "asmsh_expression.h"
#include "asmsh_file.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_operand.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_symbol.h"
#include "asmsh_sysrof.h"
#include "asmsh_types.h"

asmsh_line_mark g_line_marks[MARK_LIMIT];
char g_line_mark_count;
unsigned char g_has_marks;
int g_error_count, g_warning_count;
unsigned char g_previous_line;
FILE *g_log_file;

char g_float_warning;

asmsh_dsp_slot g_dsp_operation_slots[2], g_dsp_transfer_slots[2];
short g_dsp_immediate_class;
asmsh_expression *g_dsp_immediate;
asmsh_repeat_record *g_repeat_record;

asmsh_elf_strings g_section_names, g_debug_strings;
int g_elf_names_total, g_elf_debug_total;
asmsh_elf_relocations g_debug_relocs, g_line_relocs;
asmsh_line_table *g_elf_line_head, *g_last_elf_line;
asmsh_elf_scope *g_elf_scope_head, *g_elf_current_scope;
short g_elf_root_source, g_elf_source_id;
FILE *g_elf_file;
char g_elf_output_path[256], *g_elf_filename;
unsigned int g_elf_debug_start, g_elf_line_start;
unsigned int g_elf_debug_size, g_elf_line_size;
long g_elf_section_cursor;
asmsh_symbol *g_elf_symbol_head, *g_elf_symbol;
asmsh_section *g_elf_code_section;
int g_elf_relocated;
unsigned char g_relocation_buffer[64000];
FILE *g_elf_spill;
char *g_elf_directory;
char *g_dwi_path;
char g_dwi_filename[DWI_PATH_BYTES], g_dwi_directory[DWI_PATH_BYTES];
FILE *g_dwi_file;

int g_grammar_state, g_previous_state;
asmsh_transition *g_grammar_path;
int g_prefix_position;
int g_operator_depth;
signed char g_operator_stack[OPERATOR_STACK_BYTES];
const char *g_expression_text, *g_expression_end, *g_expression_cursor;
int g_has_atom;
const char *g_atom_text;
int g_atom_length;
int g_dispatched_token;
int g_unary_minus;
unsigned char g_operand_lead;
int g_paren_depth, g_nested_depth, g_at_depth, g_prior_at_depth;
int g_outer_depth, g_inner_depth;
int g_operand_parse;
int g_hex_float;
char g_number_parse;
const asmsh_symbol *g_address_symbol;
short g_operand_count;
int g_atom_flags, g_operand_flags, g_atom_mode, g_restored_terms;
int g_restricted_atom, g_operand_pending, g_operand_state;
int g_term_count, g_term_capacity;
asmsh_term *g_term_head, *g_term_tail;
asmsh_term *g_current_term, *g_previous_term;
int g_expression_count, g_expression_capacity;
asmsh_expression *g_expressions, *g_expression_tail;
asmsh_expression *g_current_expression;
asmsh_term *g_term_top;
asmsh_term g_term_stack[TERM_STACK_SIZE];
asmsh_term g_eval_left, g_eval_right;

unsigned char g_file_flags;
short g_input_prefix_length, g_input_stem_length;
char g_listing_buffer[OPTION_ROOM(PATH_NAME_BYTES)];
char g_input_filename[OPTION_ROOM(PATH_NAME_BYTES)];
char g_line_temp_buffer[PATH_NAME_BYTES];
char g_elf_temp_buffer[PATH_NAME_BYTES];
char *g_elf_temp_path;
const char *g_line_temp_path;

unsigned char g_row_flags;
char g_listing_flags;
char g_listing_label[3];
asmsh_value g_render_address;
unsigned char g_render_address_set;
int g_render_remaining;
char g_render_bytes[RENDER_BYTES];
const char *g_render_cursor;
unsigned char g_list_settings[7];
short g_listing_event;
int g_listing_pending;
short g_listing_kind;
unsigned char g_listing_status, g_listing_saved;
int g_statement_lines;
short g_listing_count;
asmsh_listing_record g_listing_record;
asmsh_mark_record g_mark_record;
unsigned char g_listing_staged;
unsigned char g_repeat_listing, g_eof_listing, g_listing_hold;
asmsh_line_mark g_read_marks[MARK_LIMIT];
char g_read_mark_count;
int g_listing_page;
short g_page_row, g_page_length, g_page_width;
signed char g_page_kind;
unsigned char g_page_lines_set, g_page_columns_set;
unsigned char g_page_break_pending;
unsigned char g_title_text[60], g_title_length;
FILE *g_listing_stream;
char *g_listing_path;
unsigned char g_listing_buffer_line[512], g_page_buffer[512];
asmsh_line_mark g_saved_marks[MARK_LIMIT];
asmsh_symbol *g_reference_symbol;
asmsh_references *g_reference_block;
signed char g_reference_index;
unsigned char g_expand_enabled;
FILE *g_expand_stream;
char *g_expand_path, g_expand_name[OPTION_ROOM(PATH_NAME_BYTES)];

asmsh_pool_slot g_pool_slots[POOL_LIMIT + 1];
unsigned char g_auto_literal, g_literal_selected;
asmsh_pool_start g_pool_start;
asmsh_literal_record g_literal_record;
asmsh_literal_lines g_literal_lines;
short g_pool_padding;

short g_capturing, g_capture_mode;
asmsh_macro_definition *g_macro_definitions, *g_macro_definition;
asmsh_macro_call *g_macro_call;
short g_macro_depth;
char g_macro_line[256];
char *g_macro_cursor;
short g_macro_comment;
int g_macro_serial, g_argument_index, g_reading_arguments;
short g_keep_argument_spaces;
asmsh_variable *g_variables;
char g_stream_data[516], *g_stream_out, *g_stream_cursor;
int g_stream_pending, g_stream_length, g_stream_status;
int g_stream_remaining;
char g_stream_delimiter, *g_stream_text;
short g_condition_state;
asmsh_conditional *g_conditionals;
short g_conditional_depth;
asmsh_iteration *g_iteration, *g_iteration_writer;
short g_awhile_depth, g_arepeat_depth;
int g_while_limit;
char *g_iteration_line;
short g_iteration_ending, g_iteration_scanning;

unsigned char *g_pool_next;
int g_pool_available;

asmsh_operand_context g_operand_pool[OPERAND_CONTEXTS];
asmsh_operand_context *g_first_operand, *g_operand_context;
int g_operand_number;
int g_operand_error;
int g_operand_end;
char g_operand_marker, g_operand_delimiter;
int g_precision;
int g_node_capacity, g_node_count;
asmsh_operand_node *g_node_pool, *g_node_tail, *g_last_node;
asmsh_operand_node *g_operand_nodes;
char *g_operand_text, g_operand_buffer[256];
int g_template_length;
unsigned char g_generated_flags, g_generated_text[256];
short g_generated_position, g_generated_length, g_generated_index;
short g_relocation_offset;
short g_instruction_size, g_instruction_count, g_fragment_length;
unsigned char g_collecting_fragments, g_instruction_buffer[256];
asmsh_operand_record *g_active_operand;
asmsh_expression *g_active_expression;
asmsh_operand_header g_operand_header;
asmsh_operand_record g_operand_record;
asmsh_operand_size g_operand_size;

signed char g_object_mode;
unsigned char g_list_mode, g_source_mode;
unsigned char g_cross_reference, g_section_mode;
unsigned char g_show_conditional, g_show_reserved, g_show_calls;
unsigned char g_show_definitions, g_show_expansions, g_show_code;
asmsh_default_modes g_default_modes;
signed char g_debug_mode;
char g_abort_level;
signed char g_keep_object;
signed char g_byte_order;
unsigned char g_data_order;
unsigned char g_endian_set;
char g_round_mode, g_denormal_mode;
char g_outcode;
unsigned char g_private_option, g_emulation, g_error_path;
unsigned char g_listing_option, g_page_option, g_title_option;
char g_program_set;
unsigned char g_width_a_set, g_width_b_set;
unsigned char g_option_21;
unsigned char g_cpu_option, g_cpu_settled;
const char *g_option_cursor;
char *g_input_files;
asmsh_include_path *g_include_head, *g_include_tail;
short g_include_count;
char g_ws_name[PATH_NAME_BYTES], *g_ws_path;
FILE *g_ws_stream;
char g_log_filename[OPTION_ROOM(PATH_NAME_BYTES)], *g_log_path;

asmsh_packet g_packet;
asmsh_term_record g_term_record;
asmsh_record_queue g_packet_queue;
FILE *g_packet_stream, *g_line_stream;
unsigned char g_pass_flags;

char g_source_text[SOURCE_LINE_BYTES + 1];
unsigned char g_from_expansion;
asmsh_source *g_source;
short g_source_kind;
void *g_file_context;
short g_iteration_in_macro;
int g_sources_finished, g_open_groups;
char *g_token_cursor, *g_token_start, g_token_separator;
short g_token_length;
char g_token_started, g_token_status;
unsigned char g_token_mode;
unsigned char g_cache_pending;
int g_cached_length;
char g_cached_text[SOURCE_LINE_BYTES];
asmsh_record_node *g_line_head, *g_line_cursor;
int g_source_line, g_file_line;
short g_file_number;
const unsigned char *g_primary_input;
FILE *g_primary_stream;
int g_primary_line;
short g_include_level, g_include_limit;
FILE *g_input_streams[INCLUDE_LEVELS];
char g_include_paths[INCLUDE_LEVELS][256];
int g_include_lines[INCLUDE_LEVELS], g_parent_lines[INCLUDE_LEVELS];
short g_include_files[INCLUDE_LEVELS], g_include_depths[INCLUDE_LEVELS + 1];
char g_saved_paths[INCLUDE_LEVELS][512];
long g_saved_positions[INCLUDE_LEVELS];
asmsh_include_entry *g_include_first, *g_include_next;
unsigned char g_source_pending, g_include_pending;
char g_diagnostic_buffer[256], g_next_buffer[256];
asmsh_defined_bucket g_defined_buckets[DEFINE_NAME_BYTES + 1];
unsigned char g_defined_initial[128];
unsigned char g_define_active, g_define_reached, g_define_pending;
asmsh_defined_name *g_define_first, *g_define_next;
asmsh_source_node *g_source_node, *g_source_tree, *g_source_top;
unsigned char g_mapping_pending;
asmsh_source_name *g_source_names, *g_source_name;
asmsh_source_name *g_source_name_tail;
asmsh_source_name *g_statement_source;
int g_statement_line;
char g_include_directories[INCLUDE_LEVELS][256];

unsigned char g_statement_kind;
char *g_field_text;
short g_field_length;
char g_field_status;
char g_field_separator;
asmsh_symbol_name g_label;
char g_has_label, g_label_local;
unsigned char g_statement_skipped;
asmsh_value g_statement_size;
int g_line_serial, g_line_number;
short g_line_file, g_statement_level;
char g_line_expanded;
const asmsh_operation *g_operation;
const asmsh_suffix *g_suffix;
const asmsh_qualifier *g_qualifier;
int g_form_mask;
const asmsh_opcode_form *g_opcode_form;
const asmsh_operand_table *g_opcode_table;
unsigned char g_opcode_state;
const void *g_opcode_detail;
char g_opcodes_ready;

int g_local_block;
char g_debug_symbols;
asmsh_symbol *g_sorted_symbols[SYMBOL_GROUPS];

FILE *g_object_file;
short g_record_length, g_relocation_length;
unsigned char g_record[257], g_relocation_record[257];
char g_record_pending;
short g_count_offset, g_byte_count;
unsigned short g_section_index;
asmsh_value g_record_location;
unsigned int g_record_kinds;
int g_import_count, g_export_count;
const unsigned char *g_object_path;
char g_object_name[OPTION_ROOM(PATH_NAME_BYTES)];
unsigned char g_module_stamp[STAMP_BYTES];
signed char g_module_bits;
unsigned char g_target_unit;
unsigned char g_has_entry;
unsigned short g_entry_id;
asmsh_value g_entry_address;
asmsh_section *g_entry_section;
short g_program_length;
unsigned char g_program_name[PROGRAM_NAME_BYTES];
asmsh_record_queue g_line_queue;
int g_line_count;
unsigned char g_line_state;
unsigned char g_line_pending;
unsigned char g_line_flags;
asmsh_source_file *g_source_files, *g_source_tail;
unsigned short g_source_count;

asmsh_symbol *g_symbol_buckets[SYMBOL_BUCKETS];
asmsh_section *g_sections, *g_section_tail;
unsigned int g_section_count;
char g_section_state;
asmsh_section *g_section;
int g_section_id;
asmsh_value g_location;
