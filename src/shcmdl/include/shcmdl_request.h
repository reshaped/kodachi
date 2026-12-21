// The request, as SHCMDL reads it from its .cmn file and writes it back
// (platform/cmn_reader.c and cmn_writer.c). The record is shc_cmn_info,
// in src/common/shc_cmn_wire.h. Also the request's messages
// (diag_and_path.c), the temporary files and environment directories
// (temp_and_env.c), and the signal handlers (cmn_writer.c).
#ifndef SHCMDL_REQUEST_H
#define SHCMDL_REQUEST_H

#include "shcmdl_crt.h"

// The request while read_cmn_file builds it, and the same record after.
extern shc_cmn_info *g_pending_cmn_info;
// The request once read_cmn_file has closed its file, and null before.
// report_cmn_message records nothing while it is null.
extern shc_cmn_info *g_installed_cmn_info;
// From R26 on, a copy of the path the request was read from, which
// handle_crash_signal can write it to again. write_cmn_file frees it.
extern char *g_cmn_path;
// The bytes that followed the request in its file, in a temporary file, or
// null.
extern shc_file *g_cmn_trailing_fp;
// The bytes of the fixed record and of the C++ block in a .cmn file, each as
// the file gave it.
extern short g_cmn_info_size;
extern short g_cpp_info_size;
// 1 when the request's banner isn't this compiler's, as read_cmn_body found.
extern short g_cmn_version_mismatch;
// The compiler's version and copyright lines. A request carries the lines of
// the compiler that wrote it, as banner_title and banner_copyright.
extern char g_shc_version_str[];
extern char g_shc_copyright_str[];

// The modes the work, request and temporary files open with.
extern char g_mode_wb[];
extern char g_mode_rbp[];
extern char g_mode_rb[];
extern char g_mode_ab[];
extern char g_mode_wbp[];
// "", the current directory for R26's and R28's temporary files.
extern char g_empty_str[];
// The pieces of fatal_error_exit's line, and its text for an internal error.
extern char g_fmt_pct_d[];
extern char g_str_space[];
extern char g_str_line0_sep[];
extern char g_str_nl_indent[];
extern char *g_fatal_internal_msg;
// The texts of the fatal messages, by code - FATAL_TABLE_BASE. Only
// SHC_MSG_OPEN_FAILED to SHC_MSG_WRITE_FAILED have one.
#define FATAL_TABLE_BASE 3000
#define SHCMDL_FATAL_MSG_COUNT (SHC_MSG_WRITE_FAILED - FATAL_TABLE_BASE + 1)
extern char *g_fatal_msg_table[SHCMDL_FATAL_MSG_COUNT];
// fatal_error_exit's code, in decimal.
extern char g_fatal_code_buf[];

// "SHC_TMP", and before R31 the other names select_compiler_env_names
// chooses among.
extern char g_str_shc_tmp[];
#if SHC_RELEASE < 5031
extern char g_str_shcpp_tmp[];
extern char g_str_shcpp_lib[];
extern char g_str_shcpp_inc[];
extern char g_str_shc_lib[];
extern char g_str_shc_inc[];
#endif
// ".tmp", the extension open_temp_file adds.
extern char g_ext_tmp[];
#if SHC_RELEASE <= 5104
#if SHC_RELEASE < 5104
// make_temp_name's formats before and, from R31 on, after the request is
// installed.
extern char g_fmt_tmp_name[];
#if SHC_RELEASE >= 5032
extern char g_fmt_tmp_id[];
#endif
#endif
// make_temp_name's last name.
extern char *g_temp_name_buf;
// The process ID make_temp_name puts in a name, and its decimal digits. R10's
// ID grows by one for each name.
extern int g_temp_pid_digits;
extern int g_temp_pid;
#endif
// The names make_temp_name has made, which R26 to R04 count in a name.
extern int g_temp_seq;
// get_env_dir's result.
extern char g_env_dir_buf[];
// The temporary files open_temp_file has open, each with its path.
extern int g_temp_file_count;
extern shc_temp_slot g_temp_files[];
// The path open_temp_file is building. It is null between calls.
extern char *g_cur_temp_path;
// The variables select_compiler_env_names chooses. Only R26's and R28's
// make_temp_name reads one, g_env_tmp_name.
extern char *g_env_inc_name;
extern char *g_env_tmp_name;
extern char *g_env_lib_name;
extern char *g_env_lib_alt1;
extern char *g_env_lib_alt2;
extern char *g_env_lib_alt3;

