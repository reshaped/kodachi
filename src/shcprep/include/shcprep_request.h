// The request, as SHCPREP reads it from its .cmn file
// (platform/cmn_reader.c) and writes it back for the next stage with the
// source's file tags and line count (platform/cmn_writer.c).
#ifndef SHCPREP_REQUEST_H
#define SHCPREP_REQUEST_H

#include "shcprep_types.h"

// The reader builds g_pending_cmn_info. Once the file closes it sets
// g_installed_cmn_info to the same address. Only then can a diagnostic
// reach the message file. The driver keeps that address in g_cmn_info.
extern shc_cmn_info *g_pending_cmn_info;
extern shc_cmn_info *g_installed_cmn_info;
// The reader saves a copy of the path and a temporary stream for any
// bytes beyond the last field it knows. The writer consumes both.
extern char *g_cmn_output_path;
extern shc_file *g_cmn_trailing_fp;
// The request header and the C++ block keep their sizes in bytes.
extern short g_cmn_info_size;
extern short g_cpp_info_size;
// A value of 1 means the request failed this compiler's banner check.
extern short g_cmn_version_mismatch;
extern char g_str_version[];
extern char g_str_copyright[];

// Checked failures in request and temporary file I/O skip finish_and_exit.
// I/O and allocation failures exit with SHCPREP_EXIT_FATAL. A wrong string
// count or zero length for a macro, directory, preinclude or tagged name
// exits with SHCPREP_EXIT_INTERNAL. A report before the request is
// installed writes nothing.

// Read path, stamp the new request with phase_mode and return it. The
// first two bytes give the header size. The native build rejects
// sizes below sizeof(shc_cmn_info). Before R31, the request also selects
// the environment names for C or C++.
//
// A banner mismatch reports SHC_MSG_VERSION_MISMATCH after the request
// is installed and exits with SHCPREP_EXIT_FATAL. The allocation for
// g_cmn_output_path goes unchecked, so failure faults in strcpy.
shc_cmn_info *SHC_CDECL read_cmn_file(short phase_mode,
                                      const char *path);

// Accept a byte count from read_cmn_bytes or write_cmn_bytes. A 0 or -1
// reports SHC_MSG_READ_FAILED and exits with SHCPREP_EXIT_FATAL. Any
// other count passes, so a short read goes unnoticed in the final
// string. The last is list_bin_path through R28, dwi_path in R31, and
// temp_id from R32 on.
void SHC_CDECL check_cmn_read_status(int status);

// Read g_cmn_info_size bytes into info. Its pointers still have the
// writer's values until read_cmn_body replaces them.
void SHC_CDECL read_cmn_header(shc_cmn_info *info, shc_file *fp);

// Rebuild the request's pointers from fp. Only after reading all
// SHC_CMN_STRING_COUNT strings does the reader check their count. Eight
// lists, the C++ block and list_bin_path follow. R31 adds iop_path and
// dwi_path. R32 adds temp_id.
//
// Set g_cmn_version_mismatch from the banner title and copyright. Before
// R31, a nonzero cpp_info in the header exempts a C++ request. From R31
// on, a preprocess-only request may differ, though the comparison still
// runs. Only a matching title leads to a copyright comparison. A null
// string faults if strcmp reaches it. From R31 on a mismatch with no
// C++ block faults in the original. The native build records the
// mismatch.
void SHC_CDECL read_cmn_body(shc_cmn_info *info, shc_file *fp);

// A 2-byte length counts the NUL. Store a new copy in *out_str, or
// null for length zero.
void SHC_CDECL read_cmn_string(char **out_str, shc_file *fp);

// Each list starts with a 2-byte node count. The readers allocate nodes
// in file order, replacing *head without freeing the old list. The inline
// and switch readers require *head to be null on entry.

// Read SHC_CMN_SECTION_SIZE bytes per section and clear aux. A nonzero
// name_len adds that many bytes of name and one more for its NUL.
void SHC_CDECL read_cmn_section_list(shc_cmn_section **head,
                                     shc_file *fp);

// Read macro options as counted strings. These and the next three lists
// count each string's NUL in its 2-byte length.
void SHC_CDECL read_cmn_str_list(shc_cmn_str_node **head,
                                 shc_file *fp);

// Read include directories, leaving each node's len unset.
void SHC_CDECL read_cmn_include_list(shc_cmn_sized_str **head,
                                     shc_file *fp);

// Read preinclude names and set each len to the length without the NUL.
void SHC_CDECL read_cmn_preinclude_list(shc_cmn_sized_str **head,
                                        shc_file *fp);

