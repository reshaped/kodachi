// Buffered output streams, raw request/line I/O, temporary files, environment
// paths, diagnostic .msg emission, signal handlers, and front-end driver
// lifecycle entry points.
#ifndef SHCFRT_IO_H
#define SHCFRT_IO_H

#include "shcfrt_crt.h"
#include "shcfrt_token.h"

// Temporary file table capacity (10 slots, of which SHCFRT_TEMP_LIMIT == 8 may
// be open simultaneously).
#define SHCFRT_TEMP_SLOTS 10

// Static stream descriptors and active stream pointers for intermediate
// outputs: .ila, .sym, .int, .swi, deferred string temp, .lst/.obl, .db1,
// .asl, and (from R31 on) .dwi. g_lst_stream stays null until init_frontend
// opens the earlier intermediate files, so a startup open error under
// -listfile faults if fatal_exit dereferences g_lst_stream->fp.
extern shcfrt_stream g_iobuf_ila;
extern shcfrt_stream g_iobuf_sym;
extern shcfrt_stream g_iobuf_init;
extern shcfrt_stream g_iobuf_swi;
extern shcfrt_stream g_iobuf_tmp;
extern shcfrt_stream g_iobuf_lst;
extern shcfrt_stream g_iobuf_dbg;
extern shcfrt_stream g_iobuf_asl;
extern shcfrt_stream *g_buf_ila;
extern shcfrt_stream *g_buf_sym;
extern shcfrt_stream *g_init_stream;
extern shcfrt_stream *g_buf_swi;
extern shcfrt_stream *g_buf_tmp;
extern shcfrt_stream *g_lst_stream;
extern shcfrt_stream *g_db1_stream;
extern shcfrt_stream *g_asm_out_buf;
#if SHC_RELEASE >= 5031
extern shcfrt_stream g_iobuf_disc;
extern shcfrt_stream *g_disc_stream;
#endif

// File open modes, formatting strings, and debug trace templates defined in
// shcfrt_data.c. From R03 on, g_open_mode_r opens source files in "rb".
extern char g_open_mode_r[];
extern char g_mode_rb[];
extern char g_str_mode_wb[];
extern char g_str_mode_wbp[];
extern char g_empty_str[];
extern char g_str_newline[];
extern char g_str_space[];
extern char g_str_two_spaces[];
extern char g_hex_digits[16];
extern char g_hex_alpha[6];
extern char g_fmt_buf_pdb_ntb[];
extern char g_fmt_buf_write[];
extern char g_fmt_buflsh[];

// Driver state, diagnostic scratch buffer, temporary file table, and
// environment directory state.
extern int g_phase_stage;
extern short g_unused_init_flag;
extern char **g_drv_argv;
extern char g_diag_str_buf[];
extern char g_env_dir_buf[];
extern int g_temp_file_count;
extern shc_temp_slot g_temp_files[SHCFRT_TEMP_SLOTS];
extern char *g_cur_temp_path;
extern char g_ext_tmp[];

#if SHC_RELEASE == 5010
extern char g_env_tmp_name[];
#else
extern char g_str_shc_tmp[];
extern char *g_env_inc_name;
extern char *g_env_lib_name;
extern char *g_env_lib_name2;
extern char *g_env_lib_name3;
extern char *g_env_lib_name4;
#if SHC_RELEASE < 5031 || !defined(_MSC_VER)
extern char g_str_shc_inc[];
extern char g_str_shc_lib[];
extern char g_str_shcpp_inc[];
extern char g_str_shcpp_tmp[];
extern char g_str_shcpp_lib[];
extern char *g_env_tmp_name;

// Select SHC_INC, SHC_TMP, and SHC_LIB when is_cpp is zero, or the SHCPP_*
// counterparts when nonzero (used in R26 and R28).
void SHC_CDECL select_compiler_env_names(int is_cpp);
#endif
#endif

