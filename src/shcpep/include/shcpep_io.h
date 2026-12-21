// SHCPEP's file transfers, diagnostics, temporary files and signals.
#ifndef SHCPEP_IO_H
#define SHCPEP_IO_H

#include "shcpep_crt.h"

// Read with "rb" and write with "wb". Temporary files use "wb+" and
// the message file uses "ab".
extern char g_mode_rb[];
extern char g_str_mode_wb[];
extern char g_mode_wbp[];
extern char g_str_mode_ab[];

// Read up to size bytes from fp into buf. Return the number read even
// if an error follows. With no bytes read, return 0 for clean EOF and
// -1 otherwise. A null pointer or a size outside 1 through INT_MAX
// returns -1 without reading.
int SHC_CDECL read_file_bytes(shc_file *fp, void *buf,
                              unsigned int size);

// Write size bytes from buf as a single item. Return size on success
// and -1 for a failed write, a null pointer or a nonpositive size.
int SHC_CDECL write_file_bytes(shc_file *fp, const void *buf,
                               int size);

// Return the number of bytes before the NUL, or 0 for a null s.
int SHC_CDECL string_length(const char *s);

#define SHCPEP_EXIT_FATAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL)
#define SHCPEP_EXIT_INTERNAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERNAL)

#define SHCPEP_FATAL_BASE 3000
#define SHCPEP_INTERNAL_BASE 4000

// Report msgno at line linno of the file tagged filno. Only the low
// 16 bits of each number count. Treat the line as unsigned and the tag
// and code as signed. Give report_message_by_code the first name with
// that tag. For an unknown tag, pass a null name so the record takes
// the first tag in the list, or zero for an empty list. The frame
// overflow report ends at extra. Other callers pass a fifth argument
// that goes unread.
//
// Codes from 3000 on delete the temporary files and exit, even without
// an installed request. Messages 3000 through 3999 give exit code 9.
// Messages from 4000 on give 11.
#if SHC_VC6 && defined(SHCPEP_DIAGNOSTIC_BODY)
void SHC_CDECL report_compiler_message(short filno, int linno,
                                       short msgno,
                                       const char *extra, ...);
#else
void SHC_CDECL report_compiler_message(int filno, int linno,
                                       int msgno,
                                       const char *extra, ...);
#endif

// Call report_compiler_message without extra text. The code decides
// whether the call returns.
void SHC_CDECL report_fatal_message(short filno, short linno,
                                    short msgno);

// Append code at line linno of file to the request's message file.
// Return 0. Without g_common_info, do nothing. A code below 1000 needs
// bit 0x08 of driver_flags or a message_all value of 1.
//
// A record holds the two-byte code, the four-byte line, two zero bytes,
// the two-byte tag of the first matching name, a length byte and the
// extra text. A null file takes the first tag. A missing name or empty
// list gives tag zero. All SHCPEP callers give a null extra, which
// writes length zero and no text.
//
// For nonnull extra, the length including the NUL passes through a
// signed short before the 255-byte limit. Text of 255 through 32766
// characters loses its NUL. A wrapped length below 255 supplies its
// low byte. A zero low byte, as with 32767 characters, fails the text
// write. SHCPEP prints 3303 and exits with code 41 before counting
// the message. With 32768 characters it writes one byte of text.
//
// After a successful close, count 2xxx and 6xxx as errors, 1xxx and
// 5xxx as warnings and codes below 1000 as information. Other codes
// change no counter. A failed open, write or close ends the run through
// report_message_file_error_and_exit.
short SHC_CDECL report_message_by_code(const char *file, int linno,
                                       int code,
                                       const char *extra);

// Only the last four entries hold text, for codes 3300 through 3303.
extern const char *g_fatal_msg_table[304];
extern const char *g_fatal_internal_msg;
extern char g_fatal_code_buf[];
extern char g_fmt_pct_d[];
extern char g_str_nl_indent[];
extern char g_str_line0_sep[];
extern char g_str_space[];

// Print the source file, line zero and code on stdout. A 3xxx code
// must have text in g_fatal_msg_table. Print it and exit with code 41.
// A 4xxx code gets "Internal error" and any other code gets no text.
// Both exit with 43. Delete the temporary files before exiting. Each
// exit code tells the driver the stage printed its message.
void SHC_CDECL report_message_file_error_and_exit(int code);

// The directory limit counts a final backslash.
#if SHC_RELEASE >= 5101
#define SHCPEP_ENV_LIMIT 227
#elif (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
#define SHCPEP_ENV_LIMIT 111
#else
#define SHCPEP_ENV_LIMIT 116
#endif
extern char g_env_dir_buf[];

// Borrow env_name's directory in g_env_dir_buf until the next call.
// An empty value gives "". A nonempty one gets a trailing backslash
// if it lacks one. Both an unset variable and a value exactly
// SHCPEP_ENV_LIMIT bytes long without a final backslash return null
// with *out_ok set to 1. A longer value returns null and sets *out_ok
// to 0. Success sets it to 1.
char *SHC_CDECL get_env_directory(const char *env_name,
                                  int *out_ok);

