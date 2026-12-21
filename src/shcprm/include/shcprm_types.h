// The codes and the include directory record that SHCPRM's sources share.
// The request itself is shc_cmn_info, in src/common/shc_cmn_wire.h.
#ifndef SHCPRM_TYPES_H
#define SHCPRM_TYPES_H

#include "shc_cmn_wire.h"

// Where an include directory comes from. A request's list holds the command
// line's directories first, in order, then the include variable's, and the
// library directory last. Each -include replaces the command line's. The
// .cmn file gets only each directory's text.
#define SHCPRM_ORIGIN_LIBRARY 1
#define SHCPRM_ORIGIN_ENVIRONMENT 2
#define SHCPRM_ORIGIN_COMMAND_LINE 3

// An include directory, a node of a request's include_dirs. It has
// shc_cmn_sized_str's size, with origin where that record has len.
typedef struct shcprm_include_dir {
    struct shcprm_include_dir *next;
    char *str;
    unsigned char origin;
    unsigned char pad[3];
} shcprm_include_dir;

// The numbers of the messages only SHCPRM reports. The wire header has
// those it shares with the driver and SHCTIL.
#define SHCPRM_MSG_SPECIFIED_TWICE 1300
#define SHCPRM_MSG_BROWSER_IGNORED 1301
#define SHCPRM_MSG_DOUBLE_FLOAT_IGNORED 1302
#define SHCPRM_MSG_CANNOT_OPEN_SOURCE 3019
#define SHCPRM_MSG_SOURCE_NOT_FOUND 3025
#define SHCPRM_MSG_UNSUPPORTED_OPTION 3999
// The internal errors. g_error_table lists none of them by code, so
// report_message prints each as "Internal error" under its number.
#define SHCPRM_MSG_INTERNAL_ERROR 4000
#define SHCPRM_MSG_MISSING_ARGUMENTS 4031
#define SHCPRM_MSG_BAD_FLAG_ACTION 4032
#define SHCPRM_MSG_BAD_OPTION_ENTRY 4033
#define SHCPRM_MSG_BAD_LENGTH 4034

// The exit codes of the exits outside finish_and_exit. The signal handlers
// make three of them. SHCPRM_EXIT_FATAL follows each call of
// report_fatal_message, which has ended the run by then.
#define SHCPRM_EXIT_ERROR SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_ERROR)
#define SHCPRM_EXIT_FATAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL)
#define SHCPRM_EXIT_INTERRUPT SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERRUPT)
#define SHCPRM_EXIT_FATAL_SIGNAL                                               \
    SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL_SIGNAL)

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcprm_include_dir) == sizeof(shc_cmn_sized_str) &&
                      SHC_OFFSETOF(shcprm_include_dir, origin) ==
                          SHC_OFFSETOF(shc_cmn_sized_str, len),
                  shcprm_include_dir_layout);
#endif

#endif // SHCPRM_TYPES_H