#if SHC_RELEASE <= 5104
extern char *g_temp_name_buf;
extern int g_temp_pid;
#endif
#if SHC_RELEASE >= 5026
extern int g_temp_seq;
#if SHC_RELEASE <= 5104
extern int g_temp_pid_digits;
#endif
#if SHC_RELEASE < 5104
extern char g_fmt_tmp_name[];
#if SHC_RELEASE >= 5032
extern char g_fmt_tmp_id[];
#endif
#endif
#endif

// Fatal stdout message table (populated only at indices 300..303 for codes
// 3300..3303), listing title strings, and stderr phase banners before R01.
extern const char *g_fatal_msg_table[304];
extern const char *g_fatal_internal_msg;
extern char g_fatal_code_buf[];
extern char g_fmt_pct_d[];
extern char g_str_nl_indent[];
extern char g_str_line0_sep[];
extern char g_page_prefix[];
extern char g_page_num_buf[];
extern short g_page_num_len;

#if SHC_RELEASE >= 5031
extern char *g_title_shared;
#else
extern char *g_title_c;
extern char *g_title_cpp;
#endif

#if SHC_RELEASE < 5101
extern const char *g_phase_banner_table[];
#endif

// Append len bytes of data to bs. A full buffer goes to the file only when
// the next byte arrives or buf_flush runs. A failed write reports
// SHC_MSG_WRITE_FAILED and ends the run with SHC_STAGE_STATUS_FATAL. Under
// SHCFRT_DBG_BUF_IO, buf_write only prints the bytes. Its trace passes
// bs->fp, a file handle, to %s.
void SHC_CDECL buf_write(shcfrt_stream *bs, const void *data,
                         int len);

// Write any buffered bytes in bs (0 < bs->pos <= SHCFRT_BUFFER_SIZE) to
// bs->fp and reset bs->pos to 0. A failed write reports SHC_MSG_WRITE_FAILED
// and ends the run with SHC_STAGE_STATUS_FATAL. Under SHCFRT_DBG_BUF_IO,
// buf_flush only prints a line, and bs keeps its bytes.
void SHC_CDECL buf_flush(shcfrt_stream *bs);

// Print len_in bytes from buf in uppercase hexadecimal pairs to stdout for
// debug trace output.
void SHC_CDECL dump_buf_write_debug(const void *buf, int len_in);

// Read up to size bytes from fp into buf. Returns the positive byte count read
// (even on a short read), 0 at clean EOF with zero bytes read, or -1 on a null
// pointer, nonpositive signed size, or stream error.
int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf,
                             unsigned int size);

// Write size bytes from buf to fp as a single item, returning size on success
// or -1 on a null pointer, nonpositive size, or failed write.
int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf,
                              int size);

// Read one line from fp into buf, which holds max_len + 1 bytes, and return
// its length, its newline counted. A last line that lacks a newline gets one.
// Return 0 at the end of the file, and SHCFRT_LINE_TOO_LONG for a line that
// max_len bytes can't hold. Return SHCFRT_LINE_ERROR for a failed read, a
// null pointer or a max_len below 1. From R03 on, a CR before the newline is
// dropped. A Ctrl-Z that ends the file ends the line, and a Ctrl-Z alone
// reads as the end of the file.
int SHC_CDECL read_text_line(char *buf, int max_len,
                             shc_file *fp);

// Borrow env_name's directory path in g_env_dir_buf (with a trailing backslash
// appended when nonempty) until the next call. Returns null if unset or if the
// directory plus trailing backslash exceeds SHCFRT_TMP_DIR_LIMIT; *out_ok is
// cleared to 0 only when the raw value already exceeds SHCFRT_TMP_DIR_LIMIT
// (so an exact-limit value lacking '\\' returns null with *out_ok == 1).
char *SHC_CDECL get_env_dir(const char *env_name, int *out_ok);

// Allocate and return a fresh temporary path stem without ".tmp". Caller owns
// the returned string. In R26 and R28 an unset SHC_TMP (or exact-limit value
// without '\\') falls back to the current directory; in R10 and from R31 on
// any null get_env_dir result reports SHC_MSG_BAD_ENV_VAR and exits 9.
char *SHC_CDECL make_temp_name(const char *unused);

