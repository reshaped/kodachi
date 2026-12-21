// The native build's variables and constant data that its other sources
// leave undefined, and lnk_bind_table.
#include "lnk/text.h"
#include "lnk_command.h"
#include "lnk_debug.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_library.h"
#include "lnk_listing.h"
#include "lnk_sidecar.h"
#include "lnk_symbols.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"

int g_abort_requested;
short g_check_section, g_align_section, g_cpucheck, g_udfcheck;
int g_autopage, g_debug, g_echo, g_udf, g_exclude;
int g_format_seen, g_format;
int g_output_mode, g_output_id, g_library_mode, g_library_count;
int g_print_mode, g_print_id;
short g_directory_seen;
int g_directory_count;
lnk_directory *g_directories, *g_directory_table;
lnk_argument *g_arguments;
int g_current_command, g_previous_command;
int g_saved_output_id, g_entry_seen, g_entry_id;
int g_form, g_fsymbol;
int g_rom_count, g_start_count;
int g_log_seen, g_log_id, g_enable_sdebug;
char *g_string_table, *g_names;
int g_cpu_seen, g_cpu_id;
lnk_edit *g_edit_table, *g_edits;
lnk_definition *g_definition_table, *g_definitions;
int g_input_count, g_delete_seen, g_rename_seen, g_input_seen;
int g_edit_count, g_saved_edit_count;

char g_stock_stdout[1];
int g_file_count;
lnk_rom_pair *g_rom_table, *g_rom_pairs;
int g_rom_pair_count;
int *g_library_table, *g_libraries;
unsigned int g_start_record_count;
lnk_start_record *g_start_records;
int *g_fsymbol_table, g_fsymbol_count;
int *g_section_table, *g_sections, g_section_count;
int g_subcommand_seen, g_subcommand_id, g_command_pos;
void *g_subcommand_file;
const char g_read_mode[] = "r";
char g_command_buffer[COMMAND_BUFFER_SIZE], g_command_text[COMMAND_BUFFER_SIZE];
lnk_input *g_input_table, *g_inputs;
lnk_module *g_module_table, *g_modules;
lnk_exchange *g_exchange_table, *g_exchanges;
lnk_selection *g_selection_table, *g_selections, *g_replacement_selections;
lnk_start *g_start_table, *g_starts;
unsigned int g_start_capacity;
int g_exchange_count;
int g_symbol_count, g_ref_count;
int g_cpu_record_count;
int g_export_count;
int g_definition_count;
const char g_extensions[][5] = {
#include "lnk/extensions.inc"
};
const char g_abort_message[] = TEXT_ABORT_MESSAGE;
const char g_buffer_error[] = "656";

unsigned int g_elf_capacity = ELF_BUFFER_SIZE, g_elf_pos, g_elf_offset;
unsigned char *g_elf_buffer;
void *g_elf_input;
lnk_stream *g_elf_output;
lnk_half g_elf_half;
lnk_word g_elf_word;
unsigned char g_elf_ident[16], g_lookup_prefix[32], g_name_prefix[32];
lnk_segment *g_segments, *g_segment, *g_padding_segment, *g_copy_segment;
char *g_section_names;
const char g_elf_read_mode[] = "rb", g_elf_write_mode[] = "wb";
const char g_debug_name[] = TEXT_DEBUG_NAME, g_line_name[] = TEXT_LINE_NAME;
void *g_object_file;
lnk_shdr_block *g_shdr_blocks;
lnk_data_block *g_name_blocks, *g_name_tail;
unsigned int g_name_pos, g_name_bytes;
lnk_spool g_debug_spool, g_line_spool;
lnk_ehdr g_output_header;
unsigned char g_pad_byte;
lnk_output_section *g_output_sections;
int g_output_section_count;
unsigned int g_program_padding;
lnk_program_block *g_program_blocks, *g_program_tail;
lnk_phdr_block *g_phdr_blocks, *g_phdr_tail;
lnk_program *g_current_program;
lnk_phdr *g_current_phdr;
int g_program_index, g_program_count, g_phdr_index, g_phdr_count;
int g_address_width;
unsigned int g_elf_endian;
int g_machine_id;
short g_has_entry;
unsigned int g_entry_address, g_shdr_count;
const char g_machine_sh[] = "SH", g_h8300[] = TEXT_H8300,
           g_h8500[] = TEXT_H8500;
