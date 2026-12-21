// The services under SHCTIL's passes. The temporary files, the environment
// and the signals each have a source in platform/. So do a stream's reads
// and writes, and path names. The phase's banner is in platform/title.c. The
// checked allocation, the string copy, the long conversions and the fatal
// report's wrappers are in driver/runtime_support.c.
#ifndef SHCTIL_IO_H
#define SHCTIL_IO_H

#include "shctil_crt.h"

// The temporary files open, and their count. A deleted file's path stays
// in its slot, freed, so only the count says which slots hold a file.
extern shc_temp_slot g_temp_files[];
extern int g_temp_file_count;
// The path open_temp_file is building. It is null between calls.
extern char *g_temp_path_scratch;
// ".tmp", which SHCTIL_TEMP_EXT_SIZE bytes hold with the NUL.
extern char g_str_dot_tmp[];
#define SHCTIL_TEMP_EXT_SIZE 5U
// Open a new temporary file "wb+", make_temp_name's name with ".tmp" after
// it. Record the file in g_temp_files and return its stream. Return null
// when all SHC_TEMP_FILE_SLOTS are taken. A failed allocation reports
// SHC_MSG_MEMORY_OVERFLOW and a failed open SHC_MSG_OPEN_FAILED, and
// either ends the run.
shc_file *SHC_CDECL open_temp_file(void);

// Close and delete each file in g_temp_files, then empty the table. A
// failed close or delete reports its message, which ends the run with the
// later files still in place.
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
// Return a newly allocated path for a temporary file: the directory
// get_env_dir returns for g_env_tmp_name, then a name. R10's name is eight
// digits of an ID that grows by one each call, least significant first.
// From R26 to R04 it is the process ID, a dot and the count of names made
// before. From R32 to R04, the request's temp_id follows the ID once
// g_cmn_info is set. From R08 on, the name is four hex digits of a count
// that starts at 1. Two hex digits of the request's phase_mode lead them
// once g_cmn_info is set.
//
// A null from get_env_dir reports SHC_MSG_BAD_ENV_VAR, which ends the run.
// R26 and R28 report it only for a value past SHCTIL_ENV_LIMIT, and take
// any other null as an empty directory. A failed allocation reports
// SHC_MSG_MEMORY_OVERFLOW. In R26 to R31, so does a null from tmpnam, whose
// name they take only for its length. From R08 on, the name after count
// 0xffff reports SHC_MSG_OPEN_FAILED.
char *SHC_CDECL make_temp_name(int unused);

// Read arguments from the response file named by (*argv_inout)[1].
// The count on the first line sizes the new vector. Each subsequent
// read supplies one argument, less its last byte.
//
// The count doesn't limit the reads. Extra lines, or a line split across
// reads, can give more arguments than the count. Arguments past the count
// overrun the vector.
//
// On success *argv_inout points to the null-terminated vector. The
// original stores the number of arguments read in *argc_out as a short,
// leaving the high half unchanged. Return 0 on success.
//
// If opening the file, reading the count or allocating memory fails, leave
// *argv_inout and *argc_out unchanged. Return SHC_MSG_OPEN_FAILED,
// SHC_MSG_READ_FAILED or SHC_MSG_MEMORY_OVERFLOW, respectively.
//
// The original never closes the file. The native build does, since only
// stock_fclose frees the wrapper its C runtime bridge makes for a stream.
int SHC_CDECL read_response_argv_file(char ***argv_inout,
                                      int *argc_out);

// The environment variables' names, the C driver's and the C++ driver's.
extern char g_str_shc_inc[];
extern char g_str_shc_tmp[];
extern char g_str_shc_lib[];
extern char g_str_shcpp_inc[];
extern char g_str_shcpp_tmp[];
extern char g_str_shcpp_lib[];
// The names of the variables that hold the library directory, where the
// message catalogs are, and the temporary directory. R26 and R28 point
// both at a driver's names through select_compiler_env_names. Every other
// release fixes them as "SHC_LIB" and "SHC_TMP".
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
extern const char g_env_lib_name_a[];
extern const char g_env_tmp_name[];
#else
extern const char *g_env_lib_name_a;
extern const char *g_env_tmp_name;
#endif
// The names R26 and R28 choose besides those two: the include directory's,
// and the library directory's three more times. SHCTIL reads none of them.
extern const char *g_env_inc_name;
extern const char *g_env_lib_name_b;
extern const char *g_env_lib_name_c;
extern const char *g_env_lib_name_d;
// get_env_dir's result, and the most bytes of a directory it returns,
// the backslash included.
extern char g_env_dir_buf[];
#if SHC_RELEASE >= 5101
#define SHCTIL_ENV_LIMIT 227
#elif SHC_RELEASE == 5031 || SHC_RELEASE == 5032
#define SHCTIL_ENV_LIMIT 111
#else
#define SHCTIL_ENV_LIMIT 116
#endif

// Return the directory env_name's value names, in g_env_dir_buf, with a
// backslash at its end. An empty value returns "". An unset variable returns
// null, as does a value of SHCTIL_ENV_LIMIT bytes without the backslash. A
// longer value returns null and sets *ok_out to 0, which is 1 otherwise.
char *SHC_CDECL get_env_dir(const char *env_name, int *ok_out);

#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5031
// Point the variable names at SHC_INC, SHC_TMP and SHC_LIB. When is_cpp is
// nonzero, point them at SHCPP_INC, SHCPP_TMP and SHCPP_LIB.
void SHC_CDECL select_compiler_env_names(int is_cpp);
#endif

// Unless skip is 1, catch SIGINT with handle_interrupt_signal, and
// SIGBREAK, SIGILL, SIGABRT and SIGSEGV with handle_fatal_signal.
void SHC_CDECL install_signal_handlers(int skip);

