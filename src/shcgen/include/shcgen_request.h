// The request, as SHCGEN reads it from its .cmn file and writes it back
// (platform/cmn_reader.c and cmn_writer.c). src/common/shc_cmn_wire.h
// gives the file's format.
//
// Also the lookups in the request's lists (keyed_lookup.c), its messages
// (msg_report.c), the temporary files and environment directories
// (temp_and_env.c), and the signal handlers (diag_and_signal.c).
#ifndef SHCGEN_REQUEST_H
#define SHCGEN_REQUEST_H

#include "shc_cmn_nodes.h"
#include "shcgen_crt.h"
#include "shcgen_target.h"

// R10's request keeps aggressive in a byte, where later releases keep an int,
// so its fields from inline_limit to rtnext lie this many bytes earlier than
// R26's. SHCGEN_REQUEST_OFFSET gives the offset there of a field that R26 has
// at r26.
#if SHC_RELEASE == 5010
#define SHCGEN_REQUEST_DELTA 4
#else
#define SHCGEN_REQUEST_DELTA 0
#endif
#define SHCGEN_REQUEST_OFFSET(r26) ((r26) - SHCGEN_REQUEST_DELTA)

// The first message of the fatal class, and of the internal one.
#define SHCGEN_FIRST_FATAL_MESSAGE 3000
#define SHCGEN_FIRST_INTERNAL_MESSAGE 4000

// The stage's exit codes: SHC_STAGE_EXIT_CODE of SHC_STAGE_STATUS_ERROR and of
// the statuses after it.
#define SHCGEN_EXIT_ERROR 7
#define SHCGEN_EXIT_FATAL 9
#define SHCGEN_EXIT_INTERNAL 11
#define SHCGEN_EXIT_INTERRUPT 13
#define SHCGEN_EXIT_FAULT 15

typedef struct shcgen_cmn_section shcgen_cmn_section;
typedef struct shcgen_cmn_str_node shcgen_cmn_str_node;
typedef struct shcgen_cmn_sized_str shcgen_cmn_sized_str;
typedef struct shcgen_cmn_file_tag shcgen_cmn_file_tag;
typedef struct shcgen_cmn_info shcgen_cmn_info;

// The request and the nodes of its lists: shc_cmn_info, shc_cmn_section,
// shc_cmn_str_node, shc_cmn_sized_str and shc_cmn_file_tag. Their fields have
// the shared records' names, but each of a section's four sizes has its own,
// and extra_assembler can also be read by the byte. Some fields are signed here
// and unsigned there. cmn_reader.c asserts that each record is laid out as the
// shared one, whose comments say what its fields hold.
struct shcgen_cmn_section {
    short id, name_len;
    char *name;
    // The shared record's sizes. Each is the bytes its stream has so far, and
    // location counts code before relaxation, with its literal pools.
    int location;
    unsigned int const_loc, data_loc, bss_loc;
#if SHC_RELEASE >= 5101
    unsigned char alignment[4];
#endif
    void *aux;
    shcgen_cmn_section *next;
};

struct shcgen_cmn_str_node {
    shcgen_cmn_str_node *next;
    char *str;
};

struct shcgen_cmn_sized_str {
    shcgen_cmn_sized_str *next;
    char *str;
    short len, pad;
};

struct shcgen_cmn_file_tag {
    shcgen_cmn_file_tag *next;
    short tag, len;
    char *name;
};

