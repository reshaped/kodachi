// Each module's debug file, an ELF file whose .debug and .line are relocated
// into the output's (debug/reader.c, records.c and lines.c).
#ifndef LNK_DEBUG_H
#define LNK_DEBUG_H
#include "lnk_types.h"
// A .rel.debug entry, and the string written in place of a string offset.
typedef struct lnk_debug_reloc {
    unsigned int offset, info, length;
    const unsigned char *text;
} lnk_debug_reloc;
LNK_RECORD_SIZE(lnk_debug_reloc, 0x10);
// A .rel.line entry, and the line table it names.
typedef struct lnk_line_reloc {
    unsigned int offset, info, source, target, size, length, removed;
} lnk_line_reloc;
LNK_RECORD_SIZE(lnk_line_reloc, 0x1c);

// The debug file being read. prepare_debug_data reads every file into one,
// so debug_base and line_base carry from file to file.
typedef struct lnk_debug_file {
    void *file;
    const char *name;
    struct lnk_module *module;
    lnk_shdr_entry *sections;
    unsigned char *debug;
    unsigned int debug_size;
    unsigned char *line;
    unsigned int line_size;
    union {
        unsigned char *data;
        const char *text;
    } strings, debug_strings; // Its .shstrtab and its .str_debug.
    lnk_line_reloc *line_relocs;
    unsigned int line_count;
    lnk_debug_reloc *debug_relocs;
    unsigned int debug_count;
    // Its .debug records, as build_debug_ranges lists them.
    lnk_range_block *ranges;
    unsigned int range_count;
    // Where its .debug and .line records go in the output's.
    unsigned int debug_base, line_base;
    unsigned char last_module; // 1 for the last input's last module.
    unsigned int range_blocks;
} lnk_debug_file;

// The sections a debug file may hold, and how many.
extern int g_debug_section_count;
extern const char *g_debug_section_names[];

// The indexes of g_debug_section_names that debug_section_index returns.
#define DEBUG_SECTION_DEBUG 0
#define DEBUG_SECTION_LINE 1
#define DEBUG_SECTION_REL_DEBUG 2
#define DEBUG_SECTION_REL_LINE 3
#define DEBUG_SECTION_SHSTRTAB 4
#define DEBUG_SECTION_STR_DEBUG 5
#define DEBUG_SECTION_COMMENT 6
#define DEBUG_SECTION_ENUM_VAL 7
#define DEBUG_SECTION_ENUM_STR 8

// "ab", the mode the spools' staged files open in, and those files'
// extensions.
extern const char g_append_mode[], g_debug_spool_ext[], g_line_spool_ext[];

// Relocate the debug and line data of each module's debug file. The data goes
// to g_debug_spool and g_line_spool, the output's .debug and .line. A module
// has one where its debug_file isn't -1. Its input must be of object format 0,
// and no EXCHANGE file. Return 1 if any module had one, or 0. A file that won't
// open reports LNK_CANNOT_OPEN, and a section with a name not in
// g_debug_section_names LNK_ILLEGAL_FILE_FORMAT. The native build reports
// LNK_ILLEGAL_FILE_FORMAT for a file without .debug too. Each report exits.
int SHC_CDECL prepare_debug_data(void);

// Read the ELF header that starts input's file into header, from its big-endian
// fields. A short read reports LNK_CANNOT_READ after a read error, and
// LNK_ILLEGAL_FILE_FORMAT otherwise, as does a file without the ELF magic.
// Each report exits.
void SHC_CDECL read_debug_header(lnk_debug_file *input,
                                 lnk_ehdr *header);

// Read header.sections section headers into a new array at input->sections.
// They are read from where the file stands, right after the ELF header, not
// from header.section_offset. The read takes header.section_size bytes for
// each, and the parse 40 bytes each, packed. A short read reports
// LNK_CANNOT_READ after a read error, and LNK_ILLEGAL_FILE_FORMAT
// otherwise, and exits.
void SHC_CDECL read_debug_sections(lnk_debug_file *input,
                                   lnk_ehdr header);

// Read section's bytes from input's file into a new buffer, and store it in
// *data. A failed seek reports LNK_CANNOT_READ, and a failed malloc
// LNK_MEMORY_OVERFLOW. A short read reports LNK_ILLEGAL_FILE_FORMAT, or
// LNK_CANNOT_READ after a stream error. Each report exits.
void SHC_CDECL read_debug_bytes(lnk_debug_file *input,
                                const lnk_shdr *section,
                                unsigned char **data);

// Return name's DEBUG_SECTION_ index, or -1 when it names none of them.
int SHC_CDECL debug_section_index(const char *name);

// Read section, the .rel.debug, into a new table at input->debug_relocs,
// and return its count. Each entry is read as 8 bytes, whatever the entry
// size. An entry size of 0, or one that leaves a remainder, reports
// LNK_ILLEGAL_FILE_FORMAT and exits.
unsigned int SHC_CDECL load_debug_relocs(lnk_debug_file *input,
                                         const lnk_shdr *section);

