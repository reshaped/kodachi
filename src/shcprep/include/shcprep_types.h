// The codes, message numbers and records that SHCPREP's sources share: an
// output stream, a level of the include stack and the .dtb file's macro
// records. The request itself is shc_cmn_info, in
// src/common/shc_cmn_wire.h.
#ifndef SHCPREP_TYPES_H
#define SHCPREP_TYPES_H

#include "shc_cmn_wire.h"

// The request's code_mode. Only assembly output opens the .asl file for
// asm blocks and inline_asm bodies.
#define SHCPREP_OBJECT_CODE 1
#define SHCPREP_ASSEMBLY_CODE 2

// An SH2E and an SH3E share their base CPU's number. Before R31 the
// SH3E sets exactly these two bits of fpu_flags. From R31 on
// SHC_FPU_PRESENT identifies every CPU with an FPU.
#define SHCPREP_CPU_SH2 1
#define SHCPREP_CPU_SH3 2
#define SHCPREP_CPU_SH4 4
#define SHCPREP_FPU_SH3E (SHC_FPU_FLUSH_DENORMALS | SHC_FPU_ROUND_TO_ZERO)

// The request's fpu_precision. Either setting overrides the suffix when
// converting the value. The suffix still determines the type of the
// token.
#define SHCPREP_PRECISION_SINGLE 1
#define SHCPREP_PRECISION_DOUBLE 2

// A message's number says how severe it is. The C messages number
// information from 0, warnings from 1000, errors from 2000, fatal errors
// from 3000 and internal errors from 4000. The C++ messages number
// warnings from 5000, errors from 6000, fatal errors from 7000 and
// internal errors from 8000.
#define SHCPREP_C_WARNING_FIRST 1000
#define SHCPREP_C_FATAL_FIRST 3000
// A number divided by this gives its class.
#define SHCPREP_MSG_CLASS_SPAN 1000
#define SHCPREP_C_INFO_CLASS 0
#define SHCPREP_C_WARNING_CLASS 1
#define SHCPREP_C_ERROR_CLASS 2
#define SHCPREP_C_FATAL_CLASS 3
#define SHCPREP_C_INTERNAL_CLASS 4
#define SHCPREP_CPP_WARNING_CLASS 5
#define SHCPREP_CPP_ERROR_CLASS 6