struct shcgen_cmn_info {
    char *src_file;
    short optimize, list_flags;
    int list_width, list_length;
    short list_enabled, code_mode, reserved_014;
    short debug_enabled, cpu, pic;
    short strings_in_data, nested_comments;
    short speed, sec_count;
    shcgen_cmn_section *section_list;
    short input_encoding;
    unsigned char little_endian;
    signed char division;
#if SHC_RELEASE == 5010
    unsigned char aggressive, inline_mode;
#else
    int aggressive;
    unsigned char inline_mode, logo;
#endif
    short inline_limit;
    unsigned char asm_line_directives, size_flag;
    signed char macsave;
    unsigned char fpu_flags;
    char *list_path, *output_path;
    shcgen_cmn_str_node *macro_options;
    int max_symbols;
    shcgen_cmn_sized_str *include_dirs, *preincludes;
    char *sec_program, *sec_const, *sec_data, *sec_bss;
    char *msg_path, *ila_path, *ilb_path, *sym_path, *swi_path, *int_path;
    char *db1_path, *db2_path, *reg_path, *sua_path, *sub_path, *sud_path;
    char *ofa_path, *ofb_path, *asa_path, *asb_path, *asl_path, *lit_path;
    char *log_path;
    // Once the stage's files are open, label_count also counts symbol_count and
    // SHCGEN_SYMBOL_BIAS.
    int label_count, symbol_count;
    int initial_symbol_count;
    shc_cmn_inline *inline_list, *inlasm_list;
    shc_cmn_switch *switch_positions;
    int reserved_0c4;
    int warn_count, err_count;
    int source_lines;
    int total_code_bytes;
    int reserved_0d8[3], extref_count, extdef_count;
    shcgen_cmn_file_tag *file_tags;
    char timestamp[32];
    int aux_count;
    char *list_output_path;
    int phase_mode;
    char *banner_title, *banner_copyright;
    int driver_flags;
    int extra_frt, extra_mdl, extra_back, extra_gen;
    int extra_pep;
    union {
        int mask;
        struct {
            unsigned char lo, hi, upper[2];
        } bytes;
    } extra_assembler;
    char *err_file;
    struct shc_cmn_cpp_info *cpp_info;
    unsigned char double_as_float;
    signed char extra_reg; // How many FRs take arguments, from FR4.
    unsigned char message_all;
    signed char align16;
    unsigned char nestinline, output_encoding;
    short next_switch_table;
    unsigned int global_reg_mask; // R0 to R15 in the low half, and FR0 to
                                  //                                      FR15 in the high.
    unsigned char abs16, loop;
    unsigned char rtnext;        // A return extends its char or short in R0.
    unsigned char fpu_precision; // SHCGEN_PRECISION_*. Unused in R10.
#if SHC_RELEASE >= 5031
    unsigned char denormalize, round_nearest, cpp_mode, language;
#elif SHC_RELEASE != 5010
    unsigned char denormalize, round_nearest, reserved_15a[2];
#endif
    char *list_bin_path;
    int info_count;
#if SHC_RELEASE != 5010
    unsigned int total_inline_nodes;
#endif
    unsigned char search_src_dir, errorpath;
#if SHC_RELEASE >= 5031
    unsigned char iop_enabled, dwi_enabled;
    char *iop_path, *dwi_path;
#if SHC_RELEASE >= 5032
    char *temp_id;
#endif
#if SHC_RELEASE >= 5101
    unsigned char structreg;
    unsigned char case_mode; // Selects the dispatch policy for -case.
    unsigned char pad_17a[2];
#endif
#else
    unsigned char pad_tail[2];
#endif
};

// The offsets every stage has. cmn_reader.c checks the record against
// shc_cmn_info itself.
#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shcgen_cmn_section, SHC_RELEASE >= 5101 ? 0x24 : 0x20);
SHC_STATIC_ASSERT(sizeof(shc_cmn_inline) == 0x10 &&
                      sizeof(shc_cmn_switch) == 0x10,
                  cmn_list_nodes);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, sec_program,
                           SHCGEN_REQUEST_OFFSET(0x50));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, warn_count,
                           SHCGEN_REQUEST_OFFSET(0xc8));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, err_count,
                           SHCGEN_REQUEST_OFFSET(0xcc));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, file_tags,
                           SHCGEN_REQUEST_OFFSET(0xec));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, phase_mode,
                           SHCGEN_REQUEST_OFFSET(0x118));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, driver_flags,
                           SHCGEN_REQUEST_OFFSET(0x124));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, cpp_info,
                           SHCGEN_REQUEST_OFFSET(0x144));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, message_all,
                           SHCGEN_REQUEST_OFFSET(0x14a));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, list_bin_path,
                           0x15c - 2 * SHCGEN_REQUEST_DELTA);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, info_count,
                           0x160 - 2 * SHCGEN_REQUEST_DELTA);
#endif

