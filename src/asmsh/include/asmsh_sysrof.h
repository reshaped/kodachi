// The SYSROF object file: its header records (sysrof/headers.c), the data
// and relocation records the second pass writes (sysrof/data.c), its debug
// records (sysrof/debug.c), and the line entries the first pass queues for
// them (sysrof/lines.c).
#ifndef ASMSH_SYSROF_H
#define ASMSH_SYSROF_H

#include "asmsh_types.h"

// A SYSROF record is its type, its length and its data, then a checksum that
// makes its bytes sum to 0xff. The length counts all of them, and a record
// holds no more than RECORD_LIMIT bytes. A longer one goes in parts, and
// RECORD_LAST marks the type of its last.
#define RECORD_LAST 0x80
#define RECORD_LIMIT 255

// The most bytes a record holds before its checksum, and the bytes before
// its data: its type and its length.
#define RECORD_BODY_LIMIT (RECORD_LIMIT - 1)
#define RECORD_HEAD 2

// The record types. Each writer starts its record with RECORD_LAST set, and
// append_record clears it from a part it sends on.
#define KIND_TABLE_RECORD 0
#define ATTRIBUTE_RECORD 4
#define MODULE_RECORD 6
#define DEPENDENCY_RECORD 7
#define SECTION_HEADER_RECORD 8
#define IMPORT_RECORD 0x0c
#define EXPORT_RECORD 0x14
#define SELECTION_RECORD 0x1a
#define DATA_RECORD 0x1c
#define RELOCATION_RECORD 0x20
#define DEBUG_MODULE_RECORD 0x30
#define DEBUG_SECTION_RECORD 0x32
#define DEBUG_SYMBOL_RECORD 0x34
#define LINE_RECORD 0x38
#define DEBUG_FILE_RECORD 0x40
#define END_RECORD 0x7f

// A data record's flags byte, after its length: DATA_ADDRESSED where its
// address follows, and DATA_REPEATED where a repeat count follows that.
#define DATA_ADDRESSED 0x80
#define DATA_REPEATED 0x40

// The most data bytes a data record holds after its 8-byte head, and after
// the 12 bytes of one with a repeat count.
#define DATA_CHUNK_BYTES (RECORD_BODY_LIMIT - 8)
#define REPEAT_CHUNK_BYTES (RECORD_BODY_LIMIT - 12)

// A value as its two words, the high word first, for the loops that write a
// value's bytes one word at a time. The originals shift some words as
// signed and others as unsigned, which VC4.0 builds as SAR and SHR.
typedef union asmsh_value_words {
    asmsh_value value;
    unsigned int words[2];
    int signed_words[2];
} asmsh_value_words;
#define VALUE_WORDS(value) ((const asmsh_value_words *)&(value))

// The object file, open from begin_object until close_object.
extern FILE *g_object_file;

// The record being built and the relocation record that goes with it. Each
// length counts the bytes its record holds so far, from its type on, and is
// 0 for an empty record.
extern short g_record_length, g_relocation_length;
extern unsigned char g_record[257], g_relocation_record[257];

// A data record's count byte is written last. g_record_pending is 1 while
// g_record holds a data record without it, g_count_offset the byte's place
// in g_record, and g_byte_count the data bytes to store there.
extern char g_record_pending;
extern short g_count_offset, g_byte_count;

// The section the last selection record chose, or NO_SELECTION, and the
// address the next byte of data has if it follows the last.
#define NO_SELECTION 0xffff
extern unsigned short g_section_index;
extern asmsh_value g_record_location;

#if defined(_MSC_VER)
// The writer's state as the originals hold it, in one block that begins with
// g_statement_size. R10's append_object_data passes a buffer as the block's
// address plus the buffer's offset. VC4.0 at /Od makes that add only from a
// member of a struct.
typedef struct asmsh_record_state {
    asmsh_value statement_size;
    char pending;
    short count_offset, byte_count;
    unsigned short section_index;
    asmsh_value location;
    short length, relocation_length;
    unsigned char bytes[257], relocation[257];
} asmsh_record_state;
ASMSH_RECORD_SIZE(asmsh_record_state, 544);
extern asmsh_record_state g_record_state;
#endif

