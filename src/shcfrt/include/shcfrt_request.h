// Reading and rewriting the .cmn compilation request file, together with the
// version banner strings and decimal page-number formatter shared with the
// request writer.
#ifndef SHCFRT_REQUEST_H
#define SHCFRT_REQUEST_H

#include "shcfrt_crt.h"

// Request lifecycle pointers and wire byte sizes. read_cmn_file populates
// g_pending_cmn_info and publishes it into g_installed_cmn_info once the file
// closes, enabling .msg diagnostics; init_frontend stores that pointer in
// g_cmn_info.
extern shc_cmn_info *g_pending_cmn_info;
extern shc_cmn_info *g_installed_cmn_info;
extern char *g_cmn_path;
extern shc_file *g_cmn_trailing_fp;
extern short g_cmn_info_size;
extern short g_cpp_info_size;
extern short g_cmn_version_mismatch;
extern char g_shc_version_str[];
extern char g_shc_copyright_str[];

// Read the .cmn request at path, stamp phase_mode on the restored record, and
// return it. Before R31, also selects C or C++ environment variable names via
// select_compiler_env_names. Native builds reject header sizes smaller than
// sizeof(shc_cmn_info) with SHC_MSG_READ_FAILED. A failed banner check reports
// SHC_MSG_VERSION_MISMATCH after installing the request and exits with status
// SHC_STAGE_STATUS_FATAL.
shc_cmn_info *SHC_CDECL read_cmn_file(short phase_mode,
                                      const char *path);

// Validate a byte count returned by read_cmn_bytes. Only 0 (unexpected EOF)
// and -1 abort with SHC_MSG_READ_FAILED and status SHC_STAGE_STATUS_FATAL, so
// a positive short read on the final trailing string passes unchecked.
void SHC_CDECL check_cmn_read_status(int status);

// Read g_cmn_info_size bytes of the fixed request header into *info. Pointer
// fields retain the writer's raw 32-bit values until read_cmn_body rebuilds
// them.
void SHC_CDECL read_cmn_header(shc_cmn_info *info, shc_file *fp);

// Restore the 30 counted strings, eight linked lists, the C++ block and the
// trailing paths from fp into *info. Set g_cmn_version_mismatch when the
// request's banner differs from g_shc_version_str and g_shc_copyright_str.
// Before R31, a request with a cpp_info skips that check. From R31 on, a
// preprocess-only request skips it, and a mismatch in a request without a C++
// block faults in the original. The native build records that mismatch.
void SHC_CDECL read_cmn_body(shc_cmn_info *info, shc_file *fp);

// Read a two-byte length (counting the trailing NUL) and store a fresh heap
// copy in *out_str, or null when the length is zero.
void SHC_CDECL read_cmn_string(char **out_str, shc_file *fp);

// Read a two-byte section count and SHC_CMN_SECTION_SIZE bytes per section
// into *head, clearing aux and reading name_len + 1 name bytes whenever
// name_len is nonzero.
void SHC_CDECL read_cmn_section_list(shc_cmn_section **head,
                                     shc_file *fp);

// Read a counted list of length-prefixed macro option strings into *head.
void SHC_CDECL read_cmn_str_list(shc_cmn_str_node **head,
                                 shc_file *fp);

// Read include directory paths into *head, leaving each node's len unset.
void SHC_CDECL read_cmn_include_list(shc_cmn_sized_str **head,
                                     shc_file *fp);

// Read -preinclude file paths into *head, setting each node's len to its byte
// length excluding the trailing NUL.
void SHC_CDECL read_cmn_preinclude_list(shc_cmn_sized_str **head,
                                        shc_file *fp);

// Read tagged source file entries ([tag:u16][len:i16][name]) into *head.
void SHC_CDECL read_cmn_tagged_str_list(shc_cmn_file_tag **head,
                                        shc_file *fp);

// Read 11-byte inline function or inline_asm records into *head (which must
// start null).
void SHC_CDECL read_cmn_inline_list(shc_cmn_inline **head,
                                    shc_file *fp);

// Read 12-byte switch table position records into *head (which must start
// null), swapping the wire [file_offset, switch_id] order into memory.
void SHC_CDECL read_cmn_switch_list(shc_cmn_switch **head,
                                    shc_file *fp);

