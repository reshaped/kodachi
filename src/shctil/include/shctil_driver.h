// SHCTIL's run and the request it has. The run moves the finished files,
// deletes the intermediate ones and writes the object status line. It keeps
// the error log and makes the fatal reports. The run's functions are in
// driver/trailer_main.c, driver/finalize.inc and r32/finalize.c.
#ifndef SHCTIL_DRIVER_H
#define SHCTIL_DRIVER_H

#include "shctil_crt.h"

// The request, as shctil_main got it from read_cmn_file, and null until
// then.
extern shc_cmn_info *g_til_info;
// The response file's arguments. emit_command_parameters prints them from
// SHC_FIRST_COMMAND_ARG on, and nothing reads the count.
extern int g_saved_argc;
extern char **g_saved_argv;
// 1 when the driver's word says every stage ran and the request has a
// source file's tag. emit_object_status_line reports an object only then.
extern int g_all_stages_ran;

// Run the trailer stage and exit with SHCTIL_EXIT_OK. The process's
// arguments name a response file, and that file's arguments take their
// place. argv[1] is the request's .cmn file. argv[2] is a decimal word,
// which has SHC_TIL_ALL_STAGES_RAN when every stage ran. argv[3] and
// argv[4] are the banner's lines with a '_' for each space, which are
// turned back and never read. SHC_FIRST_COMMAND_ARG holds the driver's
// space, and the user's arguments follow it. Nothing checks that the file gave
// that many, or that argv[2] is a number.
//
// The run writes the request's diagnostics, and the listing's trailer when
// list_enabled is 1. It then moves the finished .dtb, .dwi and .iop files,
// deletes the intermediate files and writes the object status line. With
// debug_enabled at 1, a C++ request's .dtb is moved, and from R31 on the
// .dwi. From R31 on, iop_enabled moves the .iop.
//
// Before R01, the run starts with SHC_CMN_TIL's banner. From R26 on, a
// request file that doesn't exist ends it at once, with SHCTIL_EXIT_OK and
// no message.
void SHC_CDECL shctil_main(int argc, char **argv);

// The error log, the request's log_path, while it is open. Each line
// write_diag_string writes goes to it too.
extern shc_file *g_error_log_fp;

// Open the request's log_path to append, as g_error_log_fp. Without a
// log_path, set g_error_log_fp to null. A failed open reports
// SHC_MSG_OPEN_FAILED, which ends the run.
void SHC_CDECL open_error_log(void);

// Close g_error_log_fp, if it is open, and set it to null. A failed close
// reports SHC_MSG_CLOSE_FAILED, which ends the run. The original leaves
// g_error_log_fp at that stream, and the report writes to it. The native
// build sets it to null first.
void SHC_CDECL close_error_log(void);

// Write str to fp, and to the error log if one is open. A failed write
// goes unreported.
void SHC_CDECL write_diag_string(const char *str, shc_file *fp);

// Find the catalogs and write the request's diagnostics. g_lib_dir_path
// gets get_env_dir's directory for g_env_lib_name_a, and a null from it
// reports SHC_MSG_BAD_ENV_VAR, which ends the run. A request for which
// SHC_CMN_BUILDS_INDEXES holds gets build_catalog_indexes and nothing
// more. Otherwise, when load_diagnostics returns 1, load the catalogs'
// indexes and write g_keyed_diags. g_unkeyed_diags is written only when no
// diagnostic had a key.
void SHC_CDECL run_diagnostic_pass(void);

// 1 when emit_diagnostics wrote an error, a fatal error or an internal
// error, and 1 when it wrote a fatal or an internal error.
extern int g_error_reported;
extern int g_fatal_reported;

// finalize_listing_file's copies of the request's list_path and
// list_output_path. Nothing bounds either copy.
extern char g_lst_src_path[];
extern char g_lst_dst_path[];

// Move the finished listing, the request's list_path, to its
// list_output_path. A list_path that doesn't exist leaves both alone. A
// list_output_path that exists and can't be written reports
// SHC_MSG_OPEN_FAILED, which ends the run. So does a failed rename, unless
// g_fatal_reported is set. The old list_output_path is deleted before the
// rename and list_path after it. So a failed rename that goes unreported
// leaves neither file.
void SHC_CDECL finalize_listing_file(void);

// ".dtb", the extension of a C++ request's debug table.
extern char g_str_dot_dtb[];
// The final path SHC_MSG_CREATE_FAILED's message quotes, or null.
extern char *g_fatal_file_path;

// Each finalizer moves a finished temporary file to its final name. The
// .dtb's is the C++ block's dtb_path, the .dwi's is dwi_path and the
// .iop's is iop_path. A request with SHC_CMN_KEEP_INTERMEDIATES keeps the
// temporary file where it is, and a temporary file that doesn't exist
// leaves nothing to move.
//
// R08, R11 and R13 take the final name from shc_v51_sidecar_path. Earlier
// releases put the file in the temporary file's directory. There the .dtb
// takes src_file's name and the others output_path's, with the new
// extension in place of the name's own. finalize.inc says where each
// release cuts the old one.
//
// A final file that exists and can't be written reports
// SHC_MSG_CREATE_FAILED with g_fatal_file_path set, once the temporary
// file is deleted. A failed rename reports SHC_MSG_OPEN_FAILED, unless
// g_fatal_reported is set. Each report ends the run. The old final file is
// deleted before the rename and the temporary file after it. So a failed
// rename that goes unreported leaves neither file.
void SHC_CDECL finalize_dtb_file(void);
#if SHC_RELEASE >= 5031
void SHC_CDECL finalize_dwi_file(void);
void SHC_CDECL finalize_iop_file(void);
#endif

