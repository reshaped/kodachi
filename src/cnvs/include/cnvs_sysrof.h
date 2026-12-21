// The SYSROF input: its records (sysrof/records.c), its module and unit
// headers (sysrof/module.c) and the conversion of its load data
// (sysrof/convert.c).
#ifndef CNVS_SYSROF_H
#define CNVS_SYSROF_H

#include "cnvs_srecord.h"

// Record kinds, a tag's low seven bits. The tag's high bit marks the
// last physical record of a group.
#define CNVS_KIND_TABLE 0
#define CNVS_MODULE_HEADER 4
#define CNVS_UNIT_HEADER 6
#define CNVS_SECTION_DEF 8
#define CNVS_SELECT_SECTION 0x1a
#define CNVS_LOAD_DATA 0x1c
#define CNVS_DEBUG_HEADER 0x30
#define CNVS_END_RECORD 0x7f

// read_record reads SYSROF through two pages, which g_page_cursor
// indexes as one buffer of 512 bytes. A cursor of -1 means the next
// record starts a page. read_record then first reads the next page of
// the file into page 0.
#define CNVS_PAGE_BYTES 256
extern int g_page_cursor;
extern unsigned char g_pages[2][CNVS_PAGE_BYTES];
// Zeroes, copied over a page before each read.
extern unsigned char g_clear_page[CNVS_PAGE_BYTES];

// The input select_record reads: &g_input.records.
extern cnvs_input *g_source;
// The payload of the record read last.
extern unsigned char g_payload[];
// Where select_record reads each payload: g_payload.
extern unsigned char *g_record_data;
// The reader select_width chose last.
extern unsigned int(SHC_CDECL *g_field_reader)(const unsigned char *p);

// Copy count bytes from src to dst. Return 0.
int SHC_CDECL copy_bytes(const unsigned char *src,
                         unsigned char *dst, short count);
// Return the big-endian value in the first 4, 3, 2 or 1 bytes of p.
unsigned int SHC_CDECL read_be32(const unsigned char *p);
unsigned int SHC_CDECL read_be24(const unsigned char *p);
unsigned int SHC_CDECL read_be16(const unsigned char *p);
unsigned int SHC_CDECL read_byte(const unsigned char *p);
// Point g_field_reader at the big-endian reader of width bytes, 1 to 4,
// and return width - 1. Any other width reports CNVS_BAD_FORMAT, keeps
// the reader and returns 0.
int SHC_CDECL select_width(int width);

// select_record's two searches, and the stop that names no kind.
#define CNVS_NEXT 0
#define CNVS_SEARCH 1
#define CNVS_NO_STOP 0xff

// Read records into g_record_data until one of kind wanted is current.
// CNVS_NEXT reads one record and reports CNVS_BAD_FORMAT if it is
// another kind. CNVS_SEARCH skips other kinds but reports
// CNVS_BAD_FORMAT at a record of kind stop, unless stop is
// CNVS_NO_STOP. A search for CNVS_SELECT_SECTION also ends, without
// error, at a debug header or end record. The return value carries no
// status: callers read g_error and g_input.records.kind.
int SHC_CDECL select_record(signed char wanted, int search,
                            unsigned char stop);
// Read the physical record at g_page_cursor and copy its payload to
// data. input gets the record's kind, payload length and end-of-group
// bit. data needs 252 bytes, the most a length byte allows past the
// tag, the length and the checksum. The checksum is skipped unchecked.
// A length below 3 or an empty kind table reports CNVS_BAD_FORMAT.
// Return 0. After an error the copy may be partial.
int SHC_CDECL read_record(cnvs_input *input, unsigned char *data);
// Clear page, then read up to the next 256 bytes of input into it. Their
// file offset goes in input->page_offset. A seek failure or an empty
// read reports CNVS_BAD_FORMAT, and a read failure CNVS_READ_ERROR.
// Return 0.
int SHC_CDECL read_page(cnvs_input *input, int page);
// At a page boundary, wrap g_page_cursor from 512 to 0 and read the next
// page of the file into the page indexed by g_page_cursor. Return 0.
int SHC_CDECL refill_at_boundary(cnvs_input *input);
// Return the section count in a unit header's first record, the 16
// bits at g_record_data + 1. Leave g_field_reader at read_be16.
unsigned short SHC_CDECL section_count(void);

