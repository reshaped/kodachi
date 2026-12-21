// The .DWF file, an ELF file of DWARF 1 debug information that DEBUG=DWARF
// writes beside the object (elf/output.c): its entries (elf/debug.c,
// elf/symbols.c), its line tables (elf/lines.c), its other sections
// (elf/sections.c, and a source for each of four), and its section headers,
// relocations and scopes (elf/unit.c). Also the .DWI sidecar of a SYSROF
// debug run (elf/dwi.c, elf/dwi_directory.c).
//
// Every failure here reports a code from 900 up, and emit_diagnostic ends the
// run on one. So the nonzero statuses these functions return after a report
// reach no caller. Each contract gives the report and leaves the status
// out.
#ifndef ASMSH_ELF_H
#define ASMSH_ELF_H

#include "asmsh_types.h"

// The .DWF file's sections, by number. The file has no symbol table. A
// relocation names a section by its name's offset in .shstrtab instead:
// one of g_elf_name_offsets, or a program section's name_offset.
#define ELF_DEBUG 1
#define ELF_LINE 2
#define ELF_REL_DEBUG 3
#define ELF_REL_LINE 4
#define ELF_STR_DEBUG 5
#define ELF_SHSTRTAB 6
#define ELF_COMMENT 7

// The section headers the file holds, the null header included, and the
// bytes of the ELF header and of a section header.
#define ELF_SECTION_HEADERS 8
#define ELF_HEADER_BYTES 52
#define ELF_SECTION_HEADER_BYTES 40

// Store value at bytes[at] as a big-endian half or word, the form of every
// number in the .DWF file.
#define ELF_HALF(bytes, at, value)                                             \
    ((bytes)[at] = (unsigned char)((value) >> 8),                              \
     (bytes)[(at) + 1] = (unsigned char)(value))
#define ELF_WORD(bytes, at, value)                                             \
    ((bytes)[at] = (unsigned char)((value) >> 24),                             \
     (bytes)[(at) + 1] = (unsigned char)((value) >> 16),                       \
     (bytes)[(at) + 2] = (unsigned char)((value) >> 8),                        \
     (bytes)[(at) + 3] = (unsigned char)(value))

// A .debug entry is DWARF 1's: its size as a word, its tag as a half, then
// its attributes. An attribute is its name, a half whose low 4 bits give
// its value's form, then the value. A name or a directory is given as its
// offset in .str_debug, a word that a relocation by .str_debug's name
// follows, where DWARF 1 would hold the string itself. A reference to
// another entry, or to a line table, is relocated by its section's name.
// TAG_SCOPE and the attributes from 0x2000 are Hitachi's own.
#define TAG_GLOBAL_VARIABLE 0x0007
#define TAG_LOCAL_VARIABLE 0x000c
#define TAG_COMPILE_UNIT 0x0011
#define TAG_SCOPE 0x7000
#define AT_SIBLING 0x0012
#define AT_LOCATION 0x0023
#define AT_NAME 0x0036
#define AT_FUND_TYPE 0x0055
#define AT_BYTE_SIZE 0x00b6
#define AT_STMT_LIST 0x0106
#define AT_LOW_PC 0x0111
#define AT_HIGH_PC 0x0121
#define AT_LANGUAGE 0x0136
#define AT_COMP_DIR 0x01b6
#define AT_CONST_VALUE 0x01c6
#define AT_PRODUCER 0x0256
#define AT_MORE_LINE_TABLES 0x2135 // How many line tables follow.
#define AT_LINE_TABLE 0x2146       // A further line table.
#define AT_SECTION_ID 0x2155
#define AT_2168 0x2168 // An empty string in an import's entry.

// A location is a block of DWARF 1's operations: a half of its length,
// then an operation's byte and its word.
#define OP_REG 1
#define OP_ADDR 3
#define LOCATION_BYTES 5

// The fundamental types of a symbol's entry.
#define FT_SIGNED_INTEGER 8
#define FT_FLOAT 14
#define FT_DOUBLE 15

