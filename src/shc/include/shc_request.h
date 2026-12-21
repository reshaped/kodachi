// The functions of cmn_reader.c, which read a .cmn request, and the
// globals they use.
#ifndef SHC_REQUEST_H
#define SHC_REQUEST_H

#include "shc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// The version and copyright that SHCPRM and SHCTIL get as arguments, each
// space made '_'. read_cmn_file ends the run on a request with another
// banner, unless its C++ block excuses it.
extern char g_shc_version_str[];
extern char g_shc_copyright_str[];
extern char *g_cmn_path;
extern shc_file *g_cmn_trailing_fp;
#if SHC_RELEASE >= 5031
extern shc_cmn_info *g_pending_cmn_info;
#else
extern shc_cmn_info *g_closed_cmn_info;
#endif
extern short g_cmn_version_mismatch;
extern short g_cpp_info_size;
extern short g_cmn_info_size;

// No reader below returns a failure. Each reports it through
// report_cmn_message, and the run ends. Every release but R31 to R04 ends it
// inside the report. In those releases the report returns, unless it can't
// write the .msg file and exits itself. The reader then exits with
// STAGE_EXIT_INTERNAL after one of the internal errors
// SHC_MSG_BAD_STRING_COUNT to SHC_MSG_EMPTY_FILE_TAG, which a malformed
// request raises. It exits with STAGE_EXIT_FATAL after any other. The
// reader's own exit bypasses the driver's cleanup of the command file and
// the queued requests. Under SHC_CMN_CONTROL, read_cmn_trailing_file ignores
// a failed read instead.

// Read the request at path and return it. The record, its strings and its
// list nodes are separate allocations. free_compile_unit frees them all in
// the native build, and the original leaks some. phase_mode is stored in
// the record and decides whether trailing bytes are copied. R26 and R28
// also pass select_compiler_env_names whether the request has a C++ block.
// Every release but R10 leaves a malloc'd copy of path in g_cmn_path.
// g_cmn_info_size holds the header's size as the file gives it. R31 and
// later build the request in g_pending_cmn_info. They set g_cmn_info to it
// once the file is closed. Earlier releases build the request in
// g_cmn_info itself. They set g_closed_cmn_info to it once the file is
// closed.
shc_cmn_info *SHC_CDECL read_cmn_file(short phase_mode,
                                      const char *path);

// Treat a status of 0 or -1 from read_cmn_bytes or write_cmn_bytes as a
// failed transfer. Report SHC_MSG_READ_FAILED for it.
void SHC_CDECL check_cmn_read_status(int status);

// Read the request's fixed header, g_cmn_info_size bytes, over *info.
void SHC_CDECL read_cmn_header(shc_cmn_info *info, shc_file *fp);

// Read the strings and lists that follow the header into *info. Each string and
// list node is an allocation of its own, which info owns. A request that does
// not count SHC_CMN_STRING_COUNT strings before its lists reports
// SHC_MSG_BAD_STRING_COUNT. g_cmn_version_mismatch becomes 1 when the request's
// banner title or copyright differs from the driver's, and 0 otherwise. Before
// R31, a C++ request skips that check. From R31 on, a preprocess-only request
// skips it. Those releases read the C++ block's preprocessor byte without
// testing cpp_info. So a request whose banner differs must carry the block.
// read_cmn_file defers the mismatch's diagnostic
// until it has closed the file.
void SHC_CDECL read_cmn_body(shc_cmn_info *info, shc_file *fp);

// Read a string written as a 2-byte length, which counts the NUL, and
// its bytes. *out_str receives a malloc'd copy, or 0 for a length of 0.
void SHC_CDECL read_cmn_string(char **out_str, shc_file *fp);

// Each list reader below reads a 2-byte count, then that many entries. The
// list keeps the writer's order.

// Read the sections. Each supplies a kind and an optional suffix. SHCPRM
// wrote the four base names among the strings before the lists.
void SHC_CDECL read_cmn_section_list(shc_cmn_section **head,
                                     shc_file *fp);

// Read the macro definitions, each written as a 2-byte length that counts its
// NUL, then its bytes. A length of 0 reports SHC_MSG_EMPTY_DEFINE.
void SHC_CDECL read_cmn_str_list(shc_cmn_str_node **head,
                                 shc_file *fp);

// Read the include directories, each written as a macro definition is, leaving
// len unset. A length of 0 reports SHC_MSG_EMPTY_PATH.
void SHC_CDECL read_cmn_include_list(shc_cmn_sized_str **head,
                                     shc_file *fp);

// Read the preincludes as the include directories are read. Each name's
// length, without its NUL, goes in len.
void SHC_CDECL read_cmn_preinclude_list(shc_cmn_sized_str **head,
                                        shc_file *fp);

// Read the file tags. Each is a 2-byte tag, a 2-byte length that counts the
// NUL, and the name. A length of 0 reports SHC_MSG_EMPTY_FILE_TAG.
void SHC_CDECL read_cmn_tagged_str_list(shc_cmn_file_tag **head,
                                        shc_file *fp);

// Read a list of 11-byte inline records. *head must be 0 on entry.
void SHC_CDECL read_cmn_inline_list(shc_cmn_inline **head,
                                    shc_file *fp);

// Read a list of 12-byte switch records. *head must be 0 on entry.
void SHC_CDECL read_cmn_switch_list(shc_cmn_switch **head,
                                    shc_file *fp);

// The C++ block starts with a 2-byte size. Zero leaves *out_cpp and
// g_cpp_info_size untouched. Any other size goes in g_cpp_info_size, and the
// caller owns the block and each non-null path. The reader reads SHCPRM's
// path count and ignores it. It always reads five strings, into tkn_path,
// id_path, preprocessor_path, dtb_path and path_14.
void SHC_CDECL read_cmn_cpp_info(struct shc_cmn_cpp_info **out_cpp,
                                 shc_file *fp);

// Copy the bytes after the known fields to a temporary file left open in
// g_cmn_trailing_fp. If no bytes follow, g_cmn_trailing_fp is 0. In
// SHC_CMN_CONTROL, g_cmn_trailing_fp is 0 even if bytes follow. The function
// copies nothing in that phase and ignores a failed read. The driver reads
// only in that phase, so it never makes the copy.
void SHC_CDECL read_cmn_trailing_file(shc_file *fp, short phase_mode);

#ifdef __cplusplus
}
#endif

#endif // SHC_REQUEST_H
