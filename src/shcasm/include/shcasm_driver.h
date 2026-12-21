// The stage's entry point, and the pass that writes its output.
#ifndef SHCASM_DRIVER_H
#define SHCASM_DRIVER_H

#include "shcasm_types.h"

// The stream's first record, which selects the first section.
extern shcasm_inst_record g_initial_backend_record;
extern char g_str_dot_end[];
extern char g_str_rb_backend[];
extern char g_str_rb_lit[];
extern char g_str_rb_src[];
extern char g_str_rb_text[];

// Assemble the request in the .cmn file argv[1], and exit with its status. The
// symbol stream is .asa or .asb, as SHCASM_FORCE_ASA and SHCASM_FORCE_ASB in
// extra_back say, or by optimize where they say nothing. The request is
// written back and the temporary files deleted before the exit. argc is
// unused.
void SHC_CDECL shcasm_main(int argc, char **argv);

// Store the counts of written labels, imports and exports in the request, free
// each section's shcasm_section_obj, and write the request to the .cmn file at
// path.
void SHC_CDECL store_request_record_updates(const char *path);

// Write the module to the object file or the assembly source, as code_mode
// says, with a listing if list_flags asks for one. Number and define the
// sections that hold anything, write the imports and exports, and then the
// code and data. A module without any takes only an .END line in assembly
// source. A stream that can't be opened reports SHC_MSG_OPEN_FAILED and
// exits.
void SHC_CDECL run_assembler_passes(void);

#endif // SHCASM_DRIVER_H
