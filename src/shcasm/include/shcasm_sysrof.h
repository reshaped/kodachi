// The SYSROF object file. Channel 1 buffers its records and takes its
// relocations (sysrof/sysrof_record_io.c). sysrof/sysrof_headers.c writes the
// header records, and sysrof/sysrof_symbols.c the imports, the exports and the
// section selects. shcasm_debug.h has the debug records. The functions below
// that end the run with a message report it through
// report_message_at_source_line.
#ifndef SHCASM_SYSROF_H
#define SHCASM_SYSROF_H

#include "shcasm_types.h"

// A record is its tag, its length, its payload and a checksum that makes its
// bytes sum to 0xff. The length counts all of them. A payload too long for one
// record goes on in another of the same tag. SHCASM_SYSROF_GROUP_END marks the
// last record of such a group.
#define SHCASM_SYSROF_HEAD_BYTES 2
#define SHCASM_SYSROF_TAG_MASK 0x7f
#define SHCASM_SYSROF_GROUP_END 0x80

// The tags of the records. A .db1 record has the tag of the debug record it
// becomes, from SHCASM_SYSROF_TAG_SCOPE on.
#define SHCASM_SYSROF_TAG_KINDS 0x00
#define SHCASM_SYSROF_TAG_MODULE 0x04
#define SHCASM_SYSROF_TAG_UNIT 0x06
#define SHCASM_SYSROF_TAG_SECTION 0x08
#define SHCASM_SYSROF_TAG_IMPORT 0x0c
#define SHCASM_SYSROF_TAG_EXPORT 0x14
#define SHCASM_SYSROF_TAG_SELECT 0x1a
#define SHCASM_SYSROF_TAG_DATA 0x1c
#define SHCASM_SYSROF_TAG_RELOC 0x20
#define SHCASM_SYSROF_TAG_DEBUG_HEADER 0x30
#define SHCASM_SYSROF_TAG_SCOPE 0x32
#define SHCASM_SYSROF_TAG_SYMBOL 0x34
#define SHCASM_SYSROF_TAG_TYPE 0x36
#define SHCASM_SYSROF_TAG_LINES 0x38
#define SHCASM_SYSROF_TAG_PROLOG 0x3a
#define SHCASM_SYSROF_TAG_FILES 0x40
#define SHCASM_SYSROF_TAG_BASE_TYPE 0x44
#define SHCASM_SYSROF_TAG_FUNCTION_TYPE 0x48
#define SHCASM_SYSROF_TAG_ENUM_TYPE 0x4a
#define SHCASM_SYSROF_TAG_STRUCT_TYPE 0x4c
#define SHCASM_SYSROF_TAG_ARRAY_TYPE 0x4e
#define SHCASM_SYSROF_TAG_POINTER_TYPE 0x50
#define SHCASM_SYSROF_TAG_END 0x7f

// The tag append_sized_value_to_repeat_data_record gives a data record whose
// caller writes the head of the payload.
#define SHCASM_SYSROF_REPEAT_DATA                                              \
    (SHCASM_SYSROF_TAG_DATA | SHCASM_SYSROF_GROUP_END)

// A data record's payload starts with these flags. The first says that a 4-byte
// section offset follows. The count of data bytes comes next, or with
// SHCASM_DATA_REPEATS a count of items, an item's size and the item.
#define SHCASM_DATA_HAS_OFFSET 0x80
#define SHCASM_DATA_REPEATS 0x40
#define SHCASM_DATA_HEAD_BYTES (SHCASM_SYSROF_HEAD_BYTES + 1 + 4 + 1)

// End the record being built as the last of its group, and start none.
#define SHCASM_END_RECORD_GROUP()                                              \
    append_object_record_bytes(                                                \
        0, 0, SHCASM_SYSROF_TAG_END | SHCASM_SYSROF_GROUP_END)

// End the record of tag being built and leave its group open, so that what
// follows starts another record.
#define SHCASM_SPLIT_RECORD(tag)                                               \
    append_object_record_bytes(0, 0, (tag) | SHCASM_SYSROF_GROUP_END)

// Store the request's timestamp, "DD-Mon-YYYY hh:mm:ss", in the 12 bytes at out
// as the digits YYMMDDhhmmss.
#define SHCASM_TIMESTAMP_DIGITS 12
#define SHCASM_STORE_TIMESTAMP(out)                                            \
    do {                                                                       \
        (out)[0] = g_request->timestamp[9];                                    \
        (out)[1] = g_request->timestamp[10];                                   \
        month_name_to_digits((out) + 2, g_request->timestamp + 3);             \
        (out)[4] = g_request->timestamp[0];                                    \
        (out)[5] = g_request->timestamp[1];                                    \
        (out)[6] = g_request->timestamp[12];                                   \
        (out)[7] = g_request->timestamp[13];                                   \
        (out)[8] = g_request->timestamp[15];                                   \
        (out)[9] = g_request->timestamp[16];                                   \
        (out)[10] = g_request->timestamp[18];                                  \
        (out)[11] = g_request->timestamp[19];                                  \
    } while (0)