// SHCGEN's messages, by number. report_message_by_code, report_stage_message
// and report_compiler_message take these. The thousands digit is the class: 1 a
// warning, 2 an error, 3 a fatal error and 4 an internal error. The last two
// end the run. SUA's are in shcgen_sua.h. The original gives two conditions the
// number 4657.
#define SHCGEN_MSG_FLOAT_DIV_ZERO 1200
#define SHCGEN_MSG_FLOAT_INVALID 1201
#define SHCGEN_MSG_NO_SWITCH_TABLE 1401
#define SHCGEN_MSG_RESERVED_NAME 2020
#define SHCGEN_MSG_DIV_ZERO 2501
#define SHCGEN_MSG_BUILTIN_ARG_COUNT 2800
#define SHCGEN_MSG_BAD_BUILTIN_ARG 2801
#define SHCGEN_MSG_IMMEDIATE_RANGE 2802
#define SHCGEN_MSG_IMMEDIATE_ALIGN 2803
#define SHCGEN_MSG_UNSUPPORTED_TARGET 2804
#define SHCGEN_MSG_TOO_MANY_SYMBOLS 3016
#define SHCGEN_MSG_NO_MEMORY 3021
#define SHCGEN_MSG_SECTION_OVERFLOW 3201
#define SHCGEN_MSG_FRAME_OVERFLOW 3204
#define SHCGEN_MSG_OPEN_FAILED 3300
#define SHCGEN_MSG_CLOSE_FAILED 3301
#define SHCGEN_MSG_READ_FAILED 3302
#define SHCGEN_MSG_WRITE_FAILED 3303
#define SHCGEN_MSG_DELETE_FAILED 3304
#define SHCGEN_MSG_VERSION_MISMATCH 3307
#define SHCGEN_MSG_BAD_ENVIRONMENT 3321
#define SHCGEN_MSG_BAD_CONSTANT_SELECTOR 4600
#define SHCGEN_MSG_BAD_MODE_SELECTOR 4601
#define SHCGEN_MSG_BAD_DISP_SELECTOR 4602
#define SHCGEN_MSG_BAD_OPERAND_ROLE 4603
#define SHCGEN_MSG_BAD_ROUTINE 4604
#define SHCGEN_MSG_MISSING_TEMPLATE 4605
#define SHCGEN_MSG_BAD_OPERATOR 4606
#define SHCGEN_MSG_BAD_DOUBLE_PUSH 4607
#define SHCGEN_MSG_LOAD_UNKNOWN_GROUP 4608
#define SHCGEN_MSG_BAD_CALL_TARGET 4609
#define SHCGEN_MSG_MISSING_GOTO_LABEL 4619
#define SHCGEN_MSG_EXPECTED_FUNCTION 4620
#define SHCGEN_MSG_SHORT_LREG 4621
#define SHCGEN_MSG_SHORT_RANGE 4622
#define SHCGEN_MSG_REG_ALLOC 4624
#define SHCGEN_MSG_RANGE_CYCLE 4625
#define SHCGEN_MSG_SHORT_SWITCH 4631
#define SHCGEN_MSG_MISSING_SWITCH 4632
#define SHCGEN_MSG_BAD_PARAMETER_TYPE 4635
#define SHCGEN_MSG_BAD_FOLD_OPERATOR 4640
#define SHCGEN_MSG_BAD_ADDRESS_FOLD 4641
#define SHCGEN_MSG_BAD_PREPARE_HANDLER 4642
#define SHCGEN_MSG_RANGE_ORDER 4643
#define SHCGEN_MSG_BAD_MOVE_MODE 4645
#define SHCGEN_MSG_BAD_OPERAND_TYPE 4646
#define SHCGEN_MSG_BAD_REGISTER_SPEC 4647
#define SHCGEN_MSG_BAD_TEMPLATE_CHOICE 4648
#define SHCGEN_MSG_NO_RELOAD_REGISTER 4649
#define SHCGEN_MSG_BAD_PUSH_ADDRESS 4650
#define SHCGEN_MSG_BAD_LOAD_ADDRESS 4651
#define SHCGEN_MSG_BAD_STORE_MODE 4652
#define SHCGEN_MSG_BAD_LOAD_MODE 4653
#define SHCGEN_MSG_BAD_FORCED_TRANSFER 4654
#define SHCGEN_MSG_BAD_TRANSFER_KIND 4655
#define SHCGEN_MSG_BAD_NODE_SOURCE 4657
#define SHCGEN_MSG_FMOV_WITHOUT_FR 4657
#define SHCGEN_MSG_BAD_EXTRA_SOURCE 4658
#define SHCGEN_MSG_BAD_CONTROL_BUILTIN 4659
#define SHCGEN_MSG_BAD_BSS_ALIGNMENT 4660
#define SHCGEN_MSG_BAD_BSS_TYPE 4661
#define SHCGEN_MSG_CANNOT_PAD 4662
#define SHCGEN_MSG_FREE_UNKNOWN_GROUP 4663
#define SHCGEN_MSG_BAD_TEMPLATE_PREDICATE 4664
#define SHCGEN_MSG_ASM_NEEDS_CONSTANT 4665
#define SHCGEN_MSG_CACHE_OVERFLOW 4667
#define SHCGEN_MSG_BAD_FR_PAIR 4668
#define SHCGEN_MSG_BAD_ASA_KIND 4670
#define SHCGEN_MSG_MISSING_ASM_BODY 4680
#define SHCGEN_MSG_BAD_R10_UPDATE 4682
#define SHCGEN_MSG_SHORT_RECORD 4690
#define SHCGEN_MSG_BAD_STRING_COUNT 4801
#define SHCGEN_MSG_MISSING_MACRO_OPTION 4802
#define SHCGEN_MSG_MISSING_INCLUDE_PATH 4803
#define SHCGEN_MSG_MISSING_SOURCE_FILE 4804
#define SHCGEN_MSG_BAD_ILB_OPCODE 4820
#define SHCGEN_MSG_NO_IL_ARITY 4821
#define SHCGEN_MSG_BLOCK_OUTSIDE_FUNCTION 4823
#define SHCGEN_MSG_ILB_SEEK_FAILED 4824
#define SHCGEN_MSG_ILB_ENDS_IN_FUNCTION 4825
#define SHCGEN_MSG_NO_POOL_SLOT 4840
#define SHCGEN_MSG_NOT_IN_CHUNK 4842
#define SHCGEN_MSG_FREED_TWICE 4843
#define SHCGEN_MSG_UNKNOWN_OPCODE 4844
#define SHCGEN_MSG_NO_SECTION 4845
#define SHCGEN_MSG_BAD_LITERAL_COUNT 4850
#define SHCGEN_MSG_SHARED_PIC_LITERAL 4851

