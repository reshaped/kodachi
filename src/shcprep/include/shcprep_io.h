// The services under SHCPREP's passes: the reads and writes of a stream,
// the environment's directories, temporary files and file names
// (platform/files.c), the check of an #include name
// (platform/dos_basename.c), the message file and the fatal reports on
// stdout (platform/messages.c), and the signals and the banner
// (driver/main.c). Source diagnostics go to the token stream or the
// message file.
#ifndef SHCPREP_IO_H
#define SHCPREP_IO_H

#include "shcprep_crt.h"

// The open modes of every file but a source. The request is read with
// "rb" and written with "wb". The token, .id, preprocessed, .dtb and .dwi
// files open with "wb", and the temporary files and the .asl file with
// "wb+". The source listing opens with "a". The object listing opens with
// "a" before R04 and with "wb" from R04 on.
//
// The message file opens with "ab". The Windows build's R28 takes R32's
// append_message and its g_str_mode_ab. The native build's R28 still
// opens with R26's literal.
extern char g_str_mode_rb[];
extern char g_str_mode_wb[];
extern char g_str_mode_wb_plus[];
extern char g_str_mode_a[];
#if SHC_RELEASE >= 5028
extern char g_str_mode_ab[];
#endif

// Read up to size bytes from fp into buf. Return the byte count, even on
// a short read. With no bytes read, return 0 at clean EOF and -1 otherwise.
// A null argument or a size outside 1 through INT_MAX returns -1 without
// reading.
int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf,
                             unsigned int size);

// Write size bytes from buf as one item. Return size on success and
// -1 on a failed write, a null pointer or a nonpositive size.
int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf,
                              int size);

#define SHCPREP_READ_ERROR (-1)
#define SHCPREP_LINE_TOO_LONG (-2)

// Read a line into buf, which holds max_len + 1 bytes. Return the length
// through LF, adding LF to the last line if needed. Return 0 at EOF.
// A null pointer, a nonpositive max_len or a failed read without EOF
// gives SHCPREP_READ_ERROR. A read with neither LF nor EOF leaves the
// prefix in buf and returns SHCPREP_LINE_TOO_LONG.
//
// Through R01 sources open in text mode, so stock_fgets drops CR before
// LF and ends the file at a Ctrl-Z. From R03 on they open in binary mode.
// read_text_line then drops the CR itself and replaces a final Ctrl-Z at
// EOF with LF. A line of just that mark ends the file. For a leading NUL,
// the native build returns 0. The original tests the byte before buf.
// It returns 0 if that byte is LF or the stream is at EOF, and
// SHCPREP_LINE_TOO_LONG otherwise.
int SHC_CDECL read_text_line(char *buf, int max_len,
                             shc_file *fp);

// get_env_dir counts the final backslash in this limit.
#if SHC_RELEASE >= 5101
#define SHCPREP_ENV_LIMIT 227
#elif SHC_RELEASE == 5031 || SHC_RELEASE == 5032
#define SHCPREP_ENV_LIMIT 111
#else
#define SHCPREP_ENV_LIMIT 116
#endif
extern char g_env_dir_buf[];

// Borrow env_name's directory in g_env_dir_buf until the next call.
// A nonempty value gets a trailing backslash if it lacks one. An unset
// variable or a directory that cannot fit returns null. Only a value
// already longer than SHCPREP_ENV_LIMIT sets *out_ok to 0. All other
// cases set it to 1.
char *SHC_CDECL get_env_dir(const char *env_name, int *out_ok);

// Only R26 and R28 select the variable names from the request. From R31
// on the temporary directory comes from SHC_TMP directly.
extern char g_str_shc_tmp[];
#if SHC_RELEASE < 5031 || !defined(_MSC_VER)
extern char g_str_shc_inc[];
extern char g_str_shc_lib[];
extern char g_str_shcpp_inc[];
extern char g_str_shcpp_tmp[];
extern char g_str_shcpp_lib[];
extern char *g_env_inc_name;
extern char *g_env_tmp_name;
// As in SHCPRM and SHCTIL, the letters follow R26's addresses. _a and _b
// lie below g_env_tmp_name, and _c and _d above it. Nothing in SHCPREP
// reads them.
extern char *g_env_lib_name_c;
extern char *g_env_lib_name_d;
extern char *g_env_lib_name_a;
extern char *g_env_lib_name_b;

