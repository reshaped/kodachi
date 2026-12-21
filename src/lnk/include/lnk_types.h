// The records that more than one part of the linker reads. A record of a
// numbered table says which table holds it. A string offset is a string's place
// in g_string_table, the string table.
#ifndef LNK_TYPES_H
#define LNK_TYPES_H

#include "lnk_crt.h"
#include "shc_release.h"

// One of the linker's growable record arrays, which resize_table manages.
// g_string_table is the string table, and its count is a byte count.
typedef struct lnk_table {
    // blocks is the first allocation's size in quanta, nonzero once data is
    // set. reserved is unused.
    short blocks, reserved;
    // The records, which can move when the table grows.
    unsigned char *data;
    // Records that fit in data, and records in use.
    int capacity, count;
} lnk_table;
LNK_RECORD_SIZE(lnk_table, 16);

// A table's growth unit in bytes, its record size and its allocated size.
typedef struct lnk_layout {
    int quantum, stride, bytes;
} lnk_layout;
LNK_RECORD_SIZE(lnk_layout, 12);

// A logged line in g_subcommand_table. text is its string offset. A line is
// logged with kind -1 and continuation unset. parse_subcommand sets kind to the
// command its line names, and continuation to 0. continue_command sets them to
// the command and 1 on g_subcommand_table's last line, after reading past a
// '&'. When that read fails, the last line is its error's message.
typedef struct lnk_subcommand_line {
    int text, kind, continuation;
} lnk_subcommand_line;

// The characters of a date in an object or a library: YYMMDDhhmmss.
#define DATE_SIZE 12

// An input, in g_input_table. kind is INPUT_FILE for a file that INPUT or
// EXCHANGE names, or INPUT_MODULE for a library's module that INPUT names or a
// search selects. name is its path's string offset, and unit that of its unit's
// counted name. format is rof_format's.
//
// A library's module also has member, its counted name's string offset. Its
// index is the next module's from its library, or -1 for the last. indexed is
// 1 when a .LCT index lies beside its library, whose date is in date.
//
// position is the file offset where the next pass over the input starts
// reading. INPUT and a library search set it to a library module's first
// record, process_inputs to the records after the symbols, and an output pass
// to the debug records, or to -1 for an input that has none.
#define INPUT_FILE 1
#define INPUT_MODULE 2
typedef struct lnk_input {
    short kind, reserved;
    int first_module, name, index;
    int member, position, unit, module_count;
    short exchange, has_entry;
    int entry_module, entry_section;
    unsigned int entry_bank, entry_address;
    int format, indexed;
    unsigned char date[DATE_SIZE];
} lnk_input;
LNK_RECORD_SIZE(lnk_input, 72);

// A DELETE or RENAME in g_edit_table. selector says what it names. Its names
// are string offsets. index heads the edit's matches in g_edit_match_table, or
// is -1.
#define EDIT_DELETE 1
#define EDIT_RENAME 2
#define SELECT_UNIT 1
#define SELECT_EXPORT 2
#define SELECT_IMPORT 3
typedef struct lnk_edit {
    short operation, selector;
    int name, qualifier, replacement;
    unsigned short resolved;
    short reserved;
    int index;
    int unused[3];
} lnk_edit;

// A match in g_edit_match_table: the module an edit matched, and the edit's
// next match, or -1.
typedef struct lnk_edit_match {
    int index, next;
} lnk_edit_match;

// An EXCHANGE command, in g_exchange_table: its file's input, and count
// selections in g_selection_table from first.
typedef struct lnk_exchange {
    int name, input, count, first;
} lnk_exchange;
LNK_RECORD_SIZE(lnk_exchange, 16);

// A module name EXCHANGE gives, and the EXCHANGE file's module of that
// name. The file's other modules leave the link.
typedef struct lnk_selection {
    int name, module;
} lnk_selection;
LNK_RECORD_SIZE(lnk_selection, 8);