#if SHC_RELEASE >= 5108
// Return the final path of the request's .dtb, .dwi or .iop file, in a
// new allocation. src/common/shc_v51_sidecar.h defines it, in
// driver/trailer_main.c.
char *SHC_CDECL shc_v51_sidecar_path(shc_cmn_info *info, int kind);
#endif

// Delete each intermediate file the request names that exists: the
// diagnostics file, the stages' work files and list_bin_path, and a C++
// request's tkn_path, id_path and path_14. A request with
// SHC_CMN_KEEP_INTERMEDIATES keeps them all. A failed delete reports
// SHC_MSG_DELETE_FAILED, which ends the run. g_til_info must not be
// null.
void SHC_CDECL delete_intermediate_files(void);

// The success and failure lines at the end of a compilation.
extern char g_str_status_created[];
extern char g_str_status_not_created[];

// Report success when g_all_stages_ran is set, g_error_reported
// is clear and the request's C++ block isn't preprocess-only. Otherwise
// report failure. Append the line to the request's err_file,
// or write it to stdout if there is none. Also write it to the error log
// if one is open. From R01 on, a request without -logo gets the line in
// the error log alone. A failed open or close reports its message, which
// ends the run.
void SHC_CDECL emit_object_status_line(void);

// A fatal message: the request's source file goes between prefix and sep,
// and the code between line and message.
typedef struct shctil_error_desc {
    int code;
    // "  ".
    char *prefix;
    // "".
    char *sep;
    // "(0) : ", since every message is at line 0.
    char *line;
    // The text after the code.
    char *message;
    // 1 quotes g_fatal_file_path after the message, and ends the line.
    short has_path;
    // The stage status of the message. Nothing reads it: the exit code
    // comes from the code's class.
    short severity;
} shctil_error_desc;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shctil_error_desc) == 0x18 &&
                      SHC_OFFSETOF(shctil_error_desc, code) == 0x00 &&
                      SHC_OFFSETOF(shctil_error_desc, prefix) == 0x04 &&
                      SHC_OFFSETOF(shctil_error_desc, sep) == 0x08 &&
                      SHC_OFFSETOF(shctil_error_desc, line) == 0x0c &&
                      SHC_OFFSETOF(shctil_error_desc, message) == 0x10 &&
                      SHC_OFFSETOF(shctil_error_desc, has_path) == 0x14,
                  shctil_error_desc_layout);
#endif

// The fatal messages, and the records report_error_and_exit prints without
// a search. A code the table lacks ends the search at the record after the
// last, whose code matches none. SHC_MSG_VERSION_MISMATCH is the one fatal
// code SHCTIL reports that the table lacks.
#define SHCTIL_FATAL_MSG_COUNT 9
#define SHCTIL_OPEN_FAILED_RECORD 1
#define SHCTIL_CLOSE_FAILED_RECORD 2
extern shctil_error_desc g_fatal_msg_table[];
// The record of an internal error, which prints under the caller's code.
extern shctil_error_desc g_internal_error_desc;
// "\"" and "\"\n", around g_fatal_file_path.
extern char g_str_quote[];
extern char g_str_quote_nl[];
// The failure line after a fatal or internal error.
extern char *g_str_obj_not_created;

// Print code's message and exit. The intermediate files are deleted
// first, unless code is SHC_MSG_DELETE_FAILED. A delete that fails there
// reports SHC_MSG_DELETE_FAILED in code's place. A report made before
// shctil_main has the request finds g_til_info null there, as every
// failure of read_cmn_file does. The original reads through the null, and
// the native build deletes nothing.
//
// The message goes on the end of the request's err_file, or to stdout
// without one, and to the error log if one is open. A fatal error, of
// class SHCTIL_C_FATAL_CLASS or SHCTIL_CPP_FATAL_CLASS, prints its record
// of g_fatal_msg_table and exits with SHC_STAGE_STATUS_FATAL's code. One
// the table lacks prints the failure line alone, and so does -1. An
// internal error, of class SHCTIL_C_INTERNAL_CLASS or
// SHCTIL_CPP_INTERNAL_CLASS, prints as print_internal_error has it and
// exits with SHC_STAGE_STATUS_INTERNAL's code. Any other code prints
// nothing and exits as an internal error does.
//
// An err_file that won't open sends SHC_MSG_OPEN_FAILED's message to
// stdout in place of code's. One that won't close gets
// SHC_MSG_CLOSE_FAILED's message after code's. The original writes it to
// the stream that failed to close, and the native build to stdout. Both
// exit as a fatal error. From R31 on, the request's iop_path is deleted if
// iop_enabled is set, and its dwi_path if dwi_enabled is, except after the
// failed open.
void SHC_CDECL report_error_and_exit(int code);

// Print g_fatal_msg_table[index] to fp if its code is code: prefix, the
// request's src_file if there is a request, sep, line, the code in decimal
// and message. A record whose has_path is 1 then quotes g_fatal_file_path.
// Then print the failure line, whatever the record's code. Before R01,
// that line goes to fp and the error log, as the message does. From R01
// on, it goes there only for a request with -logo, and otherwise to the
// error log alone.
void SHC_CDECL print_fatal_error_entry(int code, int index,
                                       shc_file *fp);

// Print code to fp as an internal error: g_internal_error_desc's fields
// around the request's src_file and code in decimal. Then print the
// failure line, as print_fatal_error_entry does.
void SHC_CDECL print_internal_error(int code, shc_file *fp);

#endif // SHCTIL_DRIVER_H