const char g_h8300h[] = TEXT_H8300H, g_h8300l[] = TEXT_H8300L;
const char g_h8s2000[] = TEXT_H8S2000, g_h8s2600[] = TEXT_H8S2600;
const char g_pid_format[] = TEXT_PID_FORMAT,
           g_suffix_format[] = TEXT_SUFFIX_FORMAT;
const char g_temp_env[] = TEXT_TEMP_ENV, g_temp_ext[] = TEXT_TEMP_EXT,
           g_debug_temp_ext[] = TEXT_DEBUG_TEMP_EXT;
char g_temp_name[32];
int g_access_status;
const char *g_debug_label = TEXT_DEBUG_LABEL, *g_line_label = TEXT_LINE_LABEL,
           *g_names_label = TEXT_NAMES_LABEL;
const char g_linker_name[] = TEXT_LINKER_NAME;
char g_linker_date[DATE_SIZE + 1];
const char g_piece_error[] = "650";
lnk_input_section *g_input_sections, *g_input_section;
lnk_module *g_input_module;
int *g_section_map, g_banked_address;
unsigned int g_piece_address;

unsigned char g_elf_repeat_buffer[LNK_CHUNK_CAPACITY];
lnk_rof_piece g_elf_pieces[PIECE_LIMIT], *g_elf_last_piece;
unsigned char g_elf_piece_buffer[PIECE_LIMIT * RECORD_LIMIT] = {0},
                                               *g_elf_piece_next;
lnk_rof_piece g_rof_output_pieces[PIECE_LIMIT], *g_rof_output_last_piece;
unsigned char g_rof_output_piece_buffer[PIECE_LIMIT * RECORD_LIMIT] = {0},
                                                      *g_rof_output_piece_next;

int g_debug_section_count = 9;
const char *g_debug_section_names[] = {
#include "lnk/debug_section_names.inc"
};
const char g_append_mode[] = "ab", g_debug_spool_ext[] = TEXT_DEBUG_SPOOL_EXT,
           g_line_spool_ext[] = TEXT_LINE_SPOOL_EXT;
int g_entry_module, g_entry_section;
unsigned int g_entry_bank;
int g_rof_version, g_debug_format;
lnk_chunk_block *g_chunk_blocks, *g_chunk_tail;
lnk_chunk_list *g_current_chunk;
unsigned int g_chunk_index, g_chunk_count;
lnk_spool *g_line_output, *g_debug_output;
lnk_shdr_block *g_shdr_tail;
lnk_shdr_entry *g_current_shdr;
int g_shdr_index;
unsigned int g_phdr_reserved, g_chunk_bytes, g_program_reserved,
    g_shdr_reserved;
lnk_data_block *g_name_base;
unsigned int g_debug_name_offset, g_line_name_offset, g_names_offset;
short g_rof_mode;
int g_rof_basename;
lnk_index g_input_index;
int *g_index_modules;
const char g_index_error[] = "654";
unsigned char g_index_key[INDEX_KEY_SIZE];

int g_library_heads[LIBRARY_LISTS], g_module_count;
lnk_library_node *g_library_nodes;
lnk_library_entry *g_library_entries;
lnk_import *g_imports;
int *g_exports;
int *g_library_tails[LIBRARY_LISTS];
lnk_library_node *g_library_node_table;
lnk_library_module *g_library_module_table;
lnk_library_entry *g_library_entry_table;
int *g_module_order_table;
char g_library_variable[] = TEXT_LIBRARY_VARIABLE;
char g_library_name[256];
lnk_cpu_record *g_cpu_records, *g_cpu_record_table;
lnk_stream *g_cpu_file;
unsigned int g_cpu_code, g_cpu_flag, g_cpu_variant;

