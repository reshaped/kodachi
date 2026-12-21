// SHCASM's file transfers, diagnostics, temporary files, signals and path
// helpers (platform), and its block pools (relax/pool_allocator.c).
#ifndef SHCASM_PLATFORM_H
#define SHCASM_PLATFORM_H

#include "shcasm_types.h"

// The longest directory get_env_directory takes, with its final backslash.
#if SHC_RELEASE >= 5101
#define SHCASM_ENV_PATH_LIMIT 227
#elif SHC_RELEASE >= 5031
#define SHCASM_ENV_PATH_LIMIT 111
#else
#define SHCASM_ENV_PATH_LIMIT 116
#endif

// The bytes get_full_path's output must hold, and the size of the buffers that
// its callers give it.
#define SHCASM_FULL_PATH_SIZE 252
#if SHC_RELEASE >= 5101
#define SHCASM_FULL_PATH_BUFFER 504
#else
#define SHCASM_FULL_PATH_BUFFER 260
#endif

// The entries of g_fatal_msg_table, whose last text is
// SHC_MSG_WRITE_FAILED's.
#define SHCASM_FATAL_MSG_COUNT 304

// The environment variable that names the temporary files' directory. Only R26
// and R28 choose it, with the five below it, in select_env_variable_names. All
// others use "SHC_TMP".
#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
extern char *g_env_tmp_name;
#else
extern const char g_env_tmp_name[];
#endif
extern char *g_env_inc_name;
extern char *g_env_lib_name;
extern char *g_env_lib_name2;
extern char *g_env_lib_name3;
extern char *g_env_lib_name4;

// The open temporary files. open_temp_file fills the first SHC_TEMP_FILE_SLOTS
// of the slots.
#define SHCASM_TEMP_SLOTS 10
extern shc_temp_slot g_temp_files[SHCASM_TEMP_SLOTS];
extern int g_temp_file_count;
// The path open_temp_file is opening, and null once its slot holds it.
extern char *g_cur_temp_path;
// The last result of make_temp_file_name, which can outlive its allocation, and
// the process ID in it.
extern char *g_temp_name_buf;
extern int g_temp_pid;
// The process ID's decimal width and the number of names issued.
extern int g_temp_pid_digits;
extern int g_temp_seq;
// get_env_directory's result.
extern char g_env_dir_buf[];

// The size classes pool_alloc has met, or null before its first call.
extern shcasm_pool_class_block *g_pool_size_classes;

// Message n's text at entry n - SHCASM_FIRST_FATAL_MESSAGE, or null.
extern char *g_fatal_msg_table[];
extern char *g_fatal_internal_msg;
extern char g_fatal_code_buf[];
#if SHC_RELEASE < 5101
// Each phase's banner, by the phase numbers in shc_cmn_phase.h. R10 has no
// entry for SHC_CMN_PREP.
extern char *g_phase_banner_table[];
#endif

// "", the current directory for R26's and R28's temporary files.
extern char g_empty_str[];
extern char g_str_space[];
// The modes of a temporary file and of the message file.
extern char g_mode_wbp[];
extern char g_str_mode_ab[];
extern char g_ext_tmp[];
// "%s%d.%d" takes the directory, the process ID and g_temp_seq.
extern char g_fmt_tmp_name[];
#if SHC_RELEASE >= 5032
// "%s%d%s.%d" has the request's temp_id after the process ID.
extern char g_fmt_tmp_id[];
#endif
extern char g_fmt_pct_d[];
extern char g_str_nl_indent[];
extern char g_str_line0_sep[];
extern char g_str_shc_inc[];
extern char g_str_shc_lib[];
extern char g_str_shc_tmp[];
extern char g_str_shcpp_inc[];
extern char g_str_shcpp_lib[];
extern char g_str_shcpp_tmp[];

