// The .RCT or .CTR sidecar beside the output. sidecar/collect.c gathers its
// tables. write.c writes them, in R10 through r10/fields.c and elf_bytes.c.
#ifndef LNK_SIDECAR_H
#define LNK_SIDECAR_H
#include "lnk_library.h"

// An area a START group places. Its name is an offset among the side names.
typedef struct lnk_area {
    unsigned int address, last; // Its first and last address.
    int count, name; // START entries that named a section, and its name.
} lnk_area;
LNK_RECORD_SIZE(lnk_area, 16);
// A saved side name, chained in its g_side_name_keys bucket.
typedef struct lnk_side_name_key {
    struct lnk_side_name_key *next;
    int offset; // Its offset among the side names.
    char *name; // Its copy in the side name blocks.
} lnk_side_name_key;
LNK_RECORD_SIZE(lnk_side_name_key, 12);

// The sidecar's tables are chains of blocks, with these entries to a block.
// Each block counts its own entries.
#define LNK_STAMP_ENTRIES 20
#define LNK_DEPENDENCY_ENTRIES 50
#define LNK_SIDE_SECTION_ENTRIES 20
#define LNK_SIDE_SYMBOL_ENTRIES 100

// The modules with a debug file.
typedef struct lnk_stamp_block {
    struct lnk_stamp_block *next;
    int count;
    lnk_index_entry entries[LNK_STAMP_ENTRIES];
} lnk_stamp_block;

// A file a module depends on, and the module.
typedef struct lnk_dependency_entry {
    int name, module;
} lnk_dependency_entry;
LNK_RECORD_SIZE(lnk_dependency_entry, 8);

typedef struct lnk_dependency_block {
    struct lnk_dependency_block *next;
    int count;
    lnk_dependency_entry entries[LNK_DEPENDENCY_ENTRIES];
} lnk_dependency_block;
LNK_RECORD_SIZE(lnk_dependency_block, 408);

// A program header as the ELF file holds it: lnk_phdr's first eight words.
typedef struct lnk_disk_phdr {
    unsigned int type, offset, virtual_address, physical_address;
    unsigned int file_size, memory_size, flags, alignment;
} lnk_disk_phdr;
LNK_RECORD_SIZE(lnk_disk_phdr, 32);

// A section of a module: its name and the module's, its first and last
// address, and its ordinal in the module.
typedef struct lnk_sidecar_section {
    int name, module;
    unsigned int address, last;
    unsigned short index;
} lnk_sidecar_section;

typedef struct lnk_sidecar_sections {
    struct lnk_sidecar_sections *next;
    int count;
    lnk_sidecar_section entries[LNK_SIDE_SECTION_ENTRIES];
} lnk_sidecar_sections;

// An exported symbol: its name and its module's, its value, and its
// SIDE_SYMBOL_ kind. An export of kind EXPORT_ENTRY gets SIDE_SYMBOL_ENTRY, and
// one of EXPORT_CONSTANT gets SIDE_SYMBOL_CONSTANT. One of EXPORT_DATA gets
// SIDE_SYMBOL_DATA, or SIDE_SYMBOL_SPECIAL when its C++ name demangled as
// special.
#define SIDE_SYMBOL_DATA 1
#define SIDE_SYMBOL_SPECIAL 2
#define SIDE_SYMBOL_ENTRY 3
#define SIDE_SYMBOL_CONSTANT 4
typedef struct lnk_sidecar_symbol {
    int name, module;
    unsigned int value;
    unsigned char kind;
} lnk_sidecar_symbol;

typedef struct lnk_sidecar_symbols {
    struct lnk_sidecar_symbols *next;
    int count;
    lnk_sidecar_symbol entries[LNK_SIDE_SYMBOL_ENTRIES];
} lnk_sidecar_symbols;

// The sidecar's tables of module stamps, dependencies, sections and symbols.
// Each has its last block (_tail), the entries used in it (_pos) and all its
// entries (_count).
extern lnk_stamp_block *g_stamp_tail;
extern int g_stamp_pos, g_stamp_count;
extern lnk_dependency_block *g_dependency_tail;
extern int g_dependency_pos, g_dependency_count;
extern lnk_sidecar_sections *g_side_section_tail;
extern int g_side_section_pos, g_side_section_count;
extern lnk_sidecar_symbols *g_side_symbol_tail;
extern int g_side_symbol_pos, g_side_symbol_count;

// The side names: the module, file, section, symbol and area names that the
// sidecar writes, from an empty name, in a chain of name blocks.
// g_side_name_tail is the last block, g_side_name_pos the bytes used in it, and
// g_side_name_bytes the bytes of all the blocks.
extern lnk_data_block *g_side_name_tail;
extern int g_side_name_pos, g_side_name_bytes;

// The side names saved, by symbol_hash bucket.
extern lnk_side_name_key *g_side_name_keys[SYMBOL_BUCKETS];

