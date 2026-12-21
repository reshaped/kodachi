// The linker's tables: arrays of records that grow as a link needs them, each
// known by its number. resize_table grows one, which can move its records. So
// each table has a pointer of the moment, as g_input_table, and most have a
// working pointer too, as g_inputs, which code sets from the first before it
// indexes.
//
// In the originals a table's pointer and its count are fields of the table's
// entry in g_tables, under a second name. The native build keeps them as
// variables, which lnk_bind_table sets after each change.
#ifndef LNK_TABLES_H
#define LNK_TABLES_H

#include "lnk_types.h"

// g_tables' slots, some of which no table uses.
#define LNK_TABLE_COUNT 40

// Each table's number, under its pointer's name.
#define LNK_STRING_TABLE 0
#define LNK_SUBCOMMAND_TABLE 1
#define LNK_INPUT_TABLE 2
#define LNK_LIBRARY_TABLE 3
#define LNK_EDIT_TABLE 4
#define LNK_EXCHANGE_TABLE 5
#define LNK_SELECTION_TABLE 6
#define LNK_DEFINITION_TABLE 7
#define LNK_START_TABLE 8
#define LNK_SECTION_TABLE 9
#define LNK_CPU_RECORD_TABLE 10
#define LNK_ROM_TABLE 12
#define LNK_MODULE_TABLE 13
#define LNK_OUTPUT_SECTIONS 14
#define LNK_INPUT_SECTIONS 15
#define LNK_LIBRARY_NODE_TABLE 17
#define LNK_LIBRARY_MODULE_TABLE 18
#define LNK_LIBRARY_ENTRY_TABLE 20
#define LNK_REF_TABLE 22
#define LNK_IMPORT_TABLE 24
#define LNK_MODULE_ORDER_TABLE 28
#define LNK_SECTION_MAP 30
#define LNK_INVOCATION_TABLE 31
#define LNK_SYMBOL_TABLE 32
#define LNK_SYMBOL_AUX_TABLE 33
#define LNK_EXPORT_TABLE 34
#define LNK_EDIT_MATCH_TABLE 35
#define LNK_DIRECTORY_TABLE 36
#define LNK_INDEX_MODULES 37
#define LNK_DEPENDENCY_TABLE 38
#define LNK_FSYMBOL_TABLE 39

// A string reserves STRING_BLOCK bytes of g_string_table at a time. Once it is
// written, the bytes it left unused go back to the table.
#define STRING_BLOCK 600

// VC5.0 breaks ties between a function's globals by their places in the order
// of declaration, so the tables come in the order its code needs. The symbol
// passes' are first.

// g_edit_match_table, the modules each DELETE or RENAME matched.
extern lnk_edit_match *g_edit_matches, *g_edit_match_table;

// g_symbol_table, the symbols, and g_symbol_aux_table, which runs beside it.
extern lnk_symbol *g_symbol_table, *g_symbols;
extern int g_symbol_count;
extern lnk_symbol_info *g_symbol_aux_table, *g_symbol_aux;

// g_export_table, each module's exports from its first_export, as indexes in
// g_symbol_table.
extern int *g_export_table, *g_exports, g_export_count;

// g_import_table, each module's imports from its first_import.
extern lnk_import *g_import_table, *g_imports;

// g_output_sections, the output sections.
extern int g_output_section_count;
extern lnk_output_section *g_output_sections;

// g_section_map, each output section's index after the sort, by its index
// before.
extern int *g_section_map;

// g_input_table, the inputs.
extern lnk_input *g_input_table, *g_inputs;
extern int g_input_count;

// g_library_node_table, the libraries read.
extern lnk_library_node *g_library_node_table, *g_library_nodes;

// g_module_table, the inputs' modules. A pass that walks them holds it in
// g_symbol_modules or g_modules.
extern int g_module_count;
extern lnk_module *g_module_table, *g_modules, *g_symbol_modules;

// g_edit_table, the DELETE and RENAME edits.
extern lnk_edit *g_edit_table, *g_edits;
extern int g_edit_count;

// g_definition_table, the DEFINE definitions.
extern lnk_definition *g_definition_table, *g_definitions;
extern int g_definition_count;

// g_string_table, the string table. Most names are offsets in it.
extern char *g_string_table;