lnk_rof_input *g_rof_input;
unsigned char g_rof_header[ROF_HEADER_BYTES];
int g_rof_formats;
const char g_sidecar_extensions[][5] = {
#include "lnk/sidecar_extensions.inc"
};
const lnk_producer g_producers[PRODUCER_COUNT] = {
#include "lnk/producers.inc"
};
short g_output_modules, g_rof_revision;
int g_rof_name1, g_rof_name2;
lnk_import *g_import_table;
char g_rof_symbol_name[256];
char g_sidecar_path[4104], g_object_path[4104], g_debug_path[4104];
char g_module_debug_path[4104];
char g_path_directory[PATH_BYTES], g_path_buffer[4100], *g_path_pos;
short g_unresolved;
int g_libraries_open;
const unsigned int g_address_limits[] = {0, 0xff, 0xffff, 0xffffff};
void *g_record_file;
int g_record_bytes, g_library_pos, g_library_end;
unsigned char g_library_data[1024], g_library_date[DATE_SIZE];
lnk_library_module *g_library_modules;
int *g_module_order;
int g_field_width;
lnk_module *g_symbol_modules;
char *g_edit_name;
lnk_edit_match *g_edit_match_table, *g_edit_matches;

int g_symbol_buckets[SYMBOL_BUCKETS], g_new_symbol, g_new_ref, g_ref_head;
lnk_symbol *g_symbol_table, *g_symbols;
lnk_symbol_info *g_symbol_aux_table, *g_symbol_aux;
lnk_symbol_ref *g_ref_table, *g_refs;
char *g_output_names;
lnk_input_section *g_rom_inputs;
lnk_output_section *g_rom_outputs;
lnk_module *g_rom_modules;
lnk_rom_pair *g_rom_commands;
lnk_data_block *g_side_name_tail;
int g_side_name_pos, g_side_name_bytes;

lnk_side_name_key *g_side_name_keys[SYMBOL_BUCKETS];
lnk_area *g_area_table, *g_areas;
int g_area_count;
const char g_path_error[] = "655", g_area_comma[] = ",", g_area_colon[] = ":";
char g_area_names[AREA_NAMES_SIZE];
lnk_stamp_block *g_stamp_tail;
int g_stamp_pos, g_stamp_count;
int g_dependency_offset, *g_dependency_table;
lnk_dependency_block *g_dependency_tail;
int g_dependency_pos, g_dependency_count;
int *g_export_table;
lnk_stamp_block *g_stamp_head;
lnk_data_block *g_side_name_head;
lnk_sidecar_sections *g_side_section_head, *g_side_section_tail;
lnk_sidecar_symbols *g_side_symbol_head, *g_side_symbol_tail;
lnk_dependency_block *g_dependency_head;
int g_side_section_pos, g_side_section_count;
int g_side_symbol_pos, g_side_symbol_count;
int g_area_pos_index;
int g_side_info[LNK_SIDE_WORDS];
char g_side_output[4104];
const char g_side_temp_ext[] = TEXT_SIDE_TEMP_EXT;
int g_side_prefix_size;
unsigned char g_side_prefix[1024];
unsigned char *g_rof_output_header;
int g_rof_imports, g_rof_exports, g_rof_module_id;

int g_rof_extra_count, g_rof_extra_head;
const char g_dbg_extension[] = "dbg";
lnk_rof_piece g_rof_pieces[PIECE_LIMIT], *g_rof_last_piece;
unsigned char g_rof_piece_buffer[PIECE_LIMIT * RECORD_LIMIT] = {0},
                                               *g_rof_piece_next;
int g_rof_piece_flags;
const unsigned int g_rof_bits[] = {
    1U,          2U,          4U,         8U,         16U,        32U,
    64U,         128U,        256U,       512U,       1024U,      2048U,
    4096U,       8192U,       16384U,     32768U,     65536U,     131072U,
    262144U,     524288U,     1048576U,   2097152U,   4194304U,   8388608U,
    16777216U,   33554432U,   67108864U,  134217728U, 268435456U, 536870912U,
    1073741824U, 2147483648U, 0xffffffffU};
