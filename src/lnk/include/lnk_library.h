// Libraries and an object's records, which library/archive.c reads. search.c,
// members.c and selected.c bring a library's modules into the link. index.c
// reads the module indexes, as r10/fields.c does for R10.
#ifndef LNK_LIBRARY_H
#define LNK_LIBRARY_H
#include "lnk_types.h"

// The header of a sidecar that write_sidecar writes beside the output. A .RCT
// indexes the output's modules. A .CTR also has their sections, symbols,
// dependencies and areas. mark is LNK_INDEX_MARK in both. The tables' counts
// follow, then the size and offset of the names that end the file. A link
// reads the .RCT beside an object file of ATTRIBUTE_FILE_TYPE_RCT. R10 reads
// and writes the words big-endian, others in host order.
#define LNK_INDEX_MARK 6
typedef struct lnk_index_header {
    unsigned int mark, modules, sections, symbols, dependencies, areas;
    unsigned int name_size, names_offset;
} lnk_index_header;
LNK_RECORD_SIZE(lnk_index_header, 32);

// A module of a sidecar: its name, the date parse_rof_date packs from its
// time stamp, and its debug file's path. name and file are offsets into the
// names.
typedef struct lnk_index_entry {
    unsigned int name;
    unsigned char date[PACKED_DATE_SIZE], padding[2];
    unsigned int file;
} lnk_index_entry;
LNK_RECORD_SIZE(lnk_index_entry, 16);

// A module index as read, each part allocated.
typedef struct lnk_index {
    unsigned char *records; // A .RCT's leading records, or a .LCT's header.
    lnk_index_header *header;
    lnk_index_entry *entries;
    char *names;
} lnk_index;

// A .LCT index's module, which read_module_index makes an lnk_index_entry.
typedef struct lnk_module_index_entry {
    unsigned int name;
    unsigned char key[PACKED_DATE_SIZE], padding[2];
    unsigned int file, reserved;
} lnk_module_index_entry;
LNK_RECORD_SIZE(lnk_module_index_entry, 20);

// A .LCT index as read, each part allocated.
typedef struct lnk_module_index {
    lnk_module_index_header *header;
    lnk_module_index_entry *entries;
    char *names;
} lnk_module_index;

// The object or library being read.
extern void *g_record_file;

// The next entry and the end of the record in g_library_data.
extern int g_library_pos, g_library_end;

// The date of the library being read.
extern unsigned char g_library_date[DATE_SIZE];

// The text of the program error for a bad index, or one that doesn't match
// its object or library.
extern const char g_index_error[];

// The length of the record read_record read last, its parts joined.
extern int g_record_bytes;

// read_import reads the next entry of an IMPORT_RECORD, and read_export the
// next of an EXPORT_RECORD. Both read as library_module reads a module
// entry.
int SHC_CDECL read_import(unsigned char **entry);
int SHC_CDECL read_export(unsigned char **entry);

// Read past module's import and export records, and read the record after
// them into g_library_data. g_library_data must hold the first of them, an
// IMPORT_RECORD, or for a module with no imports an EXPORT_RECORD. A module
// with neither reads nothing. Return 0, or a reader's LNK_CANNOT_READ or
// LNK_ILLEGAL_FILE_FORMAT. Return LNK_ILLEGAL_FILE_FORMAT for another type, an
// empty record, or entries that do not end at a record's end. The read of the
// next record passes on its LNK_CANNOT_READ and drops its
// LNK_ILLEGAL_FILE_FORMAT.
int SHC_CDECL skip_symbols(int module);

// Set *entry to the library header in g_library_data, and copy its date to
// g_library_date. If the last record is spent, it reads a
// LIBRARY_HEADER_RECORD first. Return 0, or LNK_CANNOT_READ from read_record.
// Another type, or a header that does not end its record, returns
// LNK_ILLEGAL_FILE_FORMAT. read_record's LNK_ILLEGAL_FILE_FORMAT is dropped,
// so a short record is tested only by its type.
int SHC_CDECL library_header(unsigned char **entry);