// The areas build_areas made, and how many it counted. g_areas points at
// the table too.
extern lnk_area *g_area_table, *g_areas;
extern int g_area_count;

// The first block of each table, and of the side names. For an _INDEX writer
// code, the dependency, section and symbol tables have none.
extern lnk_stamp_block *g_stamp_head;
extern lnk_data_block *g_side_name_head;
extern lnk_sidecar_sections *g_side_section_head;
extern lnk_sidecar_symbols *g_side_symbol_head;
extern lnk_dependency_block *g_dependency_head;

// The sidecar's header: the words of an lnk_index_header, which R10 writes
// one at a time.
#define LNK_SIDE_MARK 0
#define LNK_SIDE_MODULES 1
#define LNK_SIDE_SECTIONS 2
#define LNK_SIDE_SYMBOLS 3
#define LNK_SIDE_DEPENDENCIES 4
#define LNK_SIDE_AREAS 5
#define LNK_SIDE_NAME_SIZE 6
#define LNK_SIDE_NAMES_OFFSET 7
#define LNK_SIDE_WORDS 8
extern int g_side_info[LNK_SIDE_WORDS];

// The bytes g_side_prefix holds.
extern int g_side_prefix_size;

// g_path_error is the text of program error 655. resolve_input_path reports it
// for a path it can't build or that is too long, and read_rof_module for a .DWF
// path too long. collect_area_names reports it too, for an area name past
// g_area_names. g_area_comma and g_area_colon are the marks that join an area
// name's sections.
extern const char g_path_error[], g_area_comma[], g_area_colon[];

// The area name collect_area_names builds.
#define AREA_NAMES_SIZE 4096
extern char g_area_names[AREA_NAMES_SIZE];

// The dependency readers' place in g_library_data.
extern int g_dependency_offset;

// Read module index's dependency records from g_library_data, and append
// each file's name to g_dependency_table. Set the module's first_dependency
// and dependency_count to match.
void SHC_CDECL read_dependencies(int index);

// Return the dependency records' next byte, big-endian 16-bit word or
// counted name. A field that ends at the checksum moves on to the next
// record, which must be a DEPENDENCY_RECORD unless the last was the group's
// last. A failed read or another type reports through rof_input_error.
unsigned char SHC_CDECL dependency_byte(void);
unsigned short SHC_CDECL dependency_word(void);
void SHC_CDECL dependency_name(char *dest);

// Append a stamp for module index to the sidecar's stamp table. The stamp holds
// the module's name, its packed date and its debug file's path. Running out of
// memory reports LNK_MEMORY_OVERFLOW and exits.
void SHC_CDECL append_module_stamp(int index);

// Append an entry to the dependency blocks for each file that module index
// depends on. read_dependencies stored those files. An entry holds the file's
// name and the module's, both interned among the side names. A full block gets
// a new one after it. Running out of memory is fatal.
void SHC_CDECL append_dependencies(int index);

// Append an entry for each section of module index to the sidecar's section
// table. The entry names the section and the module. It holds the section's
// first and last address, and its ordinal in the module. For a section of size
// 0, R10 gives the section's own address as the last. R26 gives the address
// before it. A section with a ROM copy trades ordinals with the copy. Running
// out of memory reports LNK_MEMORY_OVERFLOW and exits.
void SHC_CDECL append_side_sections(int index);

// Append each defined symbol that module index exports to the sidecar's symbol
// table. A module out of the link adds none. A symbol goes in once: it takes
// SYMBOL_LISTED, and one that has it is skipped. A C++ name is demangled
// where it can be. Otherwise a C or C++ name loses its first byte. Running out
// of memory reports LNK_MEMORY_OVERFLOW and exits.
void SHC_CDECL append_side_symbols(int index);

// Return name's offset among the side names, saving it on first use.
int SHC_CDECL intern_side_name(const char *name);

// Copy name into the side name blocks and point *copy at the copy. A name that
// does not fit starts a block. Return its offset among all side names. Running
// out of memory is fatal.
int SHC_CDECL save_side_name(const char *name, char **copy);

// Build g_area_table from the START groups of g_start_table. A group gets an
// area when its entries name sections that reach the output. A one-entry group
// at the table's end gets none. An area's name lists those sections. Commas
// separate one entry's sections, and colons separate entries. The table has
// count_start_groups() rows, and g_area_count holds that count. g_areas points
// at the table too. With no group it allocates nothing. Running out of memory
// is fatal. A group that prune_start_groups dissolved isn't counted, but it can
// still get an area. Each such area takes a row the count left out. The last
// areas written can then land past the table's end.
void SHC_CDECL build_areas(void);

// Return the last address of the START area at address, or 0 if there is
// none. R10 returns address itself for an area of size 0.
unsigned int SHC_CDECL area_end(int address);

