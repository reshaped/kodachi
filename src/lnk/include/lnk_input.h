// The inputs: their records (input/objects.c), their imports and exports
// (input/symbols.c), and the CPU file (input/cpu_file.c).
#ifndef LNK_INPUT_H
#define LNK_INPUT_H

#include "lnk_crt.h"
#include "lnk_types.h"

// The input process_inputs is reading: its index in g_input_table, its path's
// string offset and its current module.
typedef struct lnk_rof_input {
    int index, name, module;
} lnk_rof_input;

// The target that the first input's attribute record describes. The CPU
// file's header must match it.
extern unsigned int g_cpu_code, g_cpu_flag, g_cpu_variant;

// The bank field's width in bits and the bank's shift, from the first
// input's attributes. The CPU file must match them.
extern int g_bank_width, g_bank_shift;

// A bit for each object format seen: 1 for format 0, 2 for 1 and 4 for 2.
extern int g_rof_formats;

// The extensions sidecar_path appends, by its kind.
#define SIDECAR_OBJ 0
#define SIDECAR_REL 1
#define SIDECAR_CTR 2
#define SIDECAR_DWF 3
#define SIDECAR_RCT 4
#define SIDECAR_LCT 5
extern const char g_sidecar_extensions[][5];

// Valid only while process_inputs runs.
extern lnk_rof_input *g_rof_input;

// The compilers a module record may name as its producer, and each one's
// language.
#define PRODUCER_COUNT 16
extern const lnk_producer g_producers[PRODUCER_COUNT];

// The modules the output's attribute record counts: those
// number_rof_modules numbers, or 1 for a SYSROF+ file. Then the first
// input's revision and two counted names, which the output's attributes
// copy.
extern short g_output_modules, g_rof_revision;
extern int g_rof_name1, g_rof_name2;

// The current module's .DWF debug file path. read_rof_module copies it into the
// string table for the module's g_index_modules entry.
extern char g_module_debug_path[4104];

// An input's index file, its object path and its .DWF debug file path.
extern char g_sidecar_path[], g_object_path[], g_debug_path[];

// resolve_input_path's current directory, its joined path, and its cursor. A
// path and its directory may come to PATH_BYTES together.
#define PATH_BYTES 4096
extern char g_path_directory[PATH_BYTES], g_path_buffer[], *g_path_pos;

// Read count inputs of g_input_table from start: their modules, sections and
// symbols. A failure reports its message for the input and exits.
void SHC_CDECL process_inputs(int start, int count);

// Read the input's first record, its KIND_TABLE_RECORD, into g_library_data.
// A failed read reports its error for the input, and another type
// LNK_ILLEGAL_FILE_FORMAT, and each report exits.
void SHC_CDECL read_rof_header(void);

// Read the input's ATTRIBUTE_RECORD into its g_input_table entry.
// Return the input's module count.
//
// The first input sets the link's target: its version, CPU, banked
// addressing, widths and names. A file type of ATTRIBUTE_FILE_TYPE_RCT
// or ATTRIBUTE_FILE_TYPE_DWF sets *debug to DEBUG_FROM_RCT or DEBUG_FROM_DWF.
// Another type leaves *debug as it was. Any input whose file type's byte has
// bit ATTRIBUTE_LITTLE_ENDIAN_SHIFT set asks for little-endian ELF output. A 1
// at ATTRIBUTE_HAS_ENTRY_OFFSET gives the input an entry point. The next
// record, past an ATTRIBUTE_EXTRA_RECORD, is left in g_library_data.
//
// On failure, report the error and exit. For the record checks, report
// the first error that applies:
//   File type 0: LNK_ABSOLUTE_INPUT.
//   Module count 0: LNK_ILLEGAL_RECORD_FORMAT.
//   Failed read: the read's own error.
//   Wrong record type: LNK_ILLEGAL_FILE_FORMAT.
//
// A later input whose version differs from the target's reports
// LNK_FORMAT_VERSION_MISMATCH. A difference in its CPU, banked addressing,
// field width or address width reports LNK_CPU_TYPE_MISMATCH. Under banked
// addresses, a different bank width does too. A different bank shift under
// banked addresses reports LNK_ILLEGAL_FILE_FORMAT.
int SHC_CDECL read_rof_attributes(int *debug);