// Set *entry to the next entry in g_library_data. Read another record when
// the current one is exhausted. library_module reads LIBRARY_MODULE_RECORD
// entries and library_symbol reads LIBRARY_SYMBOL_RECORD entries. An entry
// whose fixed fields end a record has its counted name in the next. The two
// records are joined at g_library_data + RECORD_DATA_OFFSET. Return 0 on
// success. Pass through LNK_CANNOT_READ from read_record. Return
// LNK_ILLEGAL_FILE_FORMAT for the wrong record type or an entry that runs
// past its record. As in library_header, do not pass through
// LNK_ILLEGAL_FILE_FORMAT from read_record.
int SHC_CDECL library_module(unsigned char **entry);
int SHC_CDECL library_symbol(unsigned char **entry);

// The record types of a library file.
#define LIBRARY_HEADER_RECORD 0x60
#define LIBRARY_MODULE_RECORD 0x62
#define LIBRARY_SYMBOL_RECORD 0x64

// A library is laid out in 256-byte blocks, and its module entries start
// at the second.
#define BLOCK_SHIFT 8
#define MODULE_ENTRIES_OFFSET 256

// A library header's first byte holds its flags. read_library and
// select_library_inputs refuse a library with LIBRARY_REFUSED set. The bit at
// LIBRARY_INDEXED_BIT is set when a .LCT index lies beside the library. The
// header's date, DATE_SIZE bytes, starts at LIBRARY_DATE_OFFSET. The module
// count, the symbol count and the block where the symbol entries start are
// big-endian halves at the next three offsets. A counted name at
// LIBRARY_NAME_OFFSET ends the header.
#define LIBRARY_REFUSED 0x80
#define LIBRARY_LIST_1 0x40
#define LIBRARY_INDEXED_BIT 5
#define LIBRARY_DATE_OFFSET 13
#define LIBRARY_MODULES_OFFSET 25
#define LIBRARY_SYMBOLS_OFFSET 27
#define LIBRARY_SYMBOL_BLOCK_OFFSET 29
#define LIBRARY_NAME_OFFSET 31

// A library's module entry holds the module's block as a big-endian half at
// MODULE_ENTRY_BLOCK_OFFSET, and its counted name at
// MODULE_ENTRY_NAME_OFFSET. A symbol entry starts with its module's number in
// the library, a big-endian half. Its counted name follows at
// SYMBOL_ENTRY_NAME_OFFSET.
#define MODULE_ENTRY_BLOCK_OFFSET 12
#define MODULE_ENTRY_NAME_OFFSET 16
#define SYMBOL_ENTRY_NAME_OFFSET 2

// When two records split an entry, its reader moves the entry's fixed bytes
// down to RECORD_DATA_OFFSET. It reads the next record in at the join, just
// after them. That record's data then moves down to the join, where the entry's
// counted name starts.
#define IMPORT_JOIN_OFFSET (RECORD_DATA_OFFSET + IMPORT_ENTRY_NAME_OFFSET)
#define MODULE_JOIN_OFFSET (RECORD_DATA_OFFSET + MODULE_ENTRY_NAME_OFFSET)
#define SYMBOL_JOIN_OFFSET (RECORD_DATA_OFFSET + SYMBOL_ENTRY_NAME_OFFSET)

// Sort g_module_order from first through last by block, the modules' order
// in the library file.
void SHC_CDECL sort_modules(int first, int last);

// Read the next record of g_record_file into buffer. Return 0, LNK_CANNOT_READ
// if a read gets no bytes, or LNK_ILLEGAL_FILE_FORMAT for a first part's length
// under RECORD_OVERHEAD. A nonzero short read goes unnoticed.
//
// An ATTRIBUTE_RECORD, MODULE_RECORD or SECTION_HEADER_RECORD takes up to three
// parts. Read a second part if the first part's type lacks RECORD_LAST. Read a
// third if the second's does. No other type check applies to the later parts.
// No later part's length is tested.
//
// Each later part's header overwrites the previous part's last byte. Its data
// then overwrites that header. So each part but the last loses its last byte,
// and each but the first its header.
int SHC_CDECL read_record(unsigned char *buffer);

// Where each g_library_heads list takes its next node. That is the last
// node's next field, or the head while the list is empty.
extern int *g_library_tails[LIBRARY_LISTS];

// HLNK_LIBRARYn, whose last character open_libraries sets to 1, 2 and 3.
extern char g_library_variable[];

// The path of the library being read.
extern char g_library_name[];

