// The request, as SHCTIL reads it from its .cmn file (platform/cmn_reader.c)
// and can write it again (platform/cmn_writer.c). The record is
// shc_cmn_info, in src/common/shc_cmn_wire.h.
#ifndef SHCTIL_REQUEST_H
#define SHCTIL_REQUEST_H

#include "shctil_io.h"

// The request read_cmn_file read, or null before it has.
extern shc_cmn_info *g_cmn_info;
// The request while read_cmn_file builds it, and the same record after.
extern shc_cmn_info *g_pending_cmn_info;
// The bytes of the fixed record and of the C++ block in a .cmn file, each
// as the file read gives it.
extern short g_cmn_info_size;
extern short g_cpp_info_size;
// 1 when the request's banner isn't this compiler's, as read_cmn_body
// found.
extern short g_cmn_version_mismatch;
// A copy of the path the request was read from, which R10 doesn't keep.
// handle_fatal_signal writes the request to it again.
extern char *g_cmn_output_path;
// The bytes that followed the request in its file, in a temporary file, or
// null. SHCTIL reads its request in the control phase, which keeps none.
extern shc_file *g_cmn_trailing_fp;
// The compiler's version and copyright lines. Each request carries the
// lines of the compiler that wrote it, as banner_title and
// banner_copyright.
extern char g_str_version[];
extern char g_str_copyright[];

// No reader below returns a failure. Each reports it through
// report_fatal_message, which ends the run: SHC_MSG_READ_FAILED for a read
// that gets no bytes, SHC_MSG_MEMORY_OVERFLOW for a failed allocation, and
// the message each contract names. A read that gets some of its bytes
// passes as a whole one.

// Read the request at path, point g_cmn_info at it and return it. The
// record, its strings and its list nodes are separate allocations. The
// record's pointers come from the file as the writer held them, and
// read_cmn_body replaces each. phase goes in the record's phase_mode, in
// place of the file's, and decides whether the bytes after the request are
// kept. R26 and R28 also pass select_compiler_env_names whether the request
// has a C++ block. Every release but R10 leaves a copy of path in
// g_cmn_output_path, whose allocation goes unchecked.
//
// A failed open reports SHC_MSG_OPEN_FAILED and a failed close
// SHC_MSG_CLOSE_FAILED. A banner mismatch reports SHC_MSG_VERSION_MISMATCH
// once the file is closed, with g_cmn_info already set. Only the native
// build checks that the file's record is as large as shc_cmn_info.
shc_cmn_info *SHC_CDECL read_cmn_file(short phase,
                                      const char *path);

// Treat a status of 0 or -1 from read_cmn_bytes as a failed read. Report
// SHC_MSG_READ_FAILED for it.
void SHC_CDECL check_cmn_read_status(int status);

// Read the fixed record, g_cmn_info_size bytes, over *info.
void SHC_CDECL read_cmn_header(shc_cmn_info *info, shc_file *fp);

// Read what follows the fixed record into *info: a count and
// SHC_CMN_STRING_COUNT strings, then the lists and the C++ block.
// list_bin_path follows. R31 appends iop_path and dwi_path. R32 adds
// temp_id. A count other than SHC_CMN_STRING_COUNT reports
// SHC_MSG_BAD_STRING_COUNT once the strings are read.
//
// g_cmn_version_mismatch becomes 1 when banner_title or banner_copyright
// differs from this compiler's, and 0 otherwise. Before R31, the check
// comes before the C++ block is read. So it tests the writer's cpp_info
// pointer, and a request that had a block there skips the check. From R31
// on, a preprocess-only request skips it. In the original, those releases
// read the block's preprocessor byte without testing cpp_info. So a
// request whose banner differs and that has no block reads through null.
// The native build counts that request as a mismatch.
void SHC_CDECL read_cmn_body(shc_cmn_info *info, shc_file *fp);

// Read a string written as a 2-byte length, which counts the NUL, and its
// bytes. *str_ptr gets a new copy, or null for a length of 0. The copy
// ends in a NUL only if the file's bytes do.
void SHC_CDECL read_cmn_string(char **str_ptr, shc_file *fp);

// Each list reader reads a 2-byte count, then that many nodes, and keeps
// the file's order. This one reads the sections of the listing's size
// table. Each is SHC_CMN_SECTION_SIZE bytes, then its name and NUL when
// name_len isn't 0.
void SHC_CDECL read_cmn_section_list(shc_cmn_section **head_ptr,
                                     shc_file *fp);

// Read the macro options, each a string as read_cmn_string reads one. A
// length of 0 reports SHC_MSG_EMPTY_DEFINE.
void SHC_CDECL read_cmn_str_list(shc_cmn_str_node **head_ptr,
                                 shc_file *fp);

// Read the include directories as the macro options are read, and leave
// each node's len unset. A length of 0 reports SHC_MSG_EMPTY_PATH.
void SHC_CDECL read_cmn_include_list(shc_cmn_sized_str **head_ptr,
                                     shc_file *fp);

// Read the -preinclude names as the include directories are read. Each
// node's len gets the name's length without its NUL, which
// write_cmn_preinclude_list writes from.
void SHC_CDECL read_cmn_preinclude_list(shc_cmn_sized_str **head_ptr,
                                        shc_file *fp);

// Read the source files' tags. Each is a 2-byte tag, a 2-byte length that
// counts the NUL, and the name. A length of 0 reports
// SHC_MSG_EMPTY_FILE_TAG.
void SHC_CDECL read_cmn_tagged_str_list(shc_cmn_file_tag **head_ptr,
                                        shc_file *fp);

