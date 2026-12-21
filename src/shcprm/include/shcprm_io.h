// SHCPRM's messages, which io/error_report.c prints, and the services under
// its parser in runtime/. strings.c holds the string, number and allocation
// helpers. path_utils.c finds, copies and checks file names. temp_files.c
// names temporary files and deletes them. platform_support.c reads the
// environment and the response file, catches signals and prints the banner.
#ifndef SHCPRM_IO_H
#define SHCPRM_IO_H

#include "shcprm_crt.h"

// A message report_message prints: the request's source file, sep, line,
// the code and message. R26 and R28 print prefix first.
typedef struct shcprm_error_desc {
    int code;
    // "  ". The record for code -1 holds its whole text here.
    char *prefix;
    // "".
    char *sep;
    // "(0) : ", since every message is at line 0.
    char *line;
    // The text after the code. Each "option ignored" text is a
    // stock_fprintf format that takes the current token.
    char *message;
    // 1 quotes the current token after the message, and ends the line.
    short has_token;
    // The stage status the message gives the run. No record has
    // SHC_STAGE_STATUS_ERROR.
    short severity;
} shcprm_error_desc;

// The messages. The record that prints an unlisted code from 4000 to 4999
// follows the listed ones, and the record for code -1 comes last.
extern shcprm_error_desc g_error_table[];
// 1 until the first message prints.
extern int g_need_newline;
// "\"", "\n", "-" and "".
extern char g_str_dquote[];
extern char g_str_newline[];
extern char g_str_dash[];
extern char g_str_empty[];
// stock_fopen's modes: "r", "w", "wb" and "a".
extern char g_str_mode_r[];
extern char g_str_mode_w[];
extern char g_str_mode_wb[];
extern char g_str_mode_a[];

// Print the message for code. A severity from SHC_STAGE_STATUS_ERROR to
// SHC_STAGE_STATUS_INTERNAL ends the run through finish_and_exit. Once
// g_prm.request is set, a warning increments warn_count on the request
// bound by g_opt_ptrs.
//
// Append the message to the error file named by g_prm.request, or print
// to stdout if none is set. If the file won't open, report
// SHC_MSG_OPEN_FAILED to stdout instead and end the run. If it won't
// close, print code to stdout with another record's line and text.
//
// For a code in g_error_table, the request's src_file, if set, precedes
// the message number and text. A record whose has_token is 1 then quotes
// the first non-null of g_tok.cur, g_tok.prev and g_tok.prev2. An unlisted
// code from 4000 to 4999 prints as an internal error, at
// SHC_STAGE_STATUS_INTERNAL. Code -1 prints the failure line and any
// other unlisted code prints nothing. The first message that prints starts
// with a newline.
void SHC_CDECL report_message(int code);

// Report code with tok as its token. If report_message returns, restore
// g_tok.cur.
void SHC_CDECL report_message_for_token(int code, char *tok);

// Report code through report_message. file, line and arg go unused.
// Return 0 when the report doesn't end the run.
short SHC_CDECL report_fatal_message(const char *file, int line,
                                     int code, const char *arg);

// format_current_timestamp's result.
#define SHCPRM_TIMESTAMP_SIZE 32
extern char g_timestamp_buf[SHCPRM_TIMESTAMP_SIZE];
// Return the time now as "DD-Mon-YYYY HH:MM:SS" in g_timestamp_buf.
// stock_ctime supplies the two-digit day at byte 8.
char *SHC_CDECL format_current_timestamp(void);

// Return a new copy of src. A len of 0 copies all of src. A positive len
// allocates len bytes and one more, and strncpy fills the first len from
// src. That copy ends in a NUL only when src is shorter than len. A len
// below -1 reports SHCPRM_MSG_BAD_LENGTH. A len of -1 allocates 0 bytes,
// and strcpy then writes all of src into them. A failed allocation reports
// SHC_MSG_MEMORY_OVERFLOW.
char *SHC_CDECL dup_string_n(const char *src, int len);

// Return size bytes from stock_malloc, zeroed. When they can't be had,
// report SHC_MSG_MEMORY_OVERFLOW, which ends the run.
void *SHC_CDECL alloc_zeroed_or_fatal(int size);

// "%ld".
extern char g_fmt_ld[];
// Write *val to buf in decimal. Return 1, or 0 when sprintf fails.
int SHC_CDECL format_long_decimal(const long *val, char *buf);

// Read a decimal long from str, after any white space, into *out. Return 1,
// or 0 when no number is there. An empty str, or one of white space only,
// also returns 1, since sscanf returns EOF for it. *out is then as it was.
int SHC_CDECL parse_long_decimal(const char *str, long *out);