#if SHC_RELEASE < 5101
// The phases' banners, by phase.
extern char *g_phase_banners[];

// diag_and_path.c: write g_phase_banners[phase] and a newline to stderr, and
// flush it.
void SHC_CDECL print_banner(short phase);
#endif

// cmn_reader.c
//
// No reader below returns a failure. Each calls report_cmn_message and exits.
// Until read_cmn_file sets g_installed_cmn_info, which it does after it closes
// the file, report_cmn_message records nothing. So a failed open, read,
// allocation or close ends the run with its status and no message. Only
// SHC_MSG_VERSION_MISMATCH is recorded. A read that gets some of its bytes
// passes as a whole one.

// Read the request at path into g_pending_cmn_info, install it as
// g_installed_cmn_info and return it. The record, its strings and its list
// nodes are separate allocations. phase_mode goes in the record, in place of
// the file's, and decides whether the bytes after the request are kept. R26
// and R28 also pass select_compiler_env_names whether the request has a C++
// block. From R26 on a copy of path goes in g_cmn_path, whose allocation goes
// unchecked.
//
// A failed open or close exits with SHCMDL_EXIT_FATAL, passing
// SHC_MSG_OPEN_FAILED or SHC_MSG_CLOSE_FAILED. A banner mismatch is recorded
// as SHC_MSG_VERSION_MISMATCH once the request is installed, and exits with
// SHCMDL_EXIT_FATAL. Only the native build checks that the file's record is as
// large as shc_cmn_info.
shc_cmn_info *SHC_CDECL read_cmn_file(short phase_mode,
                                      const char *path);

// Take a status of 0 or -1 as a failed read, and exit with SHCMDL_EXIT_FATAL,
// passing SHC_MSG_READ_FAILED. For a read_cmn_bytes result either value means
// nothing was read. read_cmn_trailing_file also passes it write_cmn_bytes'
// results, so a failed write there exits as a failed read does.
void SHC_CDECL check_cmn_read_status(int status);

// Read the fixed record, g_cmn_info_size bytes, over *info. Its pointers keep
// the writer's values until read_cmn_body replaces them.
void SHC_CDECL read_cmn_header(shc_cmn_info *info, shc_file *fp);

// Read what follows the fixed record into *info: a count and
// SHC_CMN_STRING_COUNT strings, then the eight lists and the C++ block.
// list_bin_path follows. R31 adds iop_path and dwi_path. R32 adds temp_id.
// A count other than SHC_CMN_STRING_COUNT exits with SHCMDL_EXIT_INTERNAL,
// passing SHC_MSG_BAD_STRING_COUNT, once the strings are read.
//
// g_cmn_version_mismatch becomes 1 when banner_title or banner_copyright
// differs from this compiler's, and 0 otherwise. Before R31 a request whose
// cpp_info came nonzero from the writer skips the check. From R31 on a
// preprocess-only request skips it. There the original reads the block's
// preprocessor byte without testing cpp_info, so a request whose banner
// differs and that has no block reads through null. The native build counts
// that request as a mismatch.
void SHC_CDECL read_cmn_body(shc_cmn_info *info, shc_file *fp);

// Read a string written as a 2-byte length, which counts the NUL, and its
// bytes. *out_str gets a new copy, or null for a length of 0. The copy ends in
// a NUL only if the file's bytes do.
void SHC_CDECL read_cmn_string(char **out_str, shc_file *fp);

// Each list reader sets *head to the list it reads: a 2-byte count, then that
// many nodes, in the file's order. This one reads the sections, each
// SHC_CMN_SECTION_SIZE bytes, then name_len bytes and a NUL when name_len
// isn't 0. A section without a name gets a null name, and each section a null
// aux.
void SHC_CDECL read_cmn_section_list(shc_cmn_section **head,
                                     shc_file *fp);

// Read the macro options, each a string as read_cmn_string reads one. A
// length of 0 exits with SHCMDL_EXIT_INTERNAL, passing SHC_MSG_EMPTY_DEFINE.
void SHC_CDECL read_cmn_str_list(shc_cmn_str_node **head,
                                 shc_file *fp);