const char g_reloc_format[] = TEXT_RELOC_FORMAT;
unsigned int g_reloc_address, g_reloc_mask;
char g_reloc_start, g_reloc_width;
lnk_bit_slice g_reloc_slices[SLICE_LIMIT];
const unsigned int g_reloc_bits[] = {
    0x80000000U, 0x40000000U, 0x20000000U, 0x10000000U, 0x08000000U,
    0x04000000U, 0x02000000U, 0x01000000U, 0x00800000U, 0x00400000U,
    0x00200000U, 0x00100000U, 0x00080000U, 0x00040000U, 0x00020000U,
    0x00010000U, 0x00008000U, 0x00004000U, 0x00002000U, 0x00001000U,
    0x00000800U, 0x00000400U, 0x00000200U, 0x00000100U, 0x00000080U,
    0x00000040U, 0x00000020U, 0x00000010U, 0x00000008U, 0x00000004U,
    0x00000002U, 0x00000001U};
unsigned char *g_reloc_tail;
char g_reloc_status, g_reloc_stack_error;
const char g_reloc_missing[] = "651", g_reloc_full[] = "652";
const char g_layout_hex[] = "%lx";
lnk_output_section *g_placement_outputs, *g_unplaced_outputs;
int *g_placement_names;
lnk_start *g_placement_starts;
lnk_input_section *g_placement_inputs;
lnk_stream *g_log_stream;

const char g_log_text[] = "%s";
const char g_log_mode[] = "w";
const char g_log_version[] = TEXT_LOG_VERSION;
const char g_log_copyright[] = TEXT_LOG_COPYRIGHT;
const char g_log_systems[] = TEXT_LOG_SYSTEMS;
const char g_log_license[] = TEXT_LOG_LICENSE;
const char g_log_done[] = TEXT_LOG_DONE;
const char g_log_abort[] = TEXT_LOG_ABORT;
const char g_log_status[] = TEXT_LOG_STATUS;
const char g_fsymbol_ext[] = TEXT_FSYMBOL_EXT,
           g_fsymbol_banner[] = TEXT_FSYMBOL_BANNER;
const char g_fsymbol_title[] = TEXT_FSYMBOL_TITLE;
const char g_fsymbol_dot[] = ".", g_fsymbol_date[] = TEXT_FSYMBOL_DATE;
const char g_fsymbol_label[] = TEXT_FSYMBOL_LABEL,
           g_fsymbol_wrap[] = TEXT_FSYMBOL_WRAP;
const char g_fsymbol_comma[] = ", ", g_fsymbol_break[] = TEXT_FSYMBOL_BREAK;
const char g_fsymbol_section[] = TEXT_FSYMBOL_SECTION,
           g_fsymbol_long[] = TEXT_FSYMBOL_LONG;
const char g_fsymbol_end[] = TEXT_FSYMBOL_END;
const char g_export_line[] = TEXT_EXPORT_LINE,
           g_equate_line[] = TEXT_EQUATE_LINE;
lnk_time *g_link_time;
const char g_date_digits[] = TEXT_DATE_DIGITS;

lnk_table g_tables[LNK_TABLE_COUNT];
lnk_layout g_layout[LNK_TABLE_COUNT];
int g_last_error;

