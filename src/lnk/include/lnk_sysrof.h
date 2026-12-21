// SYSROF, the object format: the outputs a link writes in it
// (sysrof/output.c and sysrof/records.c), the sections it copies and
// relocates (sysrof/relocate.c), and the debug records it carries over
// (sysrof/debug.c). lnk_types.h gives the records' layout and types.
#ifndef LNK_SYSROF_H
#define LNK_SYSROF_H

#include "lnk_types.h"

// Start a record of type in g_library_data, and point cursor at its payload.
// R10's original steps cursor in memory over the type it stores and the
// length byte. Storing the type and the payload's address directly makes
// VC4.1 drop the steps.
#define LNK_START_ROF(cursor, type)                                            \
    do {                                                                       \
        (cursor) = g_library_data;                                             \
        *(cursor)++ = type;                                                    \
        ++(cursor);                                                            \
    } while (0)

// The first input's object format version.
extern int g_rof_version;

// Nonzero where the first input's CPU banks its addresses. A record holds a
// banked address as a bank byte, then a 16-bit offset. The linker keeps the
// bank at BANK_SHIFT, under BANK_MASK, and the offset under OFFSET_MASK. An
// address with a bit under ABOVE_BANKS overflows. AUTOPAGE moves a section
// that would cross a bank's end to the next bank, BANK_SIZE on.
extern int g_banked_address;
#define BANK_SHIFT 16
#define BANK_MASK 0xff0000
#define OFFSET_MASK 0xffff
#define ABOVE_BANKS 0xff000000
#define BANK_SIZE 0x10000

// The linker's name, LINKER_NAME_SIZE characters, and the link's date as
// YYMMDDhhmmss.
#define LINKER_NAME_SIZE 6
extern const char g_linker_name[];
extern char g_linker_date[];

// The bytes that follow a module record's second name: the module's date, the
// linker's counted name and the link's date.
#define MODULE_TRAILER_SIZE (DATE_SIZE + 1 + LINKER_NAME_SIZE + DATE_SIZE)

// The kind table, the output's first record, ROF_HEADER_BYTES long. It holds a
// byte for each record kind, ROF_KIND_HELD where the output holds that kind,
// at these offsets. g_rof_output_header is the one output_rof_sections
// marks.
#define ROF_HEADER_BYTES 34
#define ROF_KIND_HELD 0x80
extern unsigned char g_rof_header[ROF_HEADER_BYTES];
extern unsigned char *g_rof_output_header;
#define ROF_KIND_ATTRIBUTES 3
#define ROF_KIND_MODULE 5
#define ROF_KIND_DEPENDENCIES 6
#define ROF_KIND_SECTIONS 7
#define ROF_KIND_IMPORTS 9
#define ROF_KIND_EXPORTS 10
#define ROF_KIND_SELECTIONS 11
#define ROF_KIND_DATA 12
#define ROF_KIND_RELOCATIONS 13
#define ROF_KIND_DEBUG 14

// The attribute record's mode byte: 0, or under FORM=R ROF_MODE_BIG_ENDIAN or
// ROF_MODE_LITTLE_ENDIAN by the target's byte order.
extern short g_rof_mode;
#define ROF_MODE_BIG_ENDIAN 0x10
#define ROF_MODE_LITTLE_ENDIAN 0x18

// The string offset of the output's counted basename.
extern int g_rof_basename;

// Whether the modules being written carry their imports and exports, and the
// output module whose imports and exports are being written.
extern int g_rof_imports, g_rof_exports, g_rof_module_id;

// How many symbols chain_rof_extras chained, and the first of them, or -1.
extern int g_rof_extra_count, g_rof_extra_head;

// "dbg", the extension of the debug file output_rof_debug_file writes.
extern const char g_dbg_extension[];

// The bytes of the counted name at name, its count included, modulo 256.
// R10's original sign-extends the count with MOVSX before it adds 1, which
// leaves the same low byte. The unsigned byte makes VC4.1 clear ECX and load
// CL.
#define ROF_NAME_BYTES(name) (((signed char)*(name) + 1) & 255)