// Read the library at node's path into node and g_library_module_table,
// g_library_entry_table and g_module_order_table. A symbol entry named like a
// defined or referenced symbol shares that symbol's string. requested is 1 for
// a LIBRARY path. Such a path joins g_library_heads[1] if its header has
// LIBRARY_LIST_1 set, and g_library_heads[0] if not. A path from HLNK_LIBRARYn
// joins g_library_heads[2]. Set *indexed to the header's bit at
// LIBRARY_INDEXED_BIT. Return 0, or the code of a failure. A header with
// LIBRARY_REFUSED set or no modules returns LNK_ILLEGAL_FILE_FORMAT, as do
// entries that don't end their records. A failure between the open and the
// close returns with g_record_file still open.
int SHC_CDECL read_library(int requested, int node,
                           int *indexed);

// Add an input to g_input_table for each library module a search selected,
// and read the new inputs with process_inputs. The libraries go list by list,
// and a library's modules in file order. A library's new inputs chain by
// index, and each takes the library's path, date and indexed flag. Each module
// added is marked MODULE_LOADED, so a later call skips it.
void SHC_CDECL load_selected(void);

// Read each library a search may take modules from. These are LIBRARY's
// paths, if that command was given, then those HLNK_LIBRARY1 to 3 name. A
// variable's file that doesn't open ends the variables' search, with no
// message. Any other failure reports its code with the path or the variable's
// name, and returns LNK_FAILURE_REPORTED. Return 0.
int SHC_CDECL open_libraries(void);

// Find the members that INPUT names in the library of input first. They are
// the module inputs chained by index from first, each named by member. Each
// found gets its position in the library and the library's date. Set *indexed
// to the header's bit at LIBRARY_INDEXED_BIT, which marks a .LCT index beside
// the library. Return the first member not found, or -1. The library's module
// entries must be in name order, since they are searched by halves. A failure
// to read the library reports its code and exits.
int SHC_CDECL select_library_inputs(int first, int *indexed);

// The index beside the current input: its .RCT, or its library's .LCT
// recast.
extern lnk_index g_input_index;

// The current input's key, the INDEX_KEY_SIZE bytes at ATTRIBUTE_KEY in its
// attribute record. Its .RCT index must carry the same key.
#define ATTRIBUTE_KEY 3
#define INDEX_KEY_SIZE 12
extern unsigned char g_index_key[INDEX_KEY_SIZE];

// Read the .RCT index in file into index. A bad record or key reports
// LNK_PROGRAM_ERROR, and a short read LNK_CANNOT_READ. Either exits.
void SHC_CDECL read_library_index(lnk_index *index, void *file,
                                  const char *name);

// Free g_input_index's parts and clear them.
void SHC_CDECL free_input_index(void);

// Find the first entry in g_input_index for the module named symbol. Add the
// entry's debug file path to g_index_modules, and return its slot there. Return
// -1 when no entry names the module.
int SHC_CDECL find_index_module(const char *symbol);

// Read the .LCT index in file as an lnk_index. index->records keeps the .LCT
// file's header, so that free_input_index frees it with the rest.
// index->header and index->entries are built new, and each entry's date takes
// the .LCT entry's key. A date other than date reports LNK_PROGRAM_ERROR, and
// running out of memory LNK_MEMORY_OVERFLOW. Either exits.
void SHC_CDECL read_module_index(lnk_index *index, void *file,
                                 const char *name,
                                 const unsigned char *date);

// Read the .LCT index in file into index. A short read reports LNK_CANNOT_READ
// and exits.
void SHC_CDECL load_module_index(lnk_module_index *index,
                                 void *file, const char *name);

#if SHC_RELEASE == 5010
// Read an index's header or count entries from file, each word big-endian.
// read_library_header and read_library_entries read a .RCT index, and
// read_module_header and read_module_entries a .LCT index. A short read
// reports LNK_CANNOT_READ for name, and running out of memory
// LNK_MEMORY_OVERFLOW. Either exits.
void SHC_CDECL read_library_header(lnk_index_header *header,
                                   const char *name, void *file);
void SHC_CDECL read_library_entries(lnk_index_entry *entries,
                                    const char *name, void *file,
                                    unsigned int count);
void SHC_CDECL read_module_header(lnk_module_index_header *header,
                                  const char *name, void *file);
void SHC_CDECL read_module_entries(lnk_module_index_entry *entries,
                                   const char *name, void *file,
                                   unsigned int count);
#endif

#endif // LNK_LIBRARY_H