const char g_delete_label[] = TEXT_DELETE_LABEL;
const char *g_edit_kinds[] = {
#include "lnk/edit_kinds.inc"
};
const char g_list_long[] = TEXT_LIST_LONG;
const char g_list_short[] = TEXT_LIST_SHORT;
const char g_list_kind[] = TEXT_LIST_KIND;
const char g_list_operation[] = TEXT_LIST_OPERATION;
const char g_rename_label[] = TEXT_RENAME_LABEL;
const char g_end_label[] = "END";
const char g_length_label[] = TEXT_LENGTH_LABEL;
const char g_list_space[] = " ";
const char g_list_version[] = TEXT_LIST_VERSION;
const char g_long_edit[] = TEXT_LONG_EDIT;
const char g_line_format[] = TEXT_LINE_FORMAT;
const char g_map_columns[] = TEXT_MAP_COLUMNS;
const char g_map_heading[] = TEXT_MAP_HEADING;
const char g_map_subcolumns[] = TEXT_MAP_SUBCOLUMNS;
const char g_map_title[] = TEXT_MAP_TITLE;
const char g_module_label[] = TEXT_MODULE_LABEL;
const char g_page_break[] = TEXT_PAGE_BREAK;
const char g_page_label[] = TEXT_PAGE_LABEL;
const char g_page_right[] = TEXT_PAGE_RIGHT;
const char g_page_top[] = TEXT_PAGE_TOP;
const char g_section_label[] = TEXT_SECTION_LABEL;
const char g_short_edit[] = TEXT_SHORT_EDIT;
const char g_start_label[] = TEXT_START_LABEL;
const char g_unit_label[] = TEXT_UNIT_LABEL;
const char g_version_bottom[] = TEXT_VERSION_BOTTOM;
const char g_version_left[] = TEXT_VERSION_LEFT;
int g_bank_width, g_bank_shift, g_list_page, g_list_line;
char g_list_address[20];

const char g_bank_format[] = TEXT_BANK_FORMAT;
const char g_define_banked[] = TEXT_DEFINE_BANKED;
const char g_define_columns[] = TEXT_DEFINE_COLUMNS;
const char g_define_format[] = TEXT_DEFINE_FORMAT;
const char g_define_linear[] = TEXT_DEFINE_LINEAR;
const char g_define_pair[] = TEXT_DEFINE_PAIR;
const char g_define_short[] = TEXT_DEFINE_SHORT;
const char g_define_title[] = TEXT_DEFINE_TITLE;
const char g_defined_label[] = TEXT_DEFINED_LABEL;
const char g_edit_heading[] = TEXT_EDIT_HEADING;
const char g_edit_indent[] = TEXT_EDIT_INDENT;
const char g_edit_title[] = TEXT_EDIT_TITLE;
const char g_edit_title_format[] = TEXT_EDIT_TITLE_FORMAT;
const char g_empty_name[] = "";
const char g_file_line[] = TEXT_FILE_LINE;
const char g_from_label[] = TEXT_FROM_LABEL;
const char g_listing_index_error[] = "700";
const char g_module_error[] = "701";
const char g_newline[] = "\n";
const char g_to_label[] = TEXT_TO_LABEL;
const char g_type_label[] = TEXT_TYPE_LABEL;
const char g_undefined_label[] = TEXT_UNDEFINED_LABEL;
const char g_unit_line[] = TEXT_UNIT_LINE;
const char g_unit_long[] = TEXT_UNIT_LONG;
const char g_value_label[] = TEXT_VALUE_LABEL;
lnk_input_section *g_listing_sections;
lnk_output_section *g_listing_outputs;
int g_map_module, g_map_section, g_map_type, g_map_access, g_map_rom;
const char *g_map_module_name, *g_map_unit_name, *g_map_section_name;
unsigned int g_map_start, g_map_end, g_map_length;
char g_map_low[20], g_map_high[20];