// Choose SHC_INC, SHC_TMP and SHC_LIB when is_cpp is zero. Otherwise
// use the SHCPP_ names. All four library names take the same value.
void SHC_CDECL select_compiler_env_names(int is_cpp);
#endif

#if SHC_RELEASE < 5108
// The last name returned, the process ID taken on the first call, its
// decimal width and the number of names made so far. The caller owns
// the name and can free it while g_temp_name_buf still points to it.
extern char *g_temp_name_buf;
extern int g_temp_pid;
extern int g_temp_pid_digits;
extern int g_temp_seq;
#if SHC_RELEASE < 5104
// "%s%d.%d" takes the directory, process ID and count.
extern char g_fmt_temp_name[];
#if SHC_RELEASE >= 5032
// "%s%d%s.%d" inserts temp_id after the process ID.
extern char g_fmt_temp_stem[];
#endif
#endif
#endif

// Return a newly allocated path without the .tmp extension. Through R04,
// use the process ID, a dot and a decimal count starting at zero. From
// R32 to R04, insert the request's temp_id after the process ID once
// g_installed_cmn_info is set. From R08 on, use four hex digits starting
// at 1, with a prefix once g_installed_cmn_info is set. The prefix is the
// signed low byte of phase_mode in at least two hex digits. Installing a
// request leaves the count alone. The call after 0xffff reports
// SHC_MSG_OPEN_FAILED and exits.
//
// From R31 on a null directory reports SHC_MSG_BAD_ENV_VAR and ends
// the run. R26 and R28 give that error only for a value longer than
// the limit. They use the current directory for an unset variable or
// a value at the limit without a final backslash. In R26 through R31,
// stock_tmpnam sizes the buffer. Its failure counts as an allocation
// failure.
char *SHC_CDECL make_temp_name(const char *unused);

// The table has room for ten files. Only the first SHC_TEMP_FILE_SLOTS
// can be in use. g_temp_path_scratch belongs to the pending open until the
// new slot takes it.
#define SHCPREP_TEMP_SLOTS 10
extern shc_temp_slot g_temp_files[SHCPREP_TEMP_SLOTS];
extern int g_temp_file_count;
extern char *g_temp_path_scratch;
extern char g_str_dot_tmp[];

// Append ".tmp" to make_temp_name's result and open it for binary update.
// Return the stream, borrowed until close_and_delete_temp_files, or null
// when the table has reached its limit. A failed open or allocation
// reports its message and exits.
shc_file *SHC_CDECL open_temp_file(void);

// Close and delete each file, free its path and clear the open count.
// A failed close or deletion reports its message and exits immediately
// with SHCPREP_EXIT_FATAL. That exit skips finish_and_exit's cleanup.
void SHC_CDECL close_and_delete_temp_files(void);

// The most bytes of argument a message record holds.
#define SHCPREP_MESSAGE_ARG_LIMIT 255

// Append code at line of file to the request's message file. Return 0.
// Without g_installed_cmn_info do nothing. Report an information message
// only when driver_flags has SHC_CMN_SHOW_INFO set or message_all is 1.
//
// A record holds the 2-byte code, 4-byte line, two zero bytes, 2-byte
// file ID, 1-byte argument length and the argument. A null file means
// the first file. An unlisted file has ID zero. A null arg takes no
// bytes. Otherwise the length including the NUL passes through a signed
// short before it is limited to SHCPREP_MESSAGE_ARG_LIMIT bytes.
// Truncation drops the NUL.
//
// After closing the file, add a C or C++ error to err_count, a C or C++
// warning to warn_count and an information message to info_count. Fatal
// and internal errors go uncounted. A failed open, write or close calls
// report_fatal_io_error.
short SHC_CDECL append_message(const char *file, int line,
                               int code, const char *arg);

