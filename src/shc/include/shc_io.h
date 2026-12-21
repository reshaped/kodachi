// The functions of temp_io.c, r32/temp_cleanup.c and r32/msg_report.c, and
// the globals they use. They name and delete temporary files, read
// directories from the environment, read and write streams with checked
// results, and write the .msg file.
#ifndef SHC_IO_H
#define SHC_IO_H

#include "shc_crt.h"

#ifdef __cplusplus
extern "C" {
#endif

extern char g_empty_str[];
// A second " ", stored among the dbx strings. r32/msg_report.c prints it
// too.
extern char g_str_space_dbx[];
extern char g_mode_r[];
extern char g_mode_w[];
extern char g_mode_wb[];
extern char g_mode_wbp[];
extern char g_mode_rb[];
extern char g_mode_a[];
extern char g_ext_tmp[];
extern char g_fmt_tmp_name[];
extern char g_env_dir_buf[];
extern char *g_temp_name_buf;
extern char g_tmp_path_buf[];
extern int g_temp_pid_digits;
extern int g_temp_pid;
extern int g_temp_seq;
extern int g_temp_file_count;
extern shc_temp_slot g_temp_files[];
extern char *g_cur_temp_path;
// The request read_cmn_file last read, which report_cmn_message and
// make_temp_name read. The driver's own pointer is g_cur_cmn_info.
extern shc_cmn_info *g_cmn_info;

#if SHC_RELEASE >= 5032
extern char g_fmt_tmp_id[];
#endif
#if SHC_RELEASE >= 5031
extern char g_str_mode_ab[];
extern char g_str_nl_indent[];
// A driver message names line 0 of its source, as "<source>(0) : ".
// r32/msg_report.c reads it in R31 to R04.
extern char g_str_line0_sep[];
extern char g_fmt_pct_d[];
extern char g_fatal_code_buf[];
// report_message_file_error_and_exit prints these messages for codes
// 3300 to 3303 and for any 4xxx code. Only R31 to R04 define the
// function. R08, R11 and R13 never read these.
//
// The native build indexes the four entries by code - 3300. The original
// indexes by code - 3000 from a symbol 300 pointer slots before the first
// entry. Built with a Microsoft compiler, these sources read past the four
// entries.
extern char *g_fatal_msg_table[];
extern char *g_fatal_internal_msg;
#endif

#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
extern char g_env_tmp_name[];
extern char g_env_lib_name[];
#else
extern char g_str_shcpp_tmp[];
extern char g_str_shcpp_lib[];
extern char g_str_shcpp_inc[];
extern char g_str_shc_tmp[];
extern char g_str_shc_lib[];
extern char g_str_shc_inc[];
// The names of the variables R26 and R28 read. select_compiler_env_names
// points them at the SHCPP_ names for a C++ request, and at the SHC_ names
// otherwise.
extern char *g_env_lib_name3;
extern char *g_env_lib_name4;
extern char *g_env_tmp_name;
extern char *g_env_lib_name;
extern char *g_env_lib_name2;
extern char *g_env_inc_name;
#endif

// Create a temporary file, make_temp_name's name plus ".tmp", opened "wb+".
// Record it in the next slot of g_temp_files and return its stream. Return 0
// when all SHC_TEMP_FILE_SLOTS are taken. A failed allocation or open reports
// SHC_MSG_MEMORY_OVERFLOW or SHC_MSG_OPEN_FAILED and ends the run. R31 to R04
// exit with STAGE_EXIT_FATAL, unless their report can't write the .msg file
// and exits itself.
shc_file *SHC_CDECL open_temp_file(void);

// Return a new malloc'd name for a temporary file, without an extension.
// open_temp_file frees the name, but the original's make_temp_path_with_ext
// leaks it. R10 sets each call's name apart by counting up from the process
// ID. R26 and later use a sequence number.
//
// The directory is the one get_env_dir returns for g_env_tmp_name.
// If get_env_dir returns 0, R26 and R28 use the current directory unless the
// variable is longer than SHC_ENV_DIR_LIMIT. All other lookup failures report
// SHC_MSG_BAD_ENV_VAR. A failed allocation reports SHC_MSG_MEMORY_OVERFLOW.
// R08, R11 and R13 report SHC_MSG_OPEN_FAILED once their sequence runs out.
//
// The run ends after each report. R31 to R04 exit with STAGE_EXIT_FATAL,
// unless their report can't write the .msg file and exits itself.
char *SHC_CDECL make_temp_name(const char *unused);

// Return a new temporary path, make_temp_name's next name followed by ext.
// The path is in g_tmp_path_buf, which the next call overwrites.
char *SHC_CDECL make_temp_path_with_ext(const char *ext);

// Return environment variable env_name's value as a directory, copied to
// g_env_dir_buf. The copy ends in a backslash unless the value is empty.
// Return 0 when the variable is unset or longer than SHC_ENV_DIR_LIMIT. A
// value of exactly that length is returned only if it already ends in a
// backslash. *out_ok is 0 for a value past the limit and 1 otherwise.
char *SHC_CDECL get_env_dir(const char *env_name, int *out_ok);

#if SHC_RELEASE > 5010 && SHC_RELEASE < 5031
// Select which environment variables the driver reads. With is_cpp
// nonzero, the g_env_ names point at SHCPP_INC, SHCPP_TMP and SHCPP_LIB.
// Otherwise they point at SHC_INC, SHC_TMP and SHC_LIB.
void SHC_CDECL select_compiler_env_names(int is_cpp);
#endif

// Read up to size bytes from fp into buf and return the count read. When
// nothing is read, return 0 at end of file without an error and -1
// otherwise. A null buf or fp, or a size not positive as an int, returns
// -1. A short read keeps its count even when the stream reports an error.
// The native build in R31 and later returns -1 for any short read.
int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf,
                             unsigned int size);

