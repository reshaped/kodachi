// The functions of stage_dispatch.c and stage_dbx.c, and the globals they
// use. They run the stages, take each request from load to free, write its
// log and run a stage under dbx.
#ifndef SHC_STAGE_H
#define SHC_STAGE_H

#include "shc_driver_state.h"

#ifdef __cplusplus
extern "C" {
#endif

// The stages each g_compile_mode runs, in column g_compile_mode from row
// 0 down to a null. Mode 0 runs SHCFRT, SHCMDL, SHCGEN and SHCASM. Mode 1
// runs SHCPEP before SHCASM. R31 and later begin both columns with SHCPREP.
// A request runs it only when it uses the C++ front end or only
// preprocesses.
extern char *g_stage_table[][2];
// A stage's argv: its program and the request's path, then a null.
extern char *g_spawn_argv[3];
extern char g_str_shcasm_exe[];
extern char g_str_shcpep_exe[];
extern char g_str_shcgen_exe[];
extern char g_str_shcmdl_exe[];
extern char g_str_shcfrt_exe[];
#if SHC_RELEASE >= 5031
extern char g_str_shcppfrt_exe[];
extern char g_str_shcprep_exe[];
// Set until the first unit ends. The driver writes SHCPRM's .prm command
// file once, for the whole run. finish_compile_unit copies both command
// files, and deletes the .prm file, only while this is set.
extern int g_prm_cmd_pending;
#endif
extern char g_str_shctil_exe[];
extern char g_str_ext_cmn_nl[];
extern char g_str_status_1[];
extern char g_str_status_0[];
// The path of each stage's program: g_exec_dir, then the program's file
// name. The driver copies both in with no bound.
extern char g_path_shctil[];
extern char g_path_shcgen[];
extern char g_path_shcpep[];
extern char g_path_shcfrt[];
extern char g_path_shcmdl[];
extern char g_path_shcasm[];
extern char g_path_shcprep[];
extern char g_til_flag_buf[];
extern int g_til_flags;

// run_stage_in_dbx's prompt, command and file names.
extern char g_str_fmt_c[];
extern char g_str_continue_prompt[];
extern char g_str_dbx_cmd[];
extern char g_str_tool[];
extern char g_str_dbxsource[];
extern char g_str_run_fmt[];
extern char g_str_stop_in_main[];
extern char g_str_dbxfile[];

// Compile each queued request, then finish and free it. g_unit_status
// takes the larger of run_compiler_stages' result and SHCTIL's status.
// A failed SHCASM run deletes output_path. When run_compiler_stages
// returns SHC_STAGE_STATUS_ERROR or more, R31 and later also delete the .iop
// file if enabled and the preprocessor's output for a preprocess-only request.
// With debug_enabled set, they also delete the .dwi, and the .dtb of a request
// that uses the C++ front end. SHC_STAGE_STATUS_INTERRUPT or
// SHC_STAGE_STATUS_FATAL_SIGNAL renames the working listing, list_path, to
// list_output_path and ends the run.
void SHC_CDECL run_all_compile_units(void);

// Run the current request through the stages in column g_compile_mode of
// g_stage_table. A status of SHC_STAGE_STATUS_ERROR or more stops the stages
// and is returned, but for SHCPREP's SHC_STAGE_STATUS_ERROR or
// SHC_STAGE_STATUS_FATAL. Otherwise return the worst status. A status is
// returned without SHC_STAGE_MESSAGE_PRINTED. g_stage_message_printed
// says instead whether the last failing stage printed its own message. SHCPREP
// is a stage from R31 on, and it runs only when the request uses the C++ front
// end or only preprocesses. A request that only preprocesses stops after
// SHCPREP. Otherwise an error or fatal status from SHCPREP still lets SHCFRT
// run. The function then returns SHCFRT's status if it is
// SHC_STAGE_STATUS_ERROR or more, and SHCPREP's if not.
// g_til_flags is SHC_TIL_ALL_STAGES_RAN once every stage has run, and 0
// otherwise. Without it SHCTIL reports no object created. A stage runs under
// dbx when its flag, such as DRIVER_DBX_SHCFRT, is set. A failed spawn reports
// SHC_MSG_MEMORY_OVERFLOW.
short SHC_CDECL run_compiler_stages(void);

// Run SHCTIL on the current request and return its status. Its command file
// carries g_til_flags in decimal after SHCTIL's path and the request's. The
// log file is closed while SHCTIL runs and then reopened for appending.
// DRIVER_DBX_SHCTIL runs SHCTIL under dbx, and a failed spawn reports
// SHC_MSG_MEMORY_OVERFLOW.
short SHC_CDECL run_til_stage(void);

// Write status=0 to the unit's log if g_unit_status is
// SHC_STAGE_STATUS_WARNING or less, else status=1. Then close the log and raise
// g_overall_status to g_unit_status. Delete the queue head's request and
// SHCTIL's .til. The first call also deletes SHCPRM's .prm, which serves the
// whole run. With SHC_CMN_KEEP_INTERMEDIATES the request moves to the source's
// name with .cmn instead. The .prm and .til are copied beside the moved
// request. R31 and later make the copies in the first call only. Before R31 a
// later call's copy of the .prm fails, since the first call deleted it. After a
// failed move or copy, report_error_and_exit calls this function again on
// the same request. The move fails in each repeat, so the reports recurse
// without end. The native build skips the move and the copies in the
// repeat. The queue head keeps the request's old path, where cleanup still
// looks for it.
void SHC_CDECL finish_compile_unit(void);

// Read the queue head's request into g_cur_cmn_info, and reset
// g_unit_status. Copy the request's stage column and driver flags to
// g_compile_mode and g_driver_flags, and open its log file.
// SHC_CMN_KEEP_INTERMEDIATES also creates or empties the .msg file,
// msg_path. read_cmn_file reports its own failures and exits, so it never
// returns null. A null request would report DRIVER_MSG_NO_REQUEST.
void SHC_CDECL load_compile_unit(void);

// Free the current request, then pop the queue head and free it.
// g_cur_cmn_info is 0 afterwards. Without a current request nothing is
// freed. The original frees the request's strings except asl_path,
// lit_path, log_path, err_file, the banners and temp_id. Of its lists it
// frees the sections, macro definitions and include directories. R31 and
// later free its C++ block too. The native build frees all of them.
void SHC_CDECL free_compile_unit(void);

// Copy the command file to base_name with new_ext. Keep the count and
// executable on the first two lines. The third line names the input file,
// originally SHCPRM's .stk or SHCTIL's temporary .cmn. Both saved commands
// name the saved .cmn there. A null src_path copies nothing, though R10 passes
// it to stock_fopen all the same. A failed open, read, write or close reports
// SHC_MSG_OPEN_FAILED, SHC_MSG_READ_FAILED, SHC_MSG_WRITE_FAILED or
// SHC_MSG_CLOSE_FAILED. The original cuts base_name at its last '.', even one
// in a directory's name. It reads before its buffer when base_name has no '.'.
// The native build replaces only the file name's extension, or appends new_ext
// where there is none. It reports SHC_MSG_OPEN_FAILED for a null base_name, a
// name with no file part, or a result longer than SHC_DRIVER_PATH_SIZE. That
// length counts new_ext as at least the five bytes of ".cmn\n", which the
// third line puts in its place.
void SHC_CDECL copy_cmd_file(const char *src_path,
                             const char *base_name,
                             const char *new_ext);

// Move the file at src_path to base_name with new_ext in place of its
// extension. A file already there is replaced. A file there that can't be
// written, or a failed rename, reports SHC_MSG_OPEN_FAILED. base_name's
// extension is found as copy_cmd_file finds it, in the original and the native
// build. The native build also reports SHC_MSG_OPEN_FAILED for the names
// copy_cmd_file refuses, but counts new_ext at its own length.
void SHC_CDECL rename_with_ext(const char *src_path,
                               const char *base_name,
                               const char *new_ext);

// If the file at the current request's list_path exists, rename it to
// list_output_path. Without a current request or a list_path nothing is
// renamed. Every release but R10 reports SHC_MSG_DELETE_FAILED when the rename
// fails. R10 reports it after a rename that succeeds, and nothing after one
// that fails.
void SHC_CDECL save_working_listing(void);

// Open the current request's log file, log_path, as g_log_fp. Mode 'w'
// truncates the file and writes the banner and a newline, and any other mode
// appends. R26 and R28 write the C++ banner for a request with a C++ block.
// Without a log path nothing is opened. A failed open reports
// SHC_MSG_OPEN_FAILED.
void SHC_CDECL open_log_file(char mode);

// Write "status=0" to the open log for a status up to
// SHC_STAGE_STATUS_WARNING, and "status=1" for any other. Without an open
// log nothing is written.
void SHC_CDECL write_log_status(short status);

// Close g_log_fp and clear it, if it is open and the current request has a log
// path. Without a current request the log stays open. A failed close reports
// SHC_MSG_CLOSE_FAILED.
void SHC_CDECL close_log_file(void);

// run_stage_in_dbx's result for a stage's status, which the caller halves as
// it does a stage's exit code.
#define DBX_RESULT(status) ((status) * 2)
// The size of run_stage_in_dbx's command buffers.
#define DBX_COMMAND_SIZE 1024

// Run the stage at exe_path under dbx, or under dbxtool with
// DRIVER_DBXTOOL set. dbx reads its commands from a new tmpnam file. The
// file holds the lines of .dbxfile, then "stop in main" and "run" with
// argv's entries after argv[0]. The lines of .dbxsource, joined by spaces,
// follow dbx's -I options. Either file may be missing. Once dbx exits, ask
// on stderr whether to continue compiling. Return DBX_RESULT(1) for 'y' and
// DBX_RESULT(SHC_STAGE_STATUS_ERROR) otherwise. Nothing here deletes the
// command file: dbx's -sr option removes it once read. No length is checked.
// argv's entries, joined by spaces, must fit in DBX_COMMAND_SIZE bytes, and so
// must .dbxsource's lines. dbx's command line must fit in as many: the -I
// options, .dbxsource's lines, the command file's name and exe_path.
int SHC_CDECL run_stage_in_dbx(const char *exe_path, char **argv);

#ifdef __cplusplus
}
#endif

#endif // SHC_STAGE_H