// Read count relocations from p into relocs, each a big-endian offset
// and info.
void SHC_CDECL read_debug_relocs(const unsigned char *p,
                                 lnk_debug_reloc *relocs,
                                 unsigned int count);

// Read section, the .rel.line, into a new table at input->line_relocs,
// and return its count. It reads and fails as load_debug_relocs does.
// Each target is offset by input->line_base.
unsigned int SHC_CDECL load_line_relocs(lnk_debug_file *input,
                                        const lnk_shdr *section);

// Read count relocations from data into relocs, as read_debug_relocs
// does. Each names the line table that starts 4 bytes before its offset.
// Its source is that table's offset in this file's .line, and its target
// is base + source.
void SHC_CDECL read_line_relocs(const unsigned char *data,
                                lnk_line_reloc *relocs,
                                unsigned int count,
                                unsigned int base);

// Write size bytes from *src to file, and advance *src past them. A short write
// reports LNK_CANNOT_WRITE_STAGED and exits.
void SHC_CDECL write_debug_bytes(const unsigned char **src,
                                 unsigned int size, void *file);

// Copy length bytes from *src to *dest, and advance both past them.
void SHC_CDECL copy_debug_bytes(unsigned char **dest,
                                const unsigned char **src,
                                int length);

// Free block and each block after it.
void SHC_CDECL free_debug_ranges(lnk_range_block *block);

// Point *path at the slash of the first ":/" in it, which drops a drive
// such as "C:". A path without one is left as it is.
void SHC_CDECL strip_debug_drive(const char **path);

// List input's .debug records in range entries, LNK_RANGE_ENTRIES to a block,
// from input->ranges. Count the blocks in input->range_blocks. Each entry's
// output offset is its offset moved by input->debug_base, and its output size
// its size, until the strings written inline grow them. Return the count of
// records.
unsigned int SHC_CDECL build_debug_ranges(lnk_debug_file *input);

// Relocate input's line tables and write them to g_line_spool, each
// entry cut to 10 bytes. Advance input->line_base past them, to where the
// next file's tables go.
void SHC_CDECL relocate_line_records(lnk_debug_file *input);

// Fill in each line relocation's size, removed and length for the line
// table it names. removed counts the bytes output_line_records drops from
// the table. Move each target back by the bytes the tables before it
// lose. Return the size of all the tables in the output's .line.
unsigned int SHC_CDECL measure_line_records(lnk_debug_file *input);

// Prepare input's line tables for the output. Each table's size word
// takes its length after compaction. A table whose relocation names a
// section takes that section's address in its address word. A section
// with a ROM copy gives the copy's. A name no section of the module bears
// takes the address found for an earlier table. With none, it reports
// LNK_ILLEGAL_FILE_FORMAT and exits.
void SHC_CDECL fix_line_records(lnk_debug_file *input);

// Write input's .line data to g_line_spool, size bytes in all, as lnk_spool
// describes. The data holds a line table for each line relocation, back to
// back. Each table keeps its 8-byte header, and each of its 14-byte entries the
// first 10 bytes. A direct write opens the staged file, and makes it where
// neither flush_debug_spool nor an earlier write has. A staged file that won't
// open reports LNK_CANNOT_OPEN_STAGED, and one that won't close
// LNK_CANNOT_CLOSE_STAGED. A short write reports LNK_CANNOT_WRITE_STAGED.
// Each report exits.
void SHC_CDECL output_line_records(lnk_debug_file *input,
                                   unsigned int size);

// Relocate input's .debug records and write them to g_debug_spool. Each
// record's length, and each reference to a record, takes the growth of
// the strings written inline. Advance input->debug_base past the records,
// to where the next file's go.
void SHC_CDECL relocate_debug_records(lnk_debug_file *input);

// Patch input's .debug for each of its relocations but those to .debug
// itself. fix_debug_references patches those once the records have moved.
// A relocation to .str_debug marks a string offset to be written as the
// string itself. So does each .enum_str relocation after one to .enum_val.
// The .enum_val relocation marks the size word of a block of them. Each
// range entry takes its record's new size and output offset. Return
// .debug's size after that growth.
unsigned int SHC_CDECL measure_debug_records(lnk_debug_file *input);

// Replace the .line offset in the attribute at data, after its 2-byte tag,
// with where its line table goes in the output's .line. An offset that starts
// none of input's line tables reports LNK_ILLEGAL_FILE_FORMAT and exits.
void SHC_CDECL fix_line_reference(lnk_debug_file *input,
                                  unsigned char *data);

// Make the attribute at data, which reloc relocates to .str_debug, a
// FORM_STRING attribute. Point reloc at the string its offset names, and set
// *delta to the bytes the attribute grows by.
void SHC_CDECL expand_debug_string(lnk_debug_file *input,
                                   unsigned char *data,
                                   int *delta,
                                   lnk_debug_reloc *reloc);