// The length of the record in g_library_data, with its checksum at cursor p.
// A record holds fewer than 256 bytes, so the mask changes nothing. Both
// originals AND with 0xFF, which VC4.1 and VC5.0 drop unless it's written.
#define ROF_RECORD_BYTES(p) (((p) - g_library_data + 1) & 255)

// Write the SYSROF output at g_output_id with its imports and exports. For
// LNK_WRITE_ROF_DEBUG and its _1 twin, and for LNK_WRITE_ROF_DEBUG_INDEX and
// LNK_WRITE_ROF_MIXED_INDEX, the inputs' debug records are copied into it.
// For LNK_WRITE_ROF under DEBUG they are copied too, and
// LNK_NO_DEBUG_INFORMATION is reported where no input held any. For
// LNK_WRITE_ROF under SDEBUG without DEBUG, none are copied, and
// LNK_NO_DEBUG_INFORMATION is reported whatever the inputs held. For an
// _INDEX code, emit_sidecar then writes the .RCT index. A file that can't be
// opened, written or renamed reports its code and exits. Under HLNK_TMP,
// though, the writes that copy a staged file into place go unchecked.
void SHC_CDECL output_rof_object(void);

// Write the absolute output, then its debug file unless NODEBUG was given.
void SHC_CDECL output_rof_pair(void);

// Write the SYSROF output at g_output_id without imports or exports.
void SHC_CDECL output_rof_absolute(void);

// Write the debug file, at the output's path with g_dbg_extension for its
// extension. It holds the headers and exports, but no imports, and the
// inputs' debug records. Under SDEBUG it reports LNK_NO_DEBUG_INFORMATION
// where no input held any. A file that can't be opened, written or renamed
// reports its code and exits. Under HLNK_TMP, though, the writes that copy the
// staged file into place go unchecked.
void SHC_CDECL output_rof_debug_file(void);

// Write the output's headers: the kind table's placeholder, then the
// attributes. Then write the modules of each input that isn't an EXCHANGE
// file. A module gets its module record and its sections. Its imports follow
// under g_rof_imports, and its exports under g_rof_exports. For
// LNK_WRITE_ROF_INDEX and LNK_WRITE_ROF_MIXED_INDEX, its dependency records
// follow its module record, where it has any. Under EXCLUDE outside FORM=R,
// chain_rof_extras first chains the extra exports.
void SHC_CDECL output_rof_headers(void);

// Chain the symbols that are referenced but not defined: SYMBOL_REFERENCED
// set, and SYMBOL_DEFINED, SYMBOL_IMPORT_USED and SYMBOL_DEFINE_APPLIED
// clear. Add their count to g_rof_extra_count. g_rof_extra_head gets the first
// one's index, or -1 for none. Each one's module field holds the next one's
// index, and the last one's holds -1. output_rof_exports writes them as
// exports of the first output module, each a 4-byte constant 0 in section
// 0. It resets each module field to -1.
void SHC_CDECL chain_rof_extras(void);

// Start the kind table in g_rof_header, and write it to the output as a
// placeholder without a checksum. Its type is 0 with RECORD_LAST, and its
// length 32 when bits 16 to 23 of g_rof_version hold '1', else 33. The
// writer writes it again over the placeholder once the output's kinds are
// known.
void SHC_CDECL write_rof_header(void);

// Write the output's attribute record to g_object_file, in parts of up to 255
// bytes. Append a copy of each part to g_side_prefix. Along the way, set
// g_rof_mode by FORM and byte order, and count a SYSROF+ output as one module.
// Resolve the entry point, and save the output's basename as a counted string
// at g_rof_basename.
void SHC_CDECL emit_rof_attributes(void);

// Write module's module record, MODULE_RECORD, and mark its byte in the kind
// table. The record holds the module's section count and its import and export
// counts. The module's counted name and its producer's counted name follow,
// then the MODULE_TRAILER_SIZE bytes of dates and the linker's name. An import
// or export count is 0 where g_rof_imports or g_rof_exports is clear. The
// first output module's export count includes the extra exports. The module's
// name, or the producer's name with the trailer, may overflow the record. The
// record so far then goes out without RECORD_LAST, and the next record
// continues it.
void SHC_CDECL output_rof_module(const lnk_module *module);

