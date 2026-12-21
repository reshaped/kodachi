// The functions of driver_main.c, runtime_support.c and driver_support.c, and
// the globals they use. They start and end the run, allocate memory, run
// SHCPRM, handle signals and report the driver's fatal messages.
#ifndef SHC_DRIVER_H
#define SHC_DRIVER_H

#include "shc_crt.h"
#include "shc_driver_state.h"

#ifdef __cplusplus
extern "C" {
#endif

extern char g_fmt_ld[];
extern char **g_stage_arg_vec;
extern char g_str_empty_quotes[];
extern char g_str_space[];
extern char g_str_shcprm_exe[];
extern char g_str_newline[];
extern char g_ext_til[];
extern char g_ext_prm[];
extern char g_ext_stk[];
extern char g_ext_cmn[];
extern char g_fmt_str[];
// The fatal messages report_error_and_exit finds by code. The original
// holds only the first nine. A 3xxx code none of them holds ends its search
// on the entry after them, g_internal_err. Its code, 4000, matches no 3xxx
// code. The tenth entry here, with code 0, takes that place inside the
// array. Either way such a code prints no line of the table.
extern shc_error_entry g_error_table[];
// The message for any 4xxx code, printed after the code.
extern shc_error_entry g_internal_err;
extern char *g_str_obj_not_created_ptr;
// 1 until the driver prints its first message.
extern int g_first_error_flag;
extern int g_exit_code_table[];
extern char g_str_dot_star[];
extern char g_str_usr_tmp[];
extern char g_str_dos4gpath[];
extern char g_str_shchlp_msg[];
// A banner is a null-ended table of lines, the last of them the license.
// print_banner and open_log_file write the C table. R26 and R28 write the
// C++ table for a request with a C++ block.
extern char *g_c_banner_table[];
#if SHC_RELEASE < 5031
extern char *g_cpp_banner_table[];
#endif
extern char g_fmt_compiler_use_time[];
extern char g_str_hdr_compiler_time[];
extern char g_str_hdr_prep_time[];
extern char g_str_hdr_til_time[];
extern char g_str_hdr_asm_time[];
extern char g_str_hdr_pep_time[];
extern char g_str_hdr_gen_time[];
extern char g_str_hdr_mdl_time[];
extern char g_str_hdr_frt_time[];
extern char g_str_time_rule[];
extern char g_fmt_stage_use_time[];
extern char g_str_hdr_prm_time[];
extern shc_stage_timer g_stage_timer;
// Cleared when SHCFRT's time is printed. Nothing sets or reads it.
extern int g_frt_time_flag;
extern char g_path_shcprm[];
extern char g_prm_cmd_buf[];
extern char g_arg_buf_a[];
extern char g_arg_buf_b[];
extern char g_til_cmd_buf[];
extern char *g_dos4gpath_buf;
extern int g_argc;
extern char **g_argv;
// 1 when the last failing stage printed its own message, or when SHCPRM's
// result was SHC_STAGE_STATUS_WARNING or more. Otherwise
// report_error_and_exit puts a newline before the run's first message.
extern int g_stage_message_printed;
extern char *g_prm_cmd_path;
extern char *g_til_cmd_path;

// The CRT's file search, declared here because shc_crt.h doesn't see
// shc_finddata. expand_wildcards uses it, and from R08 on
// remove_temp_directory.
long SHC_CDECL stock_findfirst(const char *filespec,
                               shc_finddata *fileinfo);
int SHC_CDECL stock_findnext(long handle, shc_finddata *fileinfo);

// driver_main.c

// Run the driver: expand the arguments' wildcards, read the environment, run
// SHCPRM and compile each request it lists in the .stk file. load_compile_unit
// replaces the driver flags for each request. free_compile_unit leaves
// them in force. The driver exits through exit_with_status.
void SHC_CDECL driver_main(int argc, char **argv);

// Return a new argument vector, and set *argc_p to its count. Each
// argument holding * or ? is replaced in the new vector by the paths of
// the files it matches. A pattern without an extension is searched with
// ".*" appended. An option, which starts with / or -, is kept as it is. A
// pattern that matches nothing is kept too. The vector holds 128 pointers,
// its null included. Nothing stops more than 127 arguments from writing
// past it.
char **SHC_CDECL expand_wildcards(int *argc_p, char **argv);

// Print the banner, read the environment and check the arguments. The
// 5.1 releases print the banner only with the help.
void SHC_CDECL init_driver(void);

// Exit with g_exit_code_table's code for the worst of g_overall_status,
// g_other_status_a and g_other_status_b. That code is 0 for a status from 0 to
// 2, and 1 for any other. R08 and later first remove the run's temporary
// directory.
void SHC_CDECL exit_with_status(void);

// Print the compiler's banner lines and then a newline to stderr.
void SHC_CDECL print_banner(void);

// Read the driver's directories from the environment and reset its state.
// SHC_LIB gives both g_exec_dir, where the stages are, and g_help_dir.
// DOS4GPATH is set to the same directory. R08 and later make the run's
// temporary directory, and R31 to R04 require SHC_TMP to be set.
// g_stk_path names a new temporary .stk file. A variable that is missing or
// too long, or a failed putenv, reports SHC_MSG_BAD_ENV_VAR. A failed
// allocation reports SHC_MSG_MEMORY_OVERFLOW. R08 and later report
// SHC_MSG_OPEN_FAILED when the temporary directory can't be made.
void SHC_CDECL init_env_and_state(void);

// With no arguments, print the help and end the run at
// SHC_STAGE_STATUS_FATAL, which exits with code 1. The 5.1 releases print the
// banner first. Otherwise report SHC_MSG_ARGUMENTS_TOO_LONG when the arguments'
// total length passes SHC_DRIVER_ARG_LIMIT.
void SHC_CDECL validate_args(void);

// Copy the help file, shchlp.msg in g_help_dir, to stdout. A failed open,
// read, write or close reports SHC_MSG_OPEN_FAILED, SHC_MSG_READ_FAILED,
// SHC_MSG_WRITE_FAILED or SHC_MSG_CLOSE_FAILED.
void SHC_CDECL print_help_file(void);

// Delete the .msg file, intermediate files from .ila through .lit,
// both working listings and the two command files. R31 and later also
// delete the .iop and .dwi files whose flags are set. With the C++ front
// end they also delete tkn_path, id_path, dtb_path and path_14 from
// cpp_info. Without a current request nothing is deleted.
void SHC_CDECL delete_intermediate_files(void);

// Delete any file left at each queued path, free each path and node, and
// leave g_request_queue empty. finish_compile_unit leaves the current .cmn path
// at the queue head. When the queue is empty, report_error_and_exit first
// reads the .stk file into it, so the files of requests still waiting
// there are deleted too. g_cur_cmn_info is set to 0 without freeing the
// request it points to. Only report_error_and_exit calls this, just before
// it exits.
void SHC_CDECL delete_queued_requests(void);

// Delete path if it names an existing file. A null or empty path is skipped,
// and a failed delete reports SHC_MSG_DELETE_FAILED.
void SHC_CDECL delete_file_if_exists(const char *path);

// Time the run and its stages. TIME_START_RUN starts the run clock and
// TIME_START_STAGE the stage clock. Nothing prints unless g_driver_flags has
// SHC_CMN_STAGE_TIMES. TIME_FOR_STAGE(stage) prints to stdout the seconds
// since the stage clock last started, and only then restarts it. TIME_TOTAL
// prints the whole seconds since TIME_START_RUN. spawn_prm_stage passes
// TIME_START_STAGE once, before SHCPRM. SHCPRM returns before
// load_compile_unit sets g_driver_flags, so the first printed interval
// includes SHCPRM. An untimed unit likewise counts towards the next report.
// The SHCFRT report also clears g_frt_time_flag.
void SHC_CDECL record_stage_time(short phase);

// runtime_support.c

// Return a malloc'd buffer, which the caller frees. A len of 0 copies all of
// src, including the NUL. A positive len copies at most len characters and
// includes a NUL only if src is shorter than len. Do not pass -1. It requests
// a zero-byte allocation and, if that succeeds, copies all of src into it, an
// invalid write. Every caller passes 0. A len below -1 reports internal error
// DRIVER_MSG_BAD_LENGTH. A failed allocation reports SHC_MSG_MEMORY_OVERFLOW.
// Neither returns.
char *SHC_CDECL dup_string_n(const char *src, int len);

// Return size zeroed bytes from malloc, which the caller frees. A failed
// allocation reports SHC_MSG_MEMORY_OVERFLOW and does not return.
void *SHC_CDECL alloc_zeroed_or_fatal(int size);

// Write *val to buf in decimal. buf must hold the digits, a possible
// minus sign and the terminating NUL. Return 1, or 0 if sprintf fails.
int SHC_CDECL format_long_decimal(const long *val, char *buf);

// driver_support.c

// Run SHCPRM on the command line, through a .prm command file that serves
// the whole run. Return only if the run goes on. handle_stage_status has
// then queued the requests the .stk file lists. The argument vector stays
// allocated, for SHCTIL to reuse on each request.
void SHC_CDECL run_prm_stage(void);

// build_stage_arg_vec's modes.
#define ARG_VEC_CLEAR 0
#define ARG_VEC_BUILD 1

// Return the shared argument vector for exe_path. On the first call
// vec[1] borrows g_stk_path for SHCPRM. Each SHCTIL call borrows the
// request path from the queue head instead. ARG_VEC_CLEAR sets only vec[0]
// to null, leaving the vector allocated for the next call.
char **SHC_CDECL build_stage_arg_vec(int mode, char *exe_path);

// Fill vec from vec[2] on, leaving vec[0] and vec[1] to the caller. vec[2]
// is an empty quoted string. vec[3] and vec[4] are malloc'd copies of the
// version and copyright banners, with each space made '_'. vec[5] is a
// space at SHC_FIRST_COMMAND_ARG, where SHCPRM and SHCTIL start reading.
// The command line's arguments after argv[0] follow, then a null.
void SHC_CDECL fill_stage_args(char **vec);

// Run SHCPRM at exe_path with argv, whose first two entries are quoted
// first, and ignore signals until it returns. Return its exit code halved:
// the status in the low four bits, and SHCPRM_STATUS_HELP or
// SHCPRM_STATUS_TRAILER above them. A result of SHC_STAGE_STATUS_WARNING or
// more sets g_stage_message_printed. Either request bit makes it so, even
// when SHCPRM printed nothing. A failed spawn reports
// SHC_MSG_MEMORY_OVERFLOW.
int SHC_CDECL spawn_prm_stage(char **argv, const char *exe_path);

// Act on a stage's result, and return only if the run goes on. The low four
// bits hold the status, which g_unit_status takes. A status from 0 to 2 queues
// the requests in the .stk file. g_request_queue must then be empty, as
// read_stk_file requires. When g_cur_stage is STAGE_SHCPRM, SHCPRM_STATUS_HELP
// then prints the help, or else SHCPRM_STATUS_TRAILER runs SHCTIL once on the
// queue head. SHCTIL runs on the head even when a later source requested the
// trailer. Either request ends the run at SHC_STAGE_STATUS_FATAL, which exits
// with code 1. The 5.1 releases print the banner before the help.
// SHC_STAGE_STATUS_INTERRUPT reports SHC_MSG_INTERRUPT, and
// SHC_STAGE_STATUS_FATAL_SIGNAL reports SHC_MSG_FATAL_SIGNAL. Any other status
// from SHC_STAGE_STATUS_ERROR up clears g_cur_cmn_info, then calls
// report_error_and_exit(-1). With no current request, its output goes to stdout
// and delete_intermediate_files deletes nothing. The command files and the
// requests the .stk file lists are still deleted.
void SHC_CDECL handle_stage_status(int status);

// Queue a request in g_request_queue for each read of the .stk file, then
// delete the file. g_request_queue must be empty. Otherwise the original links
// the first new request through tail before it sets tail. A read takes a line,
// or as much of one as fits in SHC_DRIVER_PATH_SIZE bytes with a NUL, one byte
// more from R08 on. A request's path is its read without the last character,
// meant to be the newline. A last line without one loses a character of its
// path. A longer line becomes a request for each read it takes. Each read but
// the last loses a character of the path. A failed open or close reports
// SHC_MSG_OPEN_FAILED or SHC_MSG_CLOSE_FAILED.
void SHC_CDECL read_stk_file(void);

// prepare_spawn_args' kinds of command file.
#define CMD_FILE_TIL 0
#define CMD_FILE_PRM 1

// Write vec to a new command file: its count on the first line, then an
// argument to a line. CMD_FILE_PRM names the file .prm, for SHCPRM, and sets
// g_prm_cmd_path. Any other kind, such as CMD_FILE_TIL, names it .til, for
// SHCTIL, and sets g_til_cmd_path. finish_compile_unit deletes both files but
// leaves the two paths set. Return vec cut down to vec[0], the file's path and
// a null. A failed open, write or close reports SHC_MSG_OPEN_FAILED,
// SHC_MSG_WRITE_FAILED or SHC_MSG_CLOSE_FAILED.
char **SHC_CDECL prepare_spawn_args(char **vec, short kind);

// Wrap pair[0] and pair[1] in double quotes. A path with a space then
// stays whole on _spawnv's command line. The quoted copies are in
// g_arg_buf_a and g_arg_buf_b, which the next call overwrites.
void SHC_CDECL format_arg_pair_buffers(char **pair);

// SIGNALS_DRIVER installs the driver's handlers, SIGNALS_DEFAULT restores
// the defaults and SIGNALS_IGNORE ignores signals while a stage runs. Any
// other mode changes nothing. The driver installs its handlers at startup
// and again after SHCPRM, before it reads any request flags.
// DRIVER_KEEP_HANDLERS leaves them installed during the unit's
// stages and, on the last unit, skips the return to defaults.
void SHC_CDECL set_signal_handlers(int mode);

// Report SHC_MSG_INTERRUPT and end the run. The handler first
// reinstalls itself, since the CRT restores SIGINT's default before it calls a
// handler.
void SHC_CDECL handle_sigint(int sig);

// Report message code, then end the run through exit_with_status. A 3xxx code
// prints its g_error_table line, if the table has one. A 4xxx code prints as an
// internal error, and any other code, such as -1, prints none. R10 to R32 then
// print the failure line, unless SHCTIL is the current stage and
// g_unit_status was already SHC_STAGE_STATUS_ERROR or more. The lines go to the
// current request's err_file, or else to stdout, and to the open log. Nothing
// checks that err_file opened. When it didn't, the lines go through a null
// stream. A 3xxx code first lowers a g_unit_status above
// SHC_STAGE_STATUS_FATAL to it. g_unit_status then rises to at least the code's
// thousands digit. Then finish_compile_unit runs on the queue head's request
// and leaves its node at the head. A failed move of the request or copy of a
// command file there reports again on the same request. The move fails in each
// repeat, so the reports recurse without end, and exit_with_status is never
// reached. The intermediate files are deleted next, unless
// SHC_CMN_KEEP_INTERMEDIATES keeps them. The queued requests are deleted last.
// An empty queue is first filled from the .stk file, if it exists. A request
// that finish_compile_unit moved to the source's name stays, since the deletion
// looks for each request at its queued path.
void SHC_CDECL report_error_and_exit(int code);

// Write s to fp, and to the unit's log as well while one is open.
void SHC_CDECL write_diag_str(const char *s, shc_file *fp);

// Report message code and end the run, as report_error_and_exit does.
void SHC_CDECL report_fatal_error(int code);

#if SHC_RELEASE < 5031
// Report message code and end the run, as report_error_and_exit does. The
// file and line numbers are ignored, and the return is never reached.
short SHC_CDECL report_fatal_message(int filno, int linno,
                                     int code);
#endif

// Report SHC_MSG_FATAL_SIGNAL, an internal error, and end the run. This
// handles SIGILL, SIGSEGV, SIGBREAK and SIGABRT, and a stage's
// SHC_STAGE_STATUS_FATAL_SIGNAL.
void SHC_CDECL handle_fatal_signal(void);

#ifdef __cplusplus
}
#endif

#endif // SHC_DRIVER_H
