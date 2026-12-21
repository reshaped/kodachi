// A pass's request: the pointers that bind the options to it, its life from
// the template to its .cmn file, and its intermediate files' names
// (io/request_state.c, io/cmn_emit.c and options/intermediate_paths.c).
#ifndef SHCPRM_REQUEST_H
#define SHCPRM_REQUEST_H

#include "shcprm_crt.h"

// Values of a request's cpu. Without -cpu it holds SHCPRM_CPU_UNSET until
// resolve_output_and_mode_options takes SHCPU's CPU or the SH1. That
// function also makes the SH3E and the SH2E the SH3 and the SH2. A written
// request holds neither.
#define SHCPRM_CPU_SH1 0
#define SHCPRM_CPU_SH2 1
#define SHCPRM_CPU_SH3 2
#define SHCPRM_CPU_SH3E 3
#define SHCPRM_CPU_SH4 4
#define SHCPRM_CPU_SH2E 5
#define SHCPRM_CPU_UNSET 0x7fff

// code_mode's values. Under -code=asmcode the compiler writes assembly
// source in place of an object file.
#define SHCPRM_CODE_OBJECT 1
#define SHCPRM_CODE_ASM 2

// language, as -lang sets it. Unset, it leaves cpp_mode as the driver and
// the source's name set it.
#define SHCPRM_LANGUAGE_UNSET 0
#define SHCPRM_LANGUAGE_CPP 1
#define SHCPRM_LANGUAGE_C 2

// loop and output_encoding, until resolve_output_and_mode_options settles
// them. An unset loop follows -speed and -optimize. An unset output_encoding
// takes input_encoding's value.
#define SHCPRM_LOOP_UNSET 2
#define SHCPRM_OUTCODE_UNSET 2

// speed as -size leaves it, until resolve_output_and_mode_options turns it
// into size_flag. inline_mode as -noinline sets it.
#define SHCPRM_SPEED_SIZE 2
#define SHCPRM_NOINLINE 2

// fpu_precision for -fpu=single and -fpu=double. 0 is neither.
#define SHCPRM_PRECISION_SINGLE 1
#define SHCPRM_PRECISION_DOUBLE 2

// extra_reg without -extra=reg, which takes 1 to 8, nestinline without
// -nestinline, which takes 0 to 16, and inline_limit until -inline gives
// another.
#define SHCPRM_DEFAULT_EXTRA_REG 8
#define SHCPRM_DEFAULT_NESTINLINE 1
#define SHCPRM_DEFAULT_INLINE_LIMIT 20

// The listing a request starts with, which each -show restores. It lists
// the object code and statistics, in 132 columns by 66 lines.
#define SHCPRM_DEFAULT_LIST_FLAGS (SHC_LIST_OBJECT | SHC_LIST_STATISTICS)
#define SHCPRM_DEFAULT_LIST_WIDTH 132
#define SHCPRM_DEFAULT_LIST_LENGTH 66

// g_opt_ptrs points each option at its field in the request being parsed.
// The option tables' actions store through these members, so one table
// serves the default request and every pass's.
typedef struct shcprm_opt_bindings {
    char **src_file;
    short *optimize;
    short *list_flags;
    int *list_width;
    int *list_length;
    short *list_enabled;
    short *code_mode;
    short *reserved_014;
    short *debug_enabled;
    char **list_output_path;
    char **output_path;
    shc_cmn_str_node **macro_options;
    shcprm_include_dir **include_dirs;
    char **sec_program;
    char **sec_const;
    char **sec_data;
    char **sec_bss;
    int *driver_flags;
    int *extra_frt;
    int *extra_mdl;
    int *extra_back;
    int *extra_gen;
    int *extra_pep;
    int *extra_assembler;
    char **err_file;
    int *warn_count;
    short *cpu;
    short *pic;
    short *strings_in_data;
    short *nested_comments;
    short *speed;
    short *input_encoding;
    char **log_path;
    unsigned char *little_endian;
    unsigned char *division;
#if SHC_RELEASE == 5010
    unsigned char *aggressive;
#else
    int *aggressive;
#endif
    unsigned char *inline_mode;
    short *inline_limit;
    shc_cmn_sized_str **preincludes;
    unsigned char *macsave;
    unsigned char *preprocessor;
    unsigned char *browser;
    unsigned char *double_as_float;
    unsigned char *extra_reg;
    unsigned char *message_all;
    unsigned char *align16;
    unsigned char *nestinline;
    unsigned char *output_encoding;
    unsigned char *abs16;
    unsigned char *loop;
    unsigned char *rtnext;
#if SHC_RELEASE >= 5026
    unsigned char *ecpp;
#endif
    unsigned char *search_src_dir;
    unsigned char *errorpath;
#if SHC_RELEASE >= 5026
    unsigned char *fpu_precision;
    unsigned char *denormalize;
    unsigned char *round_nearest;
#endif
#if SHC_RELEASE >= 5031
    unsigned char *iop_enabled;
    unsigned char *language;
    char **preprocessor_path;
#endif
#if SHC_RELEASE >= 5101
    unsigned char *structreg;
    unsigned char *logo;
#endif
#if SHC_RELEASE >= 5103
    unsigned char *case_mode;
#endif
    // Null. No code reads it.
    void *reserved_tail;
} shcprm_opt_bindings;