// Where read_rof_module finds a module's debug file. An object's attribute
// record gives DEBUG_FROM_RCT or DEBUG_FROM_DWF. process_inputs gives a library
// member DEBUG_FROM_LCT, or DEBUG_NONE when no .LCT lies beside its library.
// An object whose .RCT doesn't open gets DEBUG_NONE too.
#define DEBUG_FROM_RCT 1
#define DEBUG_FROM_DWF 2
#define DEBUG_FROM_LCT 3
#define DEBUG_NONE 4

// Read the MODULE_RECORD in g_library_data into a new g_module_table entry.
// Append it to the current input's chain. format is rof_format's, and debug
// says where the module's debug file lies. path is the input's path, beside
// which a DEBUG_FROM_DWF module's .DWF file lies. Apply the module RENAME and
// DELETE commands from g_saved_edit_count on. Drop the module if DELETE names
// it, or, outside an EXCHANGE file, if it duplicates a linked module. Return
// nonzero for a dropped module, which gives up the link's entry point if it
// held it. Then read the next record, and the files it names if it is a
// DEPENDENCY_RECORD. A bad record reports its code and exits, and a .DWF path
// over PATH_BYTES bytes LNK_PROGRAM_ERROR.
int SHC_CDECL read_rof_module(int format, int debug,
                              const char *path);

// Return the language of the producer whose counted name is at name, or 0.
short SHC_CDECL rof_language(const char *name);

// Mark module out of the link, with the counts from its header record.
void SHC_CDECL skip_rof_module(lnk_module *module);

// Make the section header record in g_library_data a new input section. It goes
// at the end of the chain of the module being read. number is its position in
// that chain. The record's first data byte, times 256, is relative. The bank
// follows when addresses are banked. Then come the address, size and alignment,
// three attribute bytes and the counted name. An absolute section, relative 0,
// keeps its address, and any other gets 0. The section starts in no output and
// with no ROM copy. The next record is read, and the one after it too if it is
// a SECTION_EXTRA_RECORD. A record of another type than SECTION_HEADER_RECORD,
// or a failed read, goes to rof_input_error, which exits.
void SHC_CDECL read_rof_section_header(int number);

// Copy the counted name at *cursor to the string table, with its length byte
// and a terminator. Step past it, and return its offset. A length byte of
// 255 wraps the count copied to 0. Then read_rof_name stores only a
// terminator and leaves *cursor where it was.
int SHC_CDECL read_rof_name(const unsigned char **cursor);

// Cut the counted name at string offset name to NAME_LIMIT bytes, reporting
// LNK_IDENTIFIER_TOO_LONG when it was longer.
void SHC_CDECL limit_rof_name(int name);

// Report code for the input being read, and exit.
void SHC_CDECL rof_input_error(int code);

// Read a big-endian field of g_field_width bytes from *src into *value, and
// advance *src past it. A width other than 2 reads 4 bytes.
void SHC_CDECL read_field(const unsigned char **src,
                          unsigned int *value);

// Return the format of the kind table in g_library_data. It is 0 with
// dependency records, 1 with debug records but no dependency records, and 2
// with neither. Also OR (1 << format) into g_rof_formats.
int SHC_CDECL rof_format(void);

// Copy src to dest, cut it at its last '.' past its first byte, and append
// kind's extension. A '.' in a directory name counts too.
void SHC_CDECL sidecar_path(const char *src, char *dest,
                            int kind);

// Pack the twelve digits YYMMDDhhmmss at text into the PACKED_DATE_SIZE bytes
// at date.
void SHC_CDECL parse_rof_date(const char *text,
                              unsigned char *date);