// Whether the request's source language is C, for the compiler's name.
#if SHC_RELEASE >= 5031
#define SHCASM_SOURCE_IS_C(req) ((req)->cpp_mode == 0)
#else
#define SHCASM_SOURCE_IS_C(req) ((req)->cpp_info == 0)
#endif

// The finished relocation entries that await a relocation record. Each buffer
// runs to its _end, with its _cursor at the next byte.
extern char *g_object_data_buffer;
extern char *g_object_data_cursor;
extern char *g_object_data_end;
// The relocation entry being built: its header, then its postfix
// expression.
extern char *g_object_expr_buffer;
extern char *g_object_expr_cursor;
extern char *g_object_expr_end;
// The tag append_object_record_bytes last took, GROUP_END bit and all.
extern int g_object_record_tag;
// 1 from flush_reloc_records until the next data record, which a section
// select record then precedes.
extern short g_object_need_section_select;

// The numbers the next import and the next export take, from 0.
extern int g_next_import_index;
extern int g_next_export_index;
// The runtime helpers imported, and the import number of each by its ID.
extern char g_runtime_routine_imported[SHCASM_RUNTIME_BITMAP_BYTES];
extern int g_runtime_routine_import_index[SHCASM_RUNTIME_INDEX_SLOTS];
// The helpers' names by ID, with null for an ID that has none.
extern char *g_runtime_routine_names[];

// The payload of the kind table record, with and without debug information. A
// byte of 0x80 marks each kind of record the file can hold.
extern char g_record_kind_table_dbg[];
extern char g_record_kind_table_nodbg[];
// Where the header records are built, before the counted strings that end
// them.
extern char g_module_header_record[0x1c];
extern char g_unit_record[8];
extern char g_section_record[0x10];
// The names the headers give the target and the compiler, "SH", and "C_SH" or
// "CPP_SH" by the source language.
extern char *g_arch_tag_sh;
extern char *g_object_language_tag_c;
extern char *g_object_language_tag_cpp;

extern char g_str_import_dir[];
extern char g_str_export_dir[];
#if SHC_RELEASE >= 5031 && SHC_RELEASE < 5103
// The names of the C++ initialization sections.
extern char g_str_data_init_prefix[];
extern char g_str_data_end_prefix[];
#endif

// sysrof_record_io.c

// Append len bytes at data to a record of tag. The record being built ends
// first if its own tag differs, or if g_object_record_break is 1. The ending
// marks it as the last of its group if the two tags differ in
// SHCASM_SYSROF_TAG_MASK. From R32 on, it also marks any record that ends
// before a relocation record. With a len of 0, the ending is all this does. A
// failed write ends the run with SHC_MSG_WRITE_FAILED.
//
// Bytes that overflow a record go on in the next. Data of 4 bytes or fewer
// moves to the next record whole. So does anything appended to a DEBUG_HEADER,
// SYMBOL, LINES, PROLOG or FILES record. An append to one of those must not
// pass the 252 bytes a record holds: it would never fit, and empty records
// would follow without end.
void SHC_CDECL append_object_record_bytes(const void *data,
                                          int len, int tag);

// Append value's low byte, its low word or all of it, big-endian, to a record
// of tag. Return the number of bytes appended.
int SHC_CDECL append_object_record_byte(int value, int tag);
int SHC_CDECL append_object_record_word(int value, int tag);
int SHC_CDECL append_object_record_long(int value, int tag);

// Append the byte, word or longword at value to a data record, as size_code is
// SHC_SIZE_BYTE, SHC_SIZE_WORD or SHC_SIZE_LONG. Return the number of bytes
// appended. Any other size_code appends nothing, and the original then returns
// an unset value. A native build returns 0.
int SHC_CDECL append_sized_value_to_data_record(const void *value,
                                                short size_code);
// The same for a SHCASM_SYSROF_REPEAT_DATA record, with value itself.
int SHC_CDECL append_sized_value_to_repeat_data_record(int value,
                                                       short size_code);

// Store the length and the checksum of the record being built, write the record
// and empty the buffer. With a tag of SHCASM_SYSROF_TAG_DATA it also stores the
// count of data bytes, moves the section's offset in g_section_object_offsets
// past them and adds the record's length to g_section_data_bytes. An empty
// buffer writes nothing. A failed write ends the run with
// SHC_MSG_WRITE_FAILED.
void SHC_CDECL finish_object_record(int tag);

// Return the checksum of the record being built: the complement of the sum of
// its bytes, whose low byte is the one that counts.
short SHC_CDECL compute_object_record_checksum(void);

// Start the entry of a relocation at offset in the current section, whose field
// is size bits wide: 8, 16 or 32. The entry starts with a byte of flags and the
// offset. Then each part of the field has a pair of bytes, its bit offset and
// its width. A big-endian field is one part. A little-endian one has a part for
// each byte, the top byte first, and bits 0x30 of the flags hold the number of
// parts less 1. Bit 0x04 of the flags is always set, and bits 0x03 are set
// unless rel is nonzero. The expression follows, through the functions below.
void SHC_CDECL append_reloc_entry_header(int offset, short size, int rel);

