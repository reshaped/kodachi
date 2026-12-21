// A run turns a source file into tokens or preprocessed text.
// driver/main.c manages the run's state and its phases from request to exit.
// platform/files.c buffers the outputs. output/token_stream.c handles
// diagnostics by file name and by file tag.
#ifndef SHCPREP_DRIVER_H
#define SHCPREP_DRIVER_H

#include "shcprep_types.h"

// The request named by argv[1]. This pointer stays null until
// read_cmn_file returns.
extern shc_cmn_info *g_cmn_info;
// finish_and_exit advances this copy of argv to the request path.
extern char **g_saved_argv;

// g_phase_state selects the cleanup to perform on exit. The request's
// phase_mode stays SHC_CMN_PREP throughout.
#define SHCPREP_INITIALIZING 0
#define SHCPREP_SCANNING 1
#define SHCPREP_FINISHING 2
#define SHCPREP_EXITING 4

extern int g_phase_state;
// Startup sets this to 1. No code reads it.
extern short g_started;
// The token loop and the scan for an inline_asm body share this count.
extern int g_brace_depth;

// The request's extra_frt mask controls tracing. The number parser tests
// only its low byte. Listing a source line temporarily clears the mask.
#define SHCPREP_DEBUG_TOKENS 0x08
#define SHCPREP_DEBUG_NEW_MACRO 0x10
#define SHCPREP_DEBUG_TRACE_WRITES 0x20

extern int g_debug_flags;
extern char g_str_empty[];
extern char g_str_newline[];

// Each location pairs a line number with a file tag from the request.
// cur is the last 'r' record in the token file. pending belongs to the
// first literal in a run of adjacent strings. saved locates the macro
// name whose expansion is being scanned.
typedef struct shcprep_line_tracker {
    unsigned short cur_line;
    short cur_file;
    unsigned short pending_line;
    short pending_file;
    unsigned short saved_line;
    short saved_file;
    short has_saved;
    short reserved_0e;
} shcprep_line_tracker;

extern shcprep_line_tracker g_line_tracker_obj;
extern shcprep_line_tracker *g_line_tracker;

// Each output owns a buffer. init_preprocessor sets its stream pointer
// just before opening the file. A failed open leaves fp null.
extern shcprep_stream g_tkn_stream_obj;
extern shcprep_stream *g_tkn_stream;
extern shcprep_stream g_id_stream_obj;
extern shcprep_stream *g_id_stream;
extern shcprep_stream g_pp_stream_obj;
extern shcprep_stream *g_pp_stream;
extern shcprep_stream g_list_stream_obj;
extern shcprep_stream *g_list_stream;
extern shcprep_stream g_xref_stream_obj;
extern shcprep_stream *g_xref_stream;
#if SHC_RELEASE >= 5031
// The .dwi file holds the DISP records.
extern shcprep_stream g_disp_stream_obj;
extern shcprep_stream *g_disp_stream;
#endif
// For assembly output the .asl file holds #pragma asm blocks and the
// bodies of inline_asm functions.
extern shcprep_stream g_asm_stream_obj;
extern shcprep_stream *g_asm_stream;

// Preprocess the source named in the .cmn file at argv[1]. Before R01,
// print the phase banner first. End the run through finish_and_exit.
//
// The status is SHC_STAGE_STATUS_ERROR if err_count is nonzero, or if no
// line reached the scanner and the source had no assembly block.
// Otherwise it is SHC_STAGE_STATUS_WARNING if warn_count is nonzero, and
// 0 if not. A blank line reaches the scanner. Directives, skipped lines
// and lines with only a // comment do not.
//
// With no token and no assembly block, both modes report
// SHCPREP_MSG_EMPTY_SOURCE. Only -preprocessor adds source diagnostics
// to the counts. A token run puts them in the token file.
void SHC_CDECL shcprep_main(int argc, char **argv);

// Read the request at argv[1]. Even a C request needs the cpp_info
// block. Reset the symbol count and file tags, open the requested
// outputs and install the keywords and predefined macros. A token run
// opens the token and ID files. A -preprocessor run opens the text file.
// With SHC_LIST_OBJECT, start a fresh intermediate listing from R04 on,
// and append to it before R04.
//
// Return 0 with the first line ready to scan, or -1 if the source ended
// first. An open failure reports SHCPREP_MSG_SOURCE_OPEN_FAILED for the
// source or SHC_MSG_OPEN_FAILED for an output and calls finish_and_exit
// with SHC_STAGE_STATUS_FATAL. The original tries to report a failed
// token open through that stream, whose flush fails and reports again
// without end. Cleanup assumes every requested listing, browser and
// DISP stream pointer is set. The native build sends a failed token
// open to the message file and skips outputs that never opened.
short SHC_CDECL init_preprocessor(int argc, char **argv);