// Read str as hex digits, in either case, into *out and return 1. Return 0
// at the first other character, and leave *out as it was.
int SHC_CDECL parse_hex_ulong(const char *str,
                              unsigned long *out);

// Return 1 when the C runtime's character table calls c a letter or a
// digit, else 0.
int SHC_CDECL is_alnum_char(char c);

// Copy the last component of src into dst, including its NUL. A trailing
// separator gives an empty name. Return 1 for a bare name and 0 if src
// contains '\\', ':' or '/'. A null argument returns -1 without copying.
short SHC_CDECL copy_file_name(char *dst, const char *src);

// Return the index of path's file name, one past its last '\\', ':' or
// '/'. Return 0 when path has none of them.
int SHC_CDECL file_name_offset(const char *path);

// Copy src and its NUL to dst, as strcpy does, and return 0.
int SHC_CDECL copy_path_string(char *dst, const char *src);

// Check path's first len bytes from the last backslash on, or all of them
// when there is none. Return 0 if they hold a byte above 0x80, a space or a
// '-', and 1 if not. A backslash inside a double-byte character ends no
// directory, and neither does a ':' or a '/'. From R31 on, the scan stops
// at the first bad byte. Unless invalid is null, R31 and later then store
// its address in *invalid.
#if SHC_RELEASE >= 5031
int SHC_CDECL is_valid_dos_basename(const char *path, int len,
                                    const char **invalid);
#else
int SHC_CDECL is_valid_dos_basename(const char *path, int len);
#endif

// file_name_of's result. Before R01 it holds 128 bytes, which is
// SHCPRM_PATH_LIMIT. A path of that length with no directory then puts its
// NUL one byte past the buffer.
extern char g_file_name_buf[];
// Return the file name after the last slash, backslash or colon. The
// caller borrows g_file_name_buf until the next call. The name and its NUL
// must fit in that buffer. A null path returns null.
char *SHC_CDECL file_name_of(const char *path);

// The temporary files open, and their count. Nothing in SHCPRM adds one.
extern shc_temp_slot g_temp_files[];
extern int g_temp_file_count;
// Close and delete each file in g_temp_files, then empty the table. A
// failed close or delete reports its message and exits.
void SHC_CDECL close_and_delete_temp_files(void);

// make_temp_name's last result, through R04.
extern char *g_temp_name_buf;
// The process ID, taken on the first call. R10 adds one to it on each
// later call.
extern int g_temp_pid;
#if SHC_RELEASE >= 5026
// The decimal digits in g_temp_pid, and the names made so far.
extern int g_temp_pid_digits;
extern int g_temp_seq;
// "%s%d.%d", for the directory, the ID and the count.
extern char g_fmt_temp_name[];
#endif
#if SHC_RELEASE >= 5032
// "%s%d%s.%d", with the request's temp_id after the ID.
extern char g_fmt_temp_stem[];
#endif
// Return a newly allocated name for a temporary file, in the temporary
// directory. R10's name is eight digits of an ID that grows by one each
// call. From R26 to R04 it is the process ID, a dot and the count of names
// made before. From R32 to R04, the request's temp_id follows the ID once
// g_prm.cmn_info is set. From R08 on, the name is four hex digits of a
// count that starts at 1. Two hex digits of the request's phase_mode lead
// them once g_prm.cmn_info is set.
//
// A null from get_env_dir reports SHC_MSG_BAD_ENV_VAR and exits. R26 and
// R28 do so only for a value past SHCPRM_ENV_LIMIT, and take any other null
// as an empty directory. A failed allocation reports
// SHC_MSG_MEMORY_OVERFLOW and exits. In R26 to R31, so does a null from
// tmpnam. From R08 on, the name after count 0xffff reports
// SHC_MSG_OPEN_FAILED and exits.
char *SHC_CDECL make_temp_name(int unused);

// make_temp_path_with_ext's result. Before R01 each call clears all but
// four bytes. In the Windows builds of R04 and later, it clears all but one.
// In every other build from R01 on, it clears all but five.
extern char g_temp_path_buf[];
#if SHC_RELEASE >= 5101
#define SHCPRM_TEMP_PATH_CLEARED 251
#else
#define SHCPRM_TEMP_PATH_CLEARED 148
#endif
// Return a new temporary file name with ext after it, in g_temp_path_buf.
char *SHC_CDECL make_temp_path_with_ext(const char *ext);