// A unit's sections. prepare_unit fills the slot of a unit that has
// sections and leaves the others as malloc left them.
// section_segments, one segment number per section, exists only for
// segmented input.
typedef struct cnvs_unit {
    unsigned short section_count;
    unsigned int *section_segments;
} cnvs_unit;

// The unit and section numbers of a segmented section selection, and the
// selected section's segment number. g_unit_index must be declared before
// g_unit_count. Declared after it, VC4.0 swaps the operands of their
// comparison in emit_sysrof_records.
extern unsigned short g_unit_index;
extern unsigned short g_section_index;
extern unsigned int g_section_segment;
// The module's units, which parse_module_header allocates.
extern cnvs_unit *g_units;
extern unsigned short g_unit_count;
// The module header's kind, which must be 0.
extern unsigned char g_module_kind;
// Set for segmented input, whose addresses are a segment number and an
// offset.
extern unsigned char g_segmented;
// The width of address and repeat fields, in bytes.
extern signed char g_sysrof_address_bytes;
// The width of a segment number on segmented input, in bytes.
extern unsigned char g_segment_bytes;
// The shift that makes a segment number its base address.
extern unsigned char g_segment_shift;
// Whether the module header gives an entry.
extern unsigned char g_has_entry;
// The entry's segment number, on segmented input.
extern unsigned int g_entry_segment;
// The SYSROF entry address, or 0 when the module has none.
extern unsigned int g_entry;

// Seek the input back to its start and skip its headers again for the next
// output. Leave g_units unchanged. rewind_sysrof makes no error check of
// its own, since read_sysrof_header has read the same records.
//
// If g_error is set on entry and the last record read did not set
// g_source->last_in_group, rewind_sysrof never returns. With g_error set,
// each call to select_record reads the next input page but parses no
// record. Past the input's end, each call sets g_error to CNVS_BAD_FORMAT
// and reports it to stdout and to any -LOG report.
void SHC_CDECL rewind_sysrof(void);
// Open the input and read its headers through the last section
// definition, filling g_units. Return 0. Callers read g_error.
int SHC_CDECL read_sysrof_header(void);
// Parse the module header in g_record_data and allocate g_units. Set
// g_module_kind, g_unit_count, g_segmented, g_sysrof_address_bytes,
// g_has_entry and g_entry. On segmented input, also set g_segment_bytes and
// g_segment_shift. Set g_entry_segment if the module is segmented and has
// an entry. A nonzero module kind or a zero unit count reports
// CNVS_BAD_FORMAT. So does an entry whose address or segment width lies
// outside 1 to 4 bytes. A failed allocation reports CNVS_OUT_OF_MEMORY. The
// return value carries no status: callers read g_error.
unsigned long SHC_CDECL parse_module_header(void);
// Read the section count for the unit at index from the unit header in
// g_record_data into *count. If the count is nonzero, record it for the
// unit and, on segmented input, allocate the unit's table of segment
// numbers. A failed allocation reports CNVS_OUT_OF_MEMORY. The return value
// carries no status: callers read *count and g_error.
unsigned long SHC_CDECL prepare_unit(unsigned short index,
                                     unsigned short *count);

// The load data block being written. emit_sysrof_records writes it
// g_repeat_count times and numbers each repetition in g_repeat_index,
// from 1. Each call to write_sysrof_data takes the byte at
// g_block_index. One more call at g_block_size ends the repetition.
// The order of these four declarations must not change. Declared in
// reverse, they change emit_sysrof_records and write_sysrof_data. In
// both, VC4.0 swaps the operands of each comparison on these globals. It
// also reorders the blocks of one test in emit_sysrof_records.
extern unsigned int g_repeat_index;
extern unsigned int g_repeat_count;
extern unsigned char g_block_size;
extern unsigned char g_block_index;
// The longest block read_data_record takes. Only a payload too short for
// its flags, fields and size byte gives a block this long. The native
// g_block holds one byte more, for the zero after such a block. In the
// original, g_load_address starts 251 bytes after g_block, so that zero
// clears the address's low byte.
#define CNVS_BLOCK_LIMIT 251
// The block's bytes, then a zero.
extern unsigned char g_block[];
// Set while the block's own load address has yet to start a line. A
// block without an address continues at g_load_address, just past the
// block before it.
extern unsigned char g_explicit_address;
extern unsigned int g_load_address;
// Whether the block carries a repeat count.
extern unsigned char g_has_repeat;
// Set by a section selection. The first block after it must carry an
// address.
extern unsigned char g_require_address;
// The address width of the open line, in bytes.
extern unsigned short g_line_address_bytes;
// g_sysrof_data_types holds each data record's tag and six zeroes, which
// its count and address overwrite. g_sysrof_ends holds each end record's
// tag. An address width of 2 to 4 bytes indexes both.
extern const char *g_sysrof_data_types[];
extern const char *g_sysrof_ends[];
extern const char *g_sysrof_s9;

