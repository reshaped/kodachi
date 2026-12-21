// The ELF32 input: its headers (elf/reader.c) and the conversion of its
// segments (elf/convert.c).
#ifndef CNVS_ELF_H
#define CNVS_ELF_H

#include "cnvs_srecord.h"

// The ELF32 file header, its fields in file order.
typedef struct cnvs_elf_header {
    unsigned char ident[16];
    unsigned short type, machine;
    unsigned int version, entry, phoff, shoff, flags;
    unsigned short ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
} cnvs_elf_header;

// An ELF32 program header, its fields in file order.
typedef struct cnvs_segment {
    unsigned int type, offset, vaddr, paddr, filesz, memsz, flags, align;
} cnvs_segment;

// Set when the ELF input's EI_DATA says little-endian.
extern int g_little_endian;
// The three bytes after an ELF file's first, 0x7f.
extern const char g_elf_magic[];
// g_elf_data_types holds each data record's tag and six zeroes, which its
// count and address overwrite. g_elf_ends holds each end record's tag. An
// address width of 2 to 4 bytes indexes both, so entries 0 and 1 go
// unread.
extern const char *g_elf_data_types[];
extern const char *g_elf_ends[];
extern const char *g_elf_s9;

// Open the input stream and read the ELF32 file header into header. Its
// phnum program headers follow in a table allocated at *segments. They are
// read right after the file header, phentsize bytes apiece, and phoff is
// ignored. Close the stream. Return 1 if g_error is set, else 0. A failure
// before the allocation leaves *segments untouched. Once allocated, the
// table is the caller's to free, even when a later read fails. To free
// *segments after any return, set it to NULL before the call.
int SHC_CDECL read_elf_headers(cnvs_elf_header *header,
                               cnvs_segment **segments);
// Read the ELF32 file header from the input stream, setting
// g_little_endian from its EI_DATA byte. Return 0 on success. On a short
// read or failed allocation, report the error and return 1.
int SHC_CDECL read_elf_header(cnvs_elf_header *header);
// Read one program header of entry_size bytes, of which the fields take
// the first 32. The native build also refuses a size below 32. Return 0 on
// success. On failure, report the error and return 1.
int SHC_CDECL read_elf_segment(cnvs_segment *segment,
                               unsigned short entry_size);
// Return the 16- or 32-bit field at *cursor and advance *cursor past
// it. g_little_endian selects the byte order.
unsigned short SHC_CDECL elf_half(unsigned char **cursor);
unsigned int SHC_CDECL elf_word(unsigned char **cursor);

// What convert_elf_segment did with a segment. convert_elf treats
// CNVS_ELF_BELOW_RANGE as CNVS_ELF_NEXT_SEGMENT, or on the last segment
// as CNVS_ELF_RANGE_EMPTY.
// It had no file data, or wrote without reaching last.
#define CNVS_ELF_NEXT_SEGMENT 0
// An error, already reported.
#define CNVS_ELF_ERROR 1
// The range ended after data was written.
#define CNVS_ELF_RANGE_DONE 2
// It lies above the range, with no data before.
#define CNVS_ELF_RANGE_EMPTY 3
// It lies wholly below the range.
#define CNVS_ELF_BELOW_RANGE 4

// Write every output from the ELF input, then free segments.
//
// Warn with CNVS_EMPTY_RANGE and try to remove a ranged output in two cases:
// - A segment with file data lies above the range and no earlier segment
//   has written data.
// - The last segment has file data and lies below the range, even after
//   earlier segments wrote data.
// A segment with no file data skips the range test. So an output whose last
// segment has none can end with no data and no warning.
//
// If an S0 write fails or no segment is listed, the original tests a stale
// or uninitialized status. Outside those cases, a segment's error or a
// failed removal stops the output loop. Any other error leaves each later
// output opened, but neither written nor closed.
//
// Return 0 on success. After an error, try to remove every output file that
// exists, and return 1. Windows refuses to remove an output the original
// still holds open. The original reports CNVS_DELETE_ERROR for that output
// and leaves its file empty. The native build removes it.
int SHC_CDECL convert_elf(cnvs_elf_header *header,
                          cnvs_segment *segments);
// Write the end record of header->entry. It is S9, S8 or S7 by the
// entry's width, whatever -RECORD forces. Return 1 if g_error is set after
// the write, and 0 otherwise.
int SHC_CDECL emit_elf_end(cnvs_elf_header *header);
// Read the segment's p_filesz bytes at p_offset and write them at p_vaddr
// through emit_elf_data. Convert every segment whatever its p_type, and
// write no zero fill up to p_memsz. Return a CNVS_ELF_ status.
int SHC_CDECL convert_elf_segment(const cnvs_segment *segment);
// Write length bytes of data, which belong at start, to g_output in lines
// of at most 16 bytes. An address range drops the bytes below first and
// stops at last. When start lies below first, the original still counts
// length bytes from first. It can then read up to first - start bytes past
// the data's end.
//
// Each line takes the narrowest of S1, S2 and S3 that holds its
// address + 15. -RECORD can force the type instead. A forced type too
// narrow for that reports CNVS_ADDRESS_OVERFLOW, ranged or not.
//
// Return a CNVS_ELF_ status. Set has_prior_data exactly when that status is
// CNVS_ELF_NEXT_SEGMENT. A ranged write that reaches last returns
// CNVS_ELF_RANGE_DONE, even when the data ends there.
int SHC_CDECL emit_elf_data(const unsigned char *data,
                            unsigned int length,
                            unsigned int start);
// Under -S9, follow a wider end record with an S9 of address 0. An entry
// of 16 bits has already ended the file with S9. Return 1 if g_error is
// set after the write, and 0 otherwise.
int SHC_CDECL emit_elf_extra_end(cnvs_elf_header header);

#endif // CNVS_ELF_H
