// SHCGEN's run: shcgen_main loads the request and opens the stage's files,
// writes the static data, generates each function in ILB's order, and finishes
// the files and the request for the next stage.
#ifndef SHCGEN_DRIVER_H
#define SHCGEN_DRIVER_H

#include "shcgen_state.h"

// Generate code for the ILB stream: a FILE node, then functions and file-level
// inline assembly up to E_FILE. Every function first gets a zeroed entry in
// g_aux_records, and the node pool is allocated. Section 1 becomes
// g_current_section, and its PROGRAM record goes out before any code. After
// E_FILE come ASA's END_CODE record and its global records.
//
// A read that gives no node reports SHCGEN_MSG_READ_FAILED, and a failed
// allocation SHCGEN_MSG_NO_MEMORY. Either ends the run. A stream that ends
// before E_FILE gives SHCGEN_ILB_EOF, which the loop dereferences.
void SHC_CDECL generate_ilb_stream(void);

// Run SHCGEN on the request at argv[1], and exit as finish_stage_and_exit does.
// It doesn't return. Before R01 it prints its banner first.
void SHC_CDECL shcgen_main(int argc, char **argv);

// alloc_node's handler for an empty node pool: report SHCGEN_MSG_NO_MEMORY,
// which ends the run.
void SHC_CDECL report_node_pool_exhausted(void);

// Without optimization, write the .lit byte that keeps the last pool. Store
// the request at request_path, write ASA's LABEL_COUNT record, close the
// stage's files and exit with twice g_message_severity plus one, which is 1
// for a run without a message. It doesn't return.
void SHC_CDECL finish_stage_and_exit(char *request_path);

// Load the request at request_path into g_request and g_stage_request, clear
// g_used_routine_bits, and open the files the request names. The OFA and
// literal files are open only without optimization, the REG file only with it,
// and the DB2 file only under debug_enabled.
//
// Labels and symbols share one 16-bit number space: SHCGEN_SYMBOL_BIAS
// reserved numbers, then SYM's symbols. label_count moves past both, so new
// labels follow. Too many symbols reports SHCGEN_MSG_TOO_MANY_SYMBOLS and a
// failed open SHCGEN_MSG_OPEN_FAILED. Either ends the run.
void SHC_CDECL
load_request_and_open_stage_files(const char *request_path);

#endif // SHCGEN_DRIVER_H