// Append size bytes at data to g_record as a record of the given type.
#define APPEND_TO(type, data, size)                                            \
    append_record((signed char)((type) | RECORD_LAST), (data), (size))

// Lay out a value's eight bytes in octets, the high word's first. word_at
// is the value's word by the index word. Then TAKE_LOW_WORD copies the low
// word's four, and byte_at is each one's place by the index to. The indexes
// and c are the caller's locals. A record takes those four alone, but the
// originals lay out all eight.
#define SPLIT_VALUE(word_at, word, at, c, octets)                              \
    do {                                                                       \
        for ((word) = 0; (word) < 2; (word)++) {                               \
            for ((at) = 0; (at) < 4; (at)++) {                                 \
                (c) = (unsigned char)((word_at) >> (24 - (at) * 8));           \
                (octets)[(word) * 4 + (at)] = (c);                             \
            }                                                                  \
        }                                                                      \
    } while (0)
#define TAKE_LOW_WORD(byte_at, octets, to, from)                               \
    do {                                                                       \
        for ((to) = 3, (from) = 7; (to) >= 0; (to)--, (from)--) {              \
            (byte_at) = (octets)[from];                                        \
        }                                                                      \
    } while (0)

// The debug information a run writes: SYSROF's records, none, or a .DWF
// file.
#define FORMAT_SYSROF 0
#define FORMAT_NONE 1
#define FORMAT_DWARF 2

// For each kind of record, 1 where every object holds it. g_record_kinds
// gathers the kinds this object holds: bit 34 - n for byte n of the kind
// table's record, from 3 to 18, and bit 15 for byte 20.
#define KIND_COUNT 29
extern const signed char g_kind_defaults[KIND_COUNT];
extern unsigned int g_record_kinds;

// The imports and exports begin_second_pass counted.
extern int g_import_count, g_export_count;

// The object file's path, or NULL until an option or select_output_path
// names it, and the buffer either of them points it at.
extern const unsigned char *g_object_path;
extern char g_object_name[OPTION_ROOM(PATH_NAME_BYTES)];

// The assembler's counted name, "A_SH", which the module record and the
// debug module record give as their producer. emit_debug_module copies it
// to a buffer of 16 bytes, so it holds 15 characters at most.
extern const signed char *g_assembler_name;

// The counted name that ends the attribute record, "SH".
extern const signed char *g_unit_producer;

// The run's date as the 12 digits YYMMDDhhmmss, which parse_arguments
// sets.
extern unsigned char g_module_stamp[STAMP_BYTES];

// The attribute record's bytes for the target: the CPU's code, its flags,
// the bits of an address, the bits of a bank and a last byte that is 0.
// While g_module_flags holds MODULE_BANKED, each address in the object has
// g_module_bits / 8 zero bytes before it, at most 8.
#define MODULE_BANKED 0x80
extern unsigned char g_processor_id, g_module_flags, g_address_bits;
extern signed char g_module_bits;
extern unsigned char g_target_unit;

// The entry point that .END named, set while g_has_entry is 1.
// g_entry_address lies in g_entry_section, whose id is g_entry_id.
extern unsigned char g_has_entry;
extern unsigned short g_entry_id;
extern asmsh_value g_entry_address;
extern asmsh_section *g_entry_section;

#if defined(_MSC_VER)
// The entry point as the originals hold it, in a block that
// emit_attribute_record reaches it through. A member has the name of the
// global it stands for.
typedef struct asmsh_module_entry {
    unsigned char has_entry;
    unsigned short entry_id;
    asmsh_value entry_address;
    asmsh_section *entry_section;
} asmsh_module_entry;
extern asmsh_module_entry g_module_entry;
#endif

// .PROGRAM's name, of g_program_length bytes. A length of 0 means the
// directive gave none.
extern short g_program_length;
extern unsigned char g_program_name[PROGRAM_NAME_BYTES];

// Open the object file and write its header records. Without a path, the
// object takes the first input's name with ".OBJ". The records are the kind
// table, then those that g_record_kinds asks for: the attributes, the
// module record, the dependencies of a DWARF run, the section headers, the
// imports and the exports. Then flush g_record and set g_section_index to
// NO_SELECTION, so that the first data writes a selection record. A run
// without object output does nothing. A file that doesn't open reports
// ASMSH_OBJECT_FILE_OUTPUT_ERROR.
void SHC_CDECL begin_object(void);