// Unless disable is 1, catch SIGINT with handle_interrupt_signal and SIGBREAK,
// SIGILL, SIGABRT and SIGSEGV with handle_fault_signal.
void SHC_CDECL configure_signal_handlers(int disable);

// Delete the temporary files and exit with SHCASM_EXIT_INTERRUPT. A cleanup
// that fails exits with SHCASM_EXIT_FATAL first.
void SHC_CDECL handle_interrupt_signal(int sig);

// Delete the temporary files and exit with SHCASM_EXIT_FATAL_SIGNAL. A cleanup
// that fails exits with SHCASM_EXIT_FATAL first.
//
// Every stage has this handler. From R26 on, a C++ request in phase SHC_CMN_FRT
// that has errors, with SHC_CMN_STAGE_TIMES clear, is written back first and
// exits with SHCASM_EXIT_ERROR. SHCASM's request is in SHC_CMN_ASM, so it never
// takes that path.
void SHC_CDECL handle_fault_signal(int sig);

// Print phase_id's banner and a newline on stderr. Only the releases before R01
// define it.
void SHC_CDECL emit_progress_banner(short phase_id);

// Append message code, at line linno of file, to the request's message file.
// Return 0. Without g_common_info, do nothing. A code below 1000 is recorded
// only with SHC_CMN_SHOW_INFO in driver_flags or a message_all of 1.
//
// A record holds the two-byte code, the four-byte line, two zero bytes, the
// two-byte tag of file in the request's file_tags, a length byte and the extra
// text. A null file takes the first tag. A name the list lacks takes tag 0.
// A null extra gives length 0 and no text.
//
// The length counts the NUL and is at most 255, so a text of 255 characters or
// more loses its NUL. It passes through a signed short first, so at 32767
// characters it wraps, and its low byte is the length. A wrapped length of 0
// fails the write.
//
// After a successful close, count 2xxx and 6xxx as errors, 1xxx and 5xxx as
// warnings and codes below 1000 as information. Other codes change no counter.
// A failed open, write or close ends the run in
// report_message_file_error_and_exit.
short SHC_CDECL report_message_by_code(const char *file, int linno,
                                       int code,
                                       const char *extra);

// Print the request's source file, line 0 and code on stdout, delete the
// temporary files and exit. A 3xxx code prints its text, which
// g_fatal_msg_table must hold, and exits with SHC_STAGE_STATUS_FATAL. A 4xxx
// code prints "Internal error". It and any other code exit with
// SHC_STAGE_STATUS_INTERNAL. Each exit code has SHC_STAGE_MESSAGE_PRINTED,
// which tells the driver that the stage printed its message.
void SHC_CDECL report_message_file_error_and_exit(int code);

// The bytes of a file name, with its NUL or with the byte that counts it.
#define SHCASM_FILE_NAME_SIZE 256

// Copy the file name that ends src to dst. Return 1 where src is that name
// alone, 0 where a directory or a drive comes before it, and -1 where either
// pointer is null. The name must fit copy_string's limit.
short SHC_CDECL copy_path_file_name(char *dst, const char *src);

// Return the offset in path of its file name, which starts after the last '\\',
// ':' or '/', or at 0 where there is none.
int SHC_CDECL find_path_file_name_offset(const char *path);

// Copy src to dst and return 0. Its index is a short, so src may hold at most
// 32767 characters.
int SHC_CDECL copy_string(char *dst, const char *src);

// Return the first place in haystack that holds needle. Return null where none
// does or needle is empty.
const char *SHC_CDECL find_substring(const char *haystack,
                                     const char *needle);

// Store the label of req's switch switch_id in *label_out and return 1. Return
// 0, with *label_out as it was, where req is null or has no such switch.
int SHC_CDECL find_switch_label(shc_cmn_info *req, int switch_id,
                                int *label_out);

// Read up to size bytes from fp into buf. Return the number read even if an
// error follows. With no bytes read, return 0 at the file's end and -1
// otherwise. A null pointer or a size outside 1 to INT_MAX returns -1 without
// reading.
int SHC_CDECL read_file_bytes(shc_file *fp, void *buf,
                              unsigned int size);