// A DEFINE in g_definition_table. Its kind gives the symbol an address, a bank
// and an offset, or another symbol's value. special is 1 for a quoted name,
// which diagnostics print demangled.
#define DEFINITION_ADDRESS 1
#define DEFINITION_BANK 2
#define DEFINITION_SYMBOL 3
typedef struct lnk_definition {
    unsigned short kind;
    short reserved;
    int name, bank, offset, target, index;
    unsigned short resolved;
    short special;
    int unused[2];
} lnk_definition;

// A START entry in g_start_table. It places count sections of g_section_table
// from first at address, which relative 1 puts in bank. group is 1 for each
// entry of a group that one START address places together. It is 0 for an
// entry placed alone. prune_start_groups sets START_EMPTY and START_DISSOLVED
// in placed.
#define START_EMPTY 1
#define START_DISSOLVED 2
typedef struct lnk_start {
    short relative, reserved;
    int bank, address, count, first, group, placed;
    int unused[2];
} lnk_start;
LNK_RECORD_SIZE(lnk_start, 36);

// A START address, as append_start copies it from its lnk_start. Placement
// sets size to the bytes its sections span, which is 0 until then.
typedef struct lnk_start_record {
    int group, bank, address, size;
} lnk_start_record;
LNK_RECORD_SIZE(lnk_start_record, 16);

// A CPU file's address range, from first through last, in g_cpu_record_table.
// kind is a memory kind up to LAST_MEMORY_KIND, or RANGE_INACCESSIBLE.
// attributes and index are read from the file and never used.
#define LAST_MEMORY_KIND 9
#define RANGE_INACCESSIBLE 0xffff
typedef struct lnk_cpu_record {
    unsigned short kind;
    unsigned int first, last;
    unsigned short attributes, index;
    int extra;
} lnk_cpu_record;

// A ROM pair in g_rom_table. Each is the string offset of a counted section
// name: source, and the destination its copy goes to.
typedef struct lnk_rom_pair {
    int source, destination;
} lnk_rom_pair;
LNK_RECORD_SIZE(lnk_rom_pair, 8);

// A DIRECTORY definition: the string offsets of its counted name, and of the
// path that $name expands to.
typedef struct lnk_directory {
    int name;
    int path;
} lnk_directory;

// A module of an input, in g_module_table. state is 0 while the module is in
// the link. It is -1 once an exchange or a skip drops it. next chains the
// input's modules and ends at -1. Each first index is -1 until it is read. name
// and producer are string offsets of counted names, and language is the
// producer's. number is the module's number in the output, or -1.
//
// dependencies is the file offset of the module's DEPENDENCY_RECORD, or -1. The
// files it names are dependency_count entries of g_dependency_table from
// first_dependency. debug_file is the g_index_modules entry of the path of the
// module's debug file, or -1.
typedef struct lnk_module {
    short state, flags;
    int next;
    unsigned short reserved_count, section_count;
    int first_section;
    unsigned short imports, reserved;
    int first_import;
    unsigned short exports, extra;
    int first_export;
    int name, producer, unused;
    unsigned char date[DATE_SIZE];
    int number;
    short language, padding;
    int dependencies, debug_file, first_dependency, dependency_count;
    int unused_words[14];
} lnk_module;
LNK_RECORD_SIZE(lnk_module, 136);

// A section's rom_copy: NO_ROM_COPY, IS_ROM_COPY for the copy that ROM made,
// or the index of that copy.
#define NO_ROM_COPY (-1)
#define IS_ROM_COPY (-2)

// An input section in g_input_sections. relative is SECTION_RELOCATABLE, or 0
// for an absolute section, which keeps its address. next chains its module's
// sections, and next_in_output its output section's. attributes holds its
// header's three attribute bytes: its type in bits 20 to 23, and its access in
// bits 16 to 19. output is -1, and rom_copy NO_ROM_COPY, until layout sets
// them.
// sidecar_index is its place in its module's chain, swapped with its ROM
// copy's.
typedef struct lnk_input_section {
    short relative, kind;
    int next, next_in_output, module;
    unsigned int address, size, alignment;
    int name, attributes, output, rom_copy;
    unsigned short sidecar_index, reserved;
    int number, unused[4];
} lnk_input_section;
LNK_RECORD_SIZE(lnk_input_section, 68);

