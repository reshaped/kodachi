// SHCFRT reads one compilation request from a .cmn file, runs integrated C
// preprocessing, parsing, semantic analysis, and intermediate emission, and
// rewrites the updated request in place. The records and constants below live
// for the duration of that run.
#ifndef SHCFRT_TYPES_H
#define SHCFRT_TYPES_H

#include "shc_cmn_wire.h"

// The request's code_mode. Only assembly output opens the .asl file for
// #pragma asm blocks and #pragma inline_asm bodies.
#define SHCFRT_OBJECT_CODE 1
#define SHCFRT_ASSEMBLY_CODE 2

// Target CPU numbers in g_cmn_info->cpu. An SH2E and an SH3E share their base
// CPU's number. Before R31 the SH3E sets exactly the first two bits of
// fpu_flags; from R31 on SHC_FPU_PRESENT identifies every CPU with an FPU.
#define SHCFRT_CPU_SH1 0
#define SHCFRT_CPU_SH2 1
#define SHCFRT_CPU_SH3 2
#define SHCFRT_CPU_SH3DSP 3
#define SHCFRT_CPU_SH4 4
#define SHCFRT_FPU_SH3E 3

// Floating-point precision settings in g_cmn_info->fpu_precision (from R26
// on). Either setting overrides a literal suffix's precision during decimal
// conversion while preserving the token's syntactic C type.
#define SHCFRT_PRECISION_SINGLE 1
#define SHCFRT_PRECISION_DOUBLE 2

// Multibyte encodings in g_cmn_info->input_encoding and output_encoding.
#define SHCFRT_ENCODING_EUC 0
#define SHCFRT_ENCODING_SJIS 1

// Lifecycle stages in g_phase_stage, governing what fatal_exit flushes or
// deletes before terminating.
#define SHCFRT_PHASE_STARTUP 0
#define SHCFRT_PHASE_PARSE 1
#define SHCFRT_PHASE_SHUTDOWN 2
#define SHCFRT_PHASE_ABORTING 4

// Pre-encoded process exit statuses for direct stock_exit calls. fatal_exit
// takes the unencoded SHC_STAGE_STATUS_* value and encodes it via 2 * s + 1.
#define SHCFRT_EXIT_ERROR SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_ERROR)
#define SHCFRT_EXIT_FATAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL)
#define SHCFRT_EXIT_INTERNAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERNAL)
#define SHCFRT_EXIT_INTERRUPT SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERRUPT)
#define SHCFRT_EXIT_FATAL_SIGNAL                                               \
    SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL_SIGNAL)

// Section IDs assigned to the default and GBR-relative sections at the start
// of section_list. In R10 each data section reserves the next ID for its
// eight-byte aligned $8 companion.
#define SHCFRT_SECTION_DEFAULT 1
#if SHC_RELEASE == 5010
#define SHCFRT_SECTION_GBR_BASE 3
#define SHCFRT_SECTION_GBR_BASE1 5
#else
#define SHCFRT_SECTION_GBR_BASE 2
#define SHCFRT_SECTION_GBR_BASE1 3
#endif

// Negative sentinels returned by read_text_line on a stream error or a
// physical line that fills the caller's buffer without a terminator.
#define SHCFRT_LINE_ERROR (-1)
#define SHCFRT_LINE_TOO_LONG (-2)

// Output stream buffer size, temporary file slot cap (out of 10 table slots),
// and #include nesting limits. Depths 6 through 30 close the ancestor four
// levels below and save its byte offset in g_reopen_stack.
#define SHCFRT_BUFFER_SIZE 1024
#define SHCFRT_TEMP_LIMIT 8
#define SHCFRT_MAX_INCLUDE_DEPTH 31
#define SHCFRT_INCLUDE_STACK_SIZE 32
#define SHCFRT_REOPEN_DEPTH 6
#define SHCFRT_REOPEN_STACK_SIZE 36