// A string section's buffer holds ELF_STRING_BYTES, and a relocation
// section's ELF_RELOCATION_LIMIT relocations of ELF_RELOCATION_BYTES each: a
// big-endian offset, then a big-endian name offset. A buffer that fills is
// written to a temporary file, the spill, and starts again. A spill's path
// has ELF_SPILL_PATH_BYTES.
#define ELF_STRING_BYTES 64000
#define ELF_RELOCATION_LIMIT 8000
#define ELF_RELOCATION_BYTES 8
#define ELF_SPILL_PATH_BYTES 132

// A relocation section. entries holds the last count relocations. Those
// before them are in spill, the temporary file at path, which is empty until
// the first spill.
typedef struct asmsh_elf_relocations {
    unsigned char *entries;
    int count;
    FILE *spill;
    char path[ELF_SPILL_PATH_BYTES];
} asmsh_elf_relocations;
ASMSH_RECORD_SIZE(asmsh_elf_relocations, 144);

// A string section. The buffer's strings since the last spill run from
// start to end. Those before them are in spill, the temporary file at
// path.
typedef struct asmsh_elf_strings {
    unsigned char *start, *end;
    FILE *spill;
    char path[ELF_SPILL_PATH_BYTES];
} asmsh_elf_strings;
ASMSH_RECORD_SIZE(asmsh_elf_strings, 144);

// The four sections that are built in memory, and the bytes each string
// section holds, its spill included. A string's offset in its section is
// the total before it.
extern asmsh_elf_strings g_section_names, g_debug_strings;
extern int g_elf_names_total, g_elf_debug_total;
extern asmsh_elf_relocations g_debug_relocs, g_line_relocs;

#if defined(_MSC_VER)
// The same six as the originals hold them, in one block. Where the
// originals reach a section from the block's address, ELF_SPILL(member)
// names it as the block's member, and a native build names its own
// global. R10's add_elf_relocation takes a section's address by adding its
// offset to the block's. VC4.0 at /Od makes that add only from a member of
// a struct.
typedef struct asmsh_elf_spills {
    asmsh_elf_strings section_names;
    int names_total;
    asmsh_elf_strings debug_strings;
    int debug_total;
    asmsh_elf_relocations debug_relocs;
    asmsh_elf_relocations line_relocs;
} asmsh_elf_spills;
extern asmsh_elf_spills g_elf_spills;
#define ELF_SPILL(member) g_elf_spills.member
#else
#define ELF_SPILL(member) g_##member
#endif

// A line table of the .line section: the lines of one source file in one
// section, or an empty table. open_elf_output adds an empty one for each
// section without a table of its own, in the file of the section's name. It
// also sees that each scope's file and file 0 has a table.
//
// section is the section's id, or LINE_TABLE_EMPTY. runs counts the runs of
// line records that count_line_run saw for the pair. table is the table's
// offset in .line, and size_at the same offset, where the table's size word
// lies. finish_elf_output patches three words from the rest. It writes
// sibling at sibling_at and table at table_at, both offsets in .debug, and
// size at size_at. An offset of 0, or a size of 0, patches nothing.
#define LINE_TABLE_EMPTY 0xffffffffU
typedef struct asmsh_line_table {
    unsigned int file, section;
    unsigned int sibling_at, sibling, table_at;
    unsigned int table, size_at, size;
    int runs;
    struct asmsh_line_table *next;
} asmsh_line_table;
ASMSH_RECORD_SIZE(asmsh_line_table, 40);

// The line tables in the order they were made, and the one count_line_run
// counted last.
extern asmsh_line_table *g_elf_line_head, *g_last_elf_line;

// A scope: a source file after the first, under the file that brought it
// in. file is its number in g_source_files. tables is the first line table
// of that file, which write_elf_scopes finds. depth counts its ancestors,
// for the .DWI file.
typedef struct asmsh_elf_scope {
    short file;
    struct asmsh_elf_scope *parent, *next, *child;
    asmsh_line_table *tables;
    unsigned char depth;
} asmsh_elf_scope;
ASMSH_RECORD_SIZE(asmsh_elf_scope, 24);

// The first top-level scope, and the scope update_elf_scope last entered.
extern asmsh_elf_scope *g_elf_scope_head, *g_elf_current_scope;