// An import in g_import_table: its symbol, and used, which a relocation through
// the import sets to 1.
typedef struct lnk_import {
    int symbol;
    short used, reserved;
} lnk_import;
LNK_RECORD_SIZE(lnk_import, 8);

// A symbol in g_symbol_table. state holds the SYMBOL_ bits below. attributes
// holds the IMPORT_KIND_MASK bits of the import that set SYMBOL_REFERENCED.
// Once SYMBOL_DEFINE_APPLIED is set, definition is the g_definition_table
// index of the DEFINE that gives the symbol its value.
typedef struct lnk_symbol {
    unsigned short state, flags;
    int name, value; // name is a counted string's offset.
    signed char size;
    unsigned char bytes[7];
    int first, next, module; // next chains a bucket. first chains a name.
    unsigned short attributes, definition;
} lnk_symbol;
LNK_RECORD_SIZE(lnk_symbol, 36);

// A live module exports the symbol, or a RENAME moved an export to it.
#define SYMBOL_DEFINED 2
// A module imports the symbol.
#define SYMBOL_REFERENCED 4
// Layout has placed the symbol, or it needs no placing: its export is a
// constant, or has no value.
#define SYMBOL_HAS_VALUE 8
// The symbol is undefined, and a live module's relocation uses it.
#define SYMBOL_IMPORT_USED 0x10
// A DEFINE gives the undefined symbol its value.
#define SYMBOL_DEFINE_APPLIED 0x20
// The module whose imports are being read imports the symbol.
#define SYMBOL_IMPORTED_HERE 0x40
// No library module still to load defines the referenced symbol.
#define SYMBOL_SEARCHED 0x80
// A live module has exported the symbol, so another export is a duplicate.
#define SYMBOL_EXPORT_SEEN 0x100
// A pass over the exports has taken the symbol. The listing and the
// sidecar each clear it from every symbol before they start.
#define SYMBOL_LISTED 0x200
// output_rof_exports has written the symbol for this output.
#define SYMBOL_EXPORT_WRITTEN 0x400

// g_symbol_aux_table, an entry per symbol beside g_symbol_table. section and
// offset place an export's address, and kind is its EXPORT_ kind.
typedef struct lnk_symbol_info {
    unsigned short section, kind;
    unsigned int offset;
} lnk_symbol_info;
LNK_RECORD_SIZE(lnk_symbol_info, 8);

// A reference in g_ref_table: a symbol's index and the next reference.
typedef struct lnk_symbol_ref {
    int index, next;
} lnk_symbol_ref;

// A library in g_library_node_table. modules counts its modules, from
// first_module in g_library_module_table. symbols counts its entries, from
// first_symbol in g_library_entry_table, which is -1 for none. record is the
// file block where they start. next chains it in its g_library_heads list.
// indexed is 1 when a .LCT index lies beside it. info and extra are unused.
typedef struct lnk_library_node {
    int info[2], first_symbol, first_module, name, next;
    unsigned short modules, symbols, record, extra;
    int indexed;
    char date[DATE_SIZE];
} lnk_library_node;
LNK_RECORD_SIZE(lnk_library_node, 48);

// A library's module in g_library_module_table: its place in the library file,
// the string offset of its counted name, and flags, 0 until it is
// MODULE_SELECTED and then MODULE_LOADED.
#define MODULE_SELECTED 1
#define MODULE_LOADED 2
typedef struct lnk_library_module {
    unsigned short block;
    int name;
    short flags;
} lnk_library_module;
LNK_RECORD_SIZE(lnk_library_module, 12);

// A library symbol in g_library_entry_table: its module in
// g_library_module_table and its counted name.
typedef struct lnk_library_entry {
    unsigned short module;
    int name, extra;
} lnk_library_entry;
LNK_RECORD_SIZE(lnk_library_entry, 12);

// The header of a library's .LCT index, which lies beside the library and
// lists its modules. date must equal the date in the library's header.
// count 20-byte entries follow the header, then name_size bytes of names.
// R10 reads its words big-endian, and the other releases in host order.
typedef struct lnk_module_index_header {
    unsigned char date[DATE_SIZE];
    unsigned int count, name_size;
} lnk_module_index_header;
LNK_RECORD_SIZE(lnk_module_index_header, 20);