// The messages SHCPREP reports. shc_cmn_wire.h names those it shares with
// other stages.
#define SHCPREP_MSG_COMMENT_DELIMITER 1
#define SHCPREP_MSG_UNKNOWN_ESCAPE 1005
#define SHCPREP_MSG_MULTIBYTE_CONSTANT 1007
#define SHCPREP_MSG_IDENTIFIER_TRUNCATED 1008
#define SHCPREP_MSG_CHARACTER_TOO_LONG 1010
#define SHCPREP_MSG_FLOAT_OVERFLOW 1012
#define SHCPREP_MSG_INT_OVERFLOW 1013
#define SHCPREP_MSG_ESCAPE_OVERFLOW 1014
#define SHCPREP_MSG_FLOAT_UNDERFLOW 1015
#define SHCPREP_MSG_UNKNOWN_DIRECTIVE 2000
#define SHCPREP_MSG_SYNTAX 2001
#define SHCPREP_MSG_MISSING_COMMA 2002
#define SHCPREP_MSG_EXPECTED_RPAREN 2003
#define SHCPREP_MSG_MISSING_ANGLE 2004
#define SHCPREP_MSG_INCLUDE_FAILED 2005
#define SHCPREP_MSG_REDEFINITION 2006
#define SHCPREP_MSG_UNEXPECTED_ELIF 2008
#define SHCPREP_MSG_UNEXPECTED_ELSE 2009
#define SHCPREP_MSG_ARGUMENT_COUNT 2010
#define SHCPREP_MSG_MACRO_OVERFLOW 2011
#define SHCPREP_MSG_RESERVED_MACRO 2012
#define SHCPREP_MSG_UNEXPECTED_ENDIF 2013
#define SHCPREP_MSG_OPEN_CONDITIONAL 2014
#define SHCPREP_MSG_IF_EXPR_TOO_LONG 2016
#define SHCPREP_MSG_UNCLOSED_FILE_NAME 2017
#define SHCPREP_MSG_LINE_RANGE 2018
#define SHCPREP_MSG_FILE_NAME_TRUNCATED 2019
#define SHCPREP_MSG_EMPTY_SOURCE 2117
#define SHCPREP_MSG_DUPLICATE_PARAMETER 2133
#define SHCPREP_MSG_STRAY_PUNCTUATOR 2400
#define SHCPREP_MSG_UNCLOSED_CHARACTER 2401
#define SHCPREP_MSG_UNCLOSED_STRING 2402
#define SHCPREP_MSG_UNCLOSED_COMMENT 2403
#define SHCPREP_MSG_INVALID_CHARACTER 2404
#define SHCPREP_MSG_EMPTY_CHARACTER 2405
#define SHCPREP_MSG_SPLICE_AT_EOF 2407
#define SHCPREP_MSG_COMMENT_DEPTH 2408
#define SHCPREP_MSG_STRAY_COMMENT_END 2500
#define SHCPREP_MSG_ZERO_DIVISOR 2501
#define SHCPREP_MSG_ERROR_DIRECTIVE 2600
#define SHCPREP_MSG_REPEATED_OPTION 2702
#define SHCPREP_MSG_INTERRUPT_SYNTAX 2703
#define SHCPREP_MSG_TN_RANGE 2707
#define SHCPREP_MSG_ASM_IN_OBJECT 2708
#define SHCPREP_MSG_SECTION_NAME_TOO_LONG 2710
#define SHCPREP_MSG_INLINE_ASM_CONFLICT 2806
#define SHCPREP_MSG_INLINE_SYNTAX 2807
#define SHCPREP_MSG_INLINE_ASM_IN_OBJECT 2808
#define SHCPREP_MSG_GBR_SYNTAX 2812
#define SHCPREP_MSG_ATTRIBUTE_SYNTAX 2815
#define SHCPREP_MSG_ABS16_SYNTAX 2819
#define SHCPREP_MSG_REGISTER_UNAVAILABLE 2822
#define SHCPREP_MSG_REGISTER_SYNTAX 2823
#define SHCPREP_MSG_ALIGNMENT_SYNTAX 2825
#define SHCPREP_MSG_CONDITIONAL_DEPTH 3002
#define SHCPREP_MSG_TOO_MANY_PARAMS 3007
#define SHCPREP_MSG_LINE_TOO_LONG 3008
#define SHCPREP_MSG_STRING_TOO_LONG 3009
#define SHCPREP_MSG_INCLUDE_DEPTH 3010
#define SHCPREP_MSG_MACRO_DEPTH 3011
#define SHCPREP_MSG_SOURCE_OPEN_FAILED 3019
#define SHCPREP_MSG_SOURCE_READ_FAILED 3020
#define SHCPREP_MSG_LINE_NUMBER_OVERFLOW 3028
#define SHCPREP_MSG_UNKNOWN_PREDEFINED 4100
#define SHCPREP_MSG_EXPECTED_PARAMETER 4101
#define SHCPREP_MSG_BAD_HEADER_KIND 4102
#define SHCPREP_MSG_BAD_ELSE_STATE 4103
#define SHCPREP_MSG_BAD_ELIF_STATE 4104
#define SHCPREP_MSG_BAD_MACRO_KIND 4105
#define SHCPREP_MSG_BAD_IF_OPERATOR 4106
#define SHCPREP_MSG_BAD_CHARACTER_CLASS 4150
#define SHCPREP_MSG_SOURCE_CLOSE_FAILED 4151
#define SHCPREP_MSG_SOURCE_SEEK_FAILED 4152
#define SHCPREP_MSG_BAD_INSERT_KIND 4350
#define SHCPREP_MSG_BAD_LOOKUP_KIND 4351
#define SHCPREP_MSG_UNKNOWN_FILE_ID 4403
#define SHCPREP_MSG_TITLE_TOO_LONG 4428
#define SHCPREP_MSG_BAD_LISTING_PATH 4429
#define SHCPREP_MSG_DUPLICATE_BODY 6001
#define SHCPREP_MSG_INVALID_CONSTANT 6002
#define SHCPREP_MSG_UNSUPPORTED_KEYWORD 6514
#define SHCPREP_MSG_EXCLUDED_FROM_ECPP 6515
#define SHCPREP_MSG_ID_LIMIT 7001
#define SHCPREP_MSG_BAD_CONSTANT_CLASS 8900
#define SHCPREP_MSG_BAD_GBR_MODE 8903
#define SHCPREP_MSG_BAD_REGISTER_ATTRIBUTE 8904
// This message reports a floating constant's digits past
// SHCPREP_FP_DIGITS. From R03 on they round, and the message is a
// warning. Before R03 they give an infinity, and it is an error.
#if SHC_RELEASE >= 5103
#define SHCPREP_MSG_MANTISSA_TOO_LONG 1024
#else
#define SHCPREP_MSG_MANTISSA_TOO_LONG 2406
#endif