// report_fatal_io_error takes a fatal error's text from entry
// code - SHCPREP_C_FATAL_FIRST. Only the entries for SHC_MSG_OPEN_FAILED
// through SHC_MSG_WRITE_FAILED hold text.
#define SHCPREP_FATAL_SLOTS (SHC_MSG_WRITE_FAILED - SHCPREP_C_FATAL_FIRST + 1)
extern char *g_fatal_msg_table[SHCPREP_FATAL_SLOTS];
extern char *g_fatal_internal_msg;
extern char g_fatal_code_buf[];
extern char g_fmt_pct_d[];
extern char g_str_nl_indent[];
extern char g_str_line0_sep[];
extern char g_str_space[];

// Print the source name, line zero and code on stdout. A C fatal error
// must be one of the four in g_fatal_msg_table. Print its text and end
// the run with SHC_STAGE_STATUS_FATAL. A C internal error prints
// "Internal error" and any other class gets no text. Both end it with
// SHC_STAGE_STATUS_INTERNAL. Delete the temporary files before exiting
// and set SHC_STAGE_MESSAGE_PRINTED so the driver omits its leading
// newline.
void SHC_CDECL report_fatal_io_error(int code);

// Return the position after the last backslash, slash or colon in path,
// or zero for a bare name.
int SHC_CDECL file_name_offset(const char *path);

// Copy the last component of src to dst with its NUL. A final separator
// gives an empty name. Return 0 if src has a separator and 1 otherwise.
// A null argument returns -1 without copying. Both the starting offset
// and the length of the name must fit in a signed short.
short SHC_CDECL copy_file_name(char *dst, const char *src);

// Copy src and its NUL to dst and return 0. The short index permits at
// most 32767 bytes before the NUL.
int SHC_CDECL copy_path_string(char *dst, const char *src);

// In the first len bytes of path, only a backslash outside a multibyte
// character separates the basename. Return 0 for a space, a '-' or a
// byte above 0x80 in that name, and 1 otherwise. From R31 on, stop at
// the first refused byte and put its address in *invalid unless invalid
// is null. A valid name leaves *invalid alone.
#if SHC_RELEASE >= 5031
int SHC_CDECL is_valid_dos_basename(char *path, int len,
                                    char **invalid);
#else
int SHC_CDECL is_valid_dos_basename(const char *path, int len);
#endif

// Unless disable is 1, catch SIGINT with handle_interrupt_signal and
// SIGILL, SIGSEGV, SIGBREAK and SIGABRT with handle_fatal_signal. In the
// native build stock_signal skips SIGBREAK and translates the other
// signal numbers to the host's.
void SHC_CDECL install_signal_handlers(int disable);

// Delete the temporary files and end the run with
// SHC_STAGE_STATUS_INTERRUPT.
void SHC_CDECL handle_interrupt_signal(int sig);

// Delete the temporary files and end the run with
// SHC_STAGE_STATUS_FATAL_SIGNAL. A C++ front end request with errors and
// SHC_CMN_STAGE_TIMES clear would go back to disk first and end the run
// with SHC_STAGE_STATUS_ERROR. SHCPREP stamps its own request with
// SHC_CMN_PREP, so it never takes that path.
void SHC_CDECL handle_fatal_signal(int sig);

#if SHC_RELEASE < 5101
// The rows use the phase numbers in shc_cmn_phase.h.
extern char *g_phase_banners[];
// Print phase's banner to stderr, end the line and flush the stream.
void SHC_CDECL print_banner(short phase);
#endif

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(SHC_OFFSETOF(shc_cmn_info, msg_path) == 0x60 &&
                      SHC_OFFSETOF(shc_cmn_info, info_count) == 0x160,
                  shcprep_message_layout);
#endif

#endif // SHCPREP_IO_H