// Append to text, comma-separated, the names of count sections of
// g_section_table from first that reach the output. A colon follows if text is
// not empty. Return 1 if a name was added, or 0. Text that would not fit
// AREA_NAMES_SIZE bytes with its NUL is fatal.
int SHC_CDECL collect_area_names(int first, int count,
                                 char *text);

// Written and never read.
extern int g_area_pos_index;

// The sidecar's path.
extern char g_side_output[];

// ".tm1", the extension of the sidecar's staged file.
extern const char g_side_temp_ext[];

// A copy of the output's attribute record, which each sidecar opens with
// but LNK_WRITE_ELF_SIDECAR's.
extern unsigned char g_side_prefix[];

// Write the sidecar through write_sidecar, with a stamp for each module that
// has a debug file. For a _SIDECAR code it adds each such module's
// dependencies, sections and exported symbols, then the areas. It first clears
// each symbol's SYMBOL_LISTED, which append_side_symbols sets. A module's input
// must be no EXCHANGE file. Its object format must be 0, or 0 or 1 under
// FORM=R. Each table is freed before return. Running out of memory reports
// LNK_MEMORY_OVERFLOW and exits.
void SHC_CDECL emit_sidecar(void);

// Write the sidecar beside the output. Its extension is .CTR for a _SIDECAR
// writer code, and .RCT for an _INDEX code. For LNK_WRITE_ELF_SIDECAR it opens
// with the output's ELF header and program headers, and otherwise with
// g_side_prefix. Then come g_side_info and the module stamps. For a _SIDECAR
// code the sections, symbols, dependencies and areas follow. The side names end
// it. With HLNK_TMP set, the file is written there first, then copied into
// place. Each failure to open, close or remove a file reports an error and
// exits. So does a short write to stream. The copy's writes go unchecked.
void SHC_CDECL write_sidecar(void);

// Copy source to dest. ident goes as it is, and each other field as
// order_elf_half or order_elf_word returns it.
void SHC_CDECL order_elf_header(const lnk_ehdr *source,
                                lnk_ehdr *dest);

// Return value byte-swapped when g_elf_endian is 1, or unchanged.
unsigned int SHC_CDECL order_elf_word(unsigned int value);
unsigned short SHC_CDECL order_elf_half(unsigned short value);

// Write each output section's program header to stream through dest. A failed
// write reports LNK_CANNOT_WRITE for path, or LNK_CANNOT_WRITE_STAGED for a
// file staged under HLNK_TMP, and exits.
void SHC_CDECL write_elf_programs(lnk_disk_phdr *dest,
                                  const char *path, void *stream,
                                  short temporary);

#if SHC_RELEASE == 5010
// Write size bytes from bytes to stream. A short write reports LNK_CANNOT_WRITE
// for path, or LNK_CANNOT_WRITE_STAGED when temporary is nonzero, and exits.
void SHC_CDECL write_elf_bytes(const unsigned char *bytes,
                               unsigned int size, const char *path,
                               void *stream, short temporary);

// Write header to stream as an ELF32 header in the output's byte order. The
// ident bytes go as they are, then each field. write_sidecar passes header
// through order_elf_header, which swaps each field for a little-endian output.
// Each field then goes out through write_be16 or write_be32.
void SHC_CDECL write_elf_header(const lnk_ehdr *header,
                                const char *path, void *stream,
                                short temporary);

// Write header to stream as an ELF32 program header, each word in the
// output's byte order. write_elf_programs fills header through
// order_elf_word, which swaps a word for a little-endian output. Each word
// then goes out through write_be32.
void SHC_CDECL write_elf_program(const lnk_disk_phdr *header,
                                 const char *path, void *stream,
                                 short temporary);

// Fill in g_side_info and write it to stream. The names' offset counts each
// record at its structure's size, which is the size R10 writes. Each table
// writer below writes nothing while its count here is 0, so this must run
// before them.
void SHC_CDECL write_side_info(const char *path, void *stream,
                               short temporary);

// Write a table to stream: the module stamps, sections, symbols, dependencies
// or areas, each entry at its structure's size with its words big-endian, or
// the side names. Each writes nothing while its g_side_info word is 0.
// temporary is 1 for a file staged under HLNK_TMP. A short write reports as
// write_elf_bytes does.
void SHC_CDECL write_side_stamps(const char *path, void *stream,
                                 short temporary);
void SHC_CDECL write_side_sections(const char *path, void *stream,
                                   short temporary);
void SHC_CDECL write_side_symbols(const char *path, void *stream,
                                  short temporary);
void SHC_CDECL write_side_dependencies(const char *path,
                                       void *stream,
                                       short temporary);
void SHC_CDECL write_side_areas(const char *path, void *stream,
                                short temporary);
void SHC_CDECL write_side_names(const char *path, void *stream,
                                short temporary);
#endif

#endif // LNK_SIDECAR_H