// Write the section record of an input section, SECTION_HEADER_RECORD, and
// mark its byte in the kind table. The record holds the high byte of its output
// section's number, and its own address, size and alignment. The output's
// attributes, permissions, flags and name follow. The number's byte is 0
// outside FORM=R, unless the output's type is TYPE_DUMMY. Under banked
// addresses a bank byte precedes the address's offset.
void SHC_CDECL output_rof_section(const lnk_input_section *section);

// Write the import records of module g_rof_module_id, and mark their byte
// in the kind table. Each import is its symbol's attributes byte, then
// its counted name. An import longer than one record puts its attributes in
// the first and its name in the next.
void SHC_CDECL output_rof_imports(void);

// Write the export records of module g_rof_module_id, and mark their byte
// in the kind table. Each export is the first symbol on its name's chain
// that is this module's and not yet SYMBOL_EXPORT_WRITTEN. The export then
// becomes SYMBOL_EXPORT_WRITTEN. Its entry holds its section, kind and value,
// then its counted name. An entry longer than one record puts its name in the
// next. The first output module also exports the symbols chain_rof_extras
// chained, each a 4-byte constant 0 in section 0.
void SHC_CDECL output_rof_exports(void);

// Copy module's dependency records from input's file to the output unchanged.
// Mark their byte in the kind table. A failure to open, seek, read or close the
// file reports its code and exits.
void SHC_CDECL copy_rof_dependencies(const lnk_input *input,
                                     const lnk_module *module);

// Write a section selection record, SELECTION_RECORD, for section of output
// module module. Mark its byte in the kind table.
void SHC_CDECL output_rof_selection(int module, int section);

// Do nothing until *p reaches the checksum of the record in g_library_data.
// Then write that record, and read the next over it with *p at its payload.
// A failed read reports its code for path and exits.
void SHC_CDECL advance_rof_record(unsigned char **p,
                                  const char *path);

// The module of the input section being read, the address of its next data
// record, and the pieces read so far.
extern lnk_module *g_input_module;
extern unsigned int g_piece_address;
extern unsigned short g_piece_count;

// The text of the program error a group past MAX_GROUP_BYTES reports.
extern const char g_piece_error[];

// The most bytes of records one group of data records may take. A record that
// ends past the limit is already in dest when read_pieces reports
// LNK_PROGRAM_ERROR.
#define MAX_GROUP_BYTES 3000

// A group of data records read for output_rof_pieces, up to PIECE_LIMIT, as
// g_elf_pieces holds one for the ELF output. g_rof_piece_flags gathers the
// kinds that output_rof_pieces or copy_rof_pieces writes, PIECES_DATA and
// PIECES_RELOCATIONS.
#define PIECE_LIMIT 256
#define PIECES_DATA 1
#define PIECES_RELOCATIONS 2
extern lnk_rof_piece g_rof_pieces[PIECE_LIMIT], *g_rof_last_piece;
extern unsigned char g_rof_piece_buffer[], *g_rof_piece_next;
extern int g_rof_piece_flags;

// g_rof_bits[n] is 2 to the n for n up to 31, and g_rof_bits[32] is all
// ones. g_rof_bits[n] - 1 thus masks the low n bits.
extern const unsigned int g_rof_bits[];

// How a relocation's address is printed in a message: "H'" and 8 hex
// digits.
extern const char g_reloc_format[];

// The relocation being applied: the address it patches, and its field. The
// field is g_reloc_size slices of g_reloc_slices, up to SLICE_LIMIT, which
// build_rof_mask turns into g_reloc_mask, g_reloc_start and g_reloc_width.
// g_reloc_bits[n] is the bit n places below the top of a word.
#define SLICE_LIMIT 16
extern unsigned int g_reloc_address, g_reloc_mask;
extern unsigned short g_reloc_size;
extern char g_reloc_start, g_reloc_width;
extern lnk_bit_slice g_reloc_slices[SLICE_LIMIT];
extern const unsigned int g_reloc_bits[];