// Write every output from the SYSROF input, rewinding it for each after the
// first. A ranged output that wrote no data warns CNVS_EMPTY_RANGE and is
// removed. An error stops the loop, except that a failed removal delays the
// stop until the next output, if any. That output's rewind_sysrof runs with
// g_error set and may never return. If it returns, the loop opens that
// output before stopping, creating or emptying its file.
//
// After any error, try to remove every output file that exists. Windows
// refuses to remove the output the original still holds open. The original
// reports CNVS_DELETE_ERROR for that output and leaves its file empty. The
// native build removes it. Return 0. Callers read g_error.
int SHC_CDECL convert_sysrof(void);
// Write g_output's data lines from the load data records after each
// section selection. Writing stops at a debug header or end record. Any
// other record among them reports CNVS_BAD_FORMAT, as does a last
// section without load data. Records before the first selection are
// skipped, but a section definition there reports CNVS_BAD_FORMAT.
//
// On segmented input, a selection past the module's last unit reports
// CNVS_BAD_FORMAT. In a unit with sections, a selection past the last
// section reports the same error. prepare_unit leaves a unit without
// sections as malloc left it. A selection in such a unit tests an unset
// count. One that passes reads through an unset section_segments.
//
// An input with no section selection writes no lines. Return 0.
int SHC_CDECL emit_sysrof_records(void);
// Parse the load data record in g_payload into g_block and the block state
// above. The parse reads g_payload and g_input.records directly, so
// g_record_data and g_source must still point at them. A missing address on
// the first block after a section selection reports CNVS_BAD_FORMAT. So
// does a size byte that disagrees with the payload, or a block over
// CNVS_BLOCK_LIMIT bytes. An address or repeat field whose width lies
// outside 1 to 4 bytes reports it too. Return 0.
//
// A payload too short for its flags, fields and size byte wraps the block's
// byte count. The size byte then lies past the payload and holds what an
// earlier record left there. Where it equals the wrapped count, the block
// taken can run past g_payload.
int SHC_CDECL read_data_record(void);
// Take one step through the block for g_output. Return 0.
//
// If g_block_index is below g_block_size, a step puts
// g_block[g_block_index] in the open line at g_load_address and advances
// both the index and the address. A ranged output leaves out a byte
// outside first to last. A step first writes the open line if it is full or
// a block with an address begins. The last repetition of a group's last
// record ends by writing the line. A line still open at a debug header or
// end record is never written. Only a group without a last record, or whose
// last record repeats 0 times, leaves one. A step with no line open starts
// one, even at g_block_size.
//
// A full output reports CNVS_ADDRESS_OVERFLOW if -RECORD forces a type
// too narrow for the line's address + 15. A ranged output writes the
// address cut to that type. On segmented input, a line address with no
// segment bits takes the section's segment.
int SHC_CDECL write_sysrof_data(void);
// Write the end record of g_entry. It is S9, S8 or S7 by the entry's
// width, whatever -RECORD forces. Return 0.
int SHC_CDECL emit_sysrof_end(void);
// Under -S9, follow a wider end record with an S9 of address 0. An entry
// of 16 bits has already ended the file with S9. Return 1 if g_error is
// set after the write, and 0 otherwise.
int SHC_CDECL emit_sysrof_extra_end(void);

#endif // CNVS_SYSROF_H