// Scan through end of input. Both modes intern identifiers. A token run
// writes each identifier as a reference to its ID. At brace depth zero,
// an inline_asm name followed by '(' starts a check for a function body.
// Any other following token stays current for the next iteration.
void SHC_CDECL run_preprocessor(void);

// Before writing a token, emit an 'r' record if the line or file changed.
// A string takes the pending location, even inside a macro. The first
// token other than a string in an expansion consumes the saved location
// of the macro name. An empty expansion clears has_saved itself.
void SHC_CDECL sync_line_marker(void);

// Flush and close the requested outputs. Only SHCPREP_FINISHING reports
// an unterminated conditional first. A failed close reports
// SHC_MSG_CLOSE_FAILED and ends the run with SHC_STAGE_STATUS_FATAL.
// The native build sends a close error to the message file. Both
// arguments are unused.
void SHC_CDECL cleanup_preprocessor(int argc, char **argv);

// End the process with SHC_STAGE_EXIT_CODE(status). Set SHCPREP_EXITING
// before cleanup so a second call exits at once with its own status.
//
// During initialization, close the listing, cross-reference, DISP and
// ID files and rewrite the request if one was read. The original deletes
// the temporary files first, leaving the writer a closed stream for any
// trailing bytes. The native build's writer copies them before deletion.
//
// During scanning, save the current file's line number as source_lines,
// finish the expansion listing and close the outputs before rewriting.
// On normal completion the outputs are already closed. Rewrite the
// request before deleting the temporary files so its trailing bytes
// survive.
void SHC_CDECL finish_and_exit(int status);

extern char g_fmt_buf_write[];
extern char g_fmt_buf_pdb_ntb[];
extern char g_fmt_buflsh[];

// Append len bytes from data. A full buffer waits for the next byte or
// an explicit flush. With SHCPREP_DEBUG_TRACE_WRITES the stream stays
// unchanged. The trace treats stream->fp as a string and dumps the bytes.
void SHC_CDECL buf_write(shcprep_stream *stream, const void *data,
                         int len);

// Write the pending bytes and reset pos. A failed write reports
// SHC_MSG_WRITE_FAILED at line zero of the source and calls
// finish_and_exit with SHC_STAGE_STATUS_FATAL. The original reports a
// token write failure through the same stream. The native build
// discards the failed buffer and reports it in the message file.
// SHCPREP_DEBUG_TRACE_WRITES prints a marker and leaves pos alone.
void SHC_CDECL buf_flush(shcprep_stream *stream);

#define SHCPREP_DIAG_ARG_LIMIT 512

// With -preprocessor, pass the message to append_message. Otherwise
// write an 'e' record with code, line, file tag, argument length and
// argument. A null file selects the first tag. No match gives tag zero.
// A null arg gives length zero. An empty string gives length one and
// a NUL, which the original stores back into arg too. The writer
// converts the length to a signed short before limiting it to
// SHCPREP_DIAG_ARG_LIMIT bytes.
void SHC_CDECL emit_diag_by_file_name(const char *file, int line,
                                      int code, const char *arg);

// "*******" stands in for a file tag missing from the request.
extern char g_str_unknown_file[];

// Before R31, discard information messages without looking up file_id
// unless message_all is set. Pass the first name tagged file_id to
// emit_diag_by_file_name along with line, code and the optional argument.
// For an unknown tag, report SHCPREP_MSG_UNKNOWN_FILE_ID at the same
// line without an argument and end the run with SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL emit_diag_by_file_id(int file_id, int line,
                                    int code, const char *arg);

// Initialization clears the tracker in four 32-bit words.
SHC_STATIC_ASSERT(sizeof(shcprep_line_tracker) == 0x10 &&
                      SHC_OFFSETOF(shcprep_line_tracker, has_saved) == 0x0c,
                  shcprep_line_tracker_layout);

#endif // SHCPREP_DRIVER_H