// Write the kind table, a record of 33 bytes with a byte of 0x80 for each
// kind the object holds, and set g_record_kinds to match. The sections, the
// imports and the exports are marked where there are any, the dependencies
// in a DWARF run. A SYSROF debug run marks the debug records. Its symbol
// records are marked if some symbol defined under .DEBUG ON is a .REG name,
// an import an operand used, or a label, a section name or an EQU that no
// DUMMY section holds. Its line records are marked if any line is queued.
// That test passes symbols emit_debug_symbols leaves out, so the table can
// claim symbol records the object lacks. The record overwrites g_record and
// leaves it empty. A short write reports
// ASMSH_OBJECT_FILE_OUTPUT_ERROR.
void SHC_CDECL emit_kind_table(void);

// Append the attribute record to g_record: the byte order, the run's date,
// the format's version and the target's bytes. Then come the entry point, if
// .END named one, as its section's id and its offset there, the module's
// name and g_unit_producer. The module's name is .PROGRAM's, or else the
// stem of the object file's name. split_source_path gives a name with a
// second dot a stem of 255 bytes, for which the copy would start before the
// name. No option lets such a name through.
void SHC_CDECL emit_attribute_record(void);

// The first byte of the module record's data, and of the debug module
// record's.
#define MODULE_BASE 0x40

// Flush g_record, then append the module record: a byte of MODULE_BASE, the
// counts of sections, imports and exports, the stem of the object file's
// name, g_assembler_name, the run's date and a 0. The stem is the path's
// last component up to its last dot, within the path's first 129 characters.
// More than 65535 imports report ASMSH_IMPORT_SYMBOL_OVERFLOW, and as many
// exports ASMSH_EXPORT_SYMBOL_OVERFLOW.
void SHC_CDECL emit_module_record(void);

// Write a section header record for each section but the DUMMY ones: its
// address, size, alignment and attributes, then its name. A section that
// LOCATE placed is absolute, and its size is its end less its address. Any
// other is relocatable. A COMMON section's type is written as DATA's. The
// last record stays in g_record. A LOCATE section that ends below its
// address reports ASMSH_INTERNAL_ERROR_913.
void SHC_CDECL emit_section_records(void);

// Flush g_record, then append an import record's entry for each symbol
// that .IMPORT declared, nothing defined and an operand used: a byte of
// 0xc0 and its counted name. They come in bucket order, the order
// begin_second_pass numbered them in. The last record stays in g_record. A
// name of 255 bytes is left out.
void SHC_CDECL emit_import_records(void);

// Flush g_record, then append an export record's entry for each exported
// label or EQU that no DUMMY section holds. A symbol in a section gives the
// section's id and its offset there. One without a section gives its value
// as a 4-byte constant. The counted name follows either. The last record
// stays in g_record. Only a value's low word is written, and a name of 255
// bytes is left out.
void SHC_CDECL emit_export_records(void);

// Append size bytes at data to the record of type kind in g_record. An empty
// g_record starts that record. When the bytes don't fit, the record so far
// goes out with kind as its type, RECORD_LAST cleared, and a new record of
// kind takes them. Nothing checks that the open record has that type, so a
// caller flushes before it changes type. A size of 255 into an empty record
// writes one stray byte and wraps the length.
void SHC_CDECL append_record(signed char kind,
                             const unsigned char *data,
                             unsigned char size);

// Return the checksum that ends a record of length bytes: their 8-bit sum,
// inverted.
unsigned char SHC_CDECL record_checksum(const unsigned char *data,
                                        short length);

// Write size bytes of the current section's data at location, as data
// records. order says how reorder_bytes turns them first, in place. A
// DUMMY section, a size of 0 and a run without object output write nothing
// and leave data alone. Data in another section than the last record's
// first sends on the records still open, then writes a selection record.
// Data at another address does the same, but writes the selection record
// only if g_record went out or was empty. Data that follows the last
// record's writes one only when both records are empty.
// append_object_data then takes the bytes, with entry, start and width for
// a relocation and repeat for a repeat count.
//
// A pending count byte that lies past 255 reports ASMSH_INTERNAL_ERROR_914.
// A change of address with g_record empty and relocations still held
// reports ASMSH_INTERNAL_ERROR_918. A change of section drops a g_record
// whose count is not pending.
void SHC_CDECL emit_object_data(void *entry, short start,
                                short width, unsigned char *data,
                                int size,
                                const asmsh_value *repeat,
                                const asmsh_value *location,
                                unsigned char order);