// The bytes of a field that runs past its piece, which come from the next
// piece's data at g_reloc_tail.
extern unsigned short g_reloc_bytes;
extern unsigned char *g_reloc_tail;

// Written and never read: a character for the last relocation's fault, and
// 2 for a full expression stack.
extern char g_reloc_status, g_reloc_stack_error;

// The texts of the program errors for a field no piece holds and a full
// expression stack.
extern const char g_reloc_missing[], g_reloc_full[];

// Write live modules' selections, and sections by output_rof_pieces, marking
// their kinds in header. Leave each input's position at its debug records, or
// -1.
void SHC_CDECL output_rof_sections(unsigned char *header);

// Write input section index's data, relocated, or under FORM=R its data and
// relocations as read. Leave the next record in g_library_data. Return the
// kinds written, PIECES_DATA and PIECES_RELOCATIONS, or an error's code.
int SHC_CDECL output_rof_pieces(int index);

// Copy the section's data and relocation records from g_record_file to the
// output as read. Leave the record after them in g_library_data. Return the
// kinds copied, PIECES_DATA and PIECES_RELOCATIONS, or a read error's code. A
// relocation record ahead of any data returns LNK_ILLEGAL_FILE_FORMAT.
int SHC_CDECL copy_rof_pieces(void);

// Copy the data record in g_library_data to dest and decode it into piece. Then
// read the rest of the group from g_record_file, to the record whose type has
// RECORD_LAST. Each record goes after the one before in dest, and into the next
// piece. g_piece_count counts each piece. Return 0 or a read error's code. A
// group reaching past MAX_GROUP_BYTES of dest reports LNK_PROGRAM_ERROR and
// exits. The native build returns LNK_ILLEGAL_FILE_FORMAT for a piece past
// PIECE_LIMIT, or a data record too short for the fields it claims.
int SHC_CDECL read_pieces(lnk_rof_piece *piece,
                          unsigned char *dest);

// Return the address of the data record at record in section, and leave it
// in g_piece_address. A record that holds its address gives that address.
// The address counts from the section's start in a relative section, or
// from its bank under banked addresses. A record without one continues at
// g_piece_address.
unsigned int SHC_CDECL piece_address(const unsigned char *record,
                                     const lnk_input_section *section);

// Fill piece from the data record at record in section. piece takes the
// record's bounds, its data and length, and the address piece_address gives
// it. Then advance g_piece_address past the bytes the record covers, its
// length times its repeat count.
void SHC_CDECL decode_piece(lnk_rof_piece *piece,
                            unsigned char *record,
                            const lnk_input_section *section);

// Write the g_piece_count data records from piece to the output, and drain
// g_piece_count to 0. A record that holds its address gets its piece's
// address there. Under banked addresses that address is masked to 16 bits
// for a 2-byte field. For a 4-byte field it loses bit 0. Each record's type
// gets RECORD_LAST, which makes it the last of its group, and the record gets
// a new checksum.
void SHC_CDECL flush_rof_pieces(lnk_rof_piece *piece);

// Apply the relocation record in g_library_data to the pieces from piece, in
// input section index. Return 0, or LNK_ILLEGAL_RECORD_FORMAT for a malformed
// entry. A field that no piece holds reports LNK_PROGRAM_ERROR and exits.
int SHC_CDECL relocate_rof_pieces(lnk_rof_piece *piece, int index);

// Find which of the g_piece_count pieces from piece holds address in its
// data. Point *found at it and *field at address's byte. The search stops
// at the first piece that starts above address, so the pieces must ascend.
// The field's g_reloc_bytes may run past the piece. The rest are then taken
// from the next piece's data. g_reloc_tail then points there, and
// g_reloc_bytes counts the bytes it holds. Return 0, or 1 where no piece
// holds address or the field runs past the last one.
int SHC_CDECL locate_rof_field(lnk_rof_piece *piece,
                               lnk_rof_piece **found,
                               unsigned char **field,
                               unsigned int address);

