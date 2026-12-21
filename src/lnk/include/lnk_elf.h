// The output file. elf/build.c and section_header.c hold its data and its
// headers. emit.c writes it as ELF or SYSROF. convert.c writes a little-endian
// copy of an ELF file. sysrof/relocate.c reads each input section into the
// output file.
#ifndef LNK_ELF_H
#define LNK_ELF_H

#include "lnk_crt.h"
#include "lnk_types.h"

// A program segment's file offset and size, which elf_convert copies.
typedef struct lnk_segment {
    unsigned int offset, size;
} lnk_segment;
LNK_RECORD_SIZE(lnk_segment, 8);

// The most output sections an ELF output may have. With the null header,
// .debug, .line and .shstrtab they make 65535, the most the ELF header's
// 16-bit count holds.
#define SECTION_LIMIT 65531

// The bytes of the ELF header, a program header and a section header.
#define ELF_HEADER_SIZE 52
#define PROGRAM_HEADER_SIZE 32
#define SECTION_HEADER_SIZE 40

// The sizes of the buffers that the header writers fill. Each is as large as
// the originals' buffer, and larger than its header. VC4.1 builds R10's frames
// only at these sizes.
#define ELF_HEADER_FRAME 60
#define PROGRAM_HEADER_FRAME 40
#define SECTION_HEADER_FRAME 50

// The kinds of block alloc_block makes.
#define LNK_PHDR_BLOCK 1
#define LNK_PROGRAM_BLOCK 2
#define LNK_CHUNK_BLOCK 3
#define LNK_DATA_BLOCK 4
#define LNK_RANGE_BLOCK 5
#define LNK_SHDR_BLOCK 6

// Section headers, chunk ranges, programs and program headers come
// LNK_BLOCK_ENTRIES to a block, and the blocks are chained through next.
#define LNK_BLOCK_ENTRIES 10

typedef struct lnk_shdr_block {
    struct lnk_shdr_block *next;
    lnk_shdr_entry entries[LNK_BLOCK_ENTRIES];
} lnk_shdr_block;

typedef struct lnk_chunk_block {
    struct lnk_chunk_block *next;
    lnk_chunk_list entries[LNK_BLOCK_ENTRIES];
} lnk_chunk_block;

typedef struct lnk_program_block {
    struct lnk_program_block *next;
    lnk_program entries[LNK_BLOCK_ENTRIES];
} lnk_program_block;

typedef struct lnk_phdr_block {
    struct lnk_phdr_block *next;
    lnk_phdr entries[LNK_BLOCK_ENTRIES];
} lnk_phdr_block;

// g_debug_format, as the writers test it.
#if SHC_VC4
// R10's original loads g_debug_format from memory for each test. The
// volatile read makes VC4.1 do so too.
#define OUTPUT_DEBUG_FORMAT (*(volatile int *)&g_debug_format)
#else
#define OUTPUT_DEBUG_FORMAT g_debug_format
#endif

// Open the staged file at string id as g_object_file.
#define OPEN_STAGED_FILE()                                                     \
    do {                                                                       \
        temp = g_string_table + id;                                            \
        g_object_file = stock_fopen(temp, g_elf_write_mode);                   \
    } while (0)

// Point temp at the staged file and out at the output, both through id.
// id holds the staged file's offset for temp, then g_output_id for out.
// VC5.0 builds R26's output_elf and output_debug_elf only through id. With
// g_output_id read directly, 87 of output_debug_elf's 748 bytes differ, and 3
// of output_elf's.
#define RESOLVE_OUTPUT_PATHS()                                                 \
    do {                                                                       \
        temp = g_string_table + id;                                            \
        id = g_output_id;                                                      \
        out = g_string_table + id;                                             \
    } while (0)

// Close g_object_file. A failure reports LNK_CANNOT_CLOSE for path, or
// LNK_CANNOT_CLOSE_STAGED under HLNK_TMP, and exits.
#define CLOSE_OUTPUT()                                                         \
    do {                                                                       \
        if (stock_fclose(g_object_file)) {                                     \
            if (!dir)                                                          \
                report_error(LNK_CANNOT_CLOSE, path, 0, 0);                    \
            else                                                               \
                report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);                \
            fatal_exit();                                                      \
        }                                                                      \
    } while (0)
