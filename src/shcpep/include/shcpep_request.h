// The .cmn request. The reader rebuilds its pointers and saves any
// trailing bytes. The writer puts them back after the updated request.
#ifndef SHCPEP_REQUEST_H
#define SHCPEP_REQUEST_H

#include "shcpep_types.h"

// The reader builds g_common_info_loaded. Only after closing the file
// does it set g_common_info, which lets messages reach the message file.
// The driver keeps the same address in g_driver_info and g_driver_info_dup.
// The writer sees changes made through any of these pointers.
//
// With macsave clear, a call need not preserve MACH and MACL. The
// -extra=reg argument registers start at FR4. SHCPRM writes the
// iop_enabled and dwi_enabled bytes from R31 on. The peepholes first
// test iop_enabled for -goptimize in R04.
extern shc_cmn_info *g_common_info_loaded;
extern shc_cmn_info *g_common_info;

// The sizes read from the file, in bytes.
extern short g_cmn_struct_size;
extern short g_cmn_cpp_ext_size;
// The compiler's banner. A request that fails the banner check sets
// g_cmn_version_mismatch to 1. A match or an exemption sets it to 0.
extern char g_shc_version_str[];
extern char g_shc_copyright_str[];
extern short g_cmn_version_mismatch;

#if SHC_RELEASE >= 5026
// The reader's copy of the path, for the fault handler.
extern char *g_cmn_file_path;
#endif
// A temporary stream for the trailing bytes, or null.
extern shc_file *g_cmn_extra_fp;

// An I/O or allocation failure the reader or writer checks ends the run
// with stage status 4 (exit code 9). A wrong request string count or
// zero length for a macro, include directory, preinclude or tagged name
// gives status 5 (exit code 11). A failure before installation prints
// nothing and leaves no message record.

// Load path, set the new request's phase_mode and return it. The first
// two bytes give the size of the fixed part. Native builds reject a size
// below sizeof(shc_cmn_info). R26 and R28 choose the environment names
// from the presence of the C++ block before saving the trailing bytes.
//
// A banner mismatch reports SHC_MSG_VERSION_MISMATCH after installation
// and ends the run with stage status 4. From R26 on, the allocation for
// g_cmn_file_path goes unchecked, so failure faults in strcpy.
shc_cmn_info *SHC_CDECL load_request_record_file(short phase_mode,
                                                 const char *path);

// Treat 0 and -1 from read_file_bytes as read failures. A positive
// short read passes and may go unnoticed in the last string. The
// trailer reader also passes its temporary file's write results here.
void SHC_CDECL check_request_read_result(int status);

// Read g_cmn_struct_size bytes into info. Its pointers still belong to
// the writer until read_request_variable_part replaces them.
void SHC_CDECL read_request_fixed_part(shc_cmn_info *info,
                                       shc_file *fp);

// Read the strings from src_file through banner_copyright before checking
// the count against SHC_CMN_STRING_COUNT. Eight lists, the C++ block
// and list_bin_path follow. R31 adds iop_path and dwi_path. R32 adds temp_id.
// Each nonnull string, node and C++ block has its own allocation.
//
// Compare the banner's title, then its copyright if the title matches.
// A null string faults if compared. Before R31, a nonzero cpp_info in
// the fixed part skips the check. From R31 on, a nonzero preprocessor
// byte in the rebuilt C++ block excuses a mismatch. A mismatch with no
// block faults on Windows and sets g_cmn_version_mismatch in a native
// build. R32 checks before reading temp_id. R01 and later check after
// reading it.
void SHC_CDECL read_request_variable_part(shc_cmn_info *info,
                                          shc_file *fp);

// Read a two-byte length and that many bytes, including the NUL. Store
// a new string in *out_str, or null for length zero.
void SHC_CDECL read_request_string(char **out_str, shc_file *fp);

// Each list starts with a two-byte count. Readers link the new nodes in
// file order at *head. None frees the old list. The inline and switch
// readers require *head to be null on entry.

// Read SHC_CMN_SECTION_SIZE bytes per section and clear aux. A nonzero
// name_len adds that many bytes and a NUL. Otherwise name is null.
void SHC_CDECL read_request_section_list(shc_cmn_section **head,
                                         shc_file *fp);