// Evaluate the postfix expression at p, through EXPRESSION_END, into *result.
// Return 0, or LNK_ILLEGAL_RECORD_FORMAT for a bad operand. Division by 0
// reports LNK_RELOCATION_DIVIDES_BY_ZERO and pushes combined as it was. A 256th
// value on the stack reports LNK_PROGRAM_ERROR and exits. For a mask wider than
// 32 bits, the originals and the native build alike read past g_rof_bits.
int SHC_CDECL evaluate_rof_expression(const unsigned char *p,
                                      int *result, int section);

// Read the expression operand at *p into *result, and advance *p past it.
// section is the input section being relocated. The type byte selects:
//
//   OPERAND_SECTION_ADDRESS  the address of a section of g_input_module, or
//                            of its ROM copy if any
//   OPERAND_LOCATION         the location being patched, g_reloc_address,
//                            from the section's start if it is relative, or
//                            from its bank under banked addresses
//   OPERAND_IMPORT           the value of an import of g_input_module, or 0
//                            while it is unresolved
//   OPERAND_CONSTANT         one signed byte, two unsigned bytes or four bytes
//   OPERAND_OUTPUT_SIZE      the size of the output section holding a section
//                            of g_input_module, or holding its ROM copy if any
//   OPERAND_OUTPUT_ADDRESS   the address of the output section holding a
//                            section of g_input_module
//
// The last two take a DUMMY section's own size or address. With START groups,
// check_rof_group also checks where an imported symbol is defined. Return 0,
// or LNK_ILLEGAL_RECORD_FORMAT with g_reloc_status 'T' for another type, or
// 'V' for a constant of another size.
int SHC_CDECL read_rof_operand(const unsigned char **p,
                               int *result, int section);

// Return the address of section index of g_input_module, or of its ROM copy
// if it has one.
unsigned int SHC_CDECL rof_section_address(int index);

// Look up the import at index in g_input_module and mark it used. A defined
// symbol gives its value. A DEFINE gives an offset, a bank and an offset joined
// at g_address_width, or another symbol's value. Store the value in *result and
// return 0. If the symbol has no value, leave *result unchanged and return 1.
// For a DEFINE of another symbol whose kind rof_symbol_value doesn't know,
// leave *result unchanged and return 0.
int SHC_CDECL rof_import_value(int index, int *result);

// Store in *result the value of symbol index, for a symbol of kind
// EXPORT_ENTRY, EXPORT_DATA or EXPORT_CONSTANT. Return 1 for EXPORT_NO_VALUE,
// or 0.
int SHC_CDECL rof_symbol_value(int index, int *result);

// Add the field's old contents, read as signed, to *value. Insert the sum, cut
// to the field, into the field's container. Leave the whole container in
// *value, its other bits as they were. The container is the 8, 16 or 32 bits at
// field, and *bits gets its size. The field is g_reloc_width bits wide, from
// g_reloc_start bits below the container's top. A split field's last
// g_reloc_bytes bytes come from g_reloc_tail. A 16- or 32-bit container of a
// field in several slices goes through reverse_rof_bytes. *value keeps that
// byte order. A sum outside the field's signed range reports
// LNK_RELOCATION_OVERFLOW for address, and sets g_reloc_status to '4'. A
// positive of 1 raises the minimum to 0. An unsigned_field of 1 raises the
// maximum to 2^width - 1. A 32-bit unsigned field and a 16-bit field under
// banked addresses aren't checked.
void SHC_CDECL apply_rof_value(unsigned char *field, int *value,
                               unsigned short unsigned_field,
                               unsigned short positive,
                               unsigned short *bits,
                               unsigned int address);

// Report LNK_RELOCATION_OVERFLOW for address in
// g_input_section, naming the section and its module. A relative section's
// address is given from the section's start.
void SHC_CDECL report_rof_overflow(unsigned int address);

// Store the low size bytes of value at p, the most significant first.
void SHC_CDECL store_rof_bytes(unsigned char *p, int value,
                               unsigned short size);

// Report LNK_ODD_RELOCATION at g_reloc_address in
// g_input_section, naming the section and its module.
void SHC_CDECL report_rof_alignment(void);