// Rename the staged file temp over the output out. A staged file under
// HLNK_TMP is copied to out instead, then removed.
#define PUBLISH_OUTPUT()                                                       \
    do {                                                                       \
        stock_unlink(out);                                                     \
        if (!dir) {                                                            \
            if (stock_rename(temp, out)) {                                     \
                report_error(LNK_CANNOT_OPEN, out, 0, 0);                      \
                fatal_exit();                                                  \
            }                                                                  \
        } else {                                                               \
            in = stock_fopen(temp, g_elf_read_mode);                           \
            if (!in) {                                                         \
                report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);                 \
                fatal_exit();                                                  \
            }                                                                  \
            dest = stock_fopen(out, g_elf_write_mode);                         \
            if (!dest) {                                                       \
                report_error(LNK_CANNOT_OPEN, out, 0, 0);                      \
                fatal_exit();                                                  \
            }                                                                  \
            copy_temp_file((lnk_stream *)in, dest);                            \
            if (stock_fclose(in)) {                                            \
                report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);                \
                fatal_exit();                                                  \
            }                                                                  \
            if (stock_fclose(dest)) {                                          \
                report_error(LNK_CANNOT_CLOSE, out, 0, 0);                     \
                fatal_exit();                                                  \
            }                                                                  \
            if (stock_remove(temp)) {                                          \
                report_error(LNK_CANNOT_DELETE_STAGED, 0, 0, 0);               \
                fatal_exit();                                                  \
            }                                                                  \
        }                                                                      \
    } while (0)

// "rb", the mode for every file the linker reads: inputs, the CPU file, the
// sidecar and its own staged files.
extern const char g_elf_read_mode[];

// The ELF output's tables. Each is a chain of blocks from alloc_block, from
// its first block (_blocks) to its last (_tail). _index is the next free
// entry of the last block, and _count counts the entries made.
// reset_output_tables empties them.

// A program for each output section, and the one made last.
extern lnk_program_block *g_program_blocks;
extern lnk_program_block *g_program_tail;
extern lnk_program *g_current_program;
extern int g_program_index, g_program_count;

// The program headers, and the one made last.
extern lnk_phdr_block *g_phdr_blocks;
extern lnk_phdr_block *g_phdr_tail;
extern lnk_phdr *g_current_phdr;
extern int g_phdr_index, g_phdr_count;

// The chunk ranges, and the first range of the section that get_chunk_range
// began last.
extern lnk_chunk_block *g_chunk_blocks, *g_chunk_tail;
extern lnk_chunk_list *g_current_chunk;
extern unsigned int g_chunk_index, g_chunk_count;

// The section headers, from the null header, and the one made last.
extern lnk_shdr_block *g_shdr_blocks;
extern lnk_shdr_block *g_shdr_tail;
extern lnk_shdr_entry *g_current_shdr;
extern int g_shdr_index;
extern unsigned int g_shdr_count;

// The section names, from the empty name, and the bytes they take.
extern lnk_data_block *g_name_blocks, *g_name_tail;
extern unsigned int g_name_bytes;

// The names of .line, .debug and .shstrtab, and where each starts in the
// section names.
extern unsigned int g_debug_name_offset, g_line_name_offset, g_names_offset;
extern const char *g_line_label, *g_debug_label, *g_names_label;

// Written and never read. g_name_base holds the first name block, and
// g_name_pos counts as g_name_bytes does. g_chunk_bytes counts the bytes
// flush_elf_chunks copies. The _reserved counters are only cleared. Each
// _output points at its spool.
extern lnk_data_block *g_name_base;
extern unsigned int g_name_pos;
extern unsigned int g_phdr_reserved, g_chunk_bytes, g_program_reserved,
    g_shdr_reserved;
extern lnk_spool *g_line_output, *g_debug_output;

// The ELF header being built.
extern lnk_ehdr g_output_header;

// The bytes that align the programs in the file, all told.
extern unsigned int g_program_padding;

// The .line and .debug data, spooled until the ELF file is written.
extern lnk_spool g_line_spool, g_debug_spool;