// Move len bytes at data, a finished entry, to g_object_data_buffer. If they
// don't fit, flush_reloc_records makes room first.
void SHC_CDECL append_reloc_record_bytes(const char *data, short len);

// Append len bytes at data to the relocation entry being built. A null data
// instead finishes the entry: it moves to g_object_data_buffer, and the next
// one can start. An entry that outgrows its buffer ends the run with
// SHCASM_MSG_EXPRESSION_OVERFLOW.
void SHC_CDECL append_reloc_expression_bytes(const char *data,
                                             short len);

// Append value's low byte, its low word or all of it, big-endian, to the
// relocation entry being built.
void SHC_CDECL append_reloc_expression_byte(int value);
void SHC_CDECL append_reloc_expression_word(int value);
void SHC_CDECL append_reloc_expression_long(int value);

// Append the finished relocation entries to a relocation record, forget them,
// and have the next data record select its section again. With no entry, a
// record of another tag still ends.
void SHC_CDECL flush_reloc_records(void);

// sysrof_headers.c. The header records and the symbols of sysrof_symbols.c
// describe an object file. For assembly source, each function that writes a
// header does nothing.

// Write the kind table record: g_record_kind_table_dbg if the request wants
// debug information, and otherwise g_record_kind_table_nodbg.
void SHC_CDECL emit_object_record_kind_table(void);

// Write the module header record: the byte order, the request's timestamp, the
// count of units, which is 1, the format's version "0200" and the target's
// fields, then the module's name and the target's.
void SHC_CDECL emit_object_module_header_record(void);

// Write the unit record: the counts of sections, imports and exports, the
// module's name, the compiler's and the timestamp that
// emit_object_module_header_record stored in g_module_header_record.
void SHC_CDECL emit_object_unit_record(void);

// End the record group being built, then write the section record for the kind
// of sec's data that kind names, SHCASM_CODE to SHCASM_BSS: its size, its
// alignment and its name. The first of these rules that holds gives the
// alignment.
//
// - From R26 on, -extra=asm's SHCASM_CODE_ALIGN32 aligns code to 32.
// - align16 aligns code to 16.
// - In R10, other kinds align to 8 in the sections whose names end in "$8".
// - From R03 on, a kind keeps an alignment of 8 or 32 that sec gives it. R01
//   does so for 32 alone.
// - From R26 to R01, other kinds align to 8 on the SH-4. R31 to R01 leave out
//   the sections D_INIT_ and D_END_.
// - Anything else aligns to 4.
void SHC_CDECL emit_section_definition_record(short kind, shc_cmn_section *sec);

// Create an SHC_AS_EXTERN_FUNCTION symbol for each runtime helper that
// g_runtime_routines_used marks. Import the helpers that no symbol of the
// stream has imported, and give the rest their import number.
void SHC_CDECL emit_runtime_routine_imports(void);

// Store the module's name at dst as a counted string. The name is the file name
// of the request's output_path, up to its first dot. dst needs room for
// SHCASM_FILE_NAME_SIZE bytes. A null output_path ends the run with
// SHCASM_MSG_PATH_MISSING.
void SHC_CDECL get_module_name(char *dst);

// Copy the string src to dst as a counted string, with no NUL. The count is the
// low byte of the length.
void SHC_CDECL copy_to_counted_string(char *dst, const char *src);

// Store the two digits of the month abbreviated at src, "Jan" to "Dec", in
// dst[0] and dst[1]. It reads only the letters that tell the months apart. A
// first letter that starts no month gives 12, and an 'M' without an 'a' stores
// nothing.
void SHC_CDECL month_name_to_digits(char *dst, const char *src);

// sysrof_symbols.c

// Add to g_import_symbol_count each external function, and each external object
// that memory holds, that the code refers to. Add each runtime helper that
// g_runtime_routines_used marks and none of those symbols names. Take 1 from
// g_export_symbol_count for each constant, data or BSS symbol of external
// linkage that a register holds, since emit_export_symbol leaves it out.
void SHC_CDECL count_import_and_export_symbols(void);

// Import the symbol numbered symbol_id. An object file gets an entry in its
// import record, and the symbol takes the next import number. Assembly source
// gets an .IMPORT line. An external object that a register holds needs neither.
//
// A symbol that names a runtime helper marks it in g_runtime_routine_imported
// with the next import number. Then a symbol the code doesn't refer to is left
// out as well, without taking that number.
void SHC_CDECL emit_import_symbol(int symbol_id);

// Export the symbol numbered symbol_id. An object file gets an entry in its
// export record, and the symbol takes the next export number. Assembly source
// gets an .EXPORT line. A constant, data or BSS symbol that a register holds
// needs neither.
void SHC_CDECL emit_export_symbol(int symbol_id);

// Store at out a section select record for the current kind of the current
// section, without its checksum, and set g_section_data_bytes to 0. Return the
// 6 bytes stored. For assembly source, store nothing and return 0.
int SHC_CDECL build_section_select_record(char *out);

#endif // SHCASM_SYSROF_H