// Logical line and macro-expansion buffer capacities. R10 caps logical lines
// at 4 KiB and macro expansions at 8 KiB; from R26 on those limits grow to
// 32 KiB and 64 KiB.
#if SHC_RELEASE == 5010
#define SHCFRT_LINE_END 0x1001
#define SHCFRT_LINE_SIZE 0x1002
#define SHCFRT_MACRO_END 0x2001
#define SHCFRT_MACRO_SIZE 0x2003U
#else
#define SHCFRT_LINE_END 0x8001
#define SHCFRT_LINE_SIZE 0x8002
#define SHCFRT_MACRO_END 0x10001
#define SHCFRT_MACRO_SIZE 0x10003U
#endif

// Maximum content bytes in a string literal (excluding the trailing NUL).
// Through R32 literals cap at 512 bytes; from R01 on they cap at 32766.
#if SHC_RELEASE >= 5101
#define SHCFRT_STRING_MAX 0x7ffe
#else
#define SHCFRT_STRING_MAX 0x200
#endif

// Maximum byte length accepted by get_env_dir for a temporary directory path
// before appending a trailing backslash.
#if SHC_RELEASE >= 5101
#define SHCFRT_TMP_DIR_LIMIT 227
#elif SHC_RELEASE >= 5031
#define SHCFRT_TMP_DIR_LIMIT 111
#else
#define SHCFRT_TMP_DIR_LIMIT 116
#endif

// Bits of g_debug_flags, which the request's extra_frt gives. The low byte's
// bits print traces to stdout. The decimal and soft-float helpers trace when
// any bit is set. Each high bit applies its #pragma to every file-scope object
// that may take it: gbr_base, gbr_base1, abs16, aligndata8 and, from R01 on,
// aligndata32.
#define SHCFRT_DBG_ILA_DB1 0x0001U
#define SHCFRT_DBG_SWITCH 0x0002U
#define SHCFRT_DBG_TOKENS 0x0008U
#define SHCFRT_DBG_SYMBOLS 0x0010U
#define SHCFRT_DBG_BUF_IO 0x0020U
#define SHCFRT_DBG_EXPR_TREE 0x0040U
#define SHCFRT_DBG_DECLS 0x0080U
#define SHCFRT_DBG_ALL_GBR_BASE 0x0800U
#define SHCFRT_DBG_ALL_GBR_BASE1 0x1000U
#define SHCFRT_DBG_ALL_ABS16 0x2000U
#define SHCFRT_DBG_ALL_ALIGN8 0x4000U
#define SHCFRT_DBG_ALL_ALIGN32 0x8000U