// Write path into out as an absolute path. A path without a drive takes the
// current one. A path not from its drive's root starts in that drive's
// current directory. An empty path is fatal. So is one that comes to over
// PATH_BYTES with its directory. A root path without a drive counts the
// drive's 2 bytes instead. The originals copy a path with a drive and a root
// unmeasured. The native build makes one over PATH_BYTES fatal.
// Each \.\ becomes one backslash, and a trailing \. or \.. stays.
// Each \..\ cuts back to the last backslash copied that no dot follows. So a
// run of .. drops only one component. A .. after a component that starts
// with a dot drops two. A .. with no such backslash before it sends the rest
// of the copy into g_path_buffer. out keeps the bytes through the backslash
// before that .., unterminated.
void SHC_CDECL resolve_input_path(const char *path, char *out);

// The import or export name being read, as a counted string.
extern char g_rof_symbol_name[];

// Read module's import record into g_import_table, an entry per import. An
// unknown name gets a new symbol. Each import's symbol takes SYMBOL_REFERENCED
// and SYMBOL_IMPORTED_HERE. Then read the next record. Return 0,
// LNK_CANNOT_READ, read_import's error, or LNK_ILLEGAL_FILE_FORMAT for a bad
// record or a name module imports twice. A name over NAME_LIMIT bytes is cut,
// with LNK_IDENTIFIER_TOO_LONG.
int SHC_CDECL read_rof_imports(int module);

// Read module's export record into g_export_table, one slot per export, from
// module's first_export on. Each export's symbol takes module, the export's
// section and kind, and its offset or constant. A name already defined keeps
// its first definition in its slot, and the export becomes a new symbol at
// the end of the name's chain, not marked defined. Otherwise the chain's last
// symbol takes the export. An export that DELETE drops takes no slot. Then
// read the next record. Return 0, LNK_CANNOT_READ, read_export's error, or
// LNK_ILLEGAL_FILE_FORMAT for a bad record. A name over NAME_LIMIT bytes is
// cut, and reports LNK_IDENTIFIER_TOO_LONG. The native build also returns
// LNK_ILLEGAL_FILE_FORMAT for a constant over 7 bytes.
int SHC_CDECL read_rof_exports(int module);

// Mark the imports that each live module's relocations use. The input's
// section records are read from the selection in g_library_data. A
// selection's module number counts from first, the input's first module.
// Stop at the debug or end record, and leave it in g_library_data. Return
// 0, read_record's or mark_rof_imports's error, or LNK_ILLEGAL_FILE_FORMAT
// for another record or one out of order. Data must follow a selection or
// data, and only data, the debug record or the end record may follow a
// selection.
int SHC_CDECL scan_rof_relocations(int first);

// Set used on each of module's imports that an expression in the relocation
// record in g_library_data names. Return 0, or LNK_ILLEGAL_FILE_FORMAT for a
// byte that is no operand type or operator. The native build also returns it
// where an entry overruns the record or its own length. It does the same for an
// import module doesn't have. The originals read on, past the record or the
// module's imports.
int SHC_CDECL mark_rof_imports(lnk_module *module);

// Read records up to the first that is neither data nor a relocation, and
// leave it in g_library_data. Return 0, or read_record's error.
int SHC_CDECL skip_section_records(void);

// The CPU file the CPU command names.
extern lnk_stream *g_cpu_file;

// Read the header of g_cpu_file and check it against the target. Return 0,
// LNK_ILLEGAL_CPU_FILE for a bad "CPUI" magic or a short file,
// LNK_CONFLICTING_DEVICE for another target, or LNK_CANNOT_READ for a read
// error. R10 also accepts six zero bytes after the magic.
int SHC_CDECL read_cpu_header(void);

// Append g_cpu_file's ranges to g_cpu_record_table. Return 0,
// LNK_ILLEGAL_CPU_FILE for a short file or an unknown kind, or
// LNK_CANNOT_READ for a read error. An unknown kind takes this call's entries
// back out. A short read leaves them in, those from it on unset.
int SHC_CDECL read_cpu_records(void);

#endif // LNK_INPUT_H