// The buffer most of read_record's callers read into, and an address field's
// width in bytes, from the first input's attributes.
extern unsigned char g_library_data[];
extern int g_field_width;

// g_subcommand_table, the subcommand lines read for the log.
extern lnk_subcommand_line *g_subcommand_table, *g_subcommand_lines;
extern int g_subcommand_count;

// g_invocation_table, the string offsets of the lines from before the prompt.
// The first is the command line, LNK and its arguments. Each message reported
// while it was read follows. The listing prints them all, and the log those
// after the command line.
extern int *g_invocation_table, *g_invocations, g_invocation_count;

// g_library_table, the string offsets of the LIBRARY paths.
extern int *g_library_table, *g_libraries;
extern int g_library_count;

// g_exchange_table, the EXCHANGE commands, and g_selection_table, the modules
// they select.
extern lnk_exchange *g_exchange_table, *g_exchanges;
extern int g_exchange_count;
extern lnk_selection *g_selection_table, *g_selections;

// g_start_table, the START entries, and g_section_table, the string offsets of
// the sections they place.
extern lnk_start *g_start_table, *g_starts;
extern int g_start_count;
extern int *g_section_table, *g_sections, g_section_count;

// The CPU file's address ranges, in g_cpu_record_table. check_cpu_ranges tests
// each output section against them and expects them in ascending order.
extern lnk_cpu_record *g_cpu_record_table, *g_cpu_records;
extern int g_cpu_record_count;

// g_rom_table, the ROM pairs.
extern lnk_rom_pair *g_rom_table, *g_rom_pairs;
extern int g_rom_count;

// g_directory_table, the DIRECTORY definitions.
extern lnk_directory *g_directory_table, *g_directories;
extern int g_directory_count;

// g_fsymbol_table holds the string offsets of FSYMBOL's section names.
extern int *g_fsymbol_table, g_fsymbol_count;

// g_input_sections, the modules' sections.
extern lnk_input_section *g_input_sections, *g_input_section;

// g_ref_table, the references.
extern lnk_symbol_ref *g_ref_table, *g_refs;
extern int g_ref_count;

// g_index_modules, the string offsets of modules' debug file paths. Each is the
// path an input's index gives the module (find_index_module), or the .DWF path
// beside its object.
extern int *g_index_modules;

// g_dependency_table, the string offsets of the files modules depend on.
extern int *g_dependency_table;

// g_library_entry_table, the symbols that the libraries' modules export.
// g_library_module_table has the modules, and g_module_order_table their
// indices sorted by block, the order of the library file.
extern lnk_library_entry *g_library_entry_table, *g_library_entries;
extern lnk_library_module *g_library_module_table, *g_library_modules;
extern int *g_module_order_table, *g_module_order;

// Clear every table descriptor without freeing its data. Reset most of the
// options and START's records for a new link. LOG's state carries over, so a
// LOG in a later link reports LNK_DUPLICATE_OPTION as a repeat.
void SHC_CDECL initialize_tables(void);

// Grow table by count records, or shrink it by -count. Return the index of the
// first new record, or the count before a shrink. Growth can move the data.
// Running out of memory or shrinking below 0 is fatal. Once the string table
// holds data, growing it by count reserves twice that. It then returns the
// first offset from the old count where count bytes stay in one 64 KiB bank.
// The table's count is set to end after them.
int SHC_CDECL resize_table(int table, int count);

// Free every table's data and the START records.
void SHC_CDECL free_tables(void);

// Read or write a big-endian field at *cursor and step past it.
unsigned short SHC_CDECL read_be16(const unsigned char **cursor);
unsigned int SHC_CDECL read_be32(const unsigned char **cursor);
void SHC_CDECL write_be16(unsigned char **cursor, int value);
void SHC_CDECL write_be32(unsigned char **cursor, int value);

// Copy size bytes from src to dest, front to back.
void SHC_CDECL copy_block(const void *src, void *dest,
                          int size);

#if !defined(_MSC_VER)
// Copy the data of table slot, and for most tables its count, into the
// variables that name them. In the originals those variables are fields of
// g_tables's own entries, which a native pointer widens. resize_table and
// initialize_tables call this after each change.
void lnk_bind_table(int slot);
#endif

#endif // LNK_TABLES_H