// Read a list of shc_cmn_inline_record onto *head_ptr, which must be null
// on entry. A count of 0 leaves it alone.
void SHC_CDECL read_cmn_inline_list(shc_cmn_inline **head_ptr,
                                    shc_file *fp);

// Read a list of shc_cmn_switch_record onto *head_ptr, which must be null
// on entry. A count of 0 leaves it alone.
void SHC_CDECL read_cmn_switch_list(shc_cmn_switch **head_ptr,
                                    shc_file *fp);

// Read the C++ block, which starts with its 2-byte size. A size of 0
// leaves *cpp_ptr and g_cpp_info_size as they were. Any other size goes in
// g_cpp_info_size, and *cpp_ptr gets the block. The reader then reads the
// count of the block's paths and ignores it. It always reads five strings,
// into tkn_path, id_path, preprocessor_path, dtb_path and path_14. Only the
// native build checks that the block is as large as shc_cmn_cpp_info.
void SHC_CDECL read_cmn_cpp_info(struct shc_cmn_cpp_info **cpp_ptr,
                                 shc_file *fp);

// Copy the bytes left in src_fp to a new temporary file and point
// g_cmn_trailing_fp at its stream, which g_temp_files owns. A file with no
// bytes left sets g_cmn_trailing_fp to null. So does a phase of
// SHC_CMN_CONTROL, which reads one byte and ignores even its failure. A
// failed write to the temporary file reports SHC_MSG_READ_FAILED, as a
// failed read does.
void SHC_CDECL read_cmn_trailing_file(shc_file *src_fp, short phase);

// No writer below returns a failure either. Each reports
// SHC_MSG_WRITE_FAILED for a write that fails, which ends the run. SHCTIL
// calls the writers only from handle_fatal_signal's exit for a front end's
// request, which no run of it takes.

// Write the request g_cmn_info points to into a new file at path, then any
// trailing bytes. The record goes out as it is, with the phase_mode it has
// now. mode goes unused. A failed open reports SHC_MSG_OPEN_FAILED and a
// failed close SHC_MSG_CLOSE_FAILED. Then free g_cmn_output_path and clear
// it, even when path is another file, and return 0. The request stays as
// it was.
short SHC_CDECL write_cmn_file(short mode, const char *path);

// Treat a status of -1 as a failed write. Report SHC_MSG_WRITE_FAILED for
// it. A status of 0 passes. write_cmn_trailing_file's reads give that at
// the end of the file.
void SHC_CDECL check_cmn_write_status(int status);

// Write the fixed record, the first g_cmn_info_size bytes of *info.
void SHC_CDECL write_cmn_header(const shc_cmn_info *info,
                                shc_file *fp);

// Write what the fixed record points to, in the order read_cmn_body reads
// it: SHC_CMN_STRING_COUNT and that many strings, then the lists and the
// C++ block. list_bin_path follows, then iop_path and dwi_path from R31
// on and temp_id from R32 on. mode goes unused.
void SHC_CDECL write_cmn_body(shc_cmn_info *info, shc_file *fp,
                              int mode);

// Write *str_ptr as a 2-byte length, which counts the NUL, and its bytes.
// A null string is a length of 0 alone.
void SHC_CDECL write_cmn_string(char **str_ptr, shc_file *fp);

// Each list writer writes a 2-byte count, then each node of the list in
// order. This one writes the first SHC_CMN_SECTION_SIZE bytes of each
// section, then its name and NUL when name_len isn't 0.
void SHC_CDECL write_cmn_section_list(shc_cmn_section **head_ptr,
                                      shc_file *fp);

// Write each macro option as write_cmn_string writes a string.
void SHC_CDECL write_cmn_str_list(shc_cmn_str_node **head_ptr,
                                  shc_file *fp);

// Write each include directory as a macro option is written. Its length
// is strlen's, since read_cmn_include_list sets no len.
void SHC_CDECL write_cmn_include_list(shc_cmn_sized_str **head_ptr,
                                      shc_file *fp);

// Write each -preinclude name as a macro option is written. Its length is
// the node's len and the NUL, not strlen's.
void SHC_CDECL write_cmn_preinclude_list(shc_cmn_sized_str **head_ptr,
                                         shc_file *fp);

// Write each source file's tag as its 2-byte tag and length, then its
// name.
void SHC_CDECL write_cmn_tagged_str_list(shc_cmn_file_tag **head_ptr,
                                         shc_file *fp);

// Write each node as a shc_cmn_inline_record, without its link or padding.
void SHC_CDECL write_cmn_inline_list(shc_cmn_inline **head_ptr,
                                     shc_file *fp);

// Write each node as a shc_cmn_switch_record, without its link.
void SHC_CDECL write_cmn_switch_list(shc_cmn_switch **head_ptr,
                                     shc_file *fp);

// Write g_cpp_info_size as 2 bytes, and nothing more when it is 0.
// Otherwise the C++ block's bytes follow, then SHC_CMN_CPP_STRING_COUNT and
// the block's paths as strings.
void SHC_CDECL write_cmn_cpp_info(struct shc_cmn_cpp_info **cpp_ptr,
                                  shc_file *fp);

// Copy g_cmn_trailing_fp from its start to dst_fp a byte at a time. Then
// forget the stream and delete the temporary files. The first read is
// tested only for the end of the file, so a failed one copies a byte that
// was never read. A later failed read reports SHC_MSG_WRITE_FAILED.
void SHC_CDECL write_cmn_trailing_file(shc_file *dst_fp);

#endif // SHCTIL_REQUEST_H