// Direct calls to stock_exit take an exit code. finish_and_exit takes
// the stage status and encodes it itself.
#define SHCPREP_EXIT_FATAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL)
#define SHCPREP_EXIT_INTERNAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERNAL)

// Each output has its own buffer. A full buffer waits for the next byte
// or an explicit flush, so pos can equal SHCPREP_BUFFER_SIZE.
#define SHCPREP_BUFFER_SIZE 1024

typedef struct shcprep_stream {
    short pos;
    short pad_02;
    char *buf;
    shc_file *fp;
} shcprep_stream;

// One level of the #include stack. Each source counts its own lines.
// The listing counts straight through a change of file, in either
// direction. file_node belongs to the request and survives the pop.
typedef struct shcprep_file_context {
    shc_file *fp;
    shc_cmn_file_tag *file_node;
    int line_no;
    int list_no;
} shcprep_file_context;

// A macro record in the .dtb cross-reference file. Bits 7 and 6 of flags
// select its kind. On a use, bit 5 marks a name in replacement text.
#define SHCPREP_XREF_KIND_MASK 0xc0U
#define SHCPREP_XREF_KIND_DEFINITION 0
#define SHCPREP_XREF_KIND_USE 0x40
#define SHCPREP_XREF_KIND_UNDEF 0x80
#define SHCPREP_XREF_KIND_PREDEFINED 0xc0
#define SHCPREP_XREF_USE_IN_EXPANSION 0x60

// The bytes of a record from name_len through flags, without the name.
#define SHCPREP_XREF_FIELD_BYTES 9
// A definition adds four 16-bit fields. Each parameter adds its name
// and three more fields for the length, line and column.
#define SHCPREP_XREF_DEFINITION_BYTES 8
#define SHCPREP_XREF_PARAM_BYTES 6

// One occurrence in a #define parameter list. The formal parameter owns
// the name.
typedef struct shcprep_xref_param {
    struct shcprep_xref_param *next;
    char *name;
    short name_len;
    short pad_0a;
    unsigned short line_no;
    unsigned short col;
} shcprep_xref_param;

// A #define's parameters and the extent of its replacement list. For an
// empty list, start_line and start_col locate the end of the line. The
// handler clears the last two words, which the writer leaves out.
typedef struct shcprep_xref_macro {
    shcprep_xref_param *params;
    short param_cnt;
    unsigned short start_line;
    unsigned short start_col;
    unsigned short end_line;
    int reserved[2];
} shcprep_xref_macro;

// A command-line macro borrows len bytes of its last definition's body
// for the write. The first fourteen bytes go unused.
typedef struct shcprep_xref_value {
    unsigned char reserved_00[14];
    short len;
    char *text;
} shcprep_xref_value;