extern shcprm_opt_bindings g_opt_ptrs;
// The request of the pass's source file, and the default request each
// pass starts from.
extern shc_cmn_info g_request_storage;
extern shc_cmn_info g_default_request_storage;
// The template the default request starts from, and its C++ block.
extern shc_cmn_info g_template_cmn;
extern struct shc_cmn_cpp_info g_template_cpp_info;
// The library directory, the last of the include directories, and its text.
extern shcprm_include_dir g_default_inc_node;
extern char g_lib_dir_buf[];
// The last of the include variable's directories, which the library
// directory follows. It is null when the variable names none.
extern shcprm_include_dir *g_env_inc_cursor;
// The default section names, "P", "C", "D" and "B".
extern char g_str_sec_p[];
extern char g_str_sec_c[];
extern char g_str_sec_d[];
extern char g_str_sec_b[];
// ".cmn".
extern char g_str_dot_cmn[];

// The -show pre_hook restores the default listing, so each -show starts
// from it.
void SHC_CDECL reset_list_format_defaults(void);

// The -define pre_hook frees the request's macros, so a -define replaces
// them.
void SHC_CDECL clear_defines(void);

// The -include pre_hook frees the command line's directories, which lead
// the list. The include variable's and the library's stay.
void SHC_CDECL clear_command_line_includes(void);

// The -section pre_hook restores the default section names, P, C, D and B.
void SHC_CDECL reset_section_name_defaults(void);

// The -extra pre_hook zeroes every -extra suboption's value but reg's, and
// frees temp's file name.
void SHC_CDECL clear_extra_options(void);

// Free *pp and set it to null. A null *pp is left alone.
void SHC_CDECL free_and_null_ptr(void **pp);

// Free each node of the list *head_ptr and its text, and set *head_ptr to
// null.
void SHC_CDECL free_str_list(shc_cmn_str_node **head_ptr);

// Free each include directory of the list *head_ptr and its text, and set
// *head_ptr to null.
void SHC_CDECL free_include_dirs(shcprm_include_dir **head_ptr);

// The -help pre_hook ends the run with SHCPRM_STATUS_HELP.
void SHC_CDECL exit_with_help(void);

#if SHC_RELEASE < 5031
// The pre_hook of -preprocessor and -browser before R31, and of -ecpp in R26
// and R28. It reports SHC_MSG_INVALID_PARAM from the C driver.
void SHC_CDECL require_cpp_driver(void);
#else
// The -lang pre_hook reports SHC_MSG_INVALID_PARAM from the C++ driver.
void SHC_CDECL require_c_driver(void);
#endif

// Point g_prm's two request pointers at g_default_request_storage and
// g_request_storage.
void SHC_CDECL init_request_pointers(void);

// Build the default request, and bind the options before the first source
// file to it.
void SHC_CDECL begin_defaults(void);

// Finish the template and copy it into dst, the default request. Its include
// list holds the include variable's directories, then the library directory.
// Before R31, only the C++ driver's template keeps its C++ block. From R31
// on, g_prm.cmn_info points at the template, which make_temp_name reads.
void SHC_CDECL init_default_request(shc_cmn_info *dst);

// Point g_opt_ptrs at req's fields, where the option actions store their
// values. Before R31, the C++ members are null for the C driver.
void SHC_CDECL bind_option_pointers(shc_cmn_info *req);