// Report LNK_RELOCATION_DIVIDES_BY_ZERO
// at g_reloc_address in g_input_section. The message names the section and its
// module.
void SHC_CDECL report_rof_division(void);

// Return the low g_reloc_size bytes of value in reverse order, for a size
// of 2 or 4. Any other size returns 0.
unsigned int SHC_CDECL reverse_rof_bytes(int value);

// Set g_reloc_mask to the bits of the g_reloc_size slices in g_reloc_slices,
// counted from the top. g_reloc_start becomes the lowest slice start, and
// g_reloc_width the sum of their widths. g_reloc_start then changes for a
// field in more than one slice whose width isn't whole bytes. It becomes
// g_reloc_size * 8 minus the width.
void SHC_CDECL build_rof_mask(void);

// Shift *value by *count into *result. A count outside 0 to 31 gives
// shift_right the sign fill, and shift_left 0.
void SHC_CDECL shift_right(const int *value, const int *count,
                           int *result);
void SHC_CDECL shift_left(const unsigned int *value,
                          const int *count, unsigned int *result);

// Report LNK_ILLEGAL_REFERENCE where import index, used from section, is
// defined in another member of section's START group. Those members share one
// address. The message names the import, demangled by R10 for a C++ module.
void SHC_CDECL check_rof_group(int index, int section);

// Copy each input's debug records to g_object_file, rewritten for the
// output. Each module's debug records open with its DEBUG_MODULE_RECORD. A kept
// module's module record takes the module's output number, and its sections'
// addresses and sizes. ROM copies add sections, and remap the records that name
// a copied section. A dropped module's module record and the records of types
// 0x31 to 0x7e after it are left out. An input with debug records marks
// ROF_KIND_DEBUG. A failure reports its code, with the input's path or, for a
// short write, the output's, and exits.
void SHC_CDECL output_rof_debug_records(void);

// Write count section entries at p, in the debug record in g_library_data, for
// module's sections from index on. These are the ROM copies, which the record
// doesn't list. Each entry is a big-endian 16-bit index, the section's address,
// then its size. The bytes from p to the checksum, the trailer, move to after
// the new entries. When the trailer is 10 bytes or fewer, this function reads
// the next record. That record's data joins the trailer. A record that would
// pass 255 bytes goes out through write_continuation. The entries go on in a
// new record. A count of 0 changes nothing. The originals ignore a failed read
// of the next record. The native build reports it and exits.
void SHC_CDECL insert_sections(unsigned char *p, int index,
                               int count,
                               const lnk_module *module);

// Write the record in g_library_data without RECORD_LAST, so that the next
// record continues it. The buffer keeps RECORD_LAST set.
void SHC_CDECL write_continuation(void);

// Point the debug section record in g_library_data at its section's ROM copy,
// if it has one. The record gives the section's position in module's chain as a
// big-endian half. The half follows the record's first data byte. Unless the
// format version's second byte is '1', one more byte comes first. It is
// rewritten in place to the copy's position. A record whose first data byte has
// bit 0x80 set is left alone. Return 0 if the record changed, or 1.
short SHC_CDECL remap_section(const lnk_module *module);

// Rewrite the debug symbol record in g_library_data for ROM copies, and
// return 0. Its continuations are read from g_record_file and joined to it.
// A symbol of kind 2, 4 or 5 names a section of module by ordinal. When that
// section has a ROM copy, the symbol takes the copy's ordinal. A symbol named
// after the section keeps its own. The record is split again where it was
// read. Each part but the last goes out through write_record, and the last
// stays in g_library_data. A record with bit 0 of byte 2 clear returns 1, and
// a failed read returns read_record's error. In the native build, a first
// part under 3 bytes or a fourth continuation returns LNK_ILLEGAL_FILE_FORMAT.
// Past those checks, the native build returns 1 for a joined record under 7
// bytes. Another malformed record returns LNK_ILLEGAL_FILE_FORMAT there.
short SHC_CDECL remap_debug_symbol(const lnk_module *module);