// These map a section's four-bit type and access fields to indexes into
// g_type_names and g_access_names.
const int g_map_types[] = {
#include "lnk/map_types.inc"
};
const int g_map_accesses[] = {
#include "lnk/map_accesses.inc"
};
const char *g_type_names[] = {
#include "lnk/type_names.inc"
};
const char *g_access_names[] = {
#include "lnk/access_names.inc"
};
const char *g_rom_labels[] = {
#include "lnk/rom_labels.inc"
};
const char g_attr_format[] = TEXT_ATTR_FORMAT;
const char g_attr_label[] = TEXT_ATTR_LABEL;
const char g_attributes_label[] = TEXT_ATTRIBUTES_LABEL;
const char g_map_banked[] = TEXT_MAP_BANKED;
const char g_map_banner[] = TEXT_MAP_BANNER;
const char g_map_fields[] = TEXT_MAP_FIELDS;
const char g_map_flat[] = TEXT_MAP_FLAT;
const char g_map_gap[] = TEXT_MAP_GAP;
const char g_map_range[] = TEXT_MAP_RANGE;
const char g_map_subtitle[] = TEXT_MAP_SUBTITLE;
const char g_map_unit_long[] = TEXT_MAP_UNIT_LONG;
const char g_map_unit_short[] = TEXT_MAP_UNIT_SHORT;
const char g_module_long[] = TEXT_MODULE_LONG;
const char g_module_short[] = TEXT_MODULE_SHORT;
const char g_out_banked[] = TEXT_OUT_BANKED;
const char g_out_flat[] = TEXT_OUT_FLAT;
const char g_section_long[] = TEXT_SECTION_LONG;
const char g_section_short[] = TEXT_SECTION_SHORT;
const char g_short_module[] = TEXT_SHORT_MODULE;
const char g_total_format[] = TEXT_TOTAL_FORMAT;
const char g_total_label[] = TEXT_TOTAL_LABEL;
const char g_unit_indent[] = TEXT_UNIT_INDENT;
int *g_symbol_order;
int g_symbol_lines, g_symbol_page, g_listed_symbols, g_listing_module,
    g_listing_kind;
char g_symbol_address[20];

// g_symbol_kinds names a symbol's kind by g_listing_kind. g_symbol_titles,
// g_symbol_columns and g_undefined_titles hold a format for each mode that
// list_crossref and list_undefined take. The format at LISTING_PRINT writes
// to the PRINT file, or to the console when PRINT names no file. The one at
// LISTING_CONSOLE writes LIST's output to the console. The two modes' formats
// are the same.
const char *g_symbol_kinds[] = {
#include "lnk/symbol_kinds.inc"
};
const char *g_defined_title = TEXT_DEFINED_TITLE;
const char *g_undefined_title = TEXT_UNDEFINED_TITLE;
const char *g_symbol_titles[] = {
#include "lnk/symbol_titles.inc"
};
const char *g_symbol_columns[] = {
#include "lnk/symbol_columns.inc"
};
const char *g_undefined_titles[] = {
#include "lnk/undefined_titles.inc"
};
const char g_symbol_label[] = TEXT_SYMBOL_LABEL;
const char g_address_label[] = TEXT_ADDRESS_LABEL;
const char g_kind_label[] = TEXT_KIND_LABEL;
const char g_symbol_flat[] = TEXT_SYMBOL_FLAT;
const char g_symbol_banked[] = TEXT_SYMBOL_BANKED;
const char g_undef_file[] = TEXT_UNDEF_FILE;
const char g_undef_indent[] = TEXT_UNDEF_INDENT;
const char g_undef_columns[] = TEXT_UNDEF_COLUMNS;
const char g_undef_long[] = TEXT_UNDEF_LONG;
const char g_undef_short[] = TEXT_UNDEF_SHORT;

const char *g_link_argv[LINK_ARGUMENTS];
int g_ws_mode;

// g_field_text holds the field match_command_field reads. It has room for a
// field as long as a command line, after a length byte. A module name has its
// length byte at [0] and its text after it. Any other field starts at [0].
// Each ends in a NUL. g_field_mangled holds a length byte and a field's
// mangled name.
char g_field_text[COMMAND_BUFFER_SIZE + 1], g_field_mangled[1024];
int g_argument_count, g_argument_capacity;
lnk_argument *g_argument_table, *g_old_arguments;
lnk_subcommand_line *g_subcommand_lines;
int g_continue_pos;
const char g_continuation_prompt[] = "- ";
int g_interactive, g_link_argc;
int *g_invocations;
const char g_command_prompt[] = ": ";
int *g_invocation_table, g_invocation_count, g_subcommand_count;
lnk_subcommand_line *g_subcommand_table;
const char g_command_banner[] = TEXT_COMMAND_BANNER;
const char g_command_header[] = TEXT_COMMAND_HEADER;
const char g_command_title[] = TEXT_COMMAND_TITLE;
const char g_command_entry[] = TEXT_COMMAND_ENTRY;
const char g_subcommand_header[] = TEXT_SUBCOMMAND_HEADER;
const char g_subcommand_title[] = TEXT_SUBCOMMAND_TITLE;
const char g_listing_temp_ext[] = TEXT_LISTING_TEMP_EXT;
char g_listing_temp_name[16];
const char g_completed_message[] = TEXT_COMPLETED_MESSAGE;
const char g_format_error[] = "653";
unsigned char *g_saved_strings;