// Front-end diagnostic message numbers written to the .msg file. Messages
// shared across compiler stages live in shc_cmn_wire.h.
#define SHCFRT_MSG_COMMENT_DELIMITER 1
#define SHCFRT_MSG_EMPTY_DECLARATION 2
#define SHCFRT_MSG_UNREACHABLE_CODE 3
#define SHCFRT_MSG_CONSTANT_CONDITION 4
#define SHCFRT_MSG_PRECISION_LOST 5
#define SHCFRT_MSG_ARGUMENT_CONVERTED 6
#define SHCFRT_MSG_RETURN_CONVERTED 8
#define SHCFRT_MSG_UNUSED_VARIABLE 12
#define SHCFRT_MSG_NO_RETURN_VALUE 15
#define SHCFRT_MSG_NO_PROTOTYPE 200
#define SHCFRT_MSG_INCOMPATIBLE_POINTER 1000
#define SHCFRT_MSG_ILLEGAL_COMPARISON 1001
#define SHCFRT_MSG_ILLEGAL_POINTER 1002
#define SHCFRT_MSG_UNKNOWN_ESCAPE 1005
#define SHCFRT_MSG_MULTICHAR_CONST 1007
#define SHCFRT_MSG_IDENTIFIER_TRUNCATED 1008
#define SHCFRT_MSG_CHAR_CONST_TOO_LONG 1010
#define SHCFRT_MSG_INTEGER_OVERFLOW 1013
#define SHCFRT_MSG_ESCAPE_VALUE_OVERFLOW 1014
#define SHCFRT_MSG_ARGUMENT_MISMATCH 1016
#define SHCFRT_MSG_RETURN_TYPE_MISMATCH 1017
#define SHCFRT_MSG_ADDRESS_COMPARE 1019
#define SHCFRT_MSG_ADDRESS_DIFFERENCE 1020
#define SHCFRT_MSG_INTERRUPT_OVERRIDE 1021
#define SHCFRT_MSG_CAST_LVALUE 1022
#define SHCFRT_MSG_INVALID_MULTIBYTE 1023
#define SHCFRT_MSG_FLOAT_DIVIDE_BY_ZERO 1200
#define SHCFRT_MSG_FLOAT_INEFFECTIVE 1201
#define SHCFRT_MSG_INLINE_NOT_EXPANDED 1400
#define SHCFRT_MSG_SYNTAX 2001
#define SHCFRT_MSG_EXPECTED_RPAREN 2003
#define SHCFRT_MSG_MISSING_ANGLE 2004
#define SHCFRT_MSG_INCLUDE_FAILED 2005
#define SHCFRT_MSG_MACRO_REDEFINED 2006
#define SHCFRT_MSG_UNEXPECTED_ELIF 2008
#define SHCFRT_MSG_MACRO_OVERFLOW 2011
#define SHCFRT_MSG_RESERVED_MACRO 2012
#define SHCFRT_MSG_IF_EXPR_TOO_LONG 2016
#define SHCFRT_MSG_UNCLOSED_FILE_NAME 2017
#define SHCFRT_MSG_BAD_LINE_NUMBER 2018
#define SHCFRT_MSG_FILE_NAME_TRUNCATED 2019
#define SHCFRT_MSG_SYSTEM_IDENT_REDEFINED 2020
#define SHCFRT_MSG_MULTIPLE_STORAGE_CLASSES 2100
#define SHCFRT_MSG_REGISTER_ADDRESS 2101
#define SHCFRT_MSG_BAD_TYPE_COMBINATION 2102
#define SHCFRT_MSG_SELF_REFERENCE 2103
#define SHCFRT_MSG_BAD_BITFIELD_WIDTH 2104
#define SHCFRT_MSG_INCOMPLETE_TAG 2105
#define SHCFRT_MSG_EXTERN_INITIALIZED 2106
#define SHCFRT_MSG_ARRAY_OF_FUNCTIONS 2107
#define SHCFRT_MSG_FUNCTION_RETURNS_ARRAY 2108
#define SHCFRT_MSG_BAD_FUNCTION_DECL 2109
#define SHCFRT_MSG_BAD_STORAGE_CLASS 2110
#define SHCFRT_MSG_FUNCTION_MEMBER 2111
#define SHCFRT_MSG_INVALID_BITFIELD_TYPE 2112
#define SHCFRT_MSG_BITFIELD_TOO_WIDE 2113
#define SHCFRT_MSG_REDECLARED 2114
#define SHCFRT_MSG_TAG_REDEFINED 2115
#define SHCFRT_MSG_EMPTY_TRANSLATION_UNIT 2117
#define SHCFRT_MSG_PROTOTYPE_MISMATCH 2118
#define SHCFRT_MSG_NOT_A_PARAMETER 2119
#define SHCFRT_MSG_BAD_PARAM_STORAGE_CLASS 2120
#define SHCFRT_MSG_TAG_KIND_MISMATCH 2121
#define SHCFRT_MSG_ZERO_WIDTH_BITFIELD 2122
#define SHCFRT_MSG_UNDEFINED_TAG 2123
#define SHCFRT_MSG_BAD_ENUM_VALUE 2124
#define SHCFRT_MSG_FUNCTION_RETURNS_FUNCTION 2125
#define SHCFRT_MSG_BAD_ARRAY_SIZE 2126
#define SHCFRT_MSG_INCOMPLETE_ARRAY 2127
#define SHCFRT_MSG_BAD_INITIALIZER_TYPE 2129
#define SHCFRT_MSG_INITIALIZER_NOT_CONSTANT 2130
#define SHCFRT_MSG_NO_TYPE_OR_CLASS 2131
#define SHCFRT_MSG_NO_PARAM_NAME 2132
#define SHCFRT_MSG_DUPLICATE_PARAMETER 2133
#define SHCFRT_MSG_PARAM_INITIALIZER 2134
#define SHCFRT_MSG_INITIALIZED_TWICE 2135
#define SHCFRT_MSG_TYPE_MISMATCH 2136
#define SHCFRT_MSG_UNNAMED_PARAMETER 2137
#define SHCFRT_MSG_TOO_MANY_INITIALIZERS 2138
#define SHCFRT_MSG_NO_PARAM_TYPE 2139
#define SHCFRT_MSG_UNION_BITFIELD 2140
#define SHCFRT_MSG_NO_NAMED_MEMBER 2141
#define SHCFRT_MSG_BAD_VOID 2142
#define SHCFRT_MSG_STATIC_NOT_DEFINED 2143
#define SHCFRT_MSG_HIDDEN_TYPE_MISMATCH 2144
#define SHCFRT_MSG_QUALIFIED_INCOMPLETE 2145
#define SHCFRT_MSG_INDEX_NOT_INTEGER 2200
#define SHCFRT_MSG_ARGUMENT_NOT_CONVERTIBLE 2201
#define SHCFRT_MSG_ARGUMENT_COUNT 2202
#define SHCFRT_MSG_BAD_DOT_MEMBER 2203
#define SHCFRT_MSG_BAD_ARROW_MEMBER 2204
#define SHCFRT_MSG_UNDEFINED_MEMBER 2205
#define SHCFRT_MSG_INC_DEC_LVALUE 2206
#define SHCFRT_MSG_LNOT_SCALAR 2207
#define SHCFRT_MSG_DEREF_POINTER 2208
#define SHCFRT_MSG_UNARY_ARITHMETIC 2209
#define SHCFRT_MSG_BNOT_INTEGER 2210
#define SHCFRT_MSG_BAD_SIZEOF 2211
#define SHCFRT_MSG_BAD_CAST 2212
#define SHCFRT_MSG_BINARY_ARITHMETIC 2213
#define SHCFRT_MSG_BINARY_INTEGER 2214
#define SHCFRT_MSG_BAD_ADD_TYPE 2215
#define SHCFRT_MSG_BAD_ARGUMENT_TYPE 2216
#define SHCFRT_MSG_BAD_SUB_TYPE 2217
#define SHCFRT_MSG_CONDITION_SCALAR 2218
#define SHCFRT_MSG_CONDITIONAL_MISMATCH 2219
#define SHCFRT_MSG_ASSIGN_LVALUE 2220
#define SHCFRT_MSG_BAD_POSTFIX_OPERAND 2221
#define SHCFRT_MSG_ASSIGN_MISMATCH 2222
#define SHCFRT_MSG_INCOMPLETE_TAG_USE 2223
#define SHCFRT_MSG_BAD_ASSIGN_TYPE 2224
#define SHCFRT_MSG_UNDECLARED_NAME 2225
#define SHCFRT_MSG_LOGICAL_SCALAR 2226
#define SHCFRT_MSG_BAD_EQUALITY_TYPE 2227
#define SHCFRT_MSG_BAD_COMPARISON_TYPE 2228
#define SHCFRT_MSG_BAD_CALL 2230
#define SHCFRT_MSG_BITFIELD_ADDRESS 2231
#define SHCFRT_MSG_BAD_PREFIX_OPERAND 2232
#define SHCFRT_MSG_BAD_SUBSCRIPT 2233
#define SHCFRT_MSG_TYPEDEF_IN_EXPR 2234
#define SHCFRT_MSG_BAD_FLOAT_CAST 2235
#define SHCFRT_MSG_BAD_CONST_CAST 2236
#define SHCFRT_MSG_BAD_CONST_EXPR 2237
#define SHCFRT_MSG_ADDRESS_LVALUE 2238
#define SHCFRT_MSG_CASE_OUTSIDE_SWITCH 2300
#define SHCFRT_MSG_DEFAULT_OUTSIDE_SWITCH 2301
#define SHCFRT_MSG_DUPLICATE_LABEL 2302
#define SHCFRT_MSG_BAD_CONTINUE 2303
#define SHCFRT_MSG_BAD_BREAK 2304
#define SHCFRT_MSG_VOID_RETURNS_VALUE 2305
#define SHCFRT_MSG_CASE_NOT_CONSTANT 2306
#define SHCFRT_MSG_DUPLICATE_CASE 2307
#define SHCFRT_MSG_DUPLICATE_DEFAULT 2308
#define SHCFRT_MSG_UNDEFINED_LABEL 2309
#define SHCFRT_MSG_LOOP_CONDITION_SCALAR 2310
#define SHCFRT_MSG_SWITCH_NOT_INTEGER 2311
#define SHCFRT_MSG_MISSING_LPAREN 2312
#define SHCFRT_MSG_MISSING_SEMICOLON 2313
#define SHCFRT_MSG_IF_CONDITION_SCALAR 2314
#define SHCFRT_MSG_BAD_RETURN_TYPE 2316
#define SHCFRT_MSG_STRAY_PUNCTUATOR 2400
#define SHCFRT_MSG_UNCLOSED_CHAR_CONST 2401
#define SHCFRT_MSG_UNCLOSED_STRING 2402
#define SHCFRT_MSG_UNCLOSED_COMMENT 2403
#define SHCFRT_MSG_INVALID_CHARACTER 2404
#define SHCFRT_MSG_EMPTY_CHAR_CONST 2405
#define SHCFRT_MSG_COMMENT_DEPTH 2408
#define SHCFRT_MSG_ILLEGAL_TOKEN 2500
#define SHCFRT_MSG_ZERO_DIVISOR 2501
#define SHCFRT_MSG_ERROR_DIRECTIVE 2600
#define SHCFRT_MSG_INTERRUPT_SYNTAX 2703
#define SHCFRT_MSG_INTERRUPT_CALL 2704
#define SHCFRT_MSG_BAD_INTERRUPT_TYPE 2713
#define SHCFRT_MSG_PRAGMA_ATTR_CONFLICT 2806
#define SHCFRT_MSG_BAD_INLINE_TYPE 2809
#define SHCFRT_MSG_DUPLICATE_PLACEMENT 2811
#define SHCFRT_MSG_BAD_GBR_BASE_TYPE 2813
#define SHCFRT_MSG_BAD_REGSAVE_TYPE 2816
#define SHCFRT_MSG_BAD_ABS16_TYPE 2820
#define SHCFRT_MSG_BAD_GLOBAL_REGISTER_TYPE 2824
#define SHCFRT_MSG_BAD_ALIGNDATA_TYPE 2826
#define SHCFRT_MSG_STATEMENT_NEST 3000
#define SHCFRT_MSG_SCOPE_DEPTH 3001
#define SHCFRT_MSG_MAX_FUNC_PARAMS 3006
#define SHCFRT_MSG_TOO_MANY_MACRO_PARAMS 3007
#define SHCFRT_MSG_LINE_TOO_LONG 3008
#define SHCFRT_MSG_STRING_LITERAL_OVERFLOW 3009
#define SHCFRT_MSG_INCLUDE_DEPTH 3010
#define SHCFRT_MSG_MACRO_DEPTH 3011
#define SHCFRT_MSG_TOO_MANY_FUNCTIONS 3012
#define SHCFRT_MSG_TOO_MANY_SWITCHES 3013
#define SHCFRT_MSG_FOR_NEST 3014
#define SHCFRT_MSG_TOO_MANY_SYMBOLS 3015
#define SHCFRT_MSG_TOO_MANY_LABELS 3016
#define SHCFRT_MSG_TOO_MANY_CASES 3017
#define SHCFRT_MSG_TOO_MANY_FUNC_LABELS 3018
#define SHCFRT_MSG_SOURCE_OPEN_FAILED 3019
#define SHCFRT_MSG_SWITCH_NEST 3022
#define SHCFRT_MSG_DERIVED_TYPE_DEPTH 3023
#define SHCFRT_MSG_ARRAY_DIMENSIONS 3024
#define SHCFRT_MSG_EXPRESSION_TOO_COMPLEX 3026
#define SHCFRT_MSG_AST_POOL_EXHAUSTED 3027
#define SHCFRT_MSG_LINE_NUMBER_OVERFLOW 3028
#define SHCFRT_MSG_TOO_MANY_BLOCKS 3030
#define SHCFRT_MSG_ARRAY_SIZE_OVERFLOW 3031
#define SHCFRT_MSG_BAD_IF_OPERATOR 4106
#define SHCFRT_MSG_SOURCE_CLOSE_FAILED 4151
#define SHCFRT_MSG_BAD_STORAGE_TOKEN 4200
#define SHCFRT_MSG_BAD_TYPE_TOKEN 4201
#define SHCFRT_MSG_NO_BASIC_TYPE 4202
#define SHCFRT_MSG_NO_SPECIFIER_TYPE 4205
#define SHCFRT_MSG_BAD_LABEL_STMT 4250
#define SHCFRT_MSG_BAD_COMPOUND_STMT 4251
#define SHCFRT_MSG_BAD_EXPR_STMT 4252
#define SHCFRT_MSG_BAD_SELECTION_STMT 4253
#define SHCFRT_MSG_BAD_ITERATION_STMT 4254
#define SHCFRT_MSG_BAD_JUMP_STMT 4255
#define SHCFRT_MSG_RETURN_OUTSIDE_FUNCTION 4256
#define SHCFRT_MSG_NO_SWITCH_TABLE 4259
#define SHCFRT_MSG_BAD_RELATIONAL_OP 4300
#define SHCFRT_MSG_BAD_UNARY_OP 4301
#define SHCFRT_MSG_BAD_POSTFIX_OP 4302
#define SHCFRT_MSG_BAD_ASSIGN_OP 4303
#define SHCFRT_MSG_BAD_COMPOUND_ASSIGN_OP 4304
#define SHCFRT_MSG_BAD_FLOAT_CONSTANT 4305
#define SHCFRT_MSG_BAD_ARG_INDEX 4307
#define SHCFRT_MSG_UNKNOWN_BINDING_KIND 4350
#define SHCFRT_MSG_NO_OPEN_BLOCK 4352
#define SHCFRT_MSG_BAD_ATTACH_MODE 4400
#define SHCFRT_MSG_SIZELESS_TYPE 4401
#define SHCFRT_MSG_UNKNOWN_TYPE_CODE 4402
#define SHCFRT_MSG_UNKNOWN_FILE_ID 4403
#define SHCFRT_MSG_BAD_CAST_STRIP 4404
#define SHCFRT_MSG_UNKNOWN_IL_OP 4421
#define SHCFRT_MSG_UNKNOWN_CONST_OP 4423
#define SHCFRT_MSG_CONST_STACK_FULL 4424
#define SHCFRT_MSG_CONST_STACK_EMPTY 4425
#define SHCFRT_MSG_SPLICE_FAILED 4426
#define SHCFRT_MSG_CHILD_SPLICE_FAILED 4427
#define SHCFRT_MSG_DBG_RECORD_OVERFLOW 4480
#define SHCFRT_MSG_DBG_RECORD_LENGTH 4481
#define SHCFRT_MSG_DBG_SYMBOL_STORAGE 4482
#define SHCFRT_MSG_DBG_TAG_KIND 4483
#define SHCFRT_MSG_DBG_NAME_CLASS 4484
#define SHCFRT_MSG_DBG_BASE_TYPE 4485
#define SHCFRT_MSG_DBG_DERIVED_TYPE 4486
#define SHCFRT_MSG_DBG_PARAM_STORAGE 4487
#define SHCFRT_MSG_DBG_SWAP_FAILED 4488
#define SHCFRT_MSG_BAD_BUILTIN_TABLE 4489
#define SHCFRT_MSG_BAD_RECORD_ALIGN 4501
// Too many digits in a floating literal is an error before R03, and a
// warning from R03 on.
#if SHC_RELEASE >= 5103
#define SHCFRT_MSG_FLOAT_DIGITS 1024
#else
#define SHCFRT_MSG_FLOAT_DIGITS 2406
#endif