// The range cursor is entry *index of block *start. Move it on to the entry for
// offset, and add delta to that entry's new size. *remaining counts the entries
// from the cursor to the last. The cursor stays only where offset lies strictly
// inside its entry. Otherwise each later entry takes shift, the growth before
// offset, on its output offset. The first of them whose end is not below offset
// also takes delta and ends the move. Where every later entry ends below
// offset, delta is dropped. Where none follows, LNK_ILLEGAL_FILE_FORMAT is
// reported and the program exits.
void SHC_CDECL adjust_debug_ranges(unsigned int *remaining,
                                   unsigned short *index,
                                   lnk_range_block **start,
                                   unsigned int offset, int shift,
                                   int delta,
                                   lnk_debug_file *input);

// Relocate the address in the debug attribute at data by the section of input's
// module named name. A section with a ROM copy gives the copy's address. A
// location's block, after its 2-byte length, holds OP_ADDR and then the 4-byte
// address. low_pc and high_pc hold it alone, in any form. An address-ranges
// block holds 8-byte pairs, an address and a length, and each address is
// relocated. Another attribute reports LNK_ILLEGAL_FILE_FORMAT and exits, and
// so does a name no section has. A location reports LNK_ILLEGAL_FILE_FORMAT
// unless it is a FORM_BLOCK2 block that opens with OP_ADDR. Address ranges
// report it unless they are a FORM_BLOCK4 block whose length is a multiple
// of 8. A location's length goes unchecked. The 4 bytes after OP_ADDR are
// relocated even where the block ends before them.
void SHC_CDECL fix_debug_address(lnk_debug_file *input,
                                 unsigned char *data,
                                 const char *name);

// reloc is input's index-th relocation, to .enum_val. Point each .enum_str
// relocation that follows it at the string its offset names. Those offsets
// are read back to back from the first one's. Grow the size word at data by
// the strings written in their place, set *delta to that growth, and return
// how many relocations there were.
unsigned int SHC_CDECL expand_enum_strings(lnk_debug_file *input,
                                           unsigned char *data,
                                           int *delta,
                                           lnk_debug_reloc *reloc,
                                           unsigned int index);

// Point each reference in input's .debug that a relocation to .debug names
// at its record's new place, through fix_debug_reference.
void SHC_CDECL fix_debug_references(lnk_debug_file *input);

// Replace the record offset in the attribute at data with that record's
// offset in the output. A FORM_REF attribute holds the offset. A FORM_BLOCK2
// attribute holds it in its block's last 4 bytes. blocks are input's range
// blocks in order, which are searched by halves. Another form, or an offset
// no range entry starts at, reports LNK_ILLEGAL_FILE_FORMAT and exits.
void SHC_CDECL fix_debug_reference(lnk_debug_file *input,
                                   unsigned char *data,
                                   lnk_range_block **blocks);

// Write input's .debug data to g_debug_spool, size bytes in all, as lnk_spool
// describes. Each string offset that a .str_debug or .enum_str relocation names
// gives way to its string and NUL. A .str_debug offset follows its attribute's
// 2-byte tag. A direct write opens the staged file, and makes it where neither
// flush_debug_spool nor an earlier write has. A staged file that won't open
// reports LNK_CANNOT_OPEN_STAGED, and one that won't close
// LNK_CANNOT_CLOSE_STAGED. A short write reports LNK_CANNOT_WRITE_STAGED.
// Each report exits.
void SHC_CDECL output_debug_records(lnk_debug_file *input,
                                    unsigned int size);

// Append spool's buffered bytes to its staged file, count them in stored and
// empty the buffer. The first flush or direct write makes the staged file, in
// HLNK_TMP's directory or else beside the output, with the extension kind
// gives it. The file is closed after each flush. A file that won't open
// reports LNK_CANNOT_OPEN_STAGED, a short write LNK_CANNOT_WRITE_STAGED and a
// failed close LNK_CANNOT_CLOSE_STAGED. Each report exits.
void SHC_CDECL flush_debug_spool(lnk_spool *spool, int kind);
#define LNK_DEBUG_SPOOL 1 // g_debug_spool, named with g_debug_spool_ext.
#define LNK_LINE_SPOOL 2  // g_line_spool, named with g_line_spool_ext.

// Write each record's new size from the range entries into its length word in
// input->debug. First, unless input belongs to the last input's last module,
// move the compile unit's sibling 4 bytes on. The sibling then points past the
// 4-byte entry that ends this file, at the next file's compile unit. That move
// needs the first record to be a compile unit with its sibling as its first
// attribute. Another first record reports LNK_ILLEGAL_FILE_FORMAT and exits.
void SHC_CDECL finish_debug_ranges(lnk_debug_file *input);

// fix_debug_references' calloc, which lnk_crt.h doesn't declare.
#if defined(_MSC_VER)
void *SHC_CDECL calloc(unsigned int count, unsigned int size);
#endif

#endif // LNK_DEBUG_H