// The request once load_request_record_file has read it, and null before.
// report_message_by_code records nothing while it is null.
extern shcgen_cmn_info *g_installed_cmn_info;
// The same record, from before its fields are read.
extern shcgen_cmn_info *g_pending_cmn_info;
// The same record again. load_request_and_open_stage_files gives the code
// generator g_request and the output passes g_stage_request.
extern shcgen_cmn_info *g_request;
extern shcgen_cmn_info *g_stage_request;
// From R26 on, a copy of the path the request was read from, which
// handle_crash_signal can write it to again. store_request_record_file frees
// it.
extern char *g_cmn_path;
// The bytes that followed the request in its file, in a temporary file, or
// null.
extern shcgen_file *g_cmn_trailing_fp;
// The bytes of the fixed record and of the C++ block in the .cmn file, each as
// the file gave it.
extern short g_cmn_info_size;
extern short g_cpp_info_size;
// 1 when the request's banner isn't this compiler's, as
// read_request_variable_part found.
extern short g_cmn_version_mismatch;
// The compiler's version and copyright lines. A request carries the lines of
// the compiler that wrote it, as banner_title and banner_copyright.
extern char g_shc_version_str[];
extern char g_shc_copyright_str[];

// The modes the request, the stage files, the message file and the temporary
// files open with.
extern char g_mode_rb[];
extern char g_mode_wbp[];
extern char g_open_mode_rb[];
extern char g_open_mode_wb[];
extern char g_str_mode_ab[];
extern char g_str_mode_wb[];
// "", the current directory for R26's and R28's temporary files.
extern char g_empty_str[];

// The pieces of report_message_file_error_and_exit's line, its code in
// decimal, and its text for an internal error.
extern char g_fmt_pct_d[];
extern char g_str_space[];
extern char g_str_line0_sep[];
extern char g_str_nl_indent[];
extern char g_fatal_code_buf[];
extern const char *g_fatal_internal_msg;
// The texts of the fatal messages, by code less SHCGEN_FIRST_FATAL_MESSAGE.
// Only SHCGEN_MSG_OPEN_FAILED to SHCGEN_MSG_WRITE_FAILED have one.
#define SHCGEN_FATAL_MSG_COUNT                                                 \
    (SHCGEN_MSG_WRITE_FAILED - SHCGEN_FIRST_FATAL_MESSAGE + 1)
extern const char *g_fatal_msg_table[SHCGEN_FATAL_MSG_COUNT];
// The phases' banners, by phase.
extern const char *g_phase_banners[];

// g_temp_files has room for SHCGEN_TEMP_SLOTS open files, though
// open_temp_file opens no more than SHC_TEMP_FILE_SLOTS, which is 8.
#define SHCGEN_TEMP_SLOTS 10

// A temporary file: its path, which the slot owns, and its open stream.
typedef struct shcgen_temp_slot {
    char *path;
    shcgen_file *fp;
} shcgen_temp_slot;

extern int g_temp_file_count;
extern shcgen_temp_slot g_temp_files[SHCGEN_TEMP_SLOTS];
// The path open_temp_file is building. It is null between calls.
extern char *g_cur_temp_path;
// make_temp_file_name's last name, and the process ID it puts in a name, its
// decimal digits and the count of names made. From R08 on, make_temp_file_name
// keeps a count of its own and reads none of these.
extern char *g_temp_name_buf;
extern int g_temp_pid;
extern int g_temp_pid_digits;
extern int g_temp_seq;
// make_temp_file_name's formats, and the extension open_temp_file adds.
extern char g_fmt_tmp_name[];
extern char g_fmt_tmp_name_suffix[];
extern char g_ext_tmp[];
// The most bytes of a directory get_env_directory returns, its backslash
// included, and that function's result.
#if SHC_RELEASE >= 5101
#define SHCGEN_ENV_LIMIT 0xe3
#elif SHC_RELEASE >= 5031
#define SHCGEN_ENV_LIMIT 0x6f
#else
#define SHCGEN_ENV_LIMIT 0x74
#endif
extern char g_env_dir_buf[];
// The environment variables' names, and the ones select_env_variable_names
// chooses. Only R26's and R28's make_temp_file_name reads one,
// g_env_tmp_name.
extern char g_str_shc_inc[];
extern char g_str_shc_lib[];
extern char g_str_shc_tmp[];
extern char g_str_shcpp_inc[];
extern char g_str_shcpp_lib[];
extern char g_str_shcpp_tmp[];
extern char *g_env_inc_name;
extern char *g_env_lib_name;
extern char *g_env_lib_name2;
extern char *g_env_lib_name3;
extern char *g_env_lib_name4;
extern char *g_env_tmp_name;