// Write size bytes from buf as one item, so that fwrite's count says whether
// all of them went. Return size, or -1 for a failed write, a null pointer or a
// size of 0 or less.
int SHC_CDECL write_file_bytes(shc_file *fp, const void *buf,
                               int size);

// Read up to count bytes of fp into buf, and leave the rest of buf as it is at
// the end of the file. A failed read reports SHC_MSG_READ_FAILED, which ends
// the run. The break and the empty else give the two jumps that R26's and R28's
// unoptimized originals have after the report.
#define SHCASM_READ_BYTES(fp, buf, count)                                      \
    do {                                                                       \
        if (read_file_bytes((fp), (buf), (count)) == -1) {                     \
            report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);    \
            break;                                                             \
        } else {                                                               \
        }                                                                      \
    } while (0)

// Write count bytes at buf to fp. A failed write reports SHC_MSG_WRITE_FAILED,
// which ends the run. In emit_debug_information, VC6 builds the loop over the
// .dwi file's symbols from the plain block and not from a do-while.
#define SHCASM_WRITE_BYTES(fp, buf, count)                                     \
    {                                                                          \
        if (write_file_bytes((fp), (buf), (count)) == -1) {                    \
            report_message_at_source_line(0, 0, SHC_MSG_WRITE_FAILED, 0, 0);   \
        }                                                                      \
    }

// Set fp to opened, what an open has just returned. A null one reports
// SHC_MSG_OPEN_FAILED, which ends the run. A source that uses this or the two
// below includes shcasm_crt.h.
#define SHCASM_OPEN_STREAM(fp, opened)                                         \
    {                                                                          \
        (fp) = (opened);                                                       \
        if ((fp) == 0) {                                                       \
            report_message_at_source_line(0, 0, SHC_MSG_OPEN_FAILED, 0, 0);    \
        }                                                                      \
    }

// Move fp to offset bytes from its start. A failure reports
// SHCASM_MSG_SEEK_FAILED, which ends the run.
#define SHCASM_SEEK_STREAM(fp, offset)                                         \
    {                                                                          \
        if (stock_fseek((fp), (offset), 0) != 0) {                             \
            report_message_at_source_line(0, 0, SHCASM_MSG_SEEK_FAILED, 0, 0); \
        }                                                                      \
    }

// Close fp. A failure reports SHC_MSG_CLOSE_FAILED, which ends the run.
#define SHCASM_CLOSE_STREAM(fp)                                                \
    {                                                                          \
        if (stock_fclose(fp) == -1) {                                          \
            report_message_at_source_line(0, 0, SHC_MSG_CLOSE_FAILED, 0, 0);   \
        }                                                                      \
    }

// Write rel_path's full path to abs_buf, which must hold SHCASM_FULL_PATH_SIZE
// bytes. Return abs_buf, or null where the path doesn't fit.
char *SHC_CDECL get_full_path(const char *rel_path,
                              char *abs_buf);

// Store the short or the int at src big-endian at dst, and return 0. On Windows
// the two swap src's bytes, so either also reads a big-endian value. src and
// dst may be the same, and neither needs to be aligned.
short SHC_CDECL store_u16_big_endian(const void *src, void *dst);
short SHC_CDECL store_u32_big_endian(const void *src, void *dst);

// Append ".tmp" to a new name and open it for binary update. The caller borrows
// the stream until close_and_delete_temp_files. Return null where every usable
// slot is taken. A failed allocation or open reports its message and exits with
// SHCASM_EXIT_FATAL.
shc_file *SHC_CDECL open_temp_file(void);