#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
extern char g_str_shc_inc[];
extern char g_str_shc_tmp[];
extern char g_str_shc_lib[];
extern char g_str_shcpp_inc[];
extern char g_str_shcpp_tmp[];
extern char g_str_shcpp_lib[];
extern char *g_env_inc_name;
extern char *g_env_tmp_name;
extern char *g_env_lib_name;
extern char *g_env_lib_name2;
extern char *g_env_lib_name3;
extern char *g_env_lib_name4;

// Select SHC_INC, SHC_TMP and SHC_LIB for zero, or the SHCPP_ names
// for nonzero is_cpp. All four library pointers take the same name.
void SHC_CDECL select_env_variable_names(int is_cpp);
#else
// Only R26 and R28 choose the names. All others use "SHC_TMP".
extern char g_env_tmp_name[];
#endif

#if SHC_RELEASE < 5101
// The empty directory name used by R26 and R28.
extern char g_empty_str[];
#endif

#if SHC_RELEASE < 5108
// The last result of make_temp_file_name and the process ID it used.
// The pointer can outlive the allocation.
extern char *g_temp_name_buf;
extern int g_temp_pid;
#endif

#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5108
// The process ID's decimal width and the number of names issued.
extern int g_temp_pid_digits;
extern int g_temp_seq;
#endif

#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5104
// "%s%d.%d" takes the directory, process ID and sequence number.
extern char g_fmt_tmp_name[];
#if SHC_RELEASE >= 5032
// "%s%d%s.%d" inserts the request's temp_id after the process ID.
extern char g_fmt_tmp_id[];
#endif
#endif

// Return a newly allocated name in the directory g_env_tmp_name selects.
// The caller supplies the extension. The argument goes unused.
//
// R10 writes the process ID's low eight decimal digits, units first,
// adding one to the saved ID on each later call. R26 to R04 write the
// decimal process ID, a dot and a count starting at zero. R32 to R04
// insert temp_id after the ID once g_common_info is set.
// From R08 on, the count starts at 1 in four hex digits. Once the
// request is installed, prefix it with the signed low byte of phase_mode
// in at least two hex digits. Installation leaves the count alone. The
// call after 0xffff reports SHC_MSG_OPEN_FAILED and exits.
//
// A null directory reports SHC_MSG_BAD_ENV_VAR and exits with code 9.
// R26 and R28 do so only for values longer than SHCPEP_ENV_LIMIT.
// They use the current directory for any other null. R26 to R31 size
// the buffer from stock_tmpnam. A failed allocation or stock_tmpnam
// call reports SHC_MSG_MEMORY_OVERFLOW and exits with code 9.
char *SHC_CDECL make_temp_file_name(const char *unused);

// Only SHC_TEMP_FILE_SLOTS of the ten slots can be in use. A successful
// open moves g_cur_temp_path to the new slot and clears the pointer.
#define SHCPEP_TEMP_SLOTS 10
extern shc_temp_slot g_temp_files[SHCPEP_TEMP_SLOTS];
extern int g_temp_file_count;
extern char *g_cur_temp_path;
extern char g_ext_tmp[];

// Append ".tmp" to a new name and open it for binary update. Borrow
// the result until close_and_delete_temp_files. Return null when all
// usable slots are taken. A failed allocation or open reports its
// message and exits with code 9.
shc_file *SHC_CDECL open_temp_file(void);

// Close and delete the files, free their paths and reset the count.
// The slots keep the freed path pointers. On a failed close or deletion,
// report 3301 or 3304 and exit with code 9. The count stays unchanged.
// That file and the remaining files stay on disk.
void SHC_CDECL close_and_delete_temp_files(void);

// Unless disable is 1, catch SIGINT with handle_interrupt_signal and
// SIGBREAK, SIGILL, SIGABRT and SIGSEGV with handle_fault_signal.
void SHC_CDECL configure_signal_handlers(int disable);

// Delete the temporary files and exit with code 13. A cleanup failure
// can exit with code 9 first.
void SHC_CDECL handle_interrupt_signal(int sig);

// Delete the temporary files. A cleanup failure gives exit code 9
// instead of the usual 15. From R26 on, a C++ request in phase
// SHC_CMN_FRT with errors and SHC_CMN_STAGE_TIMES clear would be
// written back first and give exit code 7. R26 and R28
// test for a C++ block. Later releases require cpp_mode to equal 1.
// SHCPEP sets SHC_CMN_PEP, so its request never takes that path.
void SHC_CDECL handle_fault_signal(int sig);

#if SHC_RELEASE < 5101
// Indexed by the phase numbers in shc_cmn_phase.h. R10 has no entry
// for SHC_CMN_PREP.
extern const char *g_phase_banner_table[];
// Print phase_id's banner and a newline on stderr, then flush it.
void SHC_CDECL emit_progress_banner(short phase_id);
#endif

#endif // SHCPEP_IO_H