// Free what g_prm.request holds and copy the default request into it, then
// bind the options to it.
void SHC_CDECL begin_pass(void);

// Copy src into dst. dst gets its own section, macro, include and
// -preinclude lists, and its own C++ block, banners and section names. It
// also gets its own list_output_path, output_path, log_path and err_file.
// Every other pointer still points where src's does, the section suffixes
// and the C++ block's paths included. src must have its section names and
// banners. What dst held is overwritten, not freed. A null dst or src
// copies nothing.
void SHC_CDECL copy_request(shc_cmn_info *dst, shc_cmn_info *src);

// Point g_prm.cmn_info at the request and save it to a new temporary .cmn
// file. The file's path goes on a line of its own in the .stk file. Neither
// write to the .stk file is checked.
void SHC_CDECL save_pass_request(void);

// Free the strings, lists and C++ block a request owns, then zero it.
// err_file stays allocated, as do iop_path and dwi_path from R31 on. A
// null request is left alone.
void SHC_CDECL clear_request(shc_cmn_info *req);

// Return SHC_INC's directories as a new list of SHCPRM_ORIGIN_ENVIRONMENT
// nodes, split at commas and semicolons. R26 and R28 read the variable
// named by g_env_inc_name instead. Each nonempty entry ends in a
// backslash. A separator at the start, or two in a row, leaves an empty
// entry (""). The preprocessor tries the bare file name there. A
// separator at the end starts no further directory. The result is null
// when the variable is unset or empty. A failed allocation exits.
shcprm_include_dir *SHC_CDECL parse_env_include_paths(void);

// The bytes of the fixed record and of the C++ block in a .cmn file. Before
// R31, a run under the C driver sets g_cpp_info_size to 0, and its .cmn
// files hold that size alone.
extern short g_cmn_info_size;
extern short g_cpp_info_size;
// The path handle_fatal_signal writes a request's .cmn file to again.
// Nothing in SHCPRM sets it.
extern char *g_cmn_output_path;
// The stream write_cmn_file copies after the request, or null. SHCPRM builds
// each request from its command line, so it is always null.
extern shc_file *g_cmn_trailing_fp;

// Write the request g_prm.cmn_info points to into a new file at path, then
// the stream g_cmn_trailing_fp names, if any. mode goes unused. A failed open,
// write or close reports its message and exits. Every build but R10's Windows
// one then frees g_cmn_output_path and clears it. Return 0.
short SHC_CDECL write_cmn_file(short mode, const char *path);

// Treat a status of -1 from write_cmn_bytes or read_cmn_bytes as a failed
// transfer. Report SHC_MSG_WRITE_FAILED for it and exit.
void SHC_CDECL check_cmn_io_status(int status);

// Write the fixed record, the first g_cmn_info_size bytes of *info.
void SHC_CDECL write_cmn_header(shc_cmn_info *info, shc_file *fp);

// Write what the fixed record points to: SHC_CMN_STRING_COUNT and that many
// counted strings, then the lists and the C++ block. list_bin_path follows,
// then iop_path and dwi_path from R31 on, and temp_id from R32 on.
// The writer ignores mode.
void SHC_CDECL write_cmn_body(shc_cmn_info *info, shc_file *fp,
                              int mode);

// Write *str_ptr as a counted string: a 2-byte length, which counts the
// NUL, and its bytes. A null string is a length of 0 alone.
void SHC_CDECL write_cmn_string(char **str_ptr, shc_file *fp);

// Each list writer writes a 2-byte count, then each node of the list in
// order. This one writes the first SHC_CMN_SECTION_SIZE bytes of each
// section, then its name and NUL when name_len isn't 0.
void SHC_CDECL write_cmn_section_list(shc_cmn_section **head_ptr,
                                      shc_file *fp);

// Write each macro option as a counted string.
void SHC_CDECL write_cmn_str_list(shc_cmn_str_node **head_ptr,
                                  shc_file *fp);

// Write each include directory's text as a counted string. Its origin
// stays in memory.
void SHC_CDECL write_cmn_include_list(shcprm_include_dir **head_ptr,
                                      shc_file *fp);

// Write each -preinclude name as a counted string. Its length is the
// node's len and the NUL, not strlen's.
void SHC_CDECL write_cmn_preinclude_list(shc_cmn_sized_str **head_ptr,
                                         shc_file *fp);