// msg_report.c

// Report message msgno, with text, at line linno of the source file tagged
// filno. Only linno's low 16 bits count. Where no file has the tag, or
// g_installed_cmn_info is null, report_message_by_code gets a null file and
// records the first source file's tag. A message from
// SHCGEN_FIRST_FATAL_MESSAGE up deletes the temporary files and exits, with
// SHCGEN_EXIT_FATAL below SHCGEN_FIRST_INTERNAL_MESSAGE and with
// SHCGEN_EXIT_INTERNAL from it. Unlike report_stage_message, this leaves the
// stage files open. context goes unused.
void SHC_CDECL report_compiler_message(short filno, unsigned int linno,
                                       short msgno, const char *text,
                                       int context);

// cmn_reader.c
//
// No reader below returns a failure. Each passes a message to
// report_message_by_code and exits. Until load_request_record_file sets
// g_installed_cmn_info, which it does once the file is closed, that function
// records nothing. So a failed open, read, allocation or close ends the run
// with its status and no message. Only SHCGEN_MSG_VERSION_MISMATCH is recorded.
// A read that gets some of its bytes passes as a whole one.

// Take a status of 0 or -1 as a failed read, and exit with SHCGEN_EXIT_FATAL,
// passing SHCGEN_MSG_READ_FAILED. For a read_file_bytes result either value
// means nothing was read. save_request_trailer_to_temp also passes it
// write_file_bytes's results, so a failed write there exits as a failed read
// does.
void SHC_CDECL check_request_read_result(int status);

// Read the fixed record, g_cmn_info_size bytes, over *info. Its pointers keep
// the writing stage's values until read_request_variable_part replaces them.
void SHC_CDECL read_request_fixed_part(shcgen_cmn_info *info,
                                       shcgen_file *fp);

// Read what follows the fixed record into *info: a count and
// SHC_CMN_STRING_COUNT strings, then the eight lists and the C++ block.
// list_bin_path follows. R31 adds iop_path and dwi_path. R32 adds temp_id. Any
// other count exits with SHCGEN_EXIT_INTERNAL, passing
// SHCGEN_MSG_BAD_STRING_COUNT, once the strings are read.
//
// g_cmn_version_mismatch becomes 1 when banner_title or banner_copyright
// differs from this compiler's, and 0 otherwise. Before R31 a request whose
// cpp_info came nonzero from the writing stage skips the check. From R31 on a
// preprocess-only request skips it. There the original reads the C++ block's
// preprocessor byte without testing cpp_info, so a request whose banner differs
// and that has no block reads through null. The native build counts that
// request as a mismatch.
void SHC_CDECL read_request_variable_part(shcgen_cmn_info *info,
                                          shcgen_file *fp);

// Read a string written as a 2-byte length, which counts the NUL, and its
// bytes. *out_str gets a new copy, or null for a length of 0. The copy ends in
// a NUL only if the file's bytes do.
void SHC_CDECL read_request_string(char **out_str,
                                   shcgen_file *fp);

// Each list reader sets *head to the list it reads: a 2-byte count, then that
// many nodes, in the file's order. This one reads the sections, each
// SHC_CMN_SECTION_SIZE bytes, then name_len bytes and a NUL when name_len
// isn't 0. A section without a name gets a null name, and each section a null
// aux.
void SHC_CDECL read_request_section_list(shcgen_cmn_section **head,
                                         shcgen_file *fp);

// Read macro_options, each a string as read_request_string reads one. A length
// of 0 exits with SHCGEN_EXIT_INTERNAL, passing
// SHCGEN_MSG_MISSING_MACRO_OPTION.
void SHC_CDECL read_request_macro_list(shcgen_cmn_str_node **head,
                                       shcgen_file *fp);

// Read include_dirs as macro_options is read, and leave each node's len unset.
// A length of 0 exits with SHCGEN_EXIT_INTERNAL, passing
// SHCGEN_MSG_MISSING_INCLUDE_PATH.
void SHC_CDECL read_request_include_list(shcgen_cmn_sized_str **head,
                                         shcgen_file *fp);

// Read preincludes as include_dirs is read. Each node's len gets the name's
// length without its NUL.
void SHC_CDECL read_request_preinclude_list(shcgen_cmn_sized_str **head,
                                            shcgen_file *fp);