void lnk_bind_table(int slot)
{
    void *data = g_tables[slot].data;
    int count = g_tables[slot].count;

    switch (slot) {
    case LNK_STRING_TABLE:
        g_string_table = data;
        break;
    case LNK_SUBCOMMAND_TABLE:
        g_subcommand_table = data;
        g_subcommand_count = count;
        break;
    case LNK_INPUT_TABLE:
        g_input_table = data;
        g_input_count = count;
        break;
    case LNK_LIBRARY_TABLE:
        g_library_table = data;
        g_library_count = count;
        break;
    case LNK_EDIT_TABLE:
        g_edit_table = data;
        g_edit_count = count;
        break;
    case LNK_EXCHANGE_TABLE:
        g_exchange_table = data;
        g_exchange_count = count;
        break;
    case LNK_SELECTION_TABLE:
        g_selection_table = data;
        break;
    case LNK_DEFINITION_TABLE:
        g_definition_table = data;
        g_definition_count = count;
        break;
    case LNK_START_TABLE:
        g_start_table = data;
        g_start_count = count;
        break;
    case LNK_SECTION_TABLE:
        g_section_table = data;
        g_section_count = count;
        break;
    case LNK_CPU_RECORD_TABLE:
        g_cpu_record_table = data;
        g_cpu_record_count = count;
        break;
    case LNK_ROM_TABLE:
        g_rom_table = data;
        g_rom_count = count;
        break;
    case LNK_MODULE_TABLE:
        g_module_table = data;
        g_module_count = count;
        break;
    case LNK_OUTPUT_SECTIONS:
        g_output_sections = data;
        g_output_section_count = count;
        break;
    case LNK_INPUT_SECTIONS:
        g_input_sections = data;
        break;
    case LNK_LIBRARY_NODE_TABLE:
        g_library_node_table = data;
        break;
    case LNK_LIBRARY_MODULE_TABLE:
        g_library_module_table = data;
        break;
    case LNK_LIBRARY_ENTRY_TABLE:
        g_library_entry_table = data;
        break;
    case LNK_REF_TABLE:
        g_ref_table = data;
        g_ref_count = count;
        break;
    case LNK_IMPORT_TABLE:
        g_import_table = data;
        break;
    case LNK_MODULE_ORDER_TABLE:
        g_module_order_table = data;
        break;
    case LNK_SECTION_MAP:
        g_section_map = data;
        break;
    case LNK_INVOCATION_TABLE:
        g_invocation_table = data;
        g_invocation_count = count;
        break;
    case LNK_SYMBOL_TABLE:
        g_symbol_table = data;
        g_symbol_count = count;
        break;
    case LNK_SYMBOL_AUX_TABLE:
        g_symbol_aux_table = data;
        break;
    case LNK_EXPORT_TABLE:
        g_export_table = data;
        g_export_count = count;
        break;
    case LNK_EDIT_MATCH_TABLE:
        g_edit_match_table = data;
        break;
    case LNK_DIRECTORY_TABLE:
        g_directory_table = data;
        g_directory_count = count;
        break;
    case LNK_INDEX_MODULES:
        g_index_modules = data;
        break;
    case LNK_DEPENDENCY_TABLE:
        g_dependency_table = data;
        break;
    case LNK_FSYMBOL_TABLE:
        g_fsymbol_table = data;
        g_fsymbol_count = count;
        break;
    }
}