// The target's address width in bits, from the first input's attributes.
// g_elf_endian is 1 if any input asks for a little-endian ELF file.
extern int g_address_width;
extern unsigned int g_elf_endian;

// The string offset of the first input's counted machine name.
extern int g_machine_id;

// The machine names an ELF output knows. The one that matches g_machine_id's
// name picks the header's machine.
extern const char g_machine_sh[], g_h8300[], g_h8500[], g_h8300h[], g_h8300l[];
extern const char g_h8s2000[], g_h8s2600[];

// g_has_entry is 1 where the link has an entry point. The ELF header's entry
// is then g_entry_address.
extern short g_has_entry;
extern unsigned int g_entry_address;

// A group of data records read for the ELF output: the records' bytes and
// the pieces read_pieces decodes from them. g_elf_last_piece and
// g_elf_piece_next are where the group's next record goes.
extern lnk_rof_piece g_elf_pieces[], *g_elf_last_piece;
extern unsigned char g_elf_piece_buffer[], *g_elf_piece_next;

// The same, for the SYSROF output.
extern lnk_rof_piece g_rof_output_pieces[], *g_rof_output_last_piece;
extern unsigned char g_rof_output_piece_buffer[], *g_rof_output_piece_next;

// A repeated data record's bytes, expanded, where they fit in one chunk.
extern unsigned char g_elf_repeat_buffer[LNK_CHUNK_CAPACITY];

// Build the ELF output's programs and program headers from the output
// sections, lay them out, and write the file. For LNK_WRITE_ELF_SIDECAR,
// emit_sidecar then writes the .CTR sidecar. For LNK_WRITE_ELF, DEBUG or
// SDEBUG reports LNK_NO_DEBUG_INFORMATION. More than SECTION_LIMIT output
// sections report LNK_TOO_MANY_SECTIONS, and the link exits.
void SHC_CDECL build_elf(void);

// Empty the ELF output's tables. They hold its header, program headers, chunk
// lists and programs, and its section headers and names. Nothing is freed
// here. The free_ functions free the tables after each output. g_line_output
// and g_debug_output go back to their spools.
void SHC_CDECL reset_output_tables(void);

// Read the section data of every input for an ELF output.
void SHC_CDECL read_elf_programs(void);

// Read input section index's data and relocation records from
// g_record_file. The data groups before each run of relocations are gathered,
// relocated and flushed into output section output's chunks. The record after
// them is left in g_library_data. A read, format or relocation error returns
// its code, and the native build otherwise returns 0. The originals have no
// return statement there, and return whatever the last call left.
//
// The originals misplace a group gathered after two or more pieces. Its
// pieces overwrite the earlier ones, and its bytes go where a pointer read
// from the middle of a piece points.
int SHC_CDECL read_elf_section(int index, int output);

#if !defined(_MSC_VER)
// Copy the g_piece_count data records from piece into output's chunk
// ranges, each repeat expanded. Drain g_piece_count to 0. A record goes in
// the range get_chunk_range finds at its piece's address. Under banked
// addresses, a 2-byte field's address is masked to 16 bits. A 4-byte
// field's loses bit 0. Each record's bytes are added to g_chunk_bytes.
//
// The native build skips a record of no bytes. It returns
// LNK_ILLEGAL_FILE_FORMAT for a field width other than 2 or 4, or a repeat
// whose size overflows. It returns 0 otherwise.
int SHC_CDECL flush_elf_chunks(lnk_rof_piece *piece, int output);

#else
void SHC_CDECL flush_elf_chunks(lnk_rof_piece *piece, int output);
#endif
// Give section a new zeroed program, and make it g_current_program.
void SHC_CDECL new_program(lnk_output_section *section);

// Return the chunk range of output section section's program that ends at
// address. Where none does, return a new range there, of length 0, linked in
// address order. The program's ranges field heads its ranges through
// next_range, and range_count counts those after the head. Each section's first
// range is linked through next from the one made before it, which
// g_current_chunk holds. length is unused: the caller adds the bytes it copies
// to the range's length.
lnk_chunk_list *SHC_CDECL get_chunk_range(int section,
                                          unsigned int address,
                                          unsigned int length);