// Read file_tags. Each is a 2-byte tag, a 2-byte length that counts the NUL,
// and the name, and len keeps the length. A length of 0 exits with
// SHCGEN_EXIT_INTERNAL, passing SHCGEN_MSG_MISSING_SOURCE_FILE.
void SHC_CDECL read_request_source_file_list(shcgen_cmn_file_tag **head,
                                             shcgen_file *fp);

// Read inline_list or inlasm_list, each a list of shc_cmn_inline_record, onto
// *head, which must be null on entry. A count of 0 leaves it alone.
void SHC_CDECL read_request_inline_list(shc_cmn_inline **head,
                                        shcgen_file *fp);

// Read switch_positions, a list of shc_cmn_switch_record, onto *head, which
// must be null on entry. A count of 0 leaves it alone.
void SHC_CDECL read_request_switch_list(shc_cmn_switch **head,
                                        shcgen_file *fp);

// Read the C++ block's 2-byte size. Unless it is 0, keep it in g_cpp_info_size
// for write_request_cpp_block, read the block into a new *out_cpp, then its
// string count, unchecked, and its five strings. A size of 0 leaves *out_cpp
// and g_cpp_info_size alone. The native build takes a block smaller than
// shc_cmn_cpp_info as a failed read, since its string pointers would lie past
// the allocation.
void SHC_CDECL read_request_cpp_block(struct shc_cmn_cpp_info **out_cpp,
                                      shcgen_file *fp);

// Copy the bytes left in fp to a new temporary file from open_temp_file, and
// point g_cmn_trailing_fp at its stream. store_request_record_file empties the
// request's own file when it opens it, so the bytes after the request go to a
// temporary file first. A file with no bytes left sets g_cmn_trailing_fp to
// null. So does a phase_mode of SHC_CMN_CONTROL, which reads one byte and
// ignores even its failure.
void SHC_CDECL save_request_trailer_to_temp(shcgen_file *fp,
                                            short phase_mode);

// Read the request at path, point g_installed_cmn_info at it and return it. The
// record, its strings and its list nodes are separate allocations. phase_mode
// goes in the record, in place of the file's, and decides whether the bytes
// after the request are kept. R26 and R28 also pass select_env_variable_names
// whether the request has a C++ block. From R26 on a copy of path goes in
// g_cmn_path, whose allocation goes unchecked.
//
// A failed open or close exits with SHCGEN_EXIT_FATAL, passing
// SHCGEN_MSG_OPEN_FAILED or SHCGEN_MSG_CLOSE_FAILED. A banner mismatch is
// recorded as SHCGEN_MSG_VERSION_MISMATCH, and exits with SHCGEN_EXIT_FATAL.
// Only the native build checks that the file's record is as large as
// shcgen_cmn_info.
shcgen_cmn_info *SHC_CDECL load_request_record_file(short phase_mode,
                                                    const char *path);

// cmn_writer.c
//
// store_request_record_file and the writers it calls return no failure either.
// Each records the message it passes, against the request's src_file, and exits
// with SHCGEN_EXIT_FATAL.

// Write g_installed_cmn_info into a new file at path, then the bytes
// save_request_trailer_to_temp kept. The record goes out as it is, with the
// phase_mode it has now. mode goes unused. A failed open or close passes
// SHCGEN_MSG_OPEN_FAILED or SHCGEN_MSG_CLOSE_FAILED. From R26 on, free
// g_cmn_path and set it to null, even when path is another file. Return 0.
short SHC_CDECL store_request_record_file(short mode,
                                          const char *path);

// Take a res of -1 as a failed write, and pass SHCGEN_MSG_WRITE_FAILED. A res
// of 0 passes. copy_request_trailer_from_temp also passes it read_file_bytes's
// results, which give 0 at the end of the file.
void SHC_CDECL check_request_write_result(int res);

// Write the fixed record, the first g_cmn_info_size bytes of *info.
void SHC_CDECL write_request_fixed_part(const shcgen_cmn_info *info,
                                        shcgen_file *fp);

// Write what the fixed record points to, in the order
// read_request_variable_part reads it: SHC_CMN_STRING_COUNT and that many
// strings, then the lists, the C++ block and list_bin_path. R31 adds iop_path
// and dwi_path. R32 adds temp_id. mode goes unused.
void SHC_CDECL write_request_variable_part(shcgen_cmn_info *info,
                                           shcgen_file *fp,
                                           int mode);

// Write *str_ptr as a 2-byte length, which counts the NUL, and its bytes. A
// null string is a length of 0 alone.
void SHC_CDECL write_request_string(char **str_ptr,
                                    shcgen_file *fp);

