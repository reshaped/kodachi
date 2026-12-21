// The compilation request that SHCPRM writes as a .cmn file and every later
// program reads: its fixed record and the nodes of its lists. With it come
// the C runtime's stream, the message numbers and the stage statuses those
// programs share.
#ifndef SHC_CMN_WIRE_H
#define SHC_CMN_WIRE_H

#include "shc_abi.h"
#include "shc_cmn_nodes.h"
#include "shc_cmn_options.h"
#include "shc_cmn_phase.h"

#ifdef __cplusplus
extern "C" {
#endif

// The bytes a Windows .cmn file holds for the fixed record and for each
// section. R31 adds iop_path and dwi_path. R32 appends temp_id. R01
// adds structreg, case_mode and a section's alignments. R10 keeps aggressive
// in a byte, where later releases keep an int. So R10's fields from
// inline_limit to rtnext lie SHC_CMN_FIELD_SHIFT bytes earlier than R26's,
// and its list_bin_path twice that.
#if SHC_RELEASE >= 5101
#define SHC_CMN_SECTION_SIZE 0x24
#define SHC_CMN_HEADER_SIZE 0x17c
#define SHC_CMN_FIELD_SHIFT 0
#elif SHC_RELEASE >= 5032
#define SHC_CMN_SECTION_SIZE 0x20
#define SHC_CMN_HEADER_SIZE 0x178
#define SHC_CMN_FIELD_SHIFT 0
#elif SHC_RELEASE == 5031
#define SHC_CMN_SECTION_SIZE 0x20
#define SHC_CMN_HEADER_SIZE 0x174
#define SHC_CMN_FIELD_SHIFT 0
#elif SHC_RELEASE == 5010
#define SHC_CMN_SECTION_SIZE 0x20
#define SHC_CMN_HEADER_SIZE 0x160
#define SHC_CMN_FIELD_SHIFT 4
#else
#define SHC_CMN_SECTION_SIZE 0x20
#define SHC_CMN_HEADER_SIZE 0x16c
#define SHC_CMN_FIELD_SHIFT 0
#endif

// The counted strings a .cmn file holds between its fixed record and its
// lists.
#define SHC_CMN_STRING_COUNT 30

// Whether a request is C++. From R31 on, cpp_mode says so. Before that, a
// request is C++ when it carries the C++ block.
#if SHC_RELEASE >= 5031
#define SHC_CMN_IS_CPP(info) ((info)->cpp_mode == 1)
#else
#define SHC_CMN_IS_CPP(info) ((info)->cpp_info != 0)
#endif

// Whether SHCTIL builds the message catalogs' index files in place of a
// trailer, as SHC_CMN_TRAILER_ONLY in driver_flags asks. Before R04, SHCTIL
// reads the flags as two 16-bit words, and this is bit 0 of the second.
#if SHC_RELEASE >= 5104
#define SHC_CMN_BUILDS_INDEXES(info)                                           \
    (((unsigned int)(info)->driver_flags & SHC_CMN_TRAILER_ONLY) != 0)
#else
#define SHC_CMN_BUILDS_INDEXES(info)                                           \
    ((((const unsigned short *)&(info)->driver_flags)[1] & 1) != 0)
#endif

// The temporary files open_temp_file can hold open at once.
#define SHC_TEMP_FILE_SLOTS 8

// The Microsoft C runtime sets these bits in a stream's flag, where the
// stream readers test them. A native build's runtime bridge copies them
// there from shc_dos_file_flags.
#define SHC_IOEOF 0x10
#define SHC_IOERR 0x20

// stock_access's modes, and the stock_spawnv mode that waits for the
// child.
#define SHC_ACCESS_EXISTS 0
#define SHC_ACCESS_WRITE 2
#define SHC_ACCESS_READ 4
#define SHC_SPAWN_WAIT 0

// The Microsoft C runtime's signal numbers. stock_signal takes them in a
// native build too.
#define SHC_SIGINT 2
#define SHC_SIGILL 4
#define SHC_SIGSEGV 11
#define SHC_SIGBREAK 21
#define SHC_SIGABRT 22

// The numbers of the messages these programs share.
#define SHC_MSG_MEMORY_OVERFLOW 3021
#define SHC_MSG_OPEN_FAILED 3300
#define SHC_MSG_CLOSE_FAILED 3301
#define SHC_MSG_READ_FAILED 3302
#define SHC_MSG_WRITE_FAILED 3303
#define SHC_MSG_DELETE_FAILED 3304
#define SHC_MSG_INVALID_PARAM 3305
#define SHC_MSG_INTERRUPT 3306
#define SHC_MSG_VERSION_MISMATCH 3307
#define SHC_MSG_CREATE_FAILED 3308
#define SHC_MSG_ARGUMENTS_TOO_LONG 3320
#define SHC_MSG_BAD_ENV_VAR 3321
#define SHC_MSG_BAD_SIDECAR_KIND 4045
#define SHC_MSG_FATAL_SIGNAL 4099
#define SHC_MSG_BAD_STRING_COUNT 4801
#define SHC_MSG_EMPTY_DEFINE 4802
#define SHC_MSG_EMPTY_PATH 4803
#define SHC_MSG_EMPTY_FILE_TAG 4804
#define SHC_MSG_TITLE_FAILED 4873

// A stage exits with twice its status, plus one. Bits 0 to 3 of the status
// say how the stage ended. Bit 4 from SHCPRM asks the driver for SHCTIL
// alone. From a later stage it says the stage printed its own message.
#define SHC_STAGE_STATUS_MASK 0x0f
#define SHC_STAGE_MESSAGE_PRINTED 0x10
#define SHC_STAGE_STATUS_WARNING 2
#define SHC_STAGE_STATUS_ERROR 3
#define SHC_STAGE_STATUS_FATAL 4
#define SHC_STAGE_STATUS_INTERNAL 5
#define SHC_STAGE_STATUS_INTERRUPT 6
#define SHC_STAGE_STATUS_FATAL_SIGNAL 7
#define SHC_STAGE_EXIT_CODE(status) ((status) * 2 + 1)

// Where SHCPRM and SHCTIL start reading the command line, in the vector the
// driver passes them. Before it come the program, a file, a word for the
// program alone, and the banner's version and copyright lines. The driver
// puts a space there, and the user's arguments after it.
#define SHC_FIRST_COMMAND_ARG 5
// SHCTIL's word has this bit when every stage ran. Without it SHCTIL
// reports no object created.
#define SHC_TIL_ALL_STAGES_RAN 0x10000L

typedef struct shc_file shc_file;
typedef struct shc_temp_slot shc_temp_slot;
typedef struct shc_cmn_section shc_cmn_section;
typedef struct shc_cmn_str_node shc_cmn_str_node;
typedef struct shc_cmn_sized_str shc_cmn_sized_str;
typedef struct shc_cmn_file_tag shc_cmn_file_tag;
typedef struct shc_cmn_info shc_cmn_info;

// The Microsoft C runtime's FILE, which the stock_ stream functions take.
// The stream readers test SHC_IOEOF and SHC_IOERR in flag.
struct shc_file {
    char *ptr;
    int cnt;
    char *base;
    int flag;
    int fd;
    int charbuf;
    int bufsiz;
    char *tmpfname;
};

// A temporary file, held until cleanup closes and deletes it.
struct shc_temp_slot {
    char *path;
    shc_file *fp;
};

// The kinds of the sections every request starts with. #pragma gbr_base and
// gbr_base1 fill the G0 and G1 sections. R10 pairs each section with one more,
// whose name ends in "$8".
#define SHC_SECTION_DEFAULT 1
#if SHC_RELEASE == 5010
#define SHC_SECTION_DEFAULT_8 2
#define SHC_SECTION_G0 3
#define SHC_SECTION_G0_8 4
#define SHC_SECTION_G1 5
#define SHC_SECTION_G1_8 6
#else
#define SHC_SECTION_G0 2
#define SHC_SECTION_G1 3
#endif

// An object section. kind numbers the sections from 1, and name is the
// suffix its four names take. sizes and alignment run in the order program,
// constant, data, BSS. A .cmn file holds SHC_CMN_SECTION_SIZE bytes for each
// section. A nonzero name_len adds the name and its NUL after them.
struct shc_cmn_section {
    short kind;
    short name_len;
    char *name;
    int sizes[4];
#if SHC_RELEASE >= 5101
    unsigned char alignment[4];
#endif
    void *aux;
    shc_cmn_section *next;
};

// A macro that -define or SHCPRM itself defines, as NAME or NAME=value.
struct shc_cmn_str_node {
    shc_cmn_str_node *next;
    char *str;
};

// An include directory or a -preinclude file's name. Only a preinclude sets
// len, which counts the name's bytes without the NUL.
struct shc_cmn_sized_str {
    shc_cmn_sized_str *next;
    char *str;
    short len;
    short pad;
};

// A source file's name and the tag that messages refer to it by. len counts
// the name with its NUL. SHCPRM writes the list empty.
struct shc_cmn_file_tag {
    shc_cmn_file_tag *next;
    short tag;
    short len;
    char *name;
};

// A compilation request. SHCPRM builds one for each source file. It writes
// the fixed record, then what the record's pointers point to: the strings,
// the lists and the C++ block. The pointers belong to the process that
// holds the record, so each reader makes its own from what follows. Later
// stages update the counts and masks in the same file.
struct shc_cmn_info {
    char *src_file;
    // -optimize's level, 0 or 1. Only 1 runs SHCPEP.
    short optimize;
    // -show's mask of SHC_LIST_ bits.
    short list_flags;
    // The listing's columns to a line and lines to a page.
    int list_width;
    int list_length;
    short list_enabled;
    // 1 for an object file, 2 for assembly source.
    short code_mode;
    short reserved_014;
    short debug_enabled;
    // 0 the SH1, 1 the SH2, 2 the SH3, 4 the SH4.
    short cpu;
    short pic;
    short strings_in_data;
    short nested_comments;
    // -size sets 2 here, which SHCPRM then moves to size_flag.
    short speed;
    short sec_count;
    shc_cmn_section *section_list;
    // An SHC_ENCODING_ value.
    short input_encoding;
    unsigned char little_endian;
    // 0 cpu, 1 peripheral, 2 nomask.
    unsigned char division;
#if SHC_RELEASE == 5010
    unsigned char aggressive;
    // 0 automatic, 1 -inline, 2 -noinline.
    unsigned char inline_mode;
#else
    int aggressive;
    // 0 automatic, 1 -inline, 2 -noinline.
    unsigned char inline_mode;
    // -logo, which R01 adds. Before R01 nothing sets the byte.
    unsigned char logo;
#endif
    short inline_limit;
    // Emit .LINE in the assembly source.
    unsigned char asm_line_directives;
    unsigned char size_flag;
    unsigned char macsave;
    // The FPU modes for the resolved CPU.
    unsigned char fpu_flags;
    // The working listing, which SHCTIL's trailer ends.
    char *list_path;
    // The driver deletes it when SHCASM fails.
    char *output_path;
    shc_cmn_str_node *macro_options;
    // SHCMDL assigns symbol numbers below this limit.
    int max_symbols;
    shc_cmn_sized_str *include_dirs;
    shc_cmn_sized_str *preincludes;
    // The names of the program, constant, data and BSS sections.
    char *sec_program;
    char *sec_const;
    char *sec_data;
    char *sec_bss;
    // Binary message records for SHCTIL.
    char *msg_path;
    char *ila_path;
    char *ilb_path;
    char *sym_path;
    char *swi_path;
    char *int_path;
    char *db1_path;
    char *db2_path;
    char *reg_path;
    char *sua_path;
    char *sub_path;
    char *sud_path;
    char *ofa_path;
    char *ofb_path;
    char *asa_path;
    char *asb_path;
    char *asl_path;
    char *lit_path;
    char *log_path;
    int label_count;
    int symbol_count;
    // SHCMDL saves symbol_count here before it adds symbols.
    int initial_symbol_count;
    // SHCPRM writes these three lists empty.
    shc_cmn_inline *inline_list;
    shc_cmn_inline *inlasm_list;
    shc_cmn_switch *switch_positions;
    int reserved_0c4;
    // warn_count counts the messages numbered 1xxx and 5xxx, and err_count
    // those numbered 2xxx and 6xxx. info_count counts those below 1000.
    int warn_count;
    int err_count;
    int source_lines;
    int total_code_bytes;
    int reserved_0d8[3];
    int extref_count;
    int extdef_count;
    shc_cmn_file_tag *file_tags;
    // The date and time for the listing's title.
    char timestamp[32];
    // SHCGEN writes the number of function records here.
    int aux_count;
    // The listing's final path. SHCTIL renames the finished list_path to
    // it. So does the driver after a stage ends on an interrupt or a fatal
    // signal.
    char *list_output_path;
    // The phase the request was read for, an SHC_CMN_ value that each
    // reader sets in its own copy. SHCPRM writes SHC_CMN_PRM from R08 on,
    // and 0 before.
    int phase_mode;
    // The banner's version and copyright lines, which SHCTIL compares with
    // its own.
    char *banner_title;
    char *banner_copyright;
    // -extra's hex suboptions, cnt to asm, each set one of these masks.
    // driver_flags is -extra=cnt's.
    int driver_flags;
    int extra_frt;
    int extra_mdl;
    int extra_back;
    int extra_gen;
    int extra_pep;
    int extra_assembler;
    // -extra=temp's file. Formatted messages are appended to it, or go to
    // stdout when it is null.
    char *err_file;
    // The C++ block, which a C request can carry too.
    struct shc_cmn_cpp_info *cpp_info;
    unsigned char double_as_float;
    // -extra=reg sets it, from 1 to 8.
    unsigned char extra_reg;
    // -message, which adds the messages below 1000.
    unsigned char message_all;
    unsigned char align16;
    unsigned char nestinline;
    // As input_encoding.
    unsigned char output_encoding;
    short next_switch_table;
    unsigned int global_reg_mask;
    // 0 off, 1 run, 3 all.
    unsigned char abs16;
    // 1 for -loop, 0 for -noloop.
    unsigned char loop;
    unsigned char rtnext;
#if SHC_RELEASE == 5010
    unsigned char reserved_157;
#elif SHC_RELEASE >= 5031
    // 0 unset, 1 single, 2 double.
    unsigned char fpu_precision;
    unsigned char denormalize;
    unsigned char round_nearest;
    // The request's language. 1 runs SHCPPFRT.
    unsigned char cpp_mode;
    // -lang's choice: 0 none, 1 C++, 2 C.
    unsigned char language;
#else
    // 0 unset, 1 single, 2 double.
    unsigned char fpu_precision;
    unsigned char denormalize;
    unsigned char round_nearest;
    unsigned char reserved_15a[2];
#endif
    char *list_bin_path;
    int info_count;
#if SHC_RELEASE >= 5026
    unsigned int total_inline_nodes;
#endif
    // SHCFRT searches the source's directory first for a relative quoted
    // include.
    unsigned char search_src_dir;
    // SHCTIL tries full paths in the messages for files other than the
    // main source.
    unsigned char errorpath;
#if SHC_RELEASE >= 5031
    // iop_enabled asks for an .iop file, which only -goptimize sets, from
    // R01 on. dwi_enabled asks for a .dwi file, which -debug sets. Error
    // cleanup tests both.
    unsigned char iop_enabled;
    unsigned char dwi_enabled;
    char *iop_path;
    char *dwi_path;
#if SHC_RELEASE >= 5032
    // The name of SHCPRM's list file up to its first period. Through R04,
    // a temporary file's name carries it after the process ID.
    char *temp_id;
#endif
#if SHC_RELEASE >= 5101
    unsigned char structreg;
    // 0 automatic, 1 ifthen, 2 table. R03 adds -case, which sets it.
    unsigned char case_mode;
    unsigned char pad_17a[2];
#endif
#else
    // SHCPRM's template gives both bytes 0, and no option sets either.
    unsigned char pad_tail[2];
#endif
};

#if defined(_M_IX86) || defined(__i386__)
// One assertion, since VC4 counts each assertion's typedef as a name.
SHC_STATIC_ASSERT(
    sizeof(shc_file) == 0x20 && SHC_OFFSETOF(shc_file, flag) == 0x0c &&
        sizeof(shc_temp_slot) == 0x08 &&
        sizeof(shc_cmn_section) == SHC_CMN_SECTION_SIZE &&
        SHC_OFFSETOF(shc_cmn_section, name_len) == 0x02 &&
        SHC_OFFSETOF(shc_cmn_section, name) == 0x04 &&
        SHC_OFFSETOF(shc_cmn_section, sizes) == 0x08 &&
        SHC_OFFSETOF(shc_cmn_section, next) == SHC_CMN_SECTION_SIZE - 4 &&
        sizeof(shc_cmn_str_node) == 0x08 && sizeof(shc_cmn_sized_str) == 0x0c &&
        sizeof(shc_cmn_file_tag) == 0x0c && sizeof(shc_cmn_inline) == 0x10 &&
        sizeof(shc_cmn_switch) == 0x10 &&
        sizeof(struct shc_cmn_cpp_info) == SHC_CMN_CPP_INFO_SIZE &&
        sizeof(shc_cmn_info) == SHC_CMN_HEADER_SIZE &&
        SHC_OFFSETOF(shc_cmn_info, src_file) == 0x000 &&
        SHC_OFFSETOF(shc_cmn_info, section_list) == 0x024 &&
        SHC_OFFSETOF(shc_cmn_info, list_path) == 0x038 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, sec_program) ==
            0x050 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, inline_list) ==
            0x0b8 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, warn_count) == 0x0c8 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, file_tags) == 0x0ec - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, phase_mode) == 0x118 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, driver_flags) ==
            0x124 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, cpp_info) == 0x144 - SHC_CMN_FIELD_SHIFT &&
        SHC_OFFSETOF(shc_cmn_info, list_bin_path) ==
            0x15c - SHC_CMN_FIELD_SHIFT * 2,
    cmn_wire_layout);
#endif

#ifdef __cplusplus
}
#endif

#endif // SHC_CMN_WIRE_H