// Read the include directories as the macro options are read, and leave each
// node's len unset. A length of 0 exits with SHCMDL_EXIT_INTERNAL, passing
// SHC_MSG_EMPTY_PATH.
void SHC_CDECL read_cmn_include_list(shc_cmn_sized_str **head,
                                     shc_file *fp);

// Read the -preinclude names as the include directories are read. Each node's
// len gets the name's length without its NUL.
void SHC_CDECL read_cmn_preinclude_list(shc_cmn_sized_str **head,
                                        shc_file *fp);

// Read the source files' tags. Each is a 2-byte tag, a 2-byte length that
// counts the NUL, and the name, and len keeps the length. A length of 0 exits
// with SHCMDL_EXIT_INTERNAL, passing SHC_MSG_EMPTY_FILE_TAG.
void SHC_CDECL read_cmn_tagged_str_list(shc_cmn_file_tag **head,
                                        shc_file *fp);

// Read a list of shc_cmn_inline_record onto *head, which must be null on
// entry. A count of 0 leaves it alone. The request holds two such lists, its
// inline candidates and its inline_asm spans.
void SHC_CDECL read_cmn_inline_list(shc_cmn_inline **head,
                                    shc_file *fp);

// Read a list of shc_cmn_switch_record onto *head, which must be null on
// entry. A count of 0 leaves it alone.
void SHC_CDECL read_cmn_switch_list(shc_cmn_switch **head,
                                    shc_file *fp);

// Read the C++ block's 16-bit size. Unless it is 0, keep it in
// g_cpp_info_size for write_cmn_cpp_info, read the block into a new *out_cpp,
// then its string count, unchecked, and its five strings. A size of 0 leaves
// *out_cpp and g_cpp_info_size alone. The native build takes a block smaller
// than shc_cmn_cpp_info as a failed read, since its string pointers would lie
// past the allocation.
void SHC_CDECL read_cmn_cpp_info(struct shc_cmn_cpp_info **out_cpp,
                                 shc_file *fp);

// Copy the bytes left in fp to a new temporary file from open_temp_file, and
// point g_cmn_trailing_fp at its stream. write_cmn_file opens the request's
// own .cmn file with "wb", which empties it, so the bytes after the request go
// to a temporary file first. remove_temp_files closes it. A file with no bytes
// left sets g_cmn_trailing_fp to null. So does a phase_mode of
// SHC_CMN_CONTROL, which reads one byte and ignores even its failure.
void SHC_CDECL read_cmn_trailing_file(shc_file *fp,
                                      short phase_mode);

// cmn_writer.c
//
// write_cmn_file and the writers it calls return no failure either. Each
// records the message it passes, against the request's src_file, and exits
// with SHCMDL_EXIT_FATAL.

// Write the request g_installed_cmn_info points to into a new file at path,
// then the bytes read_cmn_trailing_file kept. The record goes out as it is,
// with the phase_mode it has now. mode goes unused. A failed open or close
// passes SHC_MSG_OPEN_FAILED or SHC_MSG_CLOSE_FAILED. From R26 on, free
// g_cmn_path and set it to null, even when path is another file. Return 0.
short SHC_CDECL write_cmn_file(short mode, const char *path);

// Take a status of -1 as a failed write, and pass SHC_MSG_WRITE_FAILED. A
// status of 0 passes. write_cmn_trailing_file also passes it read_cmn_bytes'
// results, which give 0 at the end of the file.
void SHC_CDECL check_cmn_write_status(int res);

// Write the fixed record, the first g_cmn_info_size bytes of *info.
void SHC_CDECL write_cmn_header(const shc_cmn_info *info,
                                shc_file *fp);

// Write what the fixed record points to, in the order read_cmn_body reads it:
// SHC_CMN_STRING_COUNT and that many strings, then the lists and the C++
// block. list_bin_path follows, then iop_path and dwi_path from R31 on,
// and temp_id from R32 on. The writer ignores mode.
void SHC_CDECL write_cmn_body(shc_cmn_info *info, shc_file *fp,
                              int mode);

// Write *str_ptr as a 2-byte length, which counts the NUL, and its bytes. A
// null string is a length of 0 alone.
void SHC_CDECL write_cmn_string(char **str_ptr, shc_file *fp);