// Return the block of list that length more bytes go in. That is its last
// block where they fit, or else a new zeroed one chained after it. A list
// with no block gets its first. The lengths stay as they were, for
// fill_chunk to add.
lnk_data_block *SHC_CDECL reserve_chunk(lnk_chunk_list *list,
                                        unsigned int length);

// Copy length bytes from src to the end of block's data. Add length to
// block's and list's lengths. The caller has made room, as
// reserve_chunk does.
void SHC_CDECL fill_chunk(const unsigned char *src,
                          lnk_data_block *block,
                          lnk_chunk_list *list,
                          unsigned int length);

// Return a new chain of zeroed blocks that holds count copies of the size
// bytes at src. Each block fills in turn. The native build returns 0 for
// a count or size of 0, or a product past 32 bits.
lnk_data_block *SHC_CDECL repeat_chunk(const unsigned char *src,
                                       unsigned int count,
                                       unsigned int size);

// Chain block, and the blocks after it, onto list's end, and add size to
// list's length.
void SHC_CDECL append_chunks(lnk_data_block *block,
                             lnk_chunk_list *list,
                             unsigned int size);

// Return a new zeroed block of kind, the type each kind is named for, with
// next 0. Running out of memory is fatal. The native build returns 0 for
// another kind.
void *SHC_CDECL alloc_block(int kind);

// Store in *dest a new zeroed program header, and make it g_current_phdr.
// LNK_PHDR_FIRST makes it the first header of section's program, and the next
// of the header made before it, if any. LNK_PHDR_CONTINUED makes it the
// continuation of the header made before it, for more of that section.
#define LNK_PHDR_FIRST 1
#define LNK_PHDR_CONTINUED 2
void SHC_CDECL new_program_header(lnk_phdr **dest, int section,
                                  int kind);

// Build output section index's PT_LOAD program headers, one per range of
// file data. Each gap around the ranges gets one with no file data.
void SHC_CDECL build_segment(int index);

// Fill g_output_header for an output of program headers alone: one for each
// output section, and no section headers.
void SHC_CDECL make_elf_header(void);

// Free the chunk blocks and the data of their first g_chunk_count lists.
// g_chunk_blocks is left as it was, for reset_output_tables to clear.
void SHC_CDECL free_chunk_ranges(void);

// Read the section data of every input for a SYSROF output.
void SHC_CDECL read_rof_programs(void);

// Do as read_elf_section does, misplaced groups too, but flush through
// flush_rof_output_chunks.
int SHC_CDECL read_rof_section(int index, int output);

#if !defined(_MSC_VER)
// Copy the g_piece_count data records from piece into output's chunk ranges,
// and drain g_piece_count to 0. Each record goes in through fill_record_chunk,
// all but its type byte. Its range is the one get_chunk_range finds for its
// piece's address and the bytes the record expands to. Each record's address
// slot gets its piece's address. Under banked addresses, the range and the
// slot both take that address masked. The mask is 0xffff for a 2-byte field
// and 0xfffffffe for a 4-byte field. The originals store the address in a
// record without a slot too. They also OR a 4-byte repeat count into times,
// which they never clear. The native build does neither, and skips a record
// of no bytes. It returns LNK_ILLEGAL_FILE_FORMAT for a field width other than
// 2 or 4. A repeat whose size overflows 32 bits also returns it. Otherwise the
// native build returns 0.
int SHC_CDECL flush_rof_output_chunks(lnk_rof_piece *piece,
                                      int output);

#else
void SHC_CDECL flush_rof_output_chunks(lnk_rof_piece *piece,
                                       int output);
#endif
// Lay out the ELF output, a program for each output section, and write it with
// output_debug_elf. Then free its tables. When debugging is on and
// prepare_debug_data finds debug files, .debug and .line sections follow the
// programs. Where it finds none, LNK_NO_DEBUG_INFORMATION is reported. More
// than SECTION_LIMIT output sections report LNK_TOO_MANY_SECTIONS, and the
// link exits.
void SHC_CDECL build_debug_elf(void);

// The kinds of header build_section_header builds.
#define SHDR_SECTION 0
#define SHDR_LINE 1
#define SHDR_DEBUG 2
#define SHDR_NAMES 3