// reorder_bytes' orders: as they are, all reversed, or the two bytes of
// each halfword swapped.
#define ORDER_KEPT 0
#define ORDER_REVERSED 1
#define ORDER_HALFWORDS 2

// Put length bytes at data in little-endian order when the output is
// little-endian. Big-endian output and ORDER_KEPT change nothing, and
// return before length is read. Otherwise an odd length changes nothing
// either. A length below 1, taken as a short, reports
// ASMSH_INTERNAL_ERROR_955, and so does any other order with an even
// length.
void SHC_CDECL reorder_bytes(unsigned char *data, int length,
                             unsigned char order);

// Finish g_record with its length and checksum, write it to the object file
// and empty it. flush_relocation_record does the same with
// g_relocation_record. Neither touches the pending count. A short write
// reports ASMSH_OBJECT_FILE_OUTPUT_ERROR. An empty record writes one byte of
// 0xff.
void SHC_CDECL flush_record(void);
void SHC_CDECL flush_relocation_record(void);

// Append size bytes of data to the data record in g_record, which opens at
// location if g_record is empty, and move g_record_location past them.
// entry, if not NULL, is the expression whose value the linker puts in a
// field of the data: the width bits that begin start bits into it.
//
// Without a repeat count, or with a count of 0, the data goes in once, in
// parts of DATA_CHUNK_BYTES if it is longer. With a count and either an
// entry or more than REPEAT_CHUNK_BYTES of data, it goes in once for each
// repeat, and an entry gives each copy its own relocation. Any other repeat
// writes one record of its own, with DATA_REPEATED and the count, and moves
// g_record_location by size once. So the next data never follows it, and
// gets a selection record.
//
// The count is the repeat's low word. Where the data goes in once for each
// repeat, a high word that is not 0, or a low word of all ones, never ends
// the copies. A pending count byte that lies past 255 reports
// ASMSH_INTERNAL_ERROR_914.
void SHC_CDECL append_object_data(void *entry, short start,
                                  short width, unsigned char *data,
                                  int size,
                                  const asmsh_value *repeat,
                                  const asmsh_value *location);

// A relocation's type: the range the linker checks its value against.
// RELOCATION_EITHER takes a value that fits as signed or as unsigned.
// emit_relocation gives EXPR_SIGNED_HALVED and EXPR_EITHER_HALVED the
// signed range, EXPR_IMMEDIATE either, and EXPR_UNSIGNED and its halved and
// quartered kinds the unsigned.
#define RELOCATION_SIGNED 4
#define RELOCATION_EITHER 5
#define RELOCATION_UNSIGNED 7

// emit_relocation's kinds: the data is written once, at the location, or is
// one copy of a repeat, at g_record_location.
#define RELOCATION_SINGLE 0
#define RELOCATION_COPY 1

// Append a relocation to g_relocation_record for a field of data: the width
// bits that begin start bits into its size bytes. entry is the field's
// expression, an asmsh_expression, which pack_expression packs. Its kind
// gives the relocation's type, and any kind without one reports
// ASMSH_INTERNAL_ERROR_932. An expression that packs to nothing, or to too
// much for one record, reports ASMSH_OPERATION_TOO_COMPLEX and empties the
// record, which drops every relocation it held. Return 1 when the
// relocation went out in a record of its own, after one that was full, and
// else 0.
//
// For RELOCATION_SINGLE, the relocation's address is the location plus
// start / 8 in big-endian output. In little-endian output it is the
// location plus size less (start + width) / 8. For RELOCATION_COPY it is
// g_record_location, with nothing added. address is read for
// RELOCATION_SINGLE alone, and what is read goes unused.
//
// emit_relocation calls emit_relocation_big_endian for big-endian output
// and emit_relocation_little_endian for little-endian. The first describes
// the field by its first bit in its byte and its width. The second
// describes it by a shift and a bit count for each 8 bits of width, the
// bits left over first. Its shifts take no account of where the field
// starts in its byte. A width of 0 reports ASMSH_INTERNAL_ERROR_955.
int SHC_CDECL emit_relocation(unsigned char kind, short start,
                              short width, int size,
                              void *entry,
                              const unsigned int *address);