// Read the macro options as counted strings.
void SHC_CDECL read_request_macro_list(shc_cmn_str_node **head,
                                       shc_file *fp);

// Read the include directories as counted strings. Leave len unset.
// The writer measures each name again with strlen.
void SHC_CDECL read_request_include_list(shc_cmn_sized_str **head,
                                         shc_file *fp);

// Read each preinclude name and set len to its length without the NUL.
void SHC_CDECL read_request_preinclude_list(shc_cmn_sized_str **head,
                                            shc_file *fp);

// Read a two-byte tag and a counted name. Here len includes the NUL.
void SHC_CDECL read_request_source_file_list(shc_cmn_file_tag **head,
                                             shc_file *fp);

// Read either inline list as packed shc_cmn_inline_record entries.
void SHC_CDECL read_request_inline_list(shc_cmn_inline **head,
                                        shc_file *fp);

// Read switch positions as packed shc_cmn_switch_record entries.
void SHC_CDECL read_request_switch_list(shc_cmn_switch **head,
                                        shc_file *fp);

// Read a two-byte size. Zero leaves both *out_cpp and g_cmn_cpp_ext_size
// unchanged. Otherwise save the size and store the new block in *out_cpp.
// The five paths follow a count that goes unchecked. Native builds reject
// a nonzero size below sizeof(struct shc_cmn_cpp_info).
void SHC_CDECL read_request_cpp_block(struct shc_cmn_cpp_info **out_cpp,
                                      shc_file *fp);

// Copy the rest of fp into a new temporary file at g_cmn_extra_fp.
// With no bytes left, or in SHC_CMN_CONTROL, set it to null. Control
// mode still attempts the first one-byte read. A full temporary file
// table leaves a null stream. The first write then fails and, like
// any failed trailer write here, counts as a read failure (3302).
void SHC_CDECL save_request_trailer_to_temp(shc_file *fp,
                                            short phase_mode);

// Truncate path, write g_common_info and append the saved trailing
// bytes. The request keeps its phase_mode. The mode argument goes
// unused. From R26 on, free g_cmn_file_path and clear it after a
// successful close. Return 0.
short SHC_CDECL store_request_record_file(short mode,
                                          const char *path);

// A result of -1 reports SHC_MSG_WRITE_FAILED and ends the run.
void SHC_CDECL check_request_write_result(int res);

// Write the first g_cmn_struct_size bytes of *info.
void SHC_CDECL write_request_fixed_part(const shc_cmn_info *info,
                                        shc_file *fp);

// Write the strings, lists and C++ block in the reader's order.
// mode goes unused.
void SHC_CDECL write_request_variable_part(shc_cmn_info *info,
                                           shc_file *fp, int mode);

// Write *str_ptr with a two-byte length that counts the NUL. A null
// string gives only a zero length.
void SHC_CDECL write_request_string(char **str_ptr, shc_file *fp);

// Each list writer writes a two-byte count and the entries in list
// order. The section writer takes SHC_CMN_SECTION_SIZE bytes per node.
// A nonzero name_len adds the name and NUL.
void SHC_CDECL write_request_section_list(shc_cmn_section **head_ptr,
                                          shc_file *fp);

// Write each macro option as a counted string.
void SHC_CDECL write_request_macro_list(shc_cmn_str_node **head_ptr,
                                        shc_file *fp);

// Write each include directory as a counted string.
void SHC_CDECL write_request_include_list(shc_cmn_sized_str **head_ptr,
                                          shc_file *fp);

// Write each preinclude name, taking its length from len plus the NUL.
void SHC_CDECL write_request_preinclude_list(
    shc_cmn_sized_str **head_ptr, shc_file *fp);

// Write each source file's tag and counted name. Recompute the length
// from the name.
void SHC_CDECL write_request_source_file_list(
    shc_cmn_file_tag **head_ptr, shc_file *fp);

// Write either inline list without node links or padding.
void SHC_CDECL write_request_inline_list(shc_cmn_inline **head_ptr,
                                         shc_file *fp);

// Write the switch positions with SHCGEN's original file offsets and
// label numbers, even when scheduling moves the code they mark.
void SHC_CDECL write_request_switch_list(shc_cmn_switch **head_ptr,
                                         shc_file *fp);