// Append a section header of the given kind. An SHDR_SECTION header describes
// output section index from its program. It is SHT_NOBITS if the program has no
// initialized data, and SHT_PROGBITS otherwise. SHDR_DEBUG, SHDR_LINE and
// SHDR_NAMES describe .debug, .line and .shstrtab, and they ignore index. Their
// offsets assume the file's order. The ELF header comes first, then a program
// header per output section. Then come size bytes of program data and
// g_program_padding. After them come .debug, .line, the section headers and
// .shstrtab.
void SHC_CDECL build_section_header(int index, int kind,
                                    unsigned int size);

// Link a new section header after g_current_shdr, make it current, and set
// *entry to it. It takes the next entry of g_shdr_tail's block. When that block
// is full, it takes the first of a new one from alloc_block. g_shdr_count
// counts it. The chain must already hold its first header.
void SHC_CDECL new_section_header(lnk_shdr_entry **entry);

// Fill g_output_header for an output with section headers. They start past
// the program headers and data_size bytes of section data. The program
// padding and the spooled line and debug data come before them too. The last
// section holds the section names.
void SHC_CDECL make_debug_header(unsigned int data_size);

// The output file being written.
extern void *g_object_file;

// The zero byte that emit_program_data writes for each byte of padding.
extern unsigned char g_pad_byte;

// ".tm3", the extension of output_debug_elf's staged file. output_elf and
// output_sysrof stage theirs with g_temp_ext.
extern const char g_debug_temp_ext[];

// Write the output at g_output_id through a staged file. These macros use
// the caller's locals path, dir, temp, out, converted, in, dest, id and
// converted_id. A failure reports its message and exits.
#define BEGIN_OUTPUT(extension, elf)                                           \
    do {                                                                       \
        id = g_output_id;                                                      \
        path = g_string_table + id;                                            \
        BEGIN_NAMED_OUTPUT(extension, elf);                                    \
    } while (0)

// Open a staged file named for the process and extension, after checking
// that path is writable or absent. It goes in the directory HLNK_TMP names,
// or beside the output. When elf is set and g_elf_endian is 1, converted_id
// names the little-endian copy. The copy takes the staged file's name,
// beside the output. Without HLNK_TMP that is the staged file's own path,
// which publishing frees.
#define BEGIN_NAMED_OUTPUT(extension, elf)                                     \
    do {                                                                       \
        if (stock_access(path, FILE_WRITABLE) &&                               \
            g_access_status != FILE_MISSING) {                                 \
            report_error(LNK_CANNOT_OPEN, path, 0, 0);                         \
            fatal_exit();                                                      \
        }                                                                      \
        temp_basename(g_temp_name, extension);                                 \
        dir = stock_getenv(g_temp_env);                                        \
        if (dir) {                                                             \
            id = temp_in_directory(dir, g_temp_name);                          \
            if ((elf) && g_elf_endian == 1) {                                  \
                converted_id = temp_beside_output(g_temp_name, g_output_id);   \
            }                                                                  \
        } else {                                                               \
            id = temp_beside_output(g_temp_name, g_output_id);                 \
            if ((elf) && g_elf_endian == 1) {                                  \
                converted_id = id;                                             \
            }                                                                  \
        }                                                                      \
        OPEN_STAGED_FILE();                                                    \
        if (!g_object_file) {                                                  \
            if (!dir) {                                                        \
                report_error(LNK_CANNOT_OPEN, path, 0, 0);                     \
            } else {                                                           \
                report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);                 \
            }                                                                  \
            fatal_exit();                                                      \
        }                                                                      \
    } while (0)

// Close the staged file and replace the output with it. A little-endian ELF
// output is then converted beside itself and renamed over the original.
#define FINISH_OUTPUT(elf)                                                     \
    do {                                                                       \
        CLOSE_OUTPUT();                                                        \
        RESOLVE_OUTPUT_PATHS();                                                \
        PUBLISH_OUTPUT();                                                      \
        if ((elf) && g_elf_endian == 1) {                                      \
            converted = g_string_table + converted_id;                         \
            elf_convert(out, converted);                                       \
            stock_unlink(out);                                                 \
            if (stock_rename(converted, out)) {                                \
                report_error(LNK_CANNOT_OPEN, out, 0, 0);                      \
                fatal_exit();                                                  \
            }                                                                  \
        }                                                                      \
    } while (0)

