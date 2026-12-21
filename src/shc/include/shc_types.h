// The sizes, flag bits and exit codes only the driver uses, and the string
// functions it takes as intrinsics. The request is shc_cmn_info, in
// src/common/shc_cmn_wire.h.
#ifndef SHC_TYPES_H
#define SHC_TYPES_H

#include "shc_cmn_wire.h"

// SHC_DRIVER_PATH_SIZE sizes the driver's path buffers. Some of them are
// 1 byte larger.
#if SHC_RELEASE >= 5101
#define SHC_DRIVER_PATH_SIZE 251
#define SHC_DRIVER_TEMP_SIZE 251  // g_tmp_path_buf's bytes to clear.
#define SHC_DRIVER_ARG_LIMIT 4096 // The arguments' longest total.
// The longest directory get_env_dir returns, counting its backslash.
#define SHC_ENV_DIR_LIMIT 227
#else
#define SHC_DRIVER_PATH_SIZE 128
#define SHC_DRIVER_TEMP_SIZE 148
#define SHC_DRIVER_ARG_LIMIT 256
#if SHC_RELEASE >= 5031
#define SHC_ENV_DIR_LIMIT 111
#else
#define SHC_ENV_DIR_LIMIT 116
#endif
#endif

#if defined(_MSC_VER)
int SHC_CDECL abs(int);
unsigned int SHC_CDECL strlen(const char *);
char *SHC_CDECL strcpy(char *, const char *);
char *SHC_CDECL strcat(char *, const char *);
int SHC_CDECL strcmp(const char *, const char *);
void *SHC_CDECL memcpy(void *, const void *, unsigned int);
void *SHC_CDECL memset(void *, int, unsigned int);
#pragma intrinsic(abs, strlen, strcpy, strcat, strcmp, memcpy, memset)
#else
#include <stdlib.h>
#include <string.h>
#endif

// The -extra=cnt bits in driver_flags that the driver reads besides the
// shared SHC_CMN_ ones. A dbx bit selects a stage. DRIVER_DBXTOOL selects
// the debugger for all the stages so marked.
#define DRIVER_KEEP_HANDLERS 2
#define DRIVER_DBXTOOL 0x40
#define DRIVER_DBX_SHCFRT 0x80
#define DRIVER_DBX_SHCMDL 0x100
#define DRIVER_DBX_SHCGEN 0x200
#define DRIVER_DBX_SHCPEP 0x400
#define DRIVER_DBX_SHCASM 0x800
#define DRIVER_DBX_SHCTIL 0x1000
#define DRIVER_DBX_SHCPREP 0x2000

// The internal errors only the driver reports. dup_string_n reports the
// first for a len below -1, and load_compile_unit the second if
// read_cmn_file returns null.
#define DRIVER_MSG_BAD_LENGTH 4034
#define DRIVER_MSG_NO_REQUEST 4001

// A stage's exit codes for SHC_STAGE_STATUS_FATAL and
// SHC_STAGE_STATUS_INTERNAL. The request reader and the functions that name,
// open and delete temporary files exit with them once report_cmn_message
// returns. It returns only in R31 to R04.
#define STAGE_EXIT_FATAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL)
#define STAGE_EXIT_INTERNAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERNAL)

#endif // SHC_TYPES_H