// update_elf_scope's modes, and the last one it took, SCOPE_PRIMARY at
// first. g_elf_root_source is the current primary file's number, and
// g_elf_source_id the number of the file opened last.
#define SCOPE_END 0
#define SCOPE_PRIMARY 1
#define SCOPE_INCLUDE 2
#define SCOPE_LINE 3
extern signed char g_elf_scope_mode;
extern short g_elf_root_source, g_elf_source_id;

// Record where a source file begins or ends, for the scopes of the .DWF and
// .DWI files. SCOPE_PRIMARY opens a top-level scope for the primary file
// g_elf_root_source. For file 0 it does nothing: the compile unit stands for
// the first primary file. SCOPE_INCLUDE and SCOPE_LINE open a scope for file
// g_elf_source_id under the current scope, or at the top level without one.
// SCOPE_END goes back to the current scope's parent, so it needs a current
// scope. A SCOPE_LINE scope ends at the next call, whatever its mode, and
// the scope opened then takes its depth. A failed allocation reports
// ASMSH_INTERNAL_ERROR_961.
void SHC_CDECL update_elf_scope(signed char mode);

// A symbol's kind in the .DWF file, which classify_elf_symbols sets. A
// symbol of ELF_NO_ENTRY gets no entry.
#define ELF_NO_ENTRY 0
#define ELF_IMPORT 1
#define ELF_REGISTER 2       // A .REG or .FREG name.
#define ELF_ADDRESS 3        // A label, or an EQU in a section.
#define ELF_VALUE 4          // An EQU without a section.
#define ELF_GLOBAL_ADDRESS 5 // An exported ELF_ADDRESS.
#define ELF_SECTION_NAME 6
#define ELF_GLOBAL_VALUE 7   // An exported ELF_VALUE.
#define ELF_COMMON_ADDRESS 8 // An ELF_ADDRESS in a COMMON section.

// The .DWF stream, open from open_elf_output. finish_elf_output closes it
// but leaves the pointer set. emit_diagnostic removes the file at
// g_elf_filename on a fatal error while the pointer is set, so a fatal error
// after the file is finished removes it too. g_elf_output_path holds the
// name, and g_elf_filename points at it.
extern FILE *g_elf_file;
extern char g_elf_output_path[], *g_elf_filename;

// g_elf_file for the writers of one byte at a time. R26's originals load it
// again before each write, which VC4.0 at /O2 does only for a volatile
// read. R10's code is the same either way.
#if SHC_VC4
#define ELF_STREAM (*(FILE *volatile *)&g_elf_file)
#else
#define ELF_STREAM g_elf_file
#endif

// The file offsets of .debug and .line, and the bytes written to each so
// far. A relocation's offset is its section's size when it is added.
extern unsigned int g_elf_debug_start, g_elf_line_start;
extern unsigned int g_elf_debug_size, g_elf_line_size;

// The file offset of the next section header to write.
extern long g_elf_section_cursor;

// The symbols that get an entry, chained through listed, and the one the
// entry writers are at.
extern asmsh_symbol *g_elf_symbol_head, *g_elf_symbol;

// The first CODE section, or NULL. The compile unit's addresses are its.
extern asmsh_section *g_elf_code_section;

// 0 until write_elf_section_name has rewritten the unit's two relocations.
// Nothing sets it back.
extern int g_elf_relocated;

// The buffer through which the relocation spills are copied to the file,
// and the stream add_elf_relocation last spilled to.
extern unsigned char g_relocation_buffer[];
extern FILE *g_elf_spill;

// The offsets in .shstrtab of the seven section names, by section number
// less 1, and the names.
extern int g_elf_name_offsets[];
extern const char *g_elf_section_names[];

// The bytes of an entry's size and tag, of an attribute's name, and of a
// whole attribute whose value is a word, a half or a location. A null entry
// is a size alone, which counts its own 4 bytes.
#define ENTRY_HEAD_BYTES 6
#define ATTRIBUTE_NAME_BYTES 2
#define WORD_ATTRIBUTE_BYTES 6
#define HALF_ATTRIBUTE_BYTES 4
#define LOCATION_ATTRIBUTE_BYTES 9
#define NULL_ENTRY_BYTES 4

// An entry's size in .debug by its symbol's kind.
extern const int g_elf_record_sizes[];