// Create and open a new ".tmp" binary update stream in g_temp_files, returning
// the borrowed stream or null once SHCFRT_TEMP_LIMIT (8) slots are active.
// Allocation or open failure reports a 3xxx diagnostic and exits 9.
shc_file *SHC_CDECL open_temp_file(void);

// Close and remove every open temporary file in g_temp_files, free its path,
// and reset g_temp_file_count to zero. Close or unlink failure reports
// SHC_MSG_CLOSE_FAILED or SHC_MSG_DELETE_FAILED and exits 9.
void SHC_CDECL close_and_delete_temp_files(void);

// Validate the basename component of an #include header name (len bytes at
// path, split only at non-multibyte '\\'). Returns 0 if the basename contains
// ' ', '-', or any byte > 0x80, and 1 otherwise. From R31 on, stops at the
// first invalid byte and stores its address in *invalid when non-null.
#if SHC_RELEASE >= 5031
int SHC_CDECL validate_basename_chars(char *path, int len,
                                      char **invalid);
#else
int SHC_CDECL validate_basename_chars(const char *path, int len);
#endif

// Return the byte offset immediately after the last '\\', '/', or ':' in path,
// or 0 when path has no directory separator.
int SHC_CDECL find_basename_offset(const char *path);

// Copy the final path component of src (with its NUL) into dst, returning 0
// when src contained a separator, 1 when bare, or -1 if either pointer is
// null. Offsets and lengths use signed 16-bit indices.
short SHC_CDECL copy_file_name(char *dst, const char *src);

// Write page page_no_arg's heading to buf, with a newline and a NUL, and
// return its length without the newline. The title comes first, padded with
// spaces to list_width - 31 columns, or 97 when list_width is 0. The
// timestamp follows, then the page number right-aligned in four columns.
// From R31 on there is one title, and earlier releases take the C++ title for
// a C++ request. A negative page number, or any step that fails, reports
// SHC_MSG_TITLE_FAILED and exits with SHCFRT_EXIT_INTERNAL.
//
// Before R31, g_page_prefix has 6 bytes, and padding a page number of fewer
// than four digits writes up to three spaces past it. From R31 on it has 12.
short SHC_CDECL format_listing_title(char *buf, short page_no_arg);

// Append one record to the request's .msg file and return 0: msg_id in two
// bytes, line_no in four, two zero bytes and file_name's tag in two, then the
// argument's length in one byte and its bytes. A null file_name takes the
// first tag, and a name that no tag has takes 0. The argument's length counts
// its NUL, narrows to a short and then stops at 255. A null arg has length 0.
// Nothing is written before g_installed_cmn_info is set. A failed open,
// write or close of the .msg file goes to report_fatal_io_error.
//
// A message below 1000 is written only while driver_flags has
// SHC_CMN_SHOW_INFO or message_all is 1. 2xxx and 6xxx count as errors, 1xxx
// and 5xxx as warnings, and those below 1000 as information.
short SHC_CDECL report_cmn_message(const char *file_name,
                                   int line_no, int msg_id,
                                   const char *arg);

// Report msg_id at line of the file whose tag is file_id, with arg as its
// argument. From R26 on, a message below 1000 is dropped while the request's
// message_all is 0. A message of 2000 or more sets
// SHCFRT_EXPR_ERROR_RECORDED in g_expr_err_flags, and parse_expr and its kin
// then discard the tree they built. A tag that no file has reports
// SHCFRT_MSG_UNKNOWN_FILE_ID and ends in
// fatal_exit(SHC_STAGE_STATUS_INTERNAL).
void SHC_CDECL emit_diag_by_file_id(int file_id, int line,
                                    int msg_id, const char *arg);

// Report msg_id as emit_diag_by_file_id does, with the len bytes at str as
// its argument. The bytes need no NUL, since they are copied to
// g_diag_str_buf and ended there, and len + 1 must fit that buffer. A null
// str gives an empty argument.
void SHC_CDECL emit_diag_with_len_str(int file_id, int line,
                                      int msg_id, const char *str,
                                      int len);

