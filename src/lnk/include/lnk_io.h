// Diagnostics, and the names and copies of the linker's staged files.
#ifndef LNK_IO_H
#define LNK_IO_H

#include "lnk_crt.h"

// The format report_error prints for each code. A code is the message's index
// here, not the number it prints: LNK_CANNOT_OPEN prints 302.
#define LNK_MESSAGE_COUNT 106
extern const char *g_messages[LNK_MESSAGE_COUNT];

// The codes of the notices an edit prints, which have no number.
#define LNK_REPLACED 1
#define LNK_RENAMED 2
#define LNK_DELETED 3
#define LNK_DUPLICATE_UNIT 4
#define LNK_CANNOT_DEFINE 5
#define LNK_CANNOT_RENAME 6
#define LNK_CANNOT_DELETE 7
#define LNK_CANNOT_REPLACE 8

// The codes of warnings, which print 101 to 128.
#define LNK_DUPLICATE_OPTION 18
#define LNK_IDENTIFIER_TOO_LONG 19
#define LNK_CANNOT_SET_ENTRY 20
#define LNK_DUPLICATE_SYMBOL 21
#define LNK_UNDEFINED_SYMBOL 22
#define LNK_REDEFINED_SYMBOL 23
#define LNK_ATTRIBUTE_MISMATCH 24
#define LNK_RELOCATION_OVERFLOW 25
#define LNK_ENTRY_REDEFINED 26
#define LNK_SECTION_CROSSES_PAGE 27
#define LNK_DUPLICATE_SECTION_NAME 28
#define LNK_ILLEGAL_CPU_FILE 29
#define LNK_CONFLICTING_DEVICE 30
#define LNK_SECTION_SPANS_AREAS 31
#define LNK_INACCESSIBLE_RANGE 32
#define LNK_INVALID_CPU_OPTION 33
#define LNK_ADDRESS_SPACE_DUPLICATE 34
#define LNK_INVALID_UDF_OPTION 35
#define LNK_ODD_RELOCATION 36
#define LNK_NO_START_ADDRESS 37
#define LNK_SECTION_NOT_FOUND 38
#define LNK_LINE_TOO_LONG 39
#define LNK_TOO_MANY_DIRECTORIES 40
#define LNK_NO_DEBUG_INFORMATION 41
#define LNK_FSYMBOL_TOO_LONG 42
#define LNK_EXTERNAL_SYMBOL_ZERO 43
#define LNK_ILLEGAL_REFERENCE 44

// The codes of errors, which print 201 to 222.
#define LNK_ILLEGAL_SUBCOMMAND 46
#define LNK_SYNTAX_ERROR 47
#define LNK_SUBCOMMAND_TOO_LONG 48
#define LNK_ILLEGAL_SEQUENCE 49
#define LNK_ILLEGAL_SECTION_NAME 50
#define LNK_ILLEGAL_SYMBOL_NAME 51
#define LNK_CANNOT_DELETE_SYMBOL 52
#define LNK_TOO_MANY_INPUTS 53
#define LNK_FILE_NOT_FOUND 54
#define LNK_UNIT_NOT_FOUND 55
#define LNK_MODULE_NOT_FOUND 56
#define LNK_DUPLICATE_START 57
#define LNK_ILLEGAL_MODULE_NAME 58
#define LNK_PAGE_EXCEEDED 59
#define LNK_NESTED_SUBCOMMAND 60
#define LNK_DUPLICATE_SECTION 61
#define LNK_INVALID_ADDRESS 62
#define LNK_TOO_MANY_ROMS 63
#define LNK_NO_ABSOLUTE_MODULE 64
#define LNK_RELOCATION_DIVIDES_BY_ZERO 65