// Return a newly allocated name in the directory g_env_tmp_name selects. The
// caller adds the extension. The argument goes unused.
//
// R10 writes the process ID's low eight decimal digits, units first, adding one
// to the saved ID on each later call. R26 to R04 write the decimal process ID,
// a dot and a count that starts at 0. R32 to R04 put temp_id after the ID once
// g_common_info is set. From R08 on, the count starts at 1 and has four hex
// digits. Once the request is installed, its phase_mode's signed low byte comes
// before the count, in at least two hex digits. The call after count 0xffff
// reports SHC_MSG_OPEN_FAILED and exits.
//
// A null directory reports SHC_MSG_BAD_ENV_VAR and exits with
// SHCASM_EXIT_FATAL. R26 and R28 do so only for a value longer than
// SHCASM_ENV_PATH_LIMIT, and use the current directory for any other null.
// R26 to R31 size the buffer from the length of stock_tmpnam's name. A failed
// allocation or stock_tmpnam reports SHC_MSG_MEMORY_OVERFLOW and exits with
// SHCASM_EXIT_FATAL.
char *SHC_CDECL make_temp_file_name(const char *unused);

// Return the directory in environment variable env_name, in g_env_dir_buf until
// the next call. An empty value gives "". Any other gets a final backslash if
// it lacks one. Return null where the variable is unset, with *out_ok 1, and
// where the directory with its backslash is longer than SHCASM_ENV_PATH_LIMIT.
// *out_ok is then 0 for a value longer than that limit itself, and 1 for one of
// just that length. Success sets it to 1.
char *SHC_CDECL get_env_directory(const char *env_name,
                                  int *out_ok);

// Select SHC_INC, SHC_TMP and SHC_LIB where is_cpp is 0, and SHCPP_INC,
// SHCPP_TMP and SHCPP_LIB where not. All four library pointers take the same
// name. Only R26 and R28 define it.
void SHC_CDECL select_env_variable_names(int is_cpp);

// Close and delete the temporary files, free their paths and reset the count.
// The slots keep the freed pointers. A close or a deletion that fails reports
// SHC_MSG_CLOSE_FAILED or SHC_MSG_DELETE_FAILED and exits with
// SHCASM_EXIT_FATAL. That file and those after it stay on disk.
void SHC_CDECL close_and_delete_temp_files(void);

// Return size bytes of zeroed memory, where size is a multiple of 4 from 4 to
// SHCASM_POOL_BYTES. Any other size, or a failed allocation, reports
// SHC_MSG_MEMORY_OVERFLOW, which ends the run. Each size has chunks of its own.
// pool_free takes the memory back.
void *SHC_CDECL pool_alloc(int size);

// Do as pool_alloc does, but return null where it reports. Nothing calls it,
// and R10 lacks it.
char *SHC_CDECL pool_try_alloc(int size);

// Take size bytes from a chunk in the list at *head_ptr, or from a new one at
// its head. A chunk's untouched end goes before the blocks freed to it. Return
// the block as its last user left it, or null where no chunk can be
// allocated.
char *SHC_CDECL alloc_from_pool_chunks(shcasm_pool_chunk **head_ptr,
                                       int size);

// Give back ptr, which pool_alloc returned for this size. A size never
// allocated reports SHCASM_MSG_NO_SIZE_CLASS, which ends the run.
void SHC_CDECL pool_free(void *ptr, int size);

// Put ptr on the free list of its chunk in the list at *head_ptr. A chunk whose
// every block has been handed out and freed again is unlinked and freed. A ptr
// that is free already reports SHCASM_MSG_FREED_TWICE, and one in no chunk
// SHCASM_MSG_NOT_IN_CHUNK. Either ends the run.
void SHC_CDECL free_to_pool_chunks(shcasm_pool_chunk **head_ptr,
                                   char *ptr, int size);

// Return a chunk of SHCASM_POOL_BYTES unused bytes, or null where it can't be
// allocated.
shcasm_pool_chunk *SHC_CDECL new_pool_chunk(void);

#endif // SHCASM_PLATFORM_H