// The file's literals: its extension, ".DWF", the mode it opens in, the
// producer the compile unit names, "A_SH", the null entry that ends a list
// of entries, twice, and an empty line table's header and one line.
// g_elf_read_mode is "rb", which nothing reads.
extern const char g_elf_extension[], g_elf_write_mode[], g_elf_read_mode[];
extern const char g_elf_producer[];
extern const unsigned char g_elf_terminator[], g_elf_scope_end[];
extern const unsigned char g_elf_empty_line[], g_elf_empty_header[];

// The directory debug_source_path allocates. Nothing else reads it.
extern char *g_elf_directory;

// Write the .DWF file. Classify the symbols and open the file. Write the
// ELF header and room for the section headers, then sections 1 to 7 in
// order, each with its header. Last, patch what the line tables record and
// close the file. Return 0, or the first step's status that is not 0.
// finish_object, the one caller, ignores the result.
int SHC_CDECL write_elf_output(void);

// Give every symbol its ELF_ kind, and chain those that get an entry from
// g_elf_symbol_head. A literal's label, a local label and a symbol defined
// under .DEBUG OFF get none. Nor does an import no operand used, an EQU of
// an expression kept as terms, or a symbol with no origin. Of the section
// names, a DUMMY section's gets none. A label or an EQU in a DUMMY section
// still gets one. The chain holds the symbols that are neither imported nor
// exported first, then the others, each part in bucket order. A symbol's
// sibling becomes the sizes of the entries up to and including its own.
// Return 0.
int SHC_CDECL classify_elf_symbols(void);

// Open the .DWF file and set up what the writers need. The file takes the
// object file's path, cut at the first '.' after its last backslash, or at
// 128 bytes, with ".DWF" added. Allocate the four sections' buffers. Start
// .shstrtab with the seven section names, then each program section's name,
// whose offset becomes the section's name_offset. Set g_elf_code_section.
// Then add an empty line table for each section that no table names, in the
// file of the section's name. Do the same for each scope's file that has no
// table, and for file 0 if it has none. Return 0. A file that doesn't open
// reports ASMSH_OBJECT_FILE_OUTPUT_ERROR, and a failed allocation
// ASMSH_INTERNAL_ERROR_961. Every program section must have a name of under
// 256 bytes. A program with no .SECTION and no code has a section without
// one, whose name is read through a null pointer.
int SHC_CDECL open_elf_output(void);

// Write the ELF header: a relocatable file for SuperH, big-endian, with
// ELF_SECTION_HEADERS section headers right after it and .shstrtab as its
// name section. Clear the four positions and sizes of .debug and .line. Set
// *section_count to ELF_SECTION_HEADERS, and return 0. A failed write
// reports ASMSH_OBJECT_FILE_OUTPUT_ERROR.
int SHC_CDECL write_elf_header(unsigned char *section_count);

// Write count zeroed section headers at the file's position, and set
// g_elf_section_cursor past the first, the null header. Return 0. A failed
// write reports ASMSH_OBJECT_FILE_OUTPUT_ERROR.
int SHC_CDECL reserve_elf_sections(signed char count);

// Write .debug: the compile unit, the scopes, the symbols and a null entry,
// then the section's header. File 0's first line table takes the null
// entry's offset as its sibling, so the unit's sibling word points there.
// Then close the spills of .shstrtab, .str_debug and .rel.debug, whose
// pointers stay set until their writers open them again. Return 0, or the
// first step's status that is not 0.
int SHC_CDECL write_elf_debug(void);

// Write the compile unit's entry. tables is file 0's first line table, or
// NULL for none. The entry names the first source file, the working
// directory and g_elf_producer by their offsets in .str_debug. Its low and
// high addresses are g_elf_code_section's start and size. It refers to each
// of file 0's line tables. Each table's table_at takes the offset of the
// word that refers to it, and the first's sibling_at that of the entry's
// sibling word. Return the write's status. A failed allocation reports
// ASMSH_INTERNAL_ERROR_961. The working directory goes through a buffer of
// SOURCE_PATH_BYTES, unchecked. Neither the entry nor the directory is
// freed.
int SHC_CDECL write_elf_unit(asmsh_line_table *tables);