// Give each output section's program its size and initialized. size is the
// memory its headers take, and initialized the file bytes they take. A program
// with no file bytes gets offset 0 and takes no room in the file. Each of the
// others takes its whole size there. They follow the ELF header and the program
// headers in table order. Each is aligned to its first header's alignment. The
// bytes skipped to align it count in its padding and in g_program_padding.
void SHC_CDECL layout_programs(void);

// Write the ELF output at g_output_id: the ELF header, the program headers
// and the programs.
void SHC_CDECL output_elf(void);

// Write g_output_header to g_object_file as the ELF header, each multibyte
// field big-endian.
void SHC_CDECL emit_elf_header(void);

// Write header's eight ELF words to g_object_file as one program header,
// each big-endian.
void SHC_CDECL emit_program_header(const lnk_phdr *header);

// Write padding zero bytes to g_object_file, then the segment that header
// describes. With initialized 1 the segment is the bytes of header's chunks.
// Otherwise it is header->memory_size zero bytes.
void SHC_CDECL emit_program_data(const lnk_phdr *header,
                                 short initialized,
                                 unsigned int padding);

// Write count bytes to g_object_file. A failed write reports LNK_CANNOT_WRITE
// for the output and exits.
void SHC_CDECL write_object_bytes(const void *src,
                                  unsigned int count);

// Free the chain at g_program_blocks. The pointer is left as it was, for
// reset_output_tables to clear.
void SHC_CDECL free_programs(void);

// Free the chain at g_phdr_blocks. The pointer is left as it was, for
// reset_output_tables to clear.
void SHC_CDECL free_program_headers(void);

// Write the linked SYSROF file at g_output_id.
void SHC_CDECL output_sysrof(void);

// Append count bytes of src and a NUL to the section names. A name that won't
// fit with its NUL in the last block's LNK_CHUNK_CAPACITY bytes starts a new
// block. The NUL is counted but not written. alloc_block zeroes each block, so
// the byte after the name is 0 already.
void SHC_CDECL append_section_name(const char *src,
                                   unsigned int count);

// Write the ELF output at g_output_id as output_elf does, then .debug,
// .line, the section headers and the section names. Its staged file takes
// g_debug_temp_ext.
void SHC_CDECL output_debug_elf(void);

// free_section_headers frees the section header blocks, and
// free_section_names frees the name blocks. Each leaves its list's head
// pointing at a freed block.
void SHC_CDECL free_section_headers(void);
void SHC_CDECL free_section_names(void);

// Write header to the output as an ELF section header, in big-endian
// words.
void SHC_CDECL emit_section_header(const lnk_shdr *header);

// emit_debug_data writes g_debug_spool's bytes to the output, and
// emit_line_data writes g_line_spool's. The bytes in the staged file come
// first, read whole into memory. The file is then closed and removed. The bytes
// in data follow, and data is freed. A failed open reports
// LNK_CANNOT_OPEN_STAGED, and a short read LNK_CANNOT_READ_STAGED. A failed
// close reports LNK_CANNOT_CLOSE_STAGED, and a failed remove
// LNK_CANNOT_DELETE_STAGED. Running out of memory reports LNK_MEMORY_OVERFLOW.
// Each of these exits.
void SHC_CDECL emit_debug_data(void);
void SHC_CDECL emit_line_data(void);

// Write the section names to g_object_file.
void SHC_CDECL emit_section_names(void);

// Write a program header for each output section's program. It comes from the
// program's first header and the sizes layout_programs gave it. Its file size
// is the program's size, or 0 if the program takes no file bytes.
void SHC_CDECL emit_program_headers(void);

// Write the data of each program that takes file bytes. That is its padding,
// then the segment of each of its headers in chain order.
void SHC_CDECL emit_programs(void);

// Return the file bytes the programs take, not counting their padding.
unsigned int SHC_CDECL program_file_bytes(void);

// The text of the program error a read past g_elf_capacity reports.
extern const char g_buffer_error[];

// The ELF file being converted, and its little-endian copy.
extern void *g_elf_input;
extern lnk_stream *g_elf_output;