// One buffered intermediate output stream (.ila, .sym, .int, .swi, .db1,
// .lst/.obl, .asl, .dwi, or the deferred string temporary file). A full
// 1024-byte buffer waits for the next byte or an explicit buf_flush, so pos
// can reach SHCFRT_BUFFER_SIZE.
typedef struct shcfrt_stream {
    short pos;
    short pad_02;
    char *buf;
    shc_file *fp;
} shcfrt_stream;

// One active level of the #include stack in g_root_file_ctx. line_no counts
// physical lines within this source file; list_no counts listing lines
// continuously across pushes and pops. file_rec belongs to the request's
// file_tags list and survives the pop.
typedef struct shcfrt_file_context {
    shc_file *fp;
    shc_cmn_file_tag *file_rec;
    int line_no;
    int list_no;
} shcfrt_file_context;

// Saved file position for an ancestor stream temporarily closed when the
// #include stack reaches depth 6 or deeper.
typedef struct shcfrt_reopen_entry {
    shc_file *fp;
    shc_cmn_file_tag *file_node;
    long file_pos;
} shcfrt_reopen_entry;

// Line-map entry recording where a physical line starts within a spliced
// logical line buffer, together with its source and listing line numbers.
typedef struct shcfrt_line_node {
    struct shcfrt_line_node *next;
    const char *line_ptr;
    unsigned short line_no;
    short pad_0a;
    int list_no;
} shcfrt_line_node;