// Write size bytes from buf to fp and return size. Return -1 for a failed
// write, a null buf or fp, or a size that is not positive.
int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf,
                              int size);

// Read one line of fp into buf and return its length. Return -2 for a line
// that doesn't fit in buf with its newline and NUL. Return 0 at end of
// file. Return -1 for a read error, a null buf or fp, or a max_len below 1.
// A last line without a newline gets one. R03 and later turn CR LF into LF,
// and read a CTRL_Z (0x1a) that ends the file as the newline. A last line of
// only CTRL_Z then reads as end of file.
int SHC_CDECL read_text_line(char *buf, int max_len,
                             shc_file *fp);

// In R31 to R04, append a record of message code to the .msg file of
// g_cmn_info's request, msg_path, and return 0. Nothing is written while
// g_cmn_info is 0, before the first request is read. A code below 1000 is
// written only with SHC_CMN_SHOW_INFO or message_all set. A code written counts
// by its thousands digit. Digits 2 and 6 count in err_count, 1 and 5 in
// warn_count, and 0 in info_count. A failed open, write or close reports
// SHC_MSG_OPEN_FAILED, SHC_MSG_WRITE_FAILED or SHC_MSG_CLOSE_FAILED through
// report_message_file_error_and_exit, which ends the run.
//
// In R08 to R13, report message code through report_error_and_exit, which ends
// the run. That function prints only a 4xxx code or one that g_error_table
// holds. The file, line and text are ignored. The originals of R10 to R28
// have no report_cmn_message, and their calls reach report_fatal_message.
// standalone/shc_crt_bridge.c defines one for them that calls it.
short SHC_CDECL report_cmn_message(const char *file, int linno,
                                   int code, const char *extra);

#if SHC_RELEASE >= 5031
// Close, delete and free each file in g_temp_files, then mark the table empty.
// A failed close or delete reports SHC_MSG_CLOSE_FAILED or
// SHC_MSG_DELETE_FAILED and ends the run. R31 to R04 exit with
// STAGE_EXIT_FATAL, unless their report can't write the .msg file and exits
// itself.
void SHC_CDECL close_and_delete_temp_files(void);

#if SHC_RELEASE <= 5104
// Print message code to stdout, and close and delete the temporary files. Then
// exit as a stage does once it has printed its own message. g_cmn_info must
// hold a request, and code must be 3300 to 3303 or a 4xxx code. The line reads
// "\n  <source>(0) : <code> <text>". <source> is g_cmn_info's src_file. <text>
// is g_fatal_internal_msg for a 4xxx code and code's message in
// g_fatal_msg_table otherwise. The status is SHC_STAGE_STATUS_FATAL for a 3xxx
// code and SHC_STAGE_STATUS_INTERNAL for any other, with
// SHC_STAGE_MESSAGE_PRINTED set. The exit code is SHC_STAGE_EXIT_CODE of that
// status, as a stage's is.
void SHC_CDECL report_message_file_error_and_exit(int code);
#endif
#endif

#ifdef __cplusplus
}
#endif

#endif // SHC_IO_H