// Write an entry for each scope, in the tree's order: a scope, then its
// children, then its next. An entry names the scope's file by its path's
// offset in .str_debug, and refers to each of the file's line tables, which
// take their table_at from it. The scope's tables becomes the first of
// them, whose sibling_at and sibling take the entry's sibling word and the
// offset past the scope's last descendant. A null entry follows the last
// child of each scope. The top-level scopes get none: write_elf_symbols
// writes the one that ends the unit's children. Return the last step's
// status. A scope whose file has no line table would end the walk at once
// with 0, but open_elf_output gives each one. A failed allocation reports
// ASMSH_INTERNAL_ERROR_961.
//
// For each table of a scope after its first, the originals leave one byte
// of the table's word unset, which finish_elf_output then writes in the
// file. They clear another byte in its place. For the second table that is
// the entry's first byte, which is 0 already. For each later one it lies
// past the entry's buffer, unless the scope has 29 tables or more. The
// native build clears the byte meant.
int SHC_CDECL write_elf_scopes(void);

// Write an entry for each symbol from g_elf_symbol on, by its kind. base is
// the offset in .debug of the first of them. Then write a null entry if
// there is any symbol or scope. Return the last entry's status, so a
// failure before it is lost.
int SHC_CDECL write_elf_symbols(int base);

// Write the entry of g_elf_symbol. base is the offset in .debug of the
// first symbol's entry, and base plus the symbol's sibling the offset past
// this one, which the entry's sibling word takes. Every entry gives the
// symbol's name as an offset in .str_debug. The name must be under 256
// bytes. Each returns its write's status.
//
// write_elf_local_address and write_elf_global_address write a label or an
// EQU in a section: its offset from its section's start, relocated by the
// section's name, and the section's id. The symbol must have a section.
// write_elf_local_value and write_elf_global_value write an EQU without a
// section: its value's low word, as a 4-byte signed integer.
// write_elf_import writes an import, which has neither.
//
// write_elf_register writes a .REG or .FREG name, whose value is a mask, as
// a register's number. A .REG name is a general register: the place of the
// mask's lowest bit, or 16 with no bit in the low half. A .FREG mask is read
// from its top byte down. A bit in bits 24 to 31 is a double register,
// numbered from HIGH_DOUBLE_REGISTERS, and one in bits 16 to 23 a double
// numbered from DOUBLE_REGISTERS. One in bits 0 to 15 is a single register,
// numbered from FLOAT_REGISTERS. The number adds the place of the lowest bit
// in its part. For a .FREG mask of 0 the originals use four locals they
// never set, and the native build writes register 71.
//
// write_elf_section_name writes a section's name as write_elf_local_address
// writes a label, at offset 0. The first time the section is
// g_elf_code_section, it also stores the section's name_offset in the second
// and third relocations of .rel.debug's buffer, and sets g_elf_relocated.
// Those are the unit's two addresses, which name that section already. Once
// the buffer has spilled they are two other relocations.
int SHC_CDECL write_elf_local_address(int base);
int SHC_CDECL write_elf_register(int base);
int SHC_CDECL write_elf_local_value(int base);
int SHC_CDECL write_elf_section_name(int base);
int SHC_CDECL write_elf_global_value(int base);
int SHC_CDECL write_elf_global_address(int base);
int SHC_CDECL write_elf_import(int base);

// Where write_elf_register's numbers for floating registers start: the
// singles, the doubles of bits 16 to 23, and those of bits 24 to 31.
#define FLOAT_REGISTERS 55
#define DOUBLE_REGISTERS 89
#define HIGH_DOUBLE_REGISTERS 97

// Write .line, a table for each line table in order, then the section's
// header. An empty table is g_elf_empty_header and g_elf_empty_line. Any
// other holds the lines of the line queue's records that have the table's
// file and section: its header, a 14-byte line for each record, and
// g_elf_empty_line to end it. The records are read in a cycle, from where
// the last table stopped. A table is done after runs runs of its records,
// so one whose records never come is read for without end. Each table takes
// its table and size_at as it starts, and its size as the next starts.
// Close .rel.line's spill. Return 0. With no line tables it returns 0 at
// once and writes no header, which open_elf_output rules out. A record cut
// short reports ASMSH_MEMORY_OVERFLOW_905.
int SHC_CDECL write_elf_lines(void);

