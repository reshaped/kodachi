// The PRINT listing and the link map (listing/listing.c, listing/map.c), the
// symbol listings (listing/symbols.c), and the FSYMBOL file
// (listing/fsymbol.c).
#ifndef LNK_LISTING_H
#define LNK_LISTING_H

#include "lnk_types.h"

// The literals that more than one file prints.
extern const char g_list_space[];
extern const char g_section_label[], g_start_label[], g_end_label[],
    g_length_label[];
// g_line_format is "%s\n", a text on a line of its own.
extern const char g_line_format[];
extern const char g_list_long[], g_list_short[];
extern const char *g_edit_kinds[];
extern const char g_empty_name[], g_newline[];
extern const char g_map_gap[], g_module_long[], g_module_short[];
extern const char g_map_unit_long[], g_map_unit_short[];

// A listing pads a name of up to LIST_NAME_WIDTH characters to its field's
// width, and prints a longer one whole. In a column, a longer name ends its
// line, and what follows goes on the next. The first column is LIST_NAME_FIELD
// wide.
#define LIST_NAME_WIDTH 32
#define LIST_NAME_FIELD 34

// A copy of g_output_sections that the listings take on entry.
extern lnk_output_section *g_listing_outputs;

// listing.c's literals: the page heading, the output map's heading, and the
// command listing's banners. format_address prints with g_bank_format.
// g_listing_index_error and g_module_error are the numbers LNK_PROGRAM_ERROR
// reports from input_for_index and input_for_module.
extern const char g_list_version[], g_page_label[];
extern const char g_page_break[], g_version_left[], g_page_right[],
    g_page_top[], g_version_bottom[];
extern const char g_map_title[], g_map_heading[], g_map_columns[],
    g_map_subcolumns[];
extern const char g_unit_label[], g_module_label[];
extern const char g_command_banner[], g_command_header[], g_command_title[];
extern const char g_subcommand_header[], g_subcommand_title[];
extern const char g_bank_format[], g_module_error[], g_listing_index_error[];

// The extension of the staged listing file, and its name.
extern const char g_listing_temp_ext[];
extern char g_listing_temp_name[];

// Write the listing's results to stream. The output map comes first, then the
// symbols and the undefined symbols, then the edits and the DEFINEs.
void SHC_CDECL list_results(void *stream);

// Print value into text as a bank, a colon and an offset. Each number is in
// hex, of at least four digits. The bank is value shifted right by
// g_bank_shift, masked to g_bank_width bits. The offset is value's low
// g_address_width bits. text must hold 18 bytes, or 10 when both widths are
// 16 bits or less.
void SHC_CDECL format_address(int value, char *text);

// Write the PRINT listing: the commands, then the link's results unless
// aborted. It clears g_print_mode first, so a failure here exits without
// listing again. A g_print_id of -1 sends the listing to standard output.
// Otherwise it goes to a staged file in HLNK_TMP's directory, or beside the
// path. The staged file then replaces the file at the path, renamed, or copied
// from HLNK_TMP. A path that exists but can't be written reports
// LNK_CANNOT_OPEN. A failed open or close reports its code and exits. So does
// an error on the staged file's stream, or a failed rename or remove of that
// file. Nothing checks the old file's removal, the copy's writes or the writes
// to standard output.
void SHC_CDECL finish_listing(int aborted);

// Print this link's commands to stream: the command line's arguments, then each
// subcommand line as it was logged. Once DIRECTORY has been given, the lines of
// the commands above show each $name with its path. A line that names its
// command keeps that name and the character after it as written.
void SHC_CDECL list_commands(void *stream);

// Return the input in g_input_table that holds module index. Each input holds
// the next module_count indexes, in table order. An index past every input's
// modules reports LNK_PROGRAM_ERROR and exits.
int SHC_CDECL input_for_index(int index);

// Return the input in g_input_table whose module chain holds module. Files that
// EXCHANGE names are skipped. A module that no input outside those files holds
// reports LNK_PROGRAM_ERROR and exits.
int SHC_CDECL input_for_module(int module);

// A listing's mode: the PRINT file, or LIST's output to the console. The PRINT
// file's pages hold PAGE_LINES lines.
#define LISTING_PRINT 0
#define LISTING_CONSOLE 1
#define PAGE_LINES 60