// Trigraph replacement pair: the third character after "??" and the ASCII
// character that replaces the three-byte sequence before line splicing.
typedef struct shcfrt_trigraph {
    char trig;
    char repl;
} shcfrt_trigraph;

// Active compilation request and trace/placement bitmask, read across all
// front-end subsystems once init_frontend installs the .cmn record.
extern shc_cmn_info *g_cmn_info;
extern int g_debug_flags;

// Host compilers can lose track of a local across correlated option checks or
// noreturn calls. Supply an initializer only on native builds, because even a
// zero initializer alters Windows register clearing.
#if SHC_VC4 || SHC_VC6
#define SHCFRT_NATIVE_INIT(value)
#else
#define SHCFRT_NATIVE_INIT(value) = (value)
#endif

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcfrt_stream) == 0x0c &&
                      SHC_OFFSETOF(shcfrt_stream, buf) == 0x04 &&
                      SHC_OFFSETOF(shcfrt_stream, fp) == 0x08 &&
                      sizeof(shcfrt_file_context) == 0x10 &&
                      SHC_OFFSETOF(shcfrt_file_context, file_rec) == 0x04 &&
                      SHC_OFFSETOF(shcfrt_file_context, line_no) == 0x08 &&
                      sizeof(shcfrt_reopen_entry) == 0x0c &&
                      SHC_OFFSETOF(shcfrt_reopen_entry, file_pos) == 0x08 &&
                      sizeof(shcfrt_line_node) == 0x10 &&
                      SHC_OFFSETOF(shcfrt_line_node, line_no) == 0x08 &&
                      SHC_OFFSETOF(shcfrt_line_node, list_no) == 0x0c &&
                      sizeof(shcfrt_trigraph) == 0x02,
                  shcfrt_types_layout);
#endif

#endif // SHCFRT_TYPES_H