// Read the two-byte C++ extension size into g_cpp_info_size and, when nonzero,
// allocate *out_cpp and read its struct bytes plus five path strings.
void SHC_CDECL read_cmn_cpp_info(struct shc_cmn_cpp_info **out_cpp,
                                 shc_file *fp);

// Copy any bytes remaining after the request body in fp into a temporary file
// stored in g_cmn_trailing_fp (unless phase_mode is SHC_CMN_CONTROL, which
// probes one byte and discards it). EOF on the first byte leaves
// g_cmn_trailing_fp null.
void SHC_CDECL read_cmn_trailing_file(shc_file *fp,
                                      short phase_mode);

// Format val in signed decimal into g_page_num_buf, store the length in
// g_page_num_len, and return that length (or -1 past 18 digits). Negating
// INT_MIN wraps in 32-bit signed arithmetic.
short SHC_CDECL format_decimal_recursive(int val);

// Write g_installed_cmn_info to path, and return 0: the two-byte header size,
// the fixed header, the strings, the lists, the C++ block and any
// g_cmn_trailing_fp tail. mode is unused. A failed close reports
// SHC_MSG_CLOSE_FAILED and exits with SHCFRT_EXIT_FATAL.
//
// R10 leaves g_cmn_path as it is. R26 and R28 free it and clear it. From R31
// on, only a non-null g_cmn_path is freed and cleared. term_frontend and
// handle_crash_signal both close the temporary files first, so a non-null
// g_cmn_trailing_fp fails in write_cmn_trailing_file with
// SHC_MSG_WRITE_FAILED.
short SHC_CDECL write_cmn_file(short mode, const char *path);

// Abort with SHC_MSG_WRITE_FAILED against src_file and exit with status
// SHC_STAGE_STATUS_FATAL when res is -1.
void SHC_CDECL check_cmn_write_status(int res);

// Write g_cmn_info_size bytes of *info (including its raw pointer slots) to
// fp.
void SHC_CDECL write_cmn_header(const shc_cmn_info *info,
                                shc_file *fp);

// Serialize *info's strings, eight lists, C++ block, and trailing paths to fp
// in read_cmn_body's order. mode is unused.
void SHC_CDECL write_cmn_body(shc_cmn_info *info, shc_file *fp,
                              int mode);

// Write *str_ptr preceded by its two-byte length including the trailing NUL,
// or a two-byte zero when *str_ptr is null.
void SHC_CDECL write_cmn_string(char **str_ptr, shc_file *fp);

// Write *head_ptr's two-byte section count and SHC_CMN_SECTION_SIZE bytes per
// section, followed by name_len + 1 name bytes when name_len is nonzero.
void SHC_CDECL write_cmn_section_list(shc_cmn_section **head_ptr,
                                      shc_file *fp);

// Write macro option strings from *head_ptr as counted NUL-terminated
// strings.
void SHC_CDECL write_cmn_str_list(shc_cmn_str_node **head_ptr,
                                  shc_file *fp);

// Write include directories from *head_ptr, measuring each string with strlen
// because read_cmn_include_list leaves len unset.
void SHC_CDECL write_cmn_include_list(shc_cmn_sized_str **head_ptr,
                                      shc_file *fp);

// Write -preinclude paths from *head_ptr using each node's len + 1.
void SHC_CDECL write_cmn_preinclude_list(shc_cmn_sized_str **head_ptr,
                                         shc_file *fp);

// Write tagged file entries from *head_ptr, re-measuring strlen(name) + 1 for
// each entry.
void SHC_CDECL write_cmn_tagged_str_list(shc_cmn_file_tag **head_ptr,
                                         shc_file *fp);

// Write each node in *head_ptr as a packed 11-byte inline record.
void SHC_CDECL write_cmn_inline_list(shc_cmn_inline **head_ptr,
                                     shc_file *fp);

// Write each node in *head_ptr as a packed 12-byte switch position record.
void SHC_CDECL write_cmn_switch_list(shc_cmn_switch **head_ptr,
                                     shc_file *fp);

// Write g_cpp_info_size as a two-byte count and, when nonzero, serialize
// **ext_ptr followed by the count 5 and its five path strings.
void SHC_CDECL write_cmn_cpp_info(struct shc_cmn_cpp_info **ext_ptr,
                                  shc_file *fp);