// Each list writer writes a 2-byte count, then each node of the list in
// order. This one writes the first SHC_CMN_SECTION_SIZE bytes of each
// section, then its name and NUL when name_len isn't 0.
void SHC_CDECL write_cmn_section_list(shc_cmn_section **head_ptr,
                                      shc_file *fp);

// Write each macro option as write_cmn_string writes a string.
void SHC_CDECL write_cmn_str_list(shc_cmn_str_node **head_ptr,
                                  shc_file *fp);

// Write each include directory as a macro option is written. Its length is
// strlen's, since read_cmn_include_list sets no len.
void SHC_CDECL write_cmn_include_list(shc_cmn_sized_str **head_ptr,
                                      shc_file *fp);

// Write each -preinclude name as a macro option is written. Its length is the
// node's len and the NUL, not strlen's.
void SHC_CDECL write_cmn_preinclude_list(shc_cmn_sized_str **head_ptr,
                                         shc_file *fp);

// Write each source file's tag, its length with the NUL, by strlen, and its
// name.
void SHC_CDECL write_cmn_tagged_str_list(shc_cmn_file_tag **head_ptr,
                                         shc_file *fp);

// Write each node as a shc_cmn_inline_record, without its link or padding.
void SHC_CDECL write_cmn_inline_list(shc_cmn_inline **head_ptr,
                                     shc_file *fp);

// Write each node as a shc_cmn_switch_record, without its link.
void SHC_CDECL write_cmn_switch_list(shc_cmn_switch **head_ptr,
                                     shc_file *fp);

// Write g_cpp_info_size as 2 bytes, and nothing more when it is 0. Otherwise
// the C++ block's bytes follow, then SHC_CMN_CPP_STRING_COUNT and the block's
// five paths as strings.
void SHC_CDECL write_cmn_cpp_info(struct shc_cmn_cpp_info **ext_ptr,
                                  shc_file *fp);

// Copy the bytes read_cmn_trailing_file kept in g_cmn_trailing_fp to dst_fp.
// Then set g_cmn_trailing_fp to null and remove the temporary files. A failed
// write, or a failed read after the first, passes SHC_MSG_WRITE_FAILED. A
// failed first read goes unchecked: the loop writes ch, still unset, before it
// reads again.
void SHC_CDECL write_cmn_trailing_file(shc_file *dst_fp);

// Read up to size bytes from fp into buf. Return the count read, which may be
// short, or 0 at the end of the file. Return -1 for a null fp or buf, a size
// of 0 or past INT_MAX, or an error.
int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf,
                             unsigned int size);

// Write size bytes from buf to fp as one item. Return size, or -1 for a null
// fp or buf, a size below 1, or a failed write.
int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf,
                              int size);

// Unless disable is 1, install handle_interrupt_signal for SHC_SIGINT and
// handle_crash_signal for SHC_SIGBREAK, SHC_SIGILL, SHC_SIGABRT and
// SHC_SIGSEGV.
void SHC_CDECL install_signal_handlers(int disable);

// Remove the temporary files and exit with SHCMDL_EXIT_INTERRUPT.
void SHC_CDECL handle_interrupt_signal(int sig);

// Remove the temporary files and exit with SHCMDL_EXIT_FATAL_SIGNAL. From R26
// on, a C++ request in the SHC_CMN_FRT phase with err_count above 0 and
// SHC_CMN_STAGE_TIMES clear is written back to g_cmn_path first, and the exit
// is SHCMDL_EXIT_ERROR. SHCMDL's request is in SHC_CMN_MDL, so it never takes
// that exit.
void SHC_CDECL handle_crash_signal(int sig);

// diag_and_path.c

// Append message code at line linno of file to the request's msg_path, with
// extra as its text, and return 0. Do nothing while g_installed_cmn_info is
// null. The record names file by its tag in file_tags, or by 0 if it isn't
// there, and a null file takes the first entry's. A message's category is
// code / 1000. A category 0 message is recorded only when driver_flags has
// SHC_CMN_SHOW_INFO or message_all is 1. A recorded message counts in
// err_count for category 2 or 6, in warn_count for 1 or 5, and in info_count
// for 0. A text of up to 255 bytes with its NUL is written whole, and a
// longer one is cut to its first 255. The length is narrowed to a short
// first, so a text of 32767 bytes or more can wrap. A failure on the message
// file exits through fatal_error_exit.
short SHC_CDECL report_cmn_message(const char *file, int linno,
                                   int code, const char *extra);