int SHC_CDECL emit_relocation_big_endian(unsigned char kind,
                                         short start, short width,
                                         int size, void *entry,
                                         const unsigned int *address);
int SHC_CDECL emit_relocation_little_endian(unsigned char kind,
                                            short start,
                                            short width, int size,
                                            void *entry,
                                            const unsigned int *address);

// The bytes of a relocation's postfix expression, as pack_expression
// writes them. An operand's type comes first, then its section or import
// as a 2-byte index, or its counted constant. A shift or a mask takes a
// counted width after it.
#define OPERAND_SECTION_ADDRESS 0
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

// Pack request's terms into out as a relocation's expression: a count of
// the bytes after it, the operands and operators, and EXPRESSION_END. A
// symbol in a section is its section's address plus its offset, an import
// its number, and SIZEOF and STARTOF their section's size and address. A
// request of kind EXPR_SIGNED_HALVED or EXPR_UNSIGNED_HALVED ends with
// OPERATOR_CHECK_EVEN and a shift right by 1, and one of
// EXPR_UNSIGNED_QUARTERED with both twice. EXPR_EITHER_HALVED gets neither.
// Return the bytes written, or 0 for a request without terms or once the
// count byte and the terms pass 255 bytes. A term of no known type, operand or
// operator, or a SIZEOF or STARTOF without a section name before it, reports
// one of ASMSH_INTERNAL_ERROR_926, _915, _916 and _928. out must hold 256
// bytes. The bytes added after the last term can overrun it by 11.
int SHC_CDECL pack_expression(const asmsh_expression *request,
                              unsigned char *out);

// Write the selection record of section g_section_index, 7 bytes. It
// builds the record in g_record, discards what g_record held and leaves it
// empty. A short write reports ASMSH_OBJECT_FILE_OUTPUT_ERROR.
void SHC_CDECL emit_selection_record(void);

// append_fragment's kinds: FRAGMENT_RELOCATION for a relocation's bytes, and
// FRAGMENT_REPEATED for the data of a record with a repeat count. Any other
// data has the kind 0.
#define FRAGMENT_RELOCATION 1
#define FRAGMENT_REPEATED 0x80

// Append length bytes at data to g_record, or with FRAGMENT_RELOCATION to
// g_relocation_record. The record must be open. Data of more than
// DATA_CHUNK_BYTES, or REPEAT_CHUNK_BYTES with FRAGMENT_REPEATED, goes
// through append_chunks, which counts it in g_byte_count. The caller counts
// shorter data. When the data doesn't fit, the data record goes out if its
// count is pending, then the relocation record, then a selection record if
// the data record went out, and a new data record opens at address. It
// overwrites a data record that had no count pending. A relocation that doesn't
// fit sends on the data record, if its count is pending, and then the
// relocation record with RECORD_LAST cleared, and starts a new one. Return
// RELOCATION_RECORD when that happened, and else 0. A relocation of over 252
// bytes reports ASMSH_INTERNAL_ERROR_917, and a pending count byte that lies
// past 255 ASMSH_INTERNAL_ERROR_914.
unsigned char SHC_CDECL append_fragment(signed char kind,
                                        const unsigned char *data,
                                        int length,
                                        const asmsh_value *address);

// Append count chunks of length bytes from data to the data record in
// g_record, then tail bytes more, and count them in g_byte_count. A chunk
// that doesn't fit sends on the records still open as append_fragment does,
// and opens a new data record at address, which moves on by each chunk.
// length must be DATA_CHUNK_BYTES at most, and a record must be open. A
// pending count byte past 255 reports ASMSH_INTERNAL_ERROR_914.
void SHC_CDECL append_chunks(int length, int tail,
                             const unsigned char *data, int count,
                             const asmsh_value *address);

// Flush g_record, then append the dependency record of a DWARF run: the
// bytes 0x10 and 1, the count of source files, each one's path, cut to 251
// bytes, after a zero byte and its length, and two zero bytes. The last
// record stays in g_record.
void SHC_CDECL emit_dependency_record(void);