// Print code to stdout as a message against the request's source file at
// line 0, then delete the temporary files and exit. A 4xxx code is followed
// by the internal error's text. A 3xxx code is followed by its text from
// g_fatal_msg_table, which holds one only for 3300 to 3303. The exit status
// is SHC_STAGE_STATUS_FATAL for a 3xxx code and SHC_STAGE_STATUS_INTERNAL for
// any other, with SHC_STAGE_MESSAGE_PRINTED set: 41 or 43.
void SHC_CDECL report_fatal_io_error(int code);

// Clean up as g_phase_stage requires and exit with SHC_STAGE_EXIT_CODE(code).
// The driver shifts the exit status right by one to read code. Before
// parsing, once the request has been read, fatal_exit deletes the temporary
// files and closes an open listing. While parsing, it records the line
// reached in source_lines and lists that line under SHC_LIST_EXPANSION.
// term_frontend then finishes the phase and writes the request back. From
// term_frontend on, it deletes the temporary files alone. The first two
// stages set SHCFRT_PHASE_ABORTING first, so a fatal_exit during their
// cleanup exits at once.
void SHC_CDECL fatal_exit(int code);

// Unless disable is 1, catch SIGINT with handle_interrupt_signal, and
// SIGBREAK, SIGILL, SIGABRT and SIGSEGV with handle_crash_signal.
void SHC_CDECL install_signal_handlers(int disable);

// Delete the temporary files and exit with SHCFRT_EXIT_INTERRUPT, 13.
void SHC_CDECL handle_interrupt_signal(int sig);

// Delete the temporary files and exit with SHCFRT_EXIT_FATAL_SIGNAL, 15.
// From R26 on, a C++ request in the front end's phase, with err_count above
// 0 and SHC_CMN_STAGE_TIMES clear, exits with SHCFRT_EXIT_ERROR, 7, instead.
// Its .cmn file is written again before that exit.
void SHC_CDECL handle_crash_signal(int sig);

#if SHC_RELEASE < 5101
// Print phase_id's line from g_phase_banner_table to stderr, then a
// newline.
void SHC_CDECL print_banner(short phase_id);
#endif

// Run the front end on the request that argv[1] names, then exit through
// fatal_exit: with SHC_STAGE_STATUS_ERROR after errors,
// SHC_STAGE_STATUS_WARNING after warnings and 0 otherwise. A source that
// ends before any line to parse reports SHCFRT_MSG_EMPTY_TRANSLATION_UNIT as
// an error. If it held #pragma asm blocks, emit_empty_tu emits them alone
// instead.
void SHC_CDECL shcfrt_main(int argc, char **argv);

// Read the request, open its outputs and the source, and return 0 with the
// first source line read. A source that ends before any line to parse
// returns nonzero. A request that can't be read, or an output or source that
// can't be opened, ends the run. argc is unused.
short SHC_CDECL init_frontend(int argc, char **argv);

// Report SHCFRT_MSG_AST_POOL_EXHAUSTED at the current token, and end in
// fatal_exit(SHC_STAGE_STATUS_FATAL), once the expression pool is spent.
void SHC_CDECL ast_oom_handler(void);

// Finish the phase. Flush every output, append the deferred strings to .int,
// delete the temporary files and close the outputs. Then write the request
// back to argv[1] with its switch and symbol bounds set. On a normal finish,
// at SHCFRT_PHASE_SHUTDOWN, it first emits the pending globals and reports a
// conditional left open. A failed close of an output ends in
// fatal_exit(SHC_STAGE_STATUS_FATAL). argc is unused.
void SHC_CDECL term_frontend(int argc, char **argv);

// Copy the string records deferred to the temporary file onto the end of
// .int, after every initializer that refers to them. Both streams must be
// flushed first. A failed read reports SHC_MSG_READ_FAILED and a failed
// write SHC_MSG_WRITE_FAILED, and either ends in
// fatal_exit(SHC_STAGE_STATUS_FATAL).
void SHC_CDECL copy_str_temp_to_init(void);

// Print g_cur_tok's fields to stdout, with a floating constant's bytes.
void SHC_CDECL dump_cur_tok_debug(void);

#endif // SHCFRT_IO_H