// rec_len counts the bytes in the file after the count itself. The
// column in attr belongs to the call for a name in replacement text.
// A use or #undef ends at flags. A definition or command-line macro
// borrows the extra record from its caller for the duration of the write.
typedef struct shcprep_xref_node {
    struct shcprep_xref_node *next;
    short rec_len;
    short name_len;
    char *name;
    short file_no;
    unsigned short line_no;
    unsigned short attr;
    unsigned char flags;
    unsigned char pad_13;
    union {
        shcprep_xref_macro *definition;
        shcprep_xref_value *value;
    } extra;
} shcprep_xref_node;

#if defined(_M_IX86) || defined(__i386__)
// Offsets read by the listing and file readers in addition to the
// shared checks in shc_cmn_wire.h.
SHC_STATIC_ASSERT(SHC_OFFSETOF(shc_cmn_info, list_flags) == 0x06 &&
                      SHC_OFFSETOF(shc_cmn_info, list_width) == 0x08 &&
                      SHC_OFFSETOF(shc_cmn_info, list_length) == 0x0c &&
                      SHC_OFFSETOF(shc_cmn_info, list_enabled) == 0x10 &&
                      SHC_OFFSETOF(shc_cmn_info, debug_enabled) == 0x16 &&
                      SHC_OFFSETOF(shc_cmn_info, input_encoding) == 0x28 &&
                      SHC_OFFSETOF(shc_cmn_info, macro_options) == 0x40 &&
                      SHC_OFFSETOF(shc_cmn_info, include_dirs) == 0x48 &&
                      SHC_OFFSETOF(shc_cmn_info, preincludes) == 0x4c &&
                      SHC_OFFSETOF(shc_cmn_info, asl_path) == 0xa0 &&
                      SHC_OFFSETOF(shc_cmn_info, inlasm_list) == 0xbc &&
                      SHC_OFFSETOF(shc_cmn_info, timestamp) == 0xf0 &&
                      SHC_OFFSETOF(shc_cmn_info, search_src_dir) == 0x168,
                  shcprep_request_layout);
#if SHC_RELEASE >= 5031
SHC_STATIC_ASSERT(SHC_OFFSETOF(shc_cmn_info, cpp_mode) == 0x15a &&
                      SHC_OFFSETOF(shc_cmn_info, iop_enabled) == 0x16a &&
                      SHC_OFFSETOF(shc_cmn_info, dwi_enabled) == 0x16b &&
                      SHC_OFFSETOF(shc_cmn_info, dwi_path) == 0x170,
                  shcprep_disp_layout);
#endif
SHC_STATIC_ASSERT(sizeof(shcprep_stream) == 0x0c &&
                      SHC_OFFSETOF(shcprep_stream, fp) == 0x08 &&
                      sizeof(shcprep_file_context) == 0x10 &&
                      SHC_OFFSETOF(shcprep_file_context, file_node) == 0x04 &&
                      SHC_OFFSETOF(shcprep_file_context, line_no) == 0x08,
                  shcprep_stream_layout);
SHC_STATIC_ASSERT(sizeof(shcprep_xref_node) == 0x18 &&
                      SHC_OFFSETOF(shcprep_xref_node, name) == 0x08 &&
                      SHC_OFFSETOF(shcprep_xref_node, flags) == 0x12 &&
                      SHC_OFFSETOF(shcprep_xref_node, extra) == 0x14 &&
                      sizeof(shcprep_xref_param) == 0x10 &&
                      sizeof(shcprep_xref_macro) == 0x14 &&
                      sizeof(shcprep_xref_value) == 0x14 &&
                      SHC_OFFSETOF(shcprep_xref_value, text) == 0x10,
                  shcprep_xref_layout);
#endif

// GCC can lose track of a local across two tests of the same option,
// a list walk or a call that never returns. Supply an initial value in
// the native build. Even a zero changes the Windows build's code. In
// scan_punctuator VC4.1 in R26 clears EBX and VC6 in R08 clears ESI to
// hold it.
#if SHC_VC4 || SHC_VC6
#define SHCPREP_NATIVE_INIT(value)
#else
#define SHCPREP_NATIVE_INIT(value) = (value)
#endif

#endif // SHCPREP_TYPES_H