// Write g_cmn_cpp_ext_size. A nonzero size adds that many bytes from
// *ext_ptr, then the path count and five counted paths.
void SHC_CDECL write_request_cpp_block(struct shc_cmn_cpp_info **ext_ptr,
                                       shc_file *fp);

// Copy g_cmn_extra_fp from its start to dst_fp. Clear the pointer and
// delete all the temporary files. A failed first read writes an
// uninitialized byte before the next read. A later read failure counts
// as a write failure (3303).
void SHC_CDECL copy_request_trailer_from_temp(shc_file *dst_fp);

#if defined(_M_IX86) || defined(__i386__)
// R10 has four fewer bytes in the options at 0x28 and four fewer in
// the region from nestinline through the byte before list_bin_path.
// The latter starts at 0x148 in R10 and 0x14c in R26. R01 adds four
// bytes to the header and four alignment bytes after sizes in every
// section, moving aux and next but leaving the code offset in place.
SHC_STATIC_ASSERT(
    SHC_OFFSETOF(shc_cmn_section, kind) == 0x00 &&
        SHC_OFFSETOF(shc_cmn_section, aux) == SHC_CMN_SECTION_SIZE - 8 &&
        SHC_OFFSETOF(shc_cmn_file_tag, next) == 0x00 &&
        SHC_OFFSETOF(shc_cmn_file_tag, tag) == 0x04 &&
        SHC_OFFSETOF(shc_cmn_file_tag, len) == 0x06 &&
        SHC_OFFSETOF(shc_cmn_file_tag, name) == 0x08 &&
        SHC_OFFSETOF(shc_cmn_inline, next) == 0x00 &&
        SHC_OFFSETOF(shc_cmn_inline, body_offset) == 0x04 &&
        SHC_OFFSETOF(shc_cmn_inline, asm_size) == 0x08 &&
        SHC_OFFSETOF(shc_cmn_inline, automatic) == 0x0c &&
        SHC_OFFSETOF(shc_cmn_inline, pad_0d) == 0x0d &&
        SHC_OFFSETOF(shc_cmn_inline, sym_id) == 0x0e &&
        SHC_OFFSETOF(shc_cmn_switch, next) == 0x00 &&
        SHC_OFFSETOF(shc_cmn_switch, switch_id) == 0x04 &&
        SHC_OFFSETOF(shc_cmn_switch, file_offset) == 0x08 &&
        SHC_OFFSETOF(shc_cmn_switch, label_id) == 0x0c &&
        SHC_OFFSETOF(shc_cmn_info, cpu) == 0x018 &&
        SHC_OFFSETOF(shc_cmn_info, macsave) == 0x036 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, fpu_flags) == 0x037 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, msg_path) == 0x060 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, label_count) ==
            0x0ac - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, inlasm_list) ==
            0x0bc - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, switch_positions) ==
            0x0c0 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, err_count) == 0x0cc - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, total_code_bytes) ==
            0x0d4 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, aux_count) == 0x110 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, extra_pep) == 0x138 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, extra_assembler) ==
            0x13c - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, extra_reg) == 0x149 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, message_all) ==
            0x14a - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, global_reg_mask) ==
            0x150 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, abs16) == 0x154 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, info_count) ==
            0x160 - 2 * SHC_CMN_FIELD_SHIFT,
    shcpep_request_layout);

#if SHC_RELEASE >= 5032
SHC_STATIC_ASSERT(SHC_OFFSETOF(shc_cmn_info, cpp_mode) == 0x15a &&
                      SHC_OFFSETOF(shc_cmn_info, iop_enabled) == 0x16a &&
                      SHC_OFFSETOF(shc_cmn_info, dwi_enabled) == 0x16b &&
                      SHC_OFFSETOF(shc_cmn_info, iop_path) == 0x16c &&
                      SHC_OFFSETOF(shc_cmn_info, dwi_path) == 0x170 &&
                      SHC_OFFSETOF(shc_cmn_info, temp_id) == 0x174,
                  shcpep_request_paths);
#elif SHC_RELEASE == 5031
SHC_STATIC_ASSERT(SHC_OFFSETOF(shc_cmn_info, iop_path) == 0x16c &&
                      SHC_OFFSETOF(shc_cmn_info, dwi_path) == 0x170 &&
                      sizeof(shc_cmn_info) == 0x174,
                  shcpep_request_paths);
#endif
#endif

#endif // SHCPEP_REQUEST_H