// End the object's data and write what follows it. First send on the data
// and relocation records still open. A SYSROF debug run then writes its
// debug records: the module, the source files, the header, the symbols and
// a last short record. close_object follows in every run with object
// output, and write_elf_output in a DWARF run. Without object output, only
// the line queue's flag is cleared. A pending count byte that lies past 255
// reports ASMSH_INTERNAL_ERROR_914, and a short write
// ASMSH_OBJECT_FILE_OUTPUT_ERROR.
void SHC_CDECL finish_object(void);

// Write the debug module record: a byte of MODULE_BASE, two zero bytes and the
// count of sections, then each section's id, address and size, but the
// DUMMY ones, then g_assembler_name and the run's date. A LOCATE section's
// size is its end less its address. Without sections, the record ends after
// their count. It discards what g_record held.
void SHC_CDECL emit_debug_module(void);

// Write the debug file record of a SYSROF debug run: the bytes 0x10 and 1,
// the count of source files, then each one's path after a zero byte and its
// length. It discards what g_record held. A path goes through a buffer of
// 256 bytes, unchecked. add_source_file keeps a path to 251 bytes there, or
// puts a short name in its place, whose length nothing checks.
void SHC_CDECL emit_debug_files(void);

// Write a debug section record of 13 zero bytes, 0x10 and 1. It discards
// what g_record held.
void SHC_CDECL emit_debug_header(void);

// The kind byte of a symbol's debug record.
#define DEBUG_REGISTER 1
#define DEBUG_EXPORT 2
#define DEBUG_IMPORT 3
#define DEBUG_ADDRESS 4
#define DEBUG_COMMON 5

// Write a debug symbol record for each symbol defined under .DEBUG ON that
// has an origin: an import an operand used, a .REG name, a section name, a
// label, or an EQU of a value. An EQU kept as terms gets none, nor does an
// address in a DUMMY section, a literal's label or a local label. A record
// holds the symbol's number, counted from 1, its name and what it is: a
// register as R and its number, an address as its section's id and its
// offset there, a constant as its value's low word. It ends with the
// symbol's file and origin. The 65536th symbol reports
// ASMSH_SYMBOL_OVERFLOW, and an origin past 65535
// ASMSH_SOURCE_LINE_NUMBER_OVERFLOW. The origin is appended as type 4, not
// as DEBUG_SYMBOL_RECORD, so a record that fills there goes out with the
// wrong type.
void SHC_CDECL emit_debug_symbols(void);

// End the object file and close it. Flush g_record. In a SYSROF debug run
// with lines queued, write the line records first: the count of lines, then
// for each line its file, number and section, the low words of its start
// and end, its flag's two bytes and, where the flag is 1, the start's low
// word again, and last the bytes 0x10 and 1. Then write the end record,
// close the file, and clear FILE_OBJECT and FILE_LINES. A queue entry cut
// short reports ASMSH_MEMORY_OVERFLOW_905, and a short write or a failed
// close ASMSH_OBJECT_FILE_OUTPUT_ERROR.
void SHC_CDECL close_object(void);

// The lines the debug information maps to addresses. An entry of the line
// queue is 24 bytes: the line's file, number and section, 2 bytes each, the
// offsets in the section where its code starts and ends, 8 bytes each, and
// a flag. The first LINE_OPEN_BYTES are queued as one record when the line
// opens, and the last LINE_CLOSE_BYTES as another when it closes.
// g_line_count counts the entries, 65535 at most.
#define LINE_OPEN_BYTES 14
#define LINE_CLOSE_BYTES 10
extern asmsh_record_queue g_line_queue;
extern int g_line_count;

// What kind of line entry is open: none, a statement's, the one a macro
// call or a repeat opens for its whole expansion, or the lines of a .LINE
// mapping.
#define LINE_CLOSED 0
#define LINE_STATEMENT 1
#define LINE_EXPANSION 2
#define LINE_MAPPED 4
extern unsigned char g_line_state;

// 1 once .LINE has mapped the lines that follow, and 2 once such a line's
// entry is open. close_mapped_lines clears it.
extern unsigned char g_line_pending;

// A copy of the last instruction's flags. INSTRUCTION_CALL goes in a
// statement's entry as its flag, and closing an entry clears it.
extern unsigned char g_line_flags;

