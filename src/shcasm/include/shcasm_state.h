// The state that layout, scheduling, expansion and output share.
#ifndef SHCASM_STATE_H
#define SHCASM_STATE_H

#include "shcasm_types.h"

// compute_record_code_size and decide_literal_pool_placement read the request
// through g_request_copy, which holds the same pointer as g_request.
//
// R26 and R28 build some functions unoptimized. Those read the unsigned flags
// little_endian, align16, asm_line_directives and abs16 through a cast to char.
// Without the casts, each such function is 1 to 4 bytes longer in those
// releases.
extern shc_cmn_info *g_request;
extern shc_cmn_info *g_request_copy;

// The output channels, by SHCASM_CHANNEL_ number.
extern shcasm_output_channel g_output_channels[SHCASM_CHANNEL_COUNT];

// What load_symbol_stream reads: the symbols in their order, the buckets that
// find one by its ID, and the functions' records. The symbols that SHCASM
// creates join the buckets too.
extern shcasm_sym_entry *g_symbol_base;
extern shcasm_sym_entry *g_symbol_hash[SHCASM_SYMBOL_HASH_SIZE];
extern shcasm_aux_rec *g_aux_record_table;

// A record of zeros, which empties a queue's entry.
extern shcasm_inst_record g_zero_record;

// The changes to R15 that no operand shows, for the debug records.
extern shcasm_sp_adjustment *g_debug_sp_list;

// The last pass's input: .sua or .sub, .lit, and the source lines for the
// listing. g_source_listing_at_end is 1 once the source lines run out.
extern shc_file *g_backend_record_input;
extern shc_file *g_lit_input;
extern shc_file *g_source_listing_input;
extern char g_source_listing_at_end;

// The section being written and its kind, the count of output sections, and
// for each kind of the section its output number, its location counter and its
// offset in the object file.
extern shc_cmn_section *g_current_section;
extern short g_current_section_kind;
extern short g_section_count;
extern short g_section_numbers[SHCASM_SECTION_KINDS];
extern int *g_section_location_counters[SHCASM_SECTION_KINDS];
extern int g_section_object_offsets[SHCASM_SECTION_KINDS];
// The location counter of the kind being written.
#define CURRENT_LOCATION (*g_section_location_counters[g_current_section_kind])

// The bytes of the data records written since the last one that selected a
// section, the address of the next instruction, and whether the next data must
// start a new object record.
extern short g_section_data_bytes;
extern int g_location_counter;
extern int g_object_record_break;

// The sum of the section sizes, or whether any isn't 0, as
// finish_layout_passes says.
extern int g_program_size;

// The worst severity reported, which gives the stage's exit status.
extern int g_max_error_severity;

// The last label number in use. Then the counts that go back to the request:
// the local labels written to the text or the listing, the imports and the
// exports.
extern short g_last_label_number;
extern short g_new_symbol_count;
extern short g_import_symbol_count;
extern short g_export_symbol_count;

// 1 where a symbol is addressed from GBR but $G0 holds no data. $G0 gets an
// output section all the same.
extern char g_needs_empty_g0;

// The last pass's literals, which layout's pass zero uses before it, and the
// label of the pool that pass one or the last pass is filling.
extern shcasm_literal_table g_word_literal_table;
extern shcasm_literal_table g_long_literal_table;
extern short g_literal_pool_label;

// The label of the function being expanded.
extern short g_function_label_pass2;

// Each register's name, by its SHC_REG_ number, and the set of the runtime
// helpers that the module refers to.
extern const char *g_register_names[];
extern char g_runtime_routines_used[SHCASM_RUNTIME_BITMAP_BYTES];

#endif // SHCASM_STATE_H