// The bytes elf_load read last, in g_elf_capacity bytes of room. The reads take
// them from g_elf_pos on, and g_elf_offset counts what they take. elf_convert
// allocates ELF_BUFFER_SIZE bytes, and g_elf_capacity starts at that size.
// elf_load grows the buffer to a multiple of it.
#define ELF_BUFFER_SIZE 65535
extern unsigned char *g_elf_buffer;
extern unsigned int g_elf_capacity, g_elf_pos, g_elf_offset;

// The value elf_read16 or elf_read32 puts together last, a byte at a time.
extern lnk_half g_elf_half;
extern lnk_word g_elf_word;

// The input's 16 identification bytes, which elf_header copies first.
extern unsigned char g_elf_ident[];

// Each program header's segment, and the one that elf_program,
// elf_padding and elf_copy_segment each found last.
extern lnk_segment *g_segments, *g_segment;
extern lnk_segment *g_padding_segment, *g_copy_segment;

// The bytes elf_seek_section and elf_compare_section read past: the ELF
// header up to its section header offset, and a section header up to its
// data offset.
extern unsigned char g_lookup_prefix[], g_name_prefix[];

// The section names elf_load_names read, or 0.
extern char *g_section_names;

// "wb", the mode for every file the linker writes whole: the outputs and
// their staged files, the sidecar, the fsymbol file and the spools.
// g_debug_name and g_line_name name the sections elf_convert converts entry
// by entry.
extern const char g_elf_write_mode[], g_debug_name[], g_line_name[];

// Copy the big-endian ELF file at input to output, little-endian. Each call
// allocates a new g_elf_buffer of ELF_BUFFER_SIZE bytes. It frees neither the
// last call's buffer nor g_segments nor g_section_names. It leaves
// g_elf_capacity as an earlier call grew it. A later call's elf_load can then
// write past the new buffer, in the originals and the native build alike.
void SHC_CDECL elf_convert(const char *input, const char *output);

// Open or close a file of the ELF conversion. A failure reports
// LNK_CANNOT_OPEN_STAGED or LNK_CANNOT_CLOSE_STAGED and exits.
void *SHC_CDECL elf_open(const char *name, const char *mode);
void SHC_CDECL elf_close(void *file);

// Read size bytes of g_elf_input into g_elf_buffer, growing it, and read
// from its start. A short read is fatal.
void SHC_CDECL elf_load(unsigned int size);

// Take bytes from g_elf_buffer, each multibyte value big-endian, and count
// them in g_elf_offset. A read that reaches g_elf_capacity is fatal, though
// elf_read checks only its size.
unsigned int SHC_CDECL elf_read(unsigned int size,
                                unsigned char *dest);
unsigned char SHC_CDECL elf_read8(void);
unsigned short SHC_CDECL elf_read16(void);
unsigned int SHC_CDECL elf_read32(void);

// Put bytes to g_elf_output, each multibyte value little-endian. elf_write
// puts the size bytes at *src, and leaves *src where it was.
void SHC_CDECL elf_write(unsigned int size,
                         const unsigned char **src);
void SHC_CDECL elf_write8(unsigned char value);
void SHC_CDECL elf_write16(const unsigned short *src);
void SHC_CDECL elf_write32(const unsigned int *src);

// Copy the ELF header in g_elf_buffer to g_elf_output. The 16 identification
// bytes go as they stand, and each field after them swapped. Store the
// program header count in *programs and the section header count in
// *sections. Store the section headers' file offset in *section_offset.
void SHC_CDECL elf_header(unsigned short *programs,
                          unsigned short *sections,
                          unsigned int *section_offset);

// Copy the program header in g_elf_buffer to g_elf_output, each word
// swapped. Its file offset and file size go to g_segments[index], where
// g_segment is left pointing.
void SHC_CDECL elf_program(unsigned int index);

// Copy the section header in g_elf_buffer to g_elf_output, each of its ten
// words swapped.
void SHC_CDECL elf_section(void);

// Sizes in bytes for the output's .line tables. See elf_lines for the header
// and entry fields.
#define LINE_HEADER_SIZE 8
#define LINE_ENTRY_SIZE 10