// Each list writer writes a 2-byte count, then each node of the list in order.
// This one writes the first SHC_CMN_SECTION_SIZE bytes of each section, then
// its name and NUL when name_len isn't 0.
void SHC_CDECL write_request_section_list(shcgen_cmn_section **head_ptr,
                                          shcgen_file *fp);

// Write each macro option as write_request_string writes a string.
void SHC_CDECL write_request_macro_list(shcgen_cmn_str_node **head_ptr,
                                        shcgen_file *fp);

// Write each include directory as a macro option is written. Its length is
// strlen's, since read_request_include_list sets no len.
void SHC_CDECL write_request_include_list(
    shcgen_cmn_sized_str **head_ptr, shcgen_file *fp);

// Write each -preinclude name as a macro option is written. Its length is the
// node's len and the NUL, not strlen's.
void SHC_CDECL write_request_preinclude_list(
    shcgen_cmn_sized_str **head_ptr, shcgen_file *fp);

// Write each source file's tag, its length with the NUL, by strlen, and its
// name.
void SHC_CDECL write_request_source_file_list(
    shcgen_cmn_file_tag **head_ptr, shcgen_file *fp);

// Write each node as a shc_cmn_inline_record, without its link or padding.
void SHC_CDECL write_request_inline_list(shc_cmn_inline **head_ptr,
                                         shcgen_file *fp);

// Write each node as a shc_cmn_switch_record, without its link.
void SHC_CDECL write_request_switch_list(shc_cmn_switch **head_ptr,
                                         shcgen_file *fp);

// Write g_cpp_info_size as 2 bytes, and nothing more when it is 0. Otherwise
// the C++ block's bytes follow, then SHC_CMN_CPP_STRING_COUNT and the block's
// five paths as strings.
void SHC_CDECL write_request_cpp_block(struct shc_cmn_cpp_info **ext_ptr,
                                       shcgen_file *fp);

// Copy the bytes save_request_trailer_to_temp kept in g_cmn_trailing_fp to
// dst_fp. Then set g_cmn_trailing_fp to null and delete the temporary files. A
// failed write, or a failed read after the first, passes
// SHCGEN_MSG_WRITE_FAILED. A failed first read goes unchecked: the loop writes
// ch, still unset, before it reads again.
void SHC_CDECL copy_request_trailer_from_temp(shcgen_file *dst_fp);

// diag_and_signal.c

// Unless disable is 1, install handle_interrupt_signal for SHC_SIGINT and
// handle_crash_signal for SHC_SIGBREAK, SHC_SIGILL, SHC_SIGABRT and
// SHC_SIGSEGV.
void SHC_CDECL install_signal_handlers(int disable);

// Delete the temporary files and exit with SHCGEN_EXIT_INTERRUPT.
void SHC_CDECL handle_interrupt_signal(int sig);

// Delete the temporary files and exit with SHCGEN_EXIT_FAULT. From R26 on, a
// C++ request in the SHC_CMN_FRT phase with err_count above 0 and
// SHC_CMN_STAGE_TIMES clear is written back to g_cmn_path first, and the exit
// is SHCGEN_EXIT_ERROR. SHCGEN's request is in SHC_CMN_GEN, so it never takes
// that exit.
void SHC_CDECL handle_crash_signal(int sig);

#if SHC_RELEASE < 5101
// Write g_phase_banners[phase_id] and a newline to stderr, and flush it.
void SHC_CDECL print_banner(short phase_id);
#endif

// keyed_lookup.c

// Find the first of request's switch_positions whose switch_id is key. Return
// 1 and set *offset to its byte offset in .swi. Return 0, leaving *offset
// alone, when request is null or lists no such switch.
int SHC_CDECL find_switch_offset(const shcgen_cmn_info *request,
                                 int key, int *offset);

// Return the first of request's switch_positions whose switch_id is key, or
// null when request is null or lists no such switch. The switch generator sets
// the record's label_id, from which SHCASM estimates the table's reach.
shc_cmn_switch *SHC_CDECL
find_switch_position(const shcgen_cmn_info *request, int key);

// msg_report.c

// Append message code at line linno of file to the request's msg_path, with
// extra as its text, and return 0. Do nothing while g_installed_cmn_info is
// null.
//
// A record is code, a short, linno, an int, a short of 0, and the short tag
// that file_tags gives file. A file that isn't there has the tag 0, and a null
// file takes the first entry's. A length byte and the text follow. A text of up
// to 255 bytes with its NUL is written whole, and a longer one is cut to its
// first 255. The length is narrowed to a short first, so a text of 32767 bytes
// or more can wrap.
//
// A message below 1000 is recorded only when driver_flags has
// SHC_CMN_SHOW_INFO or message_all is 1. A recorded message counts in
// err_count for class 2 or 6, in warn_count for 1 or 5, and in info_count for
// 0. A failure on the message file exits through
// report_message_file_error_and_exit.
short SHC_CDECL report_message_by_code(const char *file, int linno,
                                       int code,
                                       const char *extra);