// An ELF Half, a 16-bit big-endian field, as elf_read16 assembles it: its
// first byte goes in bytes[1]. On a little-endian host, value is then the
// field.
typedef union lnk_half {
    unsigned short value;
    unsigned char bytes[2];
} lnk_half;
LNK_RECORD_SIZE(lnk_half, 2);

// An ELF Word, 32 bits that elf_read32 assembles the same way, its first
// byte in bytes[3].
typedef union lnk_word {
    unsigned int value;
    unsigned char bytes[4];
} lnk_word;
LNK_RECORD_SIZE(lnk_word, 4);

// The ELF file header, in host order until order_elf_header converts it.
#define EI_NIDENT 16
typedef struct lnk_ehdr {
    unsigned char ident[EI_NIDENT];
    unsigned short type, machine;
    unsigned int version, entry, program_offset, section_offset, flags;
    unsigned short header_size, program_size, programs, section_size, sections,
        names;
} lnk_ehdr;
LNK_RECORD_SIZE(lnk_ehdr, 52);

// An ELF section header: Elf32_Shdr's fields, in order.
typedef struct lnk_shdr {
    int name, type, flags, address, offset, size, link, info, alignment,
        entry_size;
} lnk_shdr;
LNK_RECORD_SIZE(lnk_shdr, 40);

// A section header in the ELF output's list. new_section_header adds each
// one.
typedef struct lnk_shdr_entry {
    lnk_shdr header;
    struct lnk_shdr_entry *next;
    int unused[2];
} lnk_shdr_entry;

// A chained block of up to LNK_CHUNK_CAPACITY bytes, length of them used.
// It holds names, each ending in a NUL, or a chunk of program data.
#define LNK_CHUNK_CAPACITY 4096
typedef struct lnk_data_block {
    struct lnk_data_block *next;
    unsigned int length;
    unsigned char data[LNK_CHUNK_CAPACITY];
} lnk_data_block;
LNK_RECORD_SIZE(lnk_data_block, 4104);

// A range of program data: length bytes at address, held in the blocks from
// first to last. A program's ranges chain through next_range in address
// order.
typedef struct lnk_chunk_list {
    lnk_data_block *first, *last;
    unsigned int length;
    struct lnk_chunk_list *next, *next_range;
    unsigned int address;
} lnk_chunk_list;

// A block of a debug file's .debug records. An entry holds its record's offset
// and size in the file, and its offset and size in the output's .debug.
#define LNK_RANGE_ENTRIES 100
typedef struct lnk_range_block {
    struct lnk_range {
        unsigned int offset, output_offset, size, output_size;
    } entries[LNK_RANGE_ENTRIES];
    struct lnk_range_block *next;
} lnk_range_block;
LNK_RECORD_SIZE(lnk_range_block, 0x644);

// An ELF program header: Elf32_Phdr's fields, then the linker's links to the
// section's other headers and to its data.
typedef struct lnk_phdr {
    unsigned int type, offset, virtual_address, physical_address;
    unsigned int file_size, memory_size, flags, alignment;
    struct lnk_phdr *next, *continuation;
    lnk_chunk_list *chunks;
    int unused;
} lnk_phdr;
LNK_RECORD_SIZE(lnk_phdr, 48);

// An output section's program: its headers, from first through continuation,
// and its data's ranges. size and initialized total its headers' memory and
// file sizes. offset is its place in the ELF file, 0 with nothing initialized,
// and padding counts the bytes before it that align it.
typedef struct lnk_program {
    lnk_phdr *first;
    lnk_chunk_list *ranges;
    unsigned int unused, range_count, name_offset;
    unsigned int size, initialized, padding, offset;
} lnk_program;