// Read a 2-byte tag before each file name. Here len includes the NUL.
void SHC_CDECL read_cmn_tagged_str_list(shc_cmn_file_tag **head,
                                        shc_file *fp);

// Read either inline list, one shc_cmn_inline_record at a time.
void SHC_CDECL read_cmn_inline_list(shc_cmn_inline **head,
                                    shc_file *fp);

// Read switch positions, one shc_cmn_switch_record at a time.
void SHC_CDECL read_cmn_switch_list(shc_cmn_switch **head,
                                    shc_file *fp);

// Store a new C++ block in *out_cpp and its size in g_cpp_info_size.
// A 2-byte size of zero leaves both unchanged. The native build rejects
// a smaller nonzero size than sizeof(struct shc_cmn_cpp_info). After the
// block, ignore the path count and read all five paths.
void SHC_CDECL read_cmn_cpp_info(struct shc_cmn_cpp_info **out_cpp,
                                 shc_file *fp);

// Save the rest of fp in g_cmn_trailing_fp, leaving the saved stream at
// its end. EOF on the first read leaves g_cmn_trailing_fp null.
// SHC_CMN_CONTROL tries the same 1-byte read but discards the result
// and keeps no stream.
//
// A write failure, even for lack of a free slot, counts as a read
// failure, SHC_MSG_READ_FAILED. The request is still being read, so the
// run exits with SHCPREP_EXIT_FATAL and no message on disk.
void SHC_CDECL read_cmn_trailing_file(shc_file *fp, short phase_mode);

// Replace path with g_installed_cmn_info's 2-byte header size, header,
// body and any saved tail. The tail's stream must still be open. Free and
// clear g_cmn_output_path, keep the request and return 0. mode goes unused.
short SHC_CDECL write_cmn_file(short mode, const char *path);

// A result of -1 reports SHC_MSG_WRITE_FAILED against the source file
// and ends the run. This includes reads of the saved tail after the first.
void SHC_CDECL check_cmn_write_status(int result);

// Write g_cmn_info_size bytes of *info, including its pointer values.
void SHC_CDECL write_cmn_header(const shc_cmn_info *info,
                                shc_file *fp);

// Write the strings, lists and C++ block in read_cmn_body's order.
// mode goes unused.
void SHC_CDECL write_cmn_body(shc_cmn_info *info, shc_file *fp,
                              int mode);

// Write *str with its 2-byte length, including the NUL. A null string
// contributes only a zero length.
void SHC_CDECL write_cmn_string(char **str, shc_file *fp);

// The list writers borrow *head. Each writes a 2-byte count followed
// by the nodes in order. Only a section with name_len zero may have
// a null name.

// Write SHC_CMN_SECTION_SIZE bytes per section. Only a nonzero name_len
// adds the section name and its NUL.
void SHC_CDECL write_cmn_section_list(shc_cmn_section **head,
                                      shc_file *fp);

// Write the macro options as counted strings, including each NUL.
void SHC_CDECL write_cmn_str_list(shc_cmn_str_node **head,
                                  shc_file *fp);

// Measure the include directories with strlen, as len is unset.
void SHC_CDECL write_cmn_include_list(shc_cmn_sized_str **head,
                                      shc_file *fp);

// Write len + 1 as each preinclude name's length and copy that many bytes.
void SHC_CDECL write_cmn_preinclude_list(shc_cmn_sized_str **head,
                                         shc_file *fp);

// Write the 2-byte tag before each name. Measure the name anew,
// including its NUL, even when the node already holds a length.
void SHC_CDECL write_cmn_tagged_str_list(shc_cmn_file_tag **head,
                                         shc_file *fp);

// Write each node as a shc_cmn_inline_record, without its link or
// padding.
void SHC_CDECL write_cmn_inline_list(shc_cmn_inline **head,
                                     shc_file *fp);

// Write each node as a shc_cmn_switch_record, without its link.
void SHC_CDECL write_cmn_switch_list(shc_cmn_switch **head,
                                     shc_file *fp);

// Write g_cpp_info_size in two bytes. Zero ends the record. Otherwise
// write that many bytes from *cpp, then the path count and five paths.
void SHC_CDECL write_cmn_cpp_info(struct shc_cmn_cpp_info **cpp,
                                  shc_file *fp);

// Rewind the open g_cmn_trailing_fp and append its bytes to dst. A failed
// first read writes an uninitialized byte and the loop reads on. On
// completion clear g_cmn_trailing_fp and close and delete all temporary
// files.
void SHC_CDECL write_cmn_trailing_file(shc_file *dst);

#endif // SHCPREP_REQUEST_H