// Rewind g_cmn_trailing_fp, copy its bytes onto dst_fp, clear
// g_cmn_trailing_fp, and close and delete temporary files. The initial 1-byte
// probe read goes unchecked before entering the copy loop.
void SHC_CDECL write_cmn_trailing_file(shc_file *dst_fp);

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE >= 5101
#define SHCFRT_CMN_LATE_LAYOUT                                                 \
    (SHC_OFFSETOF(shc_cmn_info, fpu_precision) == 0x157 &&                     \
     SHC_OFFSETOF(shc_cmn_info, cpp_mode) == 0x15a &&                          \
     SHC_OFFSETOF(shc_cmn_info, iop_enabled) == 0x16a &&                       \
     SHC_OFFSETOF(shc_cmn_info, dwi_enabled) == 0x16b &&                       \
     SHC_OFFSETOF(shc_cmn_info, dwi_path) == 0x170 &&                          \
     SHC_OFFSETOF(shc_cmn_info, temp_id) == 0x174 &&                           \
     SHC_OFFSETOF(shc_cmn_info, structreg) == 0x178)
#elif SHC_RELEASE >= 5032
#define SHCFRT_CMN_LATE_LAYOUT                                                 \
    (SHC_OFFSETOF(shc_cmn_info, fpu_precision) == 0x157 &&                     \
     SHC_OFFSETOF(shc_cmn_info, cpp_mode) == 0x15a &&                          \
     SHC_OFFSETOF(shc_cmn_info, iop_enabled) == 0x16a &&                       \
     SHC_OFFSETOF(shc_cmn_info, dwi_enabled) == 0x16b &&                       \
     SHC_OFFSETOF(shc_cmn_info, dwi_path) == 0x170 &&                          \
     SHC_OFFSETOF(shc_cmn_info, temp_id) == 0x174)
#elif SHC_RELEASE >= 5026
#define SHCFRT_CMN_LATE_LAYOUT                                                 \
    (SHC_OFFSETOF(shc_cmn_info, fpu_precision) == 0x157)
#else
#define SHCFRT_CMN_LATE_LAYOUT 1
#endif
SHC_STATIC_ASSERT(
    SHC_OFFSETOF(shc_cmn_info, list_flags) == 0x006 &&
        SHC_OFFSETOF(shc_cmn_info, list_width) == 0x008 &&
        SHC_OFFSETOF(shc_cmn_info, list_enabled) == 0x010 &&
        SHC_OFFSETOF(shc_cmn_info, code_mode) == 0x012 &&
        SHC_OFFSETOF(shc_cmn_info, debug_enabled) == 0x016 &&
        SHC_OFFSETOF(shc_cmn_info, cpu) == 0x018 &&
        SHC_OFFSETOF(shc_cmn_info, strings_in_data) == 0x01c &&
        SHC_OFFSETOF(shc_cmn_info, nested_comments) == 0x01e &&
        SHC_OFFSETOF(shc_cmn_info, sec_count) == 0x022 &&
        SHC_OFFSETOF(shc_cmn_info, input_encoding) == 0x028 &&
        SHC_OFFSETOF(shc_cmn_info, inline_limit) ==
            0x032 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, fpu_flags) == 0x037 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, output_path) ==
            0x03c - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, macro_options) ==
            0x040 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, max_symbols) ==
            0x044 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, include_dirs) ==
            0x048 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, preincludes) ==
            0x04c - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, msg_path) == 0x060 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, ila_path) == 0x064 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, sym_path) == 0x06c - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, swi_path) == 0x070 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, int_path) == 0x074 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, db1_path) == 0x078 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, asl_path) == 0x0a0 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, label_count) ==
            0x0ac - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, symbol_count) ==
            0x0b0 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, inlasm_list) ==
            0x0bc - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, switch_positions) ==
            0x0c0 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, err_count) == 0x0cc - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, source_lines) ==
            0x0d0 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, timestamp) == 0x0f0 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, extra_frt) == 0x128 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, double_as_float) ==
            0x148 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, message_all) ==
            0x14a - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, output_encoding) ==
            0x14d - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, next_switch_table) ==
            0x14e - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, global_reg_mask) ==
            0x150 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, info_count) ==
            0x160 - 2 * SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, search_src_dir) ==
            0x168 - 3 * SHC_CMN_FIELD_SHIFT &&
        SHCFRT_CMN_LATE_LAYOUT,
    shcfrt_request_layout);
#undef SHCFRT_CMN_LATE_LAYOUT
#endif

#endif // SHCFRT_REQUEST_H