// An output section in g_output_sections, from address through limit. name is a
// counted string's offset, and first_input heads its input sections or is
// -1. The high nibble of attributes, under TYPE_MASK, is the section's type,
// and the low, under ACCESS_MASK, its access. Layout passes over a DUMMY
// section, TYPE_DUMMY, as it does one without inputs. The inputs of an
// ACCESS_SHARED section share its address. placed is 1 for a section in a START
// group, and fixed is 1 for one whose address START gave.
#define TYPE_MASK 0xf0
#define TYPE_CODE 0x00
#define TYPE_DUMMY 0x30
#define ACCESS_MASK 0x0f
#define ACCESS_SHARED 1

// An output section's number, or an input section's relative, is
// SECTION_RELOCATABLE for a section the link places, and 0 for an absolute
// one. Placement leaves each output section it has copied NUMBER_COPIED.
#define SECTION_RELOCATABLE 0x4000
#define NUMBER_COPIED 0xffff

// An output section's info: whether START named it.
#define OUTPUT_START_NAMED 0
#define OUTPUT_START_UNNAMED 1
typedef struct lnk_output_section {
    unsigned short number;
    short index;
    unsigned int address, limit, size, alignment;
    unsigned short attributes, permissions, flags, pad;
    int name, first_input, rom_copy, original, info;
    lnk_program *program;
    int placed, fixed;
} lnk_output_section;
LNK_RECORD_SIZE(lnk_output_section, 60);

// Debug or line data on its way to the ELF output: up to LNK_SPOOL_CAPACITY
// of the latest bytes in data, and those before them in the staged file at
// name. A write that would overflow data flushes it first, and a larger write
// goes to the file. used counts data's bytes, stored the file's, total both.
#define LNK_SPOOL_CAPACITY 128000
typedef struct lnk_spool {
    unsigned char *data;
    void *file;
    const char *name;
    unsigned int used, stored, total;
} lnk_spool;

// A data record of a group, decoded. Its bytes run from record to end. Its
// length bytes of data start at data, and go to address. complete is the flag
// write_record writes it with.
typedef struct lnk_rof_piece {
    short complete, reserved;
    const unsigned char *record;
    unsigned char *end;
    const unsigned char *data;
    unsigned int address;
    unsigned int length;
} lnk_rof_piece;
LNK_RECORD_SIZE(lnk_rof_piece, 0x18);

// One pointer into a debug record, read through src and patched through
// dest. read_be32 and write_be32 thus step the same position.
typedef union lnk_cursor {
    const unsigned char *src;
    unsigned char *dest;
} lnk_cursor;

// A run of a relocation's field: width bits from bit start, counted from the
// top.
typedef struct lnk_bit_slice {
    unsigned short start, width;
} lnk_bit_slice;
LNK_RECORD_SIZE(lnk_bit_slice, 4);

// A compiler or assembler an object can name, with its name's length.
// language is a LANGUAGE_ value.
typedef struct lnk_producer {
    const char *name;
    short language;
    int length;
} lnk_producer;
LNK_RECORD_SIZE(lnk_producer, 12);

// A module's language, from its producer.
#define LANGUAGE_CPP 1
#define LANGUAGE_C 2
#define LANGUAGE_ASSEMBLY 3

// An lnk_module's language, as its tests read it. A diagnostic reads language
// itself.
#if SHC_VC4
// R10's original reads language and padding as one int to test it. VC4.1
// builds that 4-byte load only from the int.
#define MODULE_LANGUAGE(module) ((short)*(const int *)&(module).language)
#else
#define MODULE_LANGUAGE(module) ((module).language)
#endif

// A SYSROF record is its type, its length and its data, then a checksum. The
// bytes, including the checksum, sum to 0xff mod 256. The length counts all of
// them, and a record holds no more than RECORD_LIMIT bytes. A longer record
// goes in parts. RECORD_LAST marks the type byte of the last part. The data
// starts at RECORD_DATA_OFFSET. The type, the length and the checksum take
// RECORD_OVERHEAD bytes.
#define RECORD_TYPE 0x7f
#define RECORD_LAST 0x80
#define RECORD_LIMIT 255
#define RECORD_DATA_OFFSET 2
#define RECORD_OVERHEAD 3