// Set previous's size to size, unless previous is NULL. Then start current
// at .line's present size: its table and size_at both take it. Return 0.
int SHC_CDECL begin_line_table(unsigned int size,
                               asmsh_line_table *current,
                               asmsh_line_table *previous);

// Write one line of a table to .line, 14 bytes: its number as a word,
// 0xffff for its position, and the low words of its start and end offsets
// in its section. record is the line's 24-byte record from the line queue,
// which holds the two low words at 10 and 18. row holds the record's first
// 6 bytes, the line's number at 2, and takes the two words at 6 and 10.
// g_elf_line_size grows by 14. Return the write's status.
int SHC_CDECL write_elf_line(const unsigned char *record,
                             unsigned char *row);

// Write a line table's header to .line: a size of 0, which
// finish_elf_output patches, then the section's id. The id word is
// relocated by the name_offset of the first section that has the id, or by 0
// for none. A DUMMY section has id 0, as the first counted section does.
// One listed ahead of that section is found in its place. Return 0.
int SHC_CDECL write_elf_line_header(int id);

// Write a relocation section at the next 4-byte boundary of the file: its
// spill, a buffer's worth at a time, then its buffer, then its header.
// write_debug_relocs writes .rel.debug, and write_line_relocs .rel.line.
// The spill is left open for finish_elf_output. Return 0. A failed write
// of the padding or the buffer reports ASMSH_OBJECT_FILE_OUTPUT_ERROR, and
// of a spilled block ASMSH_FILE_INPUT_ERROR.
int SHC_CDECL write_debug_relocs(void);
int SHC_CDECL write_line_relocs(void);

// Write a string section at the file's position: its spill, a byte at a
// time, then its buffer, then its header. write_debug_strings writes
// .str_debug, and write_section_names .shstrtab. Return 0. A spilled byte
// that doesn't write reports ASMSH_FILE_INPUT_ERROR, and a short write of
// the buffer ASMSH_OBJECT_FILE_OUTPUT_ERROR. The spill is read into a
// signed char, so a 0xff byte in it reads as the end of the file. The copy
// stops there, and every later string lies before its offset.
int SHC_CDECL write_debug_strings(void);
int SHC_CDECL write_section_names(void);

// Write .comment and its header: a zero byte, the run's date as the 12
// digits of g_module_stamp, a zero byte, the module's name and a zero byte.
// The name is .PROGRAM's, or else the stem of the object file's name.
// Return 0. A failed write reports ASMSH_OBJECT_FILE_OUTPUT_ERROR. The name
// goes through a buffer of 132 bytes, unchecked. A stem with two dots
// counts as 255 bytes, which also read from before the path's start when
// the path is shorter.
int SHC_CDECL write_elf_comment(void);

// Patch each line table's three words into the file, and close it. Close
// and remove each spill that was opened, and free the four buffers. Return
// 0. A failed seek, write or close reports
// ASMSH_OBJECT_FILE_OUTPUT_ERROR.
int SHC_CDECL finish_elf_output(void);

// Write length bytes at bytes to file, one at a time. Return 0. A failed
// write reports ASMSH_OBJECT_FILE_OUTPUT_ERROR.
int SHC_CDECL write_elf_bytes(FILE *file,
                              const unsigned char *bytes,
                              int length);

// Append string and its terminator to .str_debug for STRINGS_DEBUG, or to
// .shstrtab for STRINGS_NAMES. Set *index to its offset in that section, and
// return 0. When the buffer can't take it, the buffer goes to the section's
// spill first, which this opens on its first use. A spill that doesn't open
// or write reports ASMSH_OBJECT_FILE_OUTPUT_ERROR. The string must be
// shorter than ELF_STRING_BYTES.
#define STRINGS_DEBUG 1
#define STRINGS_NAMES 2
int SHC_CDECL add_elf_string(signed char section,
                             const char *string, int *index);

// Write the header of section, ELF_DEBUG to ELF_COMMENT, for size bytes at
// file offset offset. It goes at g_elf_section_cursor, which moves past it,
// and the file's position is kept. Headers land in the order of the calls,
// so the callers write the sections in number order. Return 0. A failed
// write reports ASMSH_OBJECT_FILE_OUTPUT_ERROR.
int SHC_CDECL write_elf_section_header(signed char section,
                                       int offset, int size);