// The packets' queue and the line queue as the originals hold them, the
// second right after the first, and LINE_QUEUE, the line queue as the code
// reaches it.
#if defined(_MSC_VER)
extern struct asmsh_record_queues {
    asmsh_record_queue packets, lines;
} g_record_queues;
#define LINE_QUEUE g_record_queues.lines
#else
#define LINE_QUEUE g_line_queue
#endif

#if defined(_MSC_VER)
// g_default_modes.object and g_default_modes.debug, by the names that the
// originals of open_line_entry, close_object and add_source_file read them
// by.
extern unsigned char g_default_object_mode, g_default_debug_mode;
#endif

// Open a line entry of kind state for the statement at the location, and
// queue its first 14 bytes: g_line_file, g_line_number, the section and the
// offset. It does nothing in a DUMMY section, for a statement an expansion
// made, inside an expansion, with a mapped entry open, or in a run without
// object output or debug information. A .LINE mapping of two lines or more
// only notes the section and offset, for close_mapped_lines. The first call
// empties the line queue. A DWARF run also counts the line's run with
// count_line_run. After .LINE, the entry is LINE_MAPPED whatever state says.
// The 65536th line, or a statement that begins past the 65535th source line
// read, reports ASMSH_LINE_NUMBER_OVERFLOW and opens nothing. A failed
// queue write reports ASMSH_MEMORY_OVERFLOW_905, and a failed
// count_line_run ASMSH_MEMORY_OVERFLOW_958.
void SHC_CDECL open_line_entry(unsigned char state);

// Close a LINE_STATEMENT entry at the location, flagged if g_line_flags
// holds INSTRUCTION_CALL. It does nothing for another state, or for a statement
// an expansion made. A failed queue write reports ASMSH_MEMORY_OVERFLOW_905.
void SHC_CDECL close_statement_line(void);

// Close a LINE_EXPANSION entry at the location. Unless force is set, it
// does nothing while an expansion is still under way. A failed queue write
// reports ASMSH_MEMORY_OVERFLOW_905.
void SHC_CDECL close_expansion_line(unsigned char force);

// Close a LINE_MAPPED entry at the location, and clear g_line_pending
// whatever the state. Unless force is set, it does nothing more while an
// expansion is under way. A mapping of two lines or more queues a whole
// entry for each of its lines, all from the offset that the mapping noted to
// the location, and counts each line's run. The 65536th line reports
// ASMSH_LINE_NUMBER_OVERFLOW and leaves the entry open. A mapping with
// fewer lines linked than it counts reports ASMSH_INTERNAL_ERROR_960, a
// failed queue write ASMSH_MEMORY_OVERFLOW_905, and a failed count_line_run
// ASMSH_MEMORY_OVERFLOW_958.
void SHC_CDECL close_mapped_lines(unsigned char force);

// The source files, in the order they were opened, and their count. A
// file's number is its place in the list, from 0.
extern asmsh_source_file *g_source_files, *g_source_tail;
extern unsigned short g_source_count;

// Append path to g_source_files, in its absolute form where absolute_path
// gives one. A DWARF run keeps the path whole, and marks one over 251 bytes
// truncated. Any other run puts short_name in place of such a path. path
// must fit the record's 516 bytes when absolute_path fails, and short_name
// always. A failed allocation reports ASMSH_MEMORY_OVERFLOW_906.
void SHC_CDECL add_source_file(const char *path,
                               const char *short_name);

// Write path to out in its absolute form, and return 1 (option/paths.c). A
// path with a drive and a backslash is taken as it is. One with a drive alone
// starts in that drive's directory, one that starts with a backslash on the
// current drive, and any other in the working directory. Then each \.\ is
// dropped, and each \..\ cuts back to the last backslash copied that no dot
// followed. So a run of .. climbs one directory in all, and a .. after a name
// that starts with a dot climbs two. A . or .. at the path's end stays. Return
// 0 for an empty path or a directory that can't be read.
//
// out must hold 512 bytes. The path is joined to its directory in a buffer
// of that size, unchecked. A .. with no such backslash before it sends the
// rest of the copy into that buffer, and out keeps its bytes so far,
// unterminated.
int SHC_CDECL absolute_path(const char *path, char *out);

#endif // ASMSH_SYSROF_H