// The SYSROF record types. An _EXTRA record may follow an attribute record
// or a section header, and the linker reads past it.
#define KIND_TABLE_RECORD 0
#define ATTRIBUTE_RECORD 4
#define ATTRIBUTE_EXTRA_RECORD 5
#define MODULE_RECORD 6
#define DEPENDENCY_RECORD 7
#define SECTION_HEADER_RECORD 8
#define SECTION_EXTRA_RECORD 9
#define IMPORT_RECORD 0x0c
#define EXPORT_RECORD 0x14
#define SELECTION_RECORD 0x1a
#define DATA_RECORD 0x1c
#define RELOCATION_RECORD 0x20
#define DEBUG_MODULE_RECORD 0x30
#define DEBUG_SECTION_RECORD 0x32
#define DEBUG_SYMBOL_RECORD 0x34
#define LINE_RECORD 0x38
#define END_RECORD 0x7f

// A selection record selects a section of a module. Its data is the module's
// number, then the section's, each a big-endian half. SELECTION_RECORD_BYTES
// is the record's length.
#define SELECTION_RECORD_BYTES (RECORD_OVERHEAD + 4)

// A data record's flags byte follows its length. In it, DATA_ADDRESSED marks
// a record that holds its address. DATA_REPEATED marks one that holds a
// repeat count. The fields a record holds start at DATA_FIELDS_OFFSET, the
// address first. Each is g_field_width bytes. A length byte follows them, and
// then that many bytes of data. With neither field, the data starts at
// DATA_BYTES_OFFSET.
#define DATA_ADDRESSED 0x80
#define DATA_REPEATED 0x40
#define DATA_FIELDS_OFFSET (RECORD_DATA_OFFSET + 1)
#define DATA_BYTES_OFFSET (DATA_FIELDS_OFFSET + 1)

// A module record's fields, by their offsets from the record's start. Its
// section, import and export counts are big-endian halves from
// MODULE_COUNTS_OFFSET. The module's counted name lies at MODULE_NAME_OFFSET.
// Its producer's counted name and its date follow.
#define MODULE_COUNTS_OFFSET 3
#define MODULE_NAME_OFFSET 9

// An attribute record's fields, by their offsets from the record's start.
// The ATTRIBUTE_FILE_TYPE_MASK bits of the byte at ATTRIBUTE_FILE_TYPE_OFFSET
// give the file type. A file type of 0 marks an absolute file. That byte's bit
// ATTRIBUTE_LITTLE_ENDIAN_SHIFT asks for little-endian ELF output. The module
// count is a big-endian half, and the version a 4-byte big-endian value. The
// revision and the fields from ATTRIBUTE_CPU_OFFSET to
// ATTRIBUTE_HAS_ENTRY_OFFSET are a byte each. A 1 at
// ATTRIBUTE_HAS_ENTRY_OFFSET says an entry point follows at
// ATTRIBUTE_ENTRY_OFFSET. Its module and section are big-endian halves. Its
// bank follows under banked addresses, and then its address.
#define ATTRIBUTE_FILE_TYPE_OFFSET 2
#define ATTRIBUTE_FILE_TYPE_MASK 0xf0
#define ATTRIBUTE_FILE_TYPE_RCT 0x10
#define ATTRIBUTE_FILE_TYPE_DWF 0x20
#define ATTRIBUTE_LITTLE_ENDIAN_SHIFT 3
#define ATTRIBUTE_MODULES_OFFSET 15
#define ATTRIBUTE_REVISION_OFFSET 17
#define ATTRIBUTE_VERSION_OFFSET 18
#define ATTRIBUTE_CPU_OFFSET 22
#define ATTRIBUTE_FLAGS_OFFSET 23
#define ATTRIBUTE_ADDRESS_WIDTH_OFFSET 24
#define ATTRIBUTE_BANK_WIDTH_OFFSET 25
#define ATTRIBUTE_BANK_SHIFT_OFFSET 26
#define ATTRIBUTE_HAS_ENTRY_OFFSET 27
#define ATTRIBUTE_ENTRY_OFFSET 28