// Load one line table from g_elf_input and copy it to g_elf_output, each
// field swapped. The table opens with a 4-byte length, which counts the whole
// table, and a 4-byte base address. Entries of a 4-byte line, a 2-byte column
// and a 4-byte address follow until the length is spent.
void SHC_CDECL elf_lines(void);

// Put zero bytes to g_elf_output up to the file offset of segment index. They
// start at the end of the last earlier segment with an offset, or else at
// g_elf_input's position. A segment at offset 0 takes none. A failed ftell
// reports LNK_CANNOT_READ_STAGED and exits.
void SHC_CDECL elf_padding(unsigned int index);

// Copy the bytes of segment index from g_elf_input to g_elf_output, and put
// g_elf_input back where it was. Only the native build frees the buffer they
// pass through. A failed seek or read reports LNK_CANNOT_READ_STAGED, and
// running out of memory LNK_MEMORY_OVERFLOW. Either exits.
void SHC_CDECL elf_copy_segment(unsigned int index);

// Seek g_elf_input to the data of section header index, and return its size.
// The headers are found through the ELF header from the file's start. A
// failed seek reports LNK_CANNOT_READ_STAGED and exits.
unsigned int SHC_CDECL elf_seek_section(unsigned int index);

// Compare the name of section header index with name, and return strcmp's
// result. Before elf_load_names has read the names, return 1. g_elf_input is
// left past that header. A failed seek reports LNK_CANNOT_READ_STAGED and
// exits.
short SHC_CDECL elf_compare_section(unsigned int index,
                                    const char *name);

// Write the size bytes at src to g_elf_output.
void SHC_CDECL elf_write_string(unsigned short size,
                                const unsigned char *src);

// A DWARF 1 attribute's 16-bit code holds its name in ATTRIBUTE_MASK and its
// form in FORM_MASK. ATTRIBUTE_NAME(code) is the name alone, shifted down to
// the low bits. Each AT_ name here is the spec's with its form cleared.
// AT_ADDRESS_RANGES is a vendor attribute, past AT_lo_user. Its block holds
// pairs of an address and a length. debug/records.c and elf_debug_entry read
// these codes.
#define ATTRIBUTE_MASK 0xfff0
#define FORM_MASK 0xf
#define ATTRIBUTE_NAME(code) ((code) >> 4)
#define FORM_ADDR 1
#define FORM_REF 2
#define FORM_BLOCK2 3
#define FORM_BLOCK4 4
#define FORM_DATA2 5
#define FORM_DATA4 6
#define FORM_DATA8 7
#define FORM_STRING 8
#define AT_SIBLING 0x10
#define AT_LOCATION 0x20
#define AT_FUND_TYPE 0x50
#define AT_MOD_FUND_TYPE 0x60
#define AT_USER_DEF_TYPE 0x70
#define AT_MOD_U_D_TYPE 0x80
#define AT_SUBSCR_DATA 0xa0
#define AT_ELEMENT_LIST 0xf0
#define AT_LOW_PC 0x110
#define AT_HIGH_PC 0x120
#define AT_RETURN_ADDR 0x2a0
#define AT_ADDRESS_RANGES 0x2120

// Codes inside DWARF 1 entries and blocks: a tag, two location operations and
// two subscript formats.
#define TAG_COMPILE_UNIT 0x11
#define OP_ADDR 3
#define OP_ADD 7
#define FMT_FT_C_C 0
#define FMT_UT_C_C 4

// Copy one DWARF 1 entry of .debug from g_elf_input to the output. Write
// decoded numbers in little-endian order. An entry is a 4-byte length, a 2-byte
// tag, then attributes to the length's end. An entry of length 4 is padding,
// with no tag. A block is copied as bytes unless this reader knows the numbers
// in it. It knows location expressions, subscript data, modified types, element
// lists and AT_ADDRESS_RANGES's pairs of words. A FORM_DATA8 constant is copied
// as its bytes stand.
void SHC_CDECL elf_debug_entry(void);

// Read the size bytes of section names at g_elf_input's position into a new
// g_section_names. A size of 0 reads nothing and leaves g_section_names as it
// was. Running out of memory reports LNK_MEMORY_OVERFLOW, and a short read
// reports LNK_CANNOT_READ_STAGED. Either exits.
void SHC_CDECL elf_load_names(unsigned int size);

#endif // LNK_ELF_H