// Append a relocation to .rel.debug for ELF_DEBUG, or to .rel.line for
// ELF_LINE. Its offset is the present size of that section, and symbol the
// name offset it is relocated by. The writers of .debug add it before they
// count its attribute, so there the offset is that of the attribute's
// 2-byte name, and the word it relocates follows. A full buffer goes to the
// section's spill first, which this opens on its first use. Return 0. A
// spill that doesn't open or write reports
// ASMSH_OBJECT_FILE_OUTPUT_ERROR.
int SHC_CDECL add_elf_relocation(signed char section, int symbol);

// Fill in the compile unit's low address, at info[14], or its high address,
// at info[20]. The low address is 0, and the high address the size of
// g_elf_code_section, or 0 without one. With such a section, add the
// relocation of that word by the section's name. Return 0 without one, and
// else add_elf_relocation's status. In R10 a successful add returns no
// value. write_elf_unit, the one caller, ignores the result.
int SHC_CDECL set_unit_low_pc(unsigned char *info);
int SHC_CDECL set_unit_high_pc(unsigned char *info);

// Append an empty line table for file, with no section and no runs. It
// becomes g_elf_line_head in an empty list, and else follows previous,
// which must be the list's last. Return 0. A failed allocation reports
// ASMSH_INTERNAL_ERROR_961.
int SHC_CDECL append_line_table(unsigned int file,
                                asmsh_line_table *previous);

// Count a run of line records for file and section. When the pair is not
// g_last_elf_line's, its line table counts one more run, and becomes
// g_last_elf_line. A pair without a table gets a new one at the list's end,
// with one run. Return 0. A failed allocation reports
// ASMSH_INTERNAL_ERROR_961. With tables in the list, g_last_elf_line must
// be set.
int SHC_CDECL count_line_run(int file, int section);

// An absolute path for a source file. Nothing in the program calls it. It
// copies the file's path, less a drive that a relative path follows, to
// g_elf_directory, which it allocates. It returns 0, or 1 for an empty path.
// A failed allocation reports ASMSH_INTERNAL_ERROR_961. The native build
// sets *out to the copy. In the originals each Shift JIS lead byte in the
// path moves out to the next pointer, writes a byte through it, and leaves
// *out as it was. Their scratch block has the working directory's length, so
// a longer path overruns it.
int SHC_CDECL debug_source_path(const asmsh_source_file *file,
                                char **out);

// The .DWI file, which a SYSROF debug run writes in the directory dwfinf
// beside the object. It holds the run's date and the tree of source files.
// g_dwi_path points at g_dwi_filename while the file is written.
#define DWI_PATH_BYTES 150
extern char *g_dwi_path;
extern char g_dwi_filename[DWI_PATH_BYTES], g_dwi_directory[];
extern FILE *g_dwi_file;

// Write the .DWI file for the object at g_object_path. A directory that
// can't be made, a file that doesn't open, a short write and a failed close
// each report ASMSH_SUPPLEMENT_FILE_OUTPUT_ERROR.
void SHC_CDECL emit_dwi(void);

// Set out to the directory dwfinf beside the file at path, and make it if
// nothing is there. A file of that name counts as there. A directory that
// can't be made reports ASMSH_SUPPLEMENT_FILE_OUTPUT_ERROR.
void SHC_CDECL prepare_dwi_directory(const char *path, char *out);

// Set out to path's file in that directory, with ".DWI" for its extension.
// out must be apart from path, with room for path and 11 bytes more. The
// extension replaces the text from the last '.' in out. So a file name
// without one loses the text from a '.' in its directory. With no '.' at
// all, ".DWI" is written from one byte before out.
void SHC_CDECL build_dwi_path(const char *path, char *out);

// Write the .DWI file's contents to file: a zero byte, "DISA", the 12
// digits of g_module_stamp, the scopes if there is more than one source
// file, and a last byte of 0x7f. Return 0, or 1 after a short write.
int SHC_CDECL write_dwi(FILE *file);

// Write the scopes to file: a byte of 1, the number of source files less 1
// as two bytes, then each scope's depth and its file as two bytes, in the
// tree's order. Return 0, or 1 after a short write.
int SHC_CDECL write_dwi_scopes(FILE *file);

#endif // ASMSH_ELF_H