// In the flags byte, ATTRIBUTE_BANKED, bit ATTRIBUTE_BANKED_SHIFT, marks
// banked addresses. Shifted down by ATTRIBUTE_WIDTH_SHIFT and masked with
// ATTRIBUTE_WIDTH_MASK, the byte gives the field width in bytes.
#define ATTRIBUTE_BANKED 0x80
#define ATTRIBUTE_BANKED_SHIFT 7
#define ATTRIBUTE_WIDTH_SHIFT 3
#define ATTRIBUTE_WIDTH_MASK 15

// An export entry starts with its section's number, a big-endian half, and a
// kind byte at EXPORT_ENTRY_KIND_OFFSET. The kind byte's top three bits, under
// EXPORT_KIND_MASK, give the export's kind. lnk_symbol_info's kind keeps it.
// The value, if any, starts at EXPORT_ENTRY_VALUE_OFFSET. A counted name
// follows the value or starts at that offset if there is no value. EXPORT_ENTRY
// marks an entry point and EXPORT_DATA a data address. Each has an offset
// g_field_width bytes wide as its value. EXPORT_CONSTANT's value is a counted
// constant. EXPORT_NO_VALUE and any other kind have no value. The listings
// print EXPORT_ENTRY as ENT, EXPORT_DATA as DAT, EXPORT_CONSTANT as EQU and any
// other kind as ***.
#define EXPORT_ENTRY_KIND_OFFSET 2
#define EXPORT_ENTRY_VALUE_OFFSET 3
#define EXPORT_KIND_MASK 0xe0
#define EXPORT_ENTRY 0
#define EXPORT_DATA 0x20
#define EXPORT_CONSTANT 0x40
#define EXPORT_NO_VALUE 0xe0

// An import entry is an attribute byte, then a counted name at
// IMPORT_ENTRY_NAME_OFFSET. The byte's top two bits, under IMPORT_KIND_MASK,
// give the import's kind. list_undefined prints IMPORT_ENTRY as ENT,
// IMPORT_DATA as DAT, and any other kind as ***.
#define IMPORT_ENTRY_NAME_OFFSET 1
#define IMPORT_KIND_MASK 0xc0
#define IMPORT_ENTRY 0
#define IMPORT_DATA 0x40

// The lists of the libraries read, which g_library_heads and g_library_tails
// keep: two by kind for LIBRARY's paths, and one for HLNK_LIBRARYn's.
#define LIBRARY_LISTS 3

// The bytes of a relocation's postfix expression. An operand's type comes
// first, then its index or its counted constant. An operator works on the
// stack. A shift or a mask takes a counted width after it.
#define OPERAND_SECTION_ADDRESS 0
#define OPERAND_LOCATION 1
#define OPERAND_IMPORT 2
#define OPERAND_CONSTANT 3
#define OPERAND_OUTPUT_SIZE 4
#define OPERAND_OUTPUT_ADDRESS 5
#define OPERATOR_ADD 0x20
#define OPERATOR_SUBTRACT 0x21
#define OPERATOR_MULTIPLY 0x22
#define OPERATOR_DIVIDE 0x23
#define OPERATOR_NEGATE 0x24
#define OPERATOR_SHIFT_RIGHT 0x25
#define OPERATOR_SHIFT_LEFT 0x26
#define OPERATOR_MASK 0x27
#define OPERATOR_CHECK_EVEN 0x28
#define EXPRESSION_END 0xff

// The buckets symbol_hash spreads names over: g_symbol_buckets' and
// g_side_name_keys'.
#define SYMBOL_BUCKETS 293

// The bytes of a date that parse_rof_date packs.
#define PACKED_DATE_SIZE 6

// The most characters a counted name keeps. A longer name is cut to it.
#define NAME_LIMIT 251

// VC4.1 and VC5.0 break some register ties by the order in which they first
// read the names. R26's code matches only with the tables' names read right
// after the types, and R10's only where a source includes lnk_tables.h.
// Read here in R10, they make VC4.1 swap the operands of write_log's loop
// compare, with JL for JG.
#if !SHC_VC4
#include "lnk_tables.h"
#endif

#endif // LNK_TYPES_H