// The environment variables' names, the C driver's and the C++ driver's.
extern char g_str_shc_inc[];
extern char g_str_shc_tmp[];
extern char g_str_shc_lib[];
extern char g_str_shcpp_inc[];
extern char g_str_shcpp_tmp[];
extern char g_str_shcpp_lib[];
// The names select_compiler_env_names chose for the include, temporary
// and library directories. Only R26 and R28 call it, and only they read
// the names. All four library names are the one variable, and only
// g_env_lib_name_d is read.
extern char *g_env_inc_name;
extern char *g_env_tmp_name;
extern char *g_env_lib_name_a;
extern char *g_env_lib_name_b;
extern char *g_env_lib_name_c;
extern char *g_env_lib_name_d;
// get_env_dir's result, and the most bytes of a directory it returns,
// the backslash included.
extern char g_env_dir_buf[];
#if SHC_RELEASE >= 5101
#define SHCPRM_ENV_LIMIT 227
#elif SHC_RELEASE == 5031 || SHC_RELEASE == 5032
#define SHCPRM_ENV_LIMIT 111
#else
#define SHCPRM_ENV_LIMIT 116
#endif

// Return the directory env_name's value names, in g_env_dir_buf, with a
// backslash at its end. An empty value returns "". An unset variable returns
// null, as does a value of SHCPRM_ENV_LIMIT bytes without the backslash. A
// longer value returns null and sets *ok_out to 0, which is 1 otherwise.
char *SHC_CDECL get_env_dir(const char *env_name, int *ok_out);

// Point the variable names at SHC_INC, SHC_TMP and SHC_LIB. When is_cpp is
// nonzero, point them at SHCPP_INC, SHCPP_TMP and SHCPP_LIB.
void SHC_CDECL select_compiler_env_names(int is_cpp);

// The listing's extension: ".lst", or ".lpp" for C++. R26 and R28 choose by
// driver, and R31 and later by each pass's cpp_mode.
extern char g_str_dot_lst[];
extern char g_str_dot_lpp[];
extern char *g_list_ext;
// R10 names every listing .lst. Later releases take g_list_ext.
#if SHC_RELEASE == 5010
#define SHCPRM_LIST_EXTENSION ".lst"
#else
#define SHCPRM_LIST_EXTENSION g_list_ext
#endif
// Set the listing extension to .lst, or to .lpp when is_cpp is nonzero.
void SHC_CDECL select_listing_extension(int is_cpp);

// Read the arguments of the response file (*argv_inout)[1] names. Its
// first line is a count, which sizes the new vector. Each line after it is
// an argument, less its last byte. On success *argv_inout is the vector,
// which a null ends, and *argc_out the lines read. The original stores that
// count as a short, so the high half of *argc_out keeps what it held.
// Return 0, or the message for a failed open, count line or allocation.
// Only the native build closes the file.
//
// Nothing holds the lines to the count. A file with more lines than its
// count writes past the vector. So does one with a line too long for a
// single read, which arrives as one argument for each read.
int SHC_CDECL read_response_argv_file(char ***argv_inout,
                                      int *argc_out);

#if !defined(_MSC_VER)
// Free the response file's vector and its strings, if it has one.
void SHC_CDECL release_response_args(void);
#endif

// Unless skip is 1, catch SIGINT with handle_interrupt_signal, and
// SIGBREAK, SIGILL, SIGABRT and SIGSEGV with handle_fatal_signal.
void SHC_CDECL install_signal_handlers(int skip);

// Delete the temporary files and end the run as interrupted.
void SHC_CDECL handle_interrupt_signal(int sig);

// Delete the temporary files and end the run with SHCPRM_EXIT_FATAL_SIGNAL.
// Except in R10, a C++ request in g_prm.cmn_info may end it with
// SHCPRM_EXIT_ERROR instead. It must be in the front end's phase, with
// err_count above 0 and SHC_CMN_STAGE_TIMES clear. Its .cmn file is
// written again before the exit. No request SHCPRM builds counts an error.
void SHC_CDECL handle_fatal_signal(int sig);

#if SHC_RELEASE >= 5101
// The compiler's banner: its version, copyright and license lines, then a
// null.
extern char *g_c_banner_table[];
// Print the C compiler's banner lines to stderr, then a newline.
void SHC_CDECL print_banner(void);
#else
// The banner line each phase prints, by phase.
extern char *g_phase_banners[];
// Print phase's line from g_phase_banners to stderr, then a newline.
void SHC_CDECL print_banner(short phase);
#endif

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcprm_error_desc) == 0x18, shcprm_error_desc_layout);
#endif

#endif // SHCPRM_IO_H