// The codes of fatal errors, which print 301 to 340. A staged file is
// the messages' internal file.
#define LNK_ILLEGAL_PARAMETER 69
#define LNK_CANNOT_OPEN 70
#define LNK_CANNOT_READ 71
#define LNK_CANNOT_WRITE 72
#define LNK_CANNOT_CLOSE 73
#define LNK_ILLEGAL_FILE_FORMAT 74
#define LNK_ILLEGAL_RECORD_FORMAT 75
#define LNK_SECTION_OVERFLOW 76
#define LNK_ADDRESS_OVERFLOW 77
#define LNK_MEMORY_OVERFLOW 78
#define LNK_PROGRAM_ERROR 79
#define LNK_ILLEGAL_START_ALIGNMENT 80
#define LNK_START_SECTION_NOT_FOUND 81
#define LNK_AUTOPAGE_WITHOUT_PAGES 84
#define LNK_PAGE_OVERFLOW 86
#define LNK_PAGE_WITHOUT_PAGES 87
#define LNK_ROM_SECTION_MISSING 88
#define LNK_ROM_SECTION_EXISTS 89
#define LNK_ILLEGAL_START_SECTION 90
#define LNK_CANNOT_READ_COMMAND 91
#define LNK_SYMBOL_OVERFLOW 92
#define LNK_ILLEGAL_ROM_SECTION 93
#define LNK_INVALID_MEMORY_MAP 94
#define LNK_ABSOLUTE_INPUT 95
#define LNK_FORMAT_VERSION_MISMATCH 96
#define LNK_CPU_TYPE_MISMATCH 97
#define LNK_CANNOT_OPEN_STAGED 98
#define LNK_CANNOT_CLOSE_STAGED 99
#define LNK_CANNOT_DELETE_STAGED 100
#define LNK_CANNOT_WRITE_STAGED 101
#define LNK_CANNOT_READ_STAGED 102
#define LNK_DUPLICATE_PAGE_START 103
#define LNK_TOO_MANY_UNITS 104
#define LNK_TOO_MANY_SECTIONS 105

// The linker's exit status: 0, or 1 once an error or ABORT sets it.
extern int g_abort_requested;

// The last code report_error recorded, or 0 since initialize_tables. Once
// it holds LNK_MEMORY_OVERFLOW, report_error prints and records no later
// code. In the native build, report_error does the same with a code past
// g_messages.
extern int g_last_error;

// Print g_messages[code], formatted with up to three strings, and store the
// text for the log. An error's code, from LNK_ILLEGAL_SUBCOMMAND on, sets
// g_abort_requested. LNK_UNDEFINED_SYMBOL is silent under NOUDF in
// relocatable form. Every report after LNK_MEMORY_OVERFLOW is silent. The
// stored copy follows the command line in g_invocation_table until
// g_interactive is set. From then on it goes in g_subcommand_table, as a line
// of kind -1.
void SHC_CDECL report_error(int code, const char *first,
                            const char *second,
                            const char *third);

// What open_libraries and resolve_definitions return once they have reported
// an error, for their caller to exit.
#define LNK_FAILURE_REPORTED 41

// Report code for name, second and third. With special 1, name prints
// demangled if it demangles.
void SHC_CDECL symbol_error(int code, const char *name,
                            const char *second, const char *third,
                            short special);

// Report code for first, second and third. With special 1, first and second
// print demangled if they demangle. Running out of memory reports
// LNK_MEMORY_OVERFLOW and exits.
void SHC_CDECL symbol_pair_error(int code, const char *first,
                                 const char *second,
                                 const char *third, short special);

// g_length_format is "%d". temp_basename prints the process ID with it,
// output_fsymbol a year, and the mangler a name's length. g_pid_format is
// "LNK%05d" and g_suffix_format "LNK%s", the two forms of a staged file's base
// name.
extern const char g_length_format[], g_pid_format[], g_suffix_format[];

// Write "LNK", the process ID's last five digits and extension into out.
void SHC_CDECL temp_basename(char *out, const char *extension);

// Store the directory part of the path at string offset id, followed by name.
// The directory ends at the last backslash or colon. Return the new string's
// offset. Nothing checks that the string and its terminator fit the
// STRING_BLOCK bytes reserved for them.
int SHC_CDECL temp_beside_output(const char *name, int id);

// Store dir, a backslash unless dir ends in one, and name. Return the new
// string's offset. Nothing checks that the string and its terminator fit the
// STRING_BLOCK bytes reserved for them. With an empty dir, the originals test
// the byte before the reservation for that backslash. The native build stores
// name alone.
int SHC_CDECL temp_in_directory(const char *dir,
                                const char *name);

// Copy src's bytes to dest until src's flags show end of file. Nothing else
// is tested, so a read error does not end the copy.
void SHC_CDECL copy_temp_file(lnk_stream *src, void *dest);

#endif // LNK_IO_H