// Delete the temporary files and end the run as interrupted.
void SHC_CDECL handle_interrupt_signal(int sig);

// Delete the temporary files and end the run with SHCTIL_EXIT_FATAL_SIGNAL.
// Except in R10, a C++ request in g_cmn_info may end it with
// SHCTIL_EXIT_ERROR instead. It must be in the front end's phase, with
// err_count above 0 and SHC_CMN_STAGE_TIMES clear. Its .cmn file is
// written again before the exit. SHCTIL reads its request in the control
// phase, so no run of it takes that exit.
void SHC_CDECL handle_fatal_signal(int sig);

#if SHC_RELEASE < 5101
// The banner line each phase prints, by phase.
extern char *g_phase_banners[];
// Print phase's line from g_phase_banners to stderr, then a newline.
void SHC_CDECL print_banner(short phase);
#endif

// stock_fopen's modes: "r", "rb", "wb", "wb+" and "a".
extern char g_str_mode_r[];
extern char g_str_mode_rb[];
extern char g_str_mode_wb[];
extern char g_str_mode_wb_plus[];
extern char g_str_mode_a[];
// "\n", " " and "".
extern char g_str_newline[];
extern char g_str_space[];
extern char g_str_none[];

// Write len bytes of buf to fp and return len. Return -1 when the write
// fails, len isn't positive or either pointer is null.
int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf,
                              int len);

// Read up to size bytes from fp into buf and return how many came. Return
// 0 at a clean end of file. Return -1 on a read error, a size that isn't
// positive or a null pointer.
int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf,
                             unsigned int size);

// Read one line from fp into buf, which has size bytes, and return the
// line's length with its newline. A last line that lacks a newline gets
// one. Where that line is size - 1 bytes, the NUL after the newline goes
// one byte past buf. Return 0 at the end of the file, -2 for a line that
// buf can't hold, and -1 for a failed read, a null pointer or a size below
// 1.
//
// From R03 on, a CR before the newline is dropped, a Ctrl-Z that ends the
// last line reads as its newline, and a Ctrl-Z alone reads as the end of
// the file. A stream opened as text has done as much by then, and SHCTIL
// passes no other.
//
// The original reads the byte before buf for a line that starts with a
// NUL. The native build returns 0 for it.
int SHC_CDECL read_text_line(char *buf, int size,
                             shc_file *fp);

// stock_access's result for path, or -1 for an empty path.
#define SHCTIL_ACCESS(path, mode)                                              \
    (((path)[0] != '\0') ? stock_access((path), (mode)) : -1)

// The bytes get_full_path may write to abs_buf, the NUL included.
#define SHCTIL_FULL_PATH_SIZE 252U
// Store rel_path made absolute in abs_buf and return abs_buf. Return null
// when the path can't be made, or takes more than SHCTIL_FULL_PATH_SIZE
// bytes.
char *SHC_CDECL get_full_path(const char *rel_path,
                              char *abs_buf);

// file_name_of's result.
extern char g_file_name_buf[];
// Return the file name after the last slash, backslash or colon. The
// caller borrows g_file_name_buf until the next call. The name and its NUL
// must fit in that buffer. A null path returns null.
char *SHC_CDECL file_name_of(const char *path);

// Copy the last component of src into dst, including its NUL. A trailing
// separator gives an empty name. Return 1 for a bare name and 0 if src
// contains '\\', ':' or '/'. A null argument returns -1 without copying.
short SHC_CDECL copy_file_name(char *dst, const char *src);

// Return the index of path's file name, one past its last '\\', ':' or
// '/'. Return 0 when path has none of them.
int SHC_CDECL file_name_offset(const char *path);

// Copy src and its NUL to dst, as strcpy does, and return 0.
int SHC_CDECL copy_path_string(char *dst, const char *src);

// Return size bytes from stock_malloc, zeroed. When they can't be had,
// report SHC_MSG_MEMORY_OVERFLOW, which ends the run.
void *SHC_CDECL alloc_zeroed_or_fatal(int size);

// Return a new copy of src. A len of 0 copies all of src. For a positive
// len, allocate len + 1 bytes. strncpy fills the first len bytes and
// writes a NUL only when src is shorter than len. A len below -1 reports
// SHCTIL_MSG_BAD_ALLOC_SIZE. A len of -1 requests 0 bytes. If the
// allocation succeeds, strcpy has no room even for the NUL. A failed
// allocation reports SHC_MSG_MEMORY_OVERFLOW.
char *SHC_CDECL dup_string_n(const char *src, int len);

// "%ld".
extern char g_fmt_ld[];
// Write *val to buf in decimal. Return 1, or 0 when sprintf fails.
int SHC_CDECL format_long_decimal(const long *val, char *buf);

// Read a decimal long from str, after any white space, into *out. Return 1,
// or 0 when no number is there. An empty str, or one of white space only,
// also returns 1, since sscanf returns EOF for it. *out is then as it was.
int SHC_CDECL parse_long_decimal(const char *str, long *out);

// "0123456789ABCDEF", without a NUL.
extern char g_hex_digits[];
// Write the four bytes at val to buf as eight hex digits and a NUL, val[3]
// first. So a little-endian long reads as its value. Return 1.
int SHC_CDECL format_long_hex(const char *val, char *buf);

// Report code through report_error_and_exit, which ends the run.
void SHC_CDECL report_fatal_error(int code);

// Report code as report_fatal_error does. file, line and arg go unused.
// The run has ended by the time a caller's own exit would follow.
short SHC_CDECL report_fatal_message(const char *file, int line,
                                     int code, const char *arg);

#endif // SHCTIL_IO_H