// Print a page heading to stream: the linker's version and the page number,
// page. LISTING_PRINT starts with a form feed and puts both on one line.
// LISTING_CONSOLE prints the page number first and the version on the line
// below.
void SHC_CDECL list_page(void *stream, int page, int mode);

// Print the output map's title to stream. Then print the column labels of
// the two lines each input section takes.
void SHC_CDECL list_map_heading(void *stream);

// map.c's literals for the edit listing and its RENAME and DELETE lines.
extern const char g_list_kind[], g_list_operation[], g_rename_label[];
extern const char g_delete_label[], g_long_edit[], g_short_edit[];

// The page number and line count of the edit or DEFINE listing being
// written.
extern int g_list_page, g_list_line;

// The edit listing's headings.
extern const char g_edit_title[], g_edit_title_format[], g_file_line[],
    g_edit_indent[];
extern const char g_unit_line[], g_unit_long[], g_edit_heading[],
    g_from_label[], g_to_label[], g_type_label[];

// The DEFINE listing's literals, and the text of the value it prints.
extern const char g_define_format[], g_define_title[], g_define_columns[];
extern const char g_undefined_label[], g_defined_label[], g_value_label[],
    g_define_pair[];
extern const char g_define_short[], g_define_linear[], g_define_banked[];
extern char g_list_address[];

// The maps' state: a copy of g_input_sections taken on entry, then the input
// section being printed, its fields, and the texts of its address range.
extern lnk_input_section *g_listing_sections;
extern int g_map_module, g_map_section;
extern const char *g_map_module_name, *g_map_unit_name, *g_map_section_name;
extern int g_map_type, g_map_access;
extern unsigned int g_map_start, g_map_end, g_map_length;
extern char g_map_low[], g_map_high[];

// A section type's or access's nibble indexes g_map_types or g_map_accesses,
// which give its name's index in g_type_names or g_access_names.
extern const int g_map_types[], g_map_accesses[];
extern const char *g_type_names[], *g_access_names[];

// The link map's literals.
extern const char g_map_banner[], g_map_subtitle[];
extern const char g_map_fields[], g_attributes_label[];
extern const char g_map_range[], g_section_long[], g_section_short[],
    g_map_flat[], g_map_banked[];

// The output map's literals. g_map_rom picks the section's label from
// g_rom_labels: ROM for a section ROM copied, RAM for a copy, or none.
extern int g_map_rom;
extern const char *g_rom_labels[];
extern const char g_attr_format[], g_attr_label[], g_out_flat[], g_out_banked[],
    g_unit_indent[];
extern const char g_short_module[], g_total_format[], g_total_label[];

// List to stream each DEFINE whose symbol took it, PAGE_LINES lines a page. A
// line shows the symbol, the symbol whose value the DEFINE copies if any, and
// the value. With banked addresses the value is a bank and an offset. A quoted
// name is printed demangled, and so is the target of a C++ module's symbol. A
// symbol or target name over LIST_NAME_WIDTH characters ends its line, and what
// follows goes on the next. Running out of memory is fatal.
void SHC_CDECL list_definitions(void *stream);

// List to stream each match of each DELETE and RENAME, PAGE_LINES lines a page.
// Matches are listed edit by edit, in table order. A file heading opens each
// page, and is printed again when a match's input file changes. A unit
// heading, the edit's unit name, follows each file heading and each change of
// that name. A file heading past line 49, or a unit heading past line 51,
// starts a new page. list_rename and list_deletion print the matches.
void SHC_CDECL list_edits(void *stream);

// Print the listing line for RENAME edit index to stream. It shows the name it
// renames, the new name, its kind and RENAME. The kind is UN for a unit, ED for
// an export and ER for an import. When the edit's first match lies in a C++
// module, the new name prints demangled if demangle_symbol succeeds. So does
// the old name of an export or an import, but not of a unit. demangle_symbol
// reuses one buffer, so a demangled old name is copied before the new name is
// demangled. A name over LIST_NAME_WIDTH characters takes a line of its own.
// Running out of memory reports LNK_MEMORY_OVERFLOW and exits.
void SHC_CDECL list_rename(void *stream, int index);

// For the DELETE edit at index, print the deleted name, its kind and DELETE to
// stream. The kind is UN for a unit and ED for a symbol. A symbol of a C++
// module prints demangled. A name over LIST_NAME_WIDTH characters takes a line
// of its own.
void SHC_CDECL list_deletion(void *stream, int index);

