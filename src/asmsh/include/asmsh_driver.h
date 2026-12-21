// The driver: the run from the command line to the exit status
// (driver/main.c), the two passes (driver/passes.c), the end of the run
// (driver/finish.c), and the location counter (driver/location.c).
#ifndef ASMSH_DRIVER_H
#define ASMSH_DRIVER_H

#include "asmsh_types.h"

// Assemble: parse the command line, run the first pass and the second,
// finish the listing and the files, and exit. The status is 2 if the run
// reported an error, or under ABORT=WARNING a warning, and else 0. A fatal
// error exits with 4 from where it is reported.
void SHC_CDECL asmsh_driver(int argc, char **argv);

// Set the state the first pass starts from: no sections but the initial
// one, which is made current, no includes, no symbols of the .DWF file,
// the listing's settings as the command line gave them, and the first
// input to read.
void SHC_CDECL initialize_pass(void);

// Run the first pass: read each statement, define its label, assemble its
// instruction or run its directive, and queue what the second pass needs,
// until .END. In a branch that a conditional skips, only .END, .AIF,
// .AIFDEF, .AELIF, .AELSE and .AENDI run, and any other statement is only
// read.
//
// An instruction or a data directive in a STACK section reports
// ASMSH_ILLEGAL_INSTRUCTION_IN_STACK_SECTION and is dropped, and one in a
// DUMMY section ASMSH_ILLEGAL_INSTRUCTION_IN_DUMMY_SECTION. A label that
// is a register's name reports ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201,
// and one defined before ASMSH_MULTIPLE_SYMBOLS. A label on a macro
// processor's directive other than .ASSIGNA and .ASSIGNC reports
// ASMSH_ILLEGAL_SYMBOL_DEFINITION_850. A mnemonic that no table has
// assembles as a NOP.
void SHC_CDECL run_first_pass(void);

// Report an instruction at an odd address, ASMSH_ILLEGAL_ADDRESS, once a
// section. STACK and DUMMY sections are passed over, and so is a section
// aligned to less than 2 that LOCATE didn't place.
void SHC_CDECL check_instruction_alignment(void);

// Go from the first pass to the second: close the files left open, settle
// each symbol as an export, an import or neither and number the imports,
// write the object file's first records, and reset the pass's state, with
// each section's end back at its base. More than 65535 imports report
// ASMSH_IMPORT_SYMBOL_OVERFLOW, and as many exports
// ASMSH_EXPORT_SYMBOL_OVERFLOW. A failed close reports
// ASMSH_SOURCE_FILE_INPUT_ERROR. With nested include files still open,
// only the innermost is closed.
void SHC_CDECL begin_second_pass(void);

// Run the second pass: act on each packet of the queue until .END.
// TAG_OPERANDS encodes an instruction, TAG_DIRECTIVE runs a directive's
// second-pass handler, TAG_DSP writes a DSP statement's code, TAG_POOL a
// literal pool and TAG_REPEAT a REPEAT's instructions. TAG_LISTING lists
// the statement those packets came from, with the TAG_MARKS packets after
// it, and moves the location past it.
void SHC_CDECL run_second_pass(void);

// Finish the run: print the totals of errors and warnings, the cross
// reference and the section list, finish the object file, remove it and
// any .DWF file after an error, or after a warning under ABORT=WARNING,
// and close the files. A run that keeps its object file, with SYSROF's
// debug information, writes the .DWI file. SECRET_OPTION=OBJECT keeps
// the object file. In a run with object output and debug information, a
// source file whose path was too long to keep counts as a warning, and
// prints g_truncation_warning with the path. A failed close or remove
// reports its file's error.
void SHC_CDECL finish_assembly(void);
extern const char g_truncation_warning[];

// Add the statement's size to the location. In the second pass, a
// statement that takes the location past 32 bits reports
// ASMSH_LOCATION_COUNTER_OVERFLOW, and so does every later one with a size,
// since the location's high word stays set. A statement that takes it to
// 2^32 exactly reports only in a section whose base's low word is 0.
void SHC_CDECL advance_location(void);

// Add right to left. Return 1 if left's high word was not 0, or if the
// low words carried, and else 0.
int SHC_CDECL add_location(asmsh_value *left,
                           const asmsh_value *right);

#endif // ASMSH_DRIVER_H