// Return 1 if the counted name at name equals the one at string offset
// index, or 0. copy goes unused. The originals read name's length byte as
// signed. A name of 128 bytes or more then compares on past its end. It
// fails at the first byte that differs.
int SHC_CDECL matches_name(const char *name, int index,
                           int copy);

// Point each entry of the LINE_RECORD in g_library_data at its section's ROM
// copy. Where the section has one, the entry's section number becomes the
// copy's place among module's sections. An entry may run on into the records
// after. advance_debug_record writes each such record, reads the next, and
// reports an error against name. Where a section number is split across two
// records, its high byte has gone out with the first. A rewrite then puts the
// place's high byte on the second record's length byte, g_library_data[1]. Only
// the place's low byte lands in the section number. Return 1 if no entry
// changed, so the record keeps its checksum, or 0. A record that holds only
// LINE_TABLE_END, the word after a line table's last entry, returns 1.
#define LINE_TABLE_END 0x1001
short SHC_CDECL remap_debug_lines(const lnk_module *module,
                                  const char *name);

// Write the line record in g_library_data, and read the next record in its
// place. That one must be a LINE_RECORD too. Skip *remaining bytes of its data.
// *cursor then points past them, and *remaining counts the data bytes after
// them. A failed read reports its code for name, and a record of another
// type LNK_ILLEGAL_FILE_FORMAT. Either exits.
void SHC_CDECL advance_debug_record(int *remaining,
                                    unsigned char **cursor,
                                    const char *name);

// Write the record at record to g_object_file, its length in record[1]. Unless
// complete is set, first store its checksum in its last byte. A failed write
// reports LNK_CANNOT_WRITE and exits.
void SHC_CDECL write_record(unsigned char *record, short complete);

// Write value big-endian at *p and step past it. It takes 2 bytes if
// g_field_width is 2, and 4 otherwise.
void SHC_CDECL write_field(unsigned char **p, int value);

// Append piece's record to block, all but its type byte. Add the piece's
// data bytes to range's length.
void SHC_CDECL fill_record_chunk(const lnk_rof_piece *piece,
                                 lnk_data_block *block,
                                 lnk_chunk_list *range);

// Write the headers of the SYSROF output that output_sysrof builds from its
// programs: the kind table, the attributes, the module record of the first
// input that isn't an EXCHANGE file, and a section record for each output
// section.
void SHC_CDECL emit_rof_headers(void);

// Write the kind table, marking the attributes, module and sections. With
// chunks to write, it also marks the selections and data.
void SHC_CDECL emit_module_header(void);

// Write the SYSROF module record for module, MODULE_RECORD with RECORD_LAST.
// The record starts with a zero byte, the output's section count and zero
// counts of imports and exports. Then come the module's counted name, its
// input record's second counted name, and the MODULE_TRAILER_SIZE bytes of
// dates and the linker's name. When a name won't fit, the record so far goes
// out without RECORD_LAST, and a new record continues it. The second name moves
// on unless the trailer fits after it too.
void SHC_CDECL emit_rof_module(const lnk_module *module);

// Write the SYSROF section record for section, SECTION_HEADER_RECORD with
// RECORD_LAST. It holds a relocation byte, the address, the size and the
// alignment. The low bytes of the attributes, the permissions and the flags
// follow, then the name. With banked addresses a bank byte comes before the
// address's offset. The relocation byte is 0, for absolute. Under FORM=R, and
// for a TYPE_DUMMY section, it is the high byte of the section's number
// instead. A name that won't fit goes to a new record, as in
// emit_rof_module.
void SHC_CDECL emit_rof_section(const lnk_output_section *section);

// Write each output section that has a program: its selection record, then
// its data records.
void SHC_CDECL emit_record_sections(void);

// Write a SELECTION_RECORD that selects output section index of module 0.
void SHC_CDECL emit_section_number(int index);

// Write section's data records from its chunk ranges, each a DATA_RECORD with
// RECORD_LAST. A chunk holds each record without its type byte.
void SHC_CDECL emit_section_records(const lnk_output_section *section);

#endif // LNK_SYSROF_H