// Write each tagged string as its 2-byte tag and length, then its text.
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
// the block's paths as counted strings.
void SHC_CDECL write_cmn_cpp_info(struct shc_cmn_cpp_info **cpp_ptr,
                                  shc_file *fp);

// Copy g_cmn_trailing_fp from its start to fp a byte at a time. Then forget
// the stream and delete the temporary files.
void SHC_CDECL write_cmn_trailing_file(shc_file *fp);

// Write len bytes of buf to fp and return len. Return -1 when the write
// fails, len isn't positive or either pointer is null.
int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf,
                              int len);

// Read up to size bytes from fp into buf and return how many came. Return
// 0 at a clean end of file. Return -1 on a read error, a size that isn't
// positive or a null pointer.
int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf,
                             unsigned int size);

// g_timestamp_request is g_prm.request by another name. Before R31,
// build_intermediate_paths writes the timestamp through it. When the
// timestamp is written through g_prm.request instead, VC4.1 loads the
// request into ECX and msg_path into EAX for the fopen that follows. R10,
// R26 and R28 load the request into EAX and msg_path into ECX.
//
// The Windows links of R10, R26 and R28 put the symbol at g_prm.request's
// address, so no source defines it. Every other build reads the name as
// the member.
#if SHC_VC4 && SHC_RELEASE < 5031
extern shc_cmn_info *const g_timestamp_request;
#else
#define g_timestamp_request g_prm.request
#endif
// The buffers build_intermediate_paths puts a path together in.
extern char g_path_buf[];
extern char g_path_copy[];
extern char g_path_tmp[];
// The intermediate files' extensions.
extern char g_str_ext_msg[];
extern char g_str_ext_ila[];
extern char g_str_ext_ilb[];
extern char g_str_ext_sym[];
extern char g_str_ext_swi[];
extern char g_str_ext_int[];
extern char g_str_ext_db1[];
extern char g_str_ext_db2[];
extern char g_str_ext_reg[];
extern char g_str_ext_sua[];
extern char g_str_ext_sub[];
extern char g_str_ext_sud[];
extern char g_str_ext_ofa[];
extern char g_str_ext_ofb[];
extern char g_str_ext_asa[];
extern char g_str_ext_asb[];
extern char g_str_ext_asl[];
extern char g_str_ext_lit[];
extern char g_str_ext_obl[];
extern char g_str_ext_tkn[];
extern char g_str_ext_id[];
extern char g_str_ext_dtb[];
// The .dtb file's directory, "cppdtb".
extern char g_str_cppdtb[];
// The preprocessor's output takes ".pp", or ".p" in R10.
extern char g_str_dot_pp[];
#if SHC_RELEASE >= 5031
extern char g_str_ext_iop[];
extern char g_str_ext_dwi[];
// The .iop and .dwi files' directories, "shciop" and "dwfinf".
extern char g_str_shciop[];
extern char g_str_dwfinf[];
// ".p".
extern char g_str_dot_p[];
#endif

// Name the request's intermediate files for this pass, and check that its
// output files can be written. timestamp takes the current time. The message
// file is created and removed as a test. A failure reports SHC_MSG_OPEN_FAILED,
// SHC_MSG_CLOSE_FAILED or SHC_MSG_DELETE_FAILED.
//
// Under SHC_CMN_KEEP_INTERMEDIATES, the names take the source's stem. From R31
// on, the .iop and .dwi names take the object's stem. The listing's takes a
// temporary file's name. Without the bit, each name is a new temporary file's.
// The directories cppdtb, shciop and dwfinf are then made beside the object,
// where they are missing, for the .dtb, .iop and .dwi files. Before R31,
// cppdtb is beside the source. From R08 on, SHCTIL moves each file into its
// directory. Before R08, each of the three names is its directory and the
// temporary file's name. Before R08, the listing's is list_output_path's
// directory and its temporary file's name. From R31 on, -preprocessor's path
// or else the source names the preprocessor's output, with the bit or
// without.
void SHC_CDECL build_intermediate_paths(void);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcprm_opt_bindings, warn_count) == 0x64 &&
                      SHC_OFFSETOF(shcprm_opt_bindings, preprocessor) == 0xa0,
                  shcprm_opt_bindings_layout);
#endif

#endif // SHCPRM_REQUEST_H