// Print code's message to stdout, for a message file that can't be written,
// delete the temporary files and exit. After a newline the line reads "  ",
// the request's src_file, "(0) : ", the code and its text. A 3xxx code
// takes its text from g_fatal_msg_table, which must hold it, and a 4xxx code
// is an internal error. The status is SHC_STAGE_STATUS_FATAL for a 3xxx code
// and SHC_STAGE_STATUS_INTERNAL for any other, with SHC_STAGE_MESSAGE_PRINTED
// set.
void SHC_CDECL report_message_file_error_and_exit(int code);

// stream_io.c

// Read up to size bytes from fp into buf. Return the count read, which may be
// short, or 0 at the end of the file. Return -1 for a null fp or buf, a size
// of 0 or past INT_MAX, or an error.
int SHC_CDECL read_file_bytes(shcgen_file *fp, void *buf,
                              unsigned int size);

// Write size bytes from buf to fp as one item. Return size, or -1 for a null
// fp or buf, a size below 1, or a failed write.
int SHC_CDECL write_file_bytes(shcgen_file *fp, const void *buf,
                               int size);

// temp_and_env.c
//
// Each failure below passes its message to report_message_by_code, and exits
// with SHCGEN_EXIT_FATAL.

// Create a temporary file, named by make_temp_file_name and g_ext_tmp, open it
// "wb+" and add it to g_temp_files, which owns its path. Return its stream, or
// null when SHC_TEMP_FILE_SLOTS are open already. A failed allocation passes
// SHCGEN_MSG_NO_MEMORY, and a failed open SHCGEN_MSG_OPEN_FAILED.
shcgen_file *SHC_CDECL open_temp_file(void);

// Return a newly allocated name for a temporary file, without an extension,
// which the caller frees. unused goes unused.
//
// R10's name is the directory and eight decimal digits of an ID, least
// significant first. The ID starts as the process ID and grows by one each
// call. From R26 to R04 the name is the directory, the process ID, a dot and
// the count of names made before. From R08 on it is the directory and four hex
// digits of a count that starts at 1. SHCGEN makes its one name before
// g_installed_cmn_info is set, so the name never carries temp_id or the phase.
//
// The directory is SHC_TMP's, through get_env_directory. R26 and R28 read the
// variable g_env_tmp_name names, which is SHCPP_TMP for a C++ request. Without
// a directory, R26 and R28 use the current one unless the value passes
// SHCGEN_ENV_LIMIT. Every other case passes SHCGEN_MSG_BAD_ENVIRONMENT. A
// failed allocation, and in R26 to R31 a null from stock_tmpnam, passes
// SHCGEN_MSG_NO_MEMORY. From R08 on the name after count 0xffff passes
// SHCGEN_MSG_OPEN_FAILED.
char *SHC_CDECL make_temp_file_name(const char *unused);

// Return the directory env_name's value names, in g_env_dir_buf, with a
// backslash at its end. The buffer holds it until the next call. An empty
// value returns "". An unset variable returns null, as does a value of
// SHCGEN_ENV_LIMIT bytes without the backslash. A longer value returns null
// and sets *out_ok to 0, which is 1 otherwise.
char *SHC_CDECL get_env_directory(const char *env_name,
                                  int *out_ok);

// Point g_env_inc_name, g_env_tmp_name and g_env_lib_name at SHC_INC, SHC_TMP
// and SHC_LIB, or for a C++ request, is_cpp nonzero, at SHCPP_INC, SHCPP_TMP
// and SHCPP_LIB. g_env_lib_name2 to g_env_lib_name4 take the same library
// variable. Only R26 and R28 call it, from load_request_record_file.
void SHC_CDECL select_env_variable_names(int is_cpp);

// Close and delete each file in g_temp_files, free its path and empty the
// table. A failed close passes SHCGEN_MSG_CLOSE_FAILED, and a failed delete
// SHCGEN_MSG_DELETE_FAILED.
void SHC_CDECL close_and_delete_temp_files(void);

// keyed_lookup.c

// Find symx, an IL symbol number without SHCGEN_SYMBOL_BIAS, in info's
// inlasm_list, the #pragma inline_asm functions. Return 1 and set *body_offset
// to the body's byte offset in .asl. Return 0, leaving *body_offset alone,
// when info is null or doesn't list symx.
int SHC_CDECL find_inline_asm_offset(shcgen_cmn_info *info, short symx,
                                     int *body_offset);

// Find symx as find_inline_asm_offset does, and set *asm_size to the body's
// declared code size in bytes, or 0 where the source gives none.
int SHC_CDECL find_inline_asm_size(shcgen_cmn_info *info, short symx,
                                   int *asm_size);

#endif // SHCGEN_REQUEST_H