// Print code's message to stdout, for a message file that can't be written,
// remove the temporary files and exit. After a newline the line reads "  ",
// the request's src_file, "(0) : ", the code and its text. A 3xxx code takes
// its text from g_fatal_msg_table, which must hold it, and a 4xxx code is an
// internal error. The status is SHC_STAGE_STATUS_FATAL for a 3xxx code and
// SHC_STAGE_STATUS_INTERNAL for any other, with SHC_STAGE_MESSAGE_PRINTED
// set.
void SHC_CDECL fatal_error_exit(int code);

// temp_and_env.c
//
// Each failure below passes its message to report_cmn_message, and exits with
// SHCMDL_EXIT_FATAL.

// Create a temporary file, named by make_temp_name and g_ext_tmp, open it
// "wb+" and add it to g_temp_files, which owns its path. Return its stream,
// or null when SHC_TEMP_FILE_SLOTS are open already. A failed allocation
// passes SHC_MSG_MEMORY_OVERFLOW, and a failed open SHC_MSG_OPEN_FAILED.
shc_file *SHC_CDECL open_temp_file(void);

// Return a newly allocated name for a temporary file, without an extension,
// which the caller frees. unused goes unused.
//
// R10's name is the directory and eight decimal digits of an ID, least
// significant first. The ID starts as the process ID and grows by one each
// call. From R26 to R04 the name is the directory, the process ID, a dot and
// the count of names made before. From R08 on it is the directory and four
// hex digits of a count that starts at 1. SHCMDL makes its one name before
// the request is installed, so the name never carries temp_id or the phase.
//
// The directory is SHC_TMP's, through get_env_dir. R26 and R28 read the
// variable g_env_tmp_name names, which is SHCPP_TMP for a C++ request. Without
// a directory, R26 and R28 use the current one unless the value passes
// SHCMDL_DIR_LIMIT. Every other case passes SHC_MSG_BAD_ENV_VAR. A failed
// allocation, and in R26 through R31 a null from stock_tmpnam, passes
// SHC_MSG_MEMORY_OVERFLOW. From R08 on the name after count 0xffff passes
// SHC_MSG_OPEN_FAILED.
char *SHC_CDECL make_temp_name(const char *unused);

// Return the directory env_name's value names, in g_env_dir_buf, with a
// backslash at its end. The buffer holds it until the next call. An empty
// value returns "". An unset variable returns null, as does a value of
// SHCMDL_DIR_LIMIT bytes without the backslash. A longer value returns null
// and sets *out_ok to 0, which is 1 otherwise.
char *SHC_CDECL get_env_dir(const char *env_name, int *out_ok);

#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5031
// Point g_env_inc_name, g_env_tmp_name and g_env_lib_name at SHC_INC, SHC_TMP
// and SHC_LIB, or for a C++ request, is_cpp nonzero, at SHCPP_INC, SHCPP_TMP
// and SHCPP_LIB. g_env_lib_alt1 to g_env_lib_alt3 take the same library
// variable. Only R26 and R28 have it, and call it from read_cmn_file.
void SHC_CDECL select_compiler_env_names(int is_cpp);
#endif

// Close and delete each file in g_temp_files, free its path and empty the
// table. A failed close passes SHC_MSG_CLOSE_FAILED, and a failed delete
// SHC_MSG_DELETE_FAILED.
void SHC_CDECL remove_temp_files(void);

// diag_and_path.c

// Copy the last component of path src to dst. Return 1 when src has no
// directory part and 0 when it has one. Return -1 for a null src or dst.
short SHC_CDECL copy_file_basename(char *dst, char *src);

// Return the offset just past path's last backslash, colon or slash, or 0
// when it has none.
int SHC_CDECL find_basename_offset(const char *path);

// Copy the string src, NUL included, to dst and return 0. A short indexes it,
// so src must hold at most 32767 characters.
int SHC_CDECL copy_path_string(char *dst, char *src);

// Find the switch numbered key in info's switch_positions. Return 1 and set
// *out_val to its offset in the .swi file. Return 0, leaving *out_val alone,
// when info is null or doesn't list key.
int SHC_CDECL find_switch_offset(shc_cmn_info *info, int key,
                                 int *out_val);

#endif // SHCMDL_REQUEST_H