// Print the link map to standard output: the sections of each input's
// modules in the link. Modules without sections are left out, and so are
// inputs that EXCHANGE names. A page heading comes before the first line.
// The path heads each file, and a library's chained members share one path
// line. The module name heads each input, and the unit name each module.
// Each section's name, type and access take one line. The section's start,
// end and length take an indented line below. A section name over
// LIST_NAME_WIDTH characters ends its line, and the type and access go on the
// next.
void SHC_CDECL list_map(void);

// Print the output map to stream: each output section with its input
// sections from modules in the link. A section that shows any opens with an
// attribute line of its type, access and ROM label. The label is ROM for a
// section ROM copied, and RAM for the copy it added. Each input section's
// range and length take one line, and its unit and module names take the
// next. The first input section's range follows the output's name, and a
// DUMMY section's end shows as 0. An output or unit name over LIST_NAME_WIDTH
// characters ends its line, and what follows goes on the next. A total of the
// output's range and size closes the section. A new page that an input section
// starts repeats the attribute line and the output's name.
void SHC_CDECL list_output_map(void *stream);

// The symbol listings' state: the g_listed_symbols symbols to list, in
// g_symbol_order, the line and page reached, the module being read, and the
// listed symbol's kind, an index in g_symbol_kinds, and address text.
extern int *g_symbol_order;
extern int g_symbol_lines, g_symbol_page, g_listed_symbols, g_listing_module,
    g_listing_kind;
extern char g_symbol_address[];

// The symbol listings' literals. A title or column format is picked by the
// listing's mode.
extern const char *g_symbol_titles[], *g_symbol_columns[], *g_symbol_kinds[],
    *g_defined_title;
extern const char g_symbol_label[], g_address_label[], g_kind_label[],
    g_symbol_flat[], g_symbol_banked[];
extern const char *g_undefined_title, *g_undefined_titles[];
extern const char g_undef_file[], g_undef_indent[], g_undef_columns[],
    g_undef_long[], g_undef_short[];

// List to stream, in name order, each defined symbol that a live module
// exports. Each is listed once, PAGE_LINES lines a page. LISTING_PRINT lists
// nothing without output sections. LISTING_CONSOLE skips the files EXCHANGE
// names. SYMBOL_LISTED marks each symbol listed, and stays set on return.
// Running out of memory is fatal.
void SHC_CDECL list_crossref(void *stream, int mode);

// List to stream the undefined symbols that the modules in the link import. A
// symbol is undefined if it has neither SYMBOL_DEFINED nor
// SYMBOL_DEFINE_APPLIED. Under EXCLUDE, list only those with
// SYMBOL_IMPORT_USED. The symbols are grouped by file, module and unit, and
// sorted by name within a unit. A C++ unit's symbols print demangled. The kind
// is ENT for IMPORT_ENTRY, DAT for IMPORT_DATA, and *** otherwise.
// LISTING_PRINT lists PAGE_LINES lines a page, and nothing without output
// sections. LISTING_CONSOLE skips the files EXCHANGE names and counts no lines.
// Running out of memory reports LNK_MEMORY_OVERFLOW and exits.
void SHC_CDECL list_undefined(void *stream, int mode);

// The FSYMBOL file's extension and literals.
extern const char g_fsymbol_ext[], g_fsymbol_banner[], g_fsymbol_title[],
    g_fsymbol_dot[], g_fsymbol_date[];
extern const char g_fsymbol_label[], g_fsymbol_wrap[], g_fsymbol_comma[],
    g_fsymbol_break[];
extern const char g_fsymbol_section[], g_fsymbol_long[], g_fsymbol_end[];
extern const char g_export_line[], g_equate_line[];

// Write the FSYMBOL file, with each named section's exports as equates. It
// replaces the old file only if some section had an export to write.
void SHC_CDECL output_fsymbol(void);

// Write to file an export line and an equate for symbols of the input sections
// chained from index. R10 takes each section's module's exports through
// g_export_table. The other builds index g_symbol_table and g_symbol_aux_table
// from the module's first_export directly, one entry for each export. It writes
// only a symbol of kind EXPORT_ENTRY or EXPORT_DATA whose section is that input
// section's number. A name over 238 bytes reports LNK_FSYMBOL_TOO_LONG instead.
// Return 0, or -1 if nothing was written.
int SHC_CDECL write_section_equates(void *file, int index);

#endif // LNK_LISTING_H
