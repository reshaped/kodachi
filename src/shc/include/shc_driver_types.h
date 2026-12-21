// The driver's types: its request queue, message record and file search.
#ifndef SHC_DRIVER_TYPES_H
#define SHC_DRIVER_TYPES_H
#include "shc_types.h"

// The numbers g_cur_stage gives the running program, which aren't the
// SHC_CMN_ phases of phase_mode. SHCPPFRT runs under SHCFRT's number.
#define STAGE_SHCPRM 1
#define STAGE_SHCFRT 2
#define STAGE_SHCMDL 3
#define STAGE_SHCGEN 4
#define STAGE_SHCPEP 5
#define STAGE_SHCASM 6
#define STAGE_SHCTIL 7
#define STAGE_SHCPREP 8
// record_stage_time reserves its first two phases for starting clocks.
#define TIME_START_RUN 0
#define TIME_START_STAGE 1
#define TIME_FOR_STAGE(stage) ((stage) + 1)
#define TIME_TOTAL 10
// set_signal_handlers' modes.
#define SIGNALS_DRIVER 0
#define SIGNALS_DEFAULT 1
#define SIGNALS_IGNORE 2

#ifdef __cplusplus
extern "C" {
#endif

#if SHC_RELEASE >= 5031
// Whether a request compiles with the C++ front end, SHCPPFRT. R31 and later
// choose it when cpp_mode is 1. The original then assumes a C++ block, which
// SHCPRM always writes. The native build also requires cpp_info, as a request
// from elsewhere may lack one.
#if !defined(_MSC_VER)
#define SHC_USE_CPP_FRONTEND(info)                                             \
    (SHC_CMN_IS_CPP(info) && (info)->cpp_info != 0)
#else
#define SHC_USE_CPP_FRONTEND(info) SHC_CMN_IS_CPP(info)
#endif
#endif

typedef struct shc_request_node shc_request_node;
typedef struct shc_error_entry shc_error_entry;
typedef struct shc_finddata shc_finddata;

// A queued request, the .cmn path from one line of SHCPRM's .stk file.
// The node and its path are freed once the request is compiled.
struct shc_request_node {
    char *cmn_path;
    shc_request_node *next;
};

// The original's g_error_table entries. This tree's table holds one more.
#define ERROR_TABLE_ENTRIES 9
// A message, printed after the source file as sep, line, code and message.
struct shc_error_entry {
    int code;
    char *prefix; // "  ", which the driver never reads.
    char *sep;    // "".
    char *line;   // "(0) : ", since every message is at line 0.
    char *message;
    short has_token; // 0. The driver reads neither short.
    short severity;  // The message's stage status.
};

// The CRT's _finddata_t, which stock_findfirst and stock_findnext fill.
struct shc_finddata {
    unsigned int attrib;
    long time_create;
    long time_access;
    long time_write;
    unsigned long size;
    char name[260];
};

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shc_request_node, 0x08);
SHC_STATIC_ASSERT_OFFSETOF(shc_request_node, cmn_path, 0x00);
SHC_STATIC_ASSERT_OFFSETOF(shc_request_node, next, 0x04);

SHC_STATIC_ASSERT_SIZEOF(shc_error_entry, 0x18);
SHC_STATIC_ASSERT_OFFSETOF(shc_error_entry, code, 0x00);
SHC_STATIC_ASSERT_OFFSETOF(shc_error_entry, prefix, 0x04);
SHC_STATIC_ASSERT_OFFSETOF(shc_error_entry, sep, 0x08);
SHC_STATIC_ASSERT_OFFSETOF(shc_error_entry, line, 0x0c);
SHC_STATIC_ASSERT_OFFSETOF(shc_error_entry, message, 0x10);
SHC_STATIC_ASSERT_OFFSETOF(shc_error_entry, severity, 0x16);

SHC_STATIC_ASSERT_SIZEOF(shc_finddata, 0x118);
SHC_STATIC_ASSERT_OFFSETOF(shc_finddata, name, 0x14);
// shc_driver_state.h says why these asserts keep their lines.
#endif

#ifdef __cplusplus
}
#endif

#endif // SHC_DRIVER_TYPES_H
