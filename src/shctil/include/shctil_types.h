// The size type and the exit codes SHCTIL's sources share. The request is
// shc_cmn_info, in src/common/shc_cmn_wire.h.
#ifndef SHCTIL_TYPES_H
#define SHCTIL_TYPES_H

#include "shc_cmn_wire.h"

// size_t, which the Windows build spells without <stddef.h>, for the reason
// shc_abi.h gives.
#if defined(_MSC_VER)
typedef unsigned int shc_size_t;
#else
typedef size_t shc_size_t;
#endif

// The exit codes of the exits outside report_error_and_exit.
// SHCTIL_EXIT_OK ends a run that got through every step, whatever its
// diagnostics said. From R26 on, it also ends one whose request file
// doesn't exist. The signal handlers make three of the others.
// SHCTIL_EXIT_FATAL and SHCTIL_EXIT_INTERNAL follow calls of
// report_fatal_message, which has ended the run by then.
#define SHCTIL_EXIT_OK SHC_STAGE_EXIT_CODE(0)
#define SHCTIL_EXIT_ERROR SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_ERROR)
#define SHCTIL_EXIT_FATAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL)
#define SHCTIL_EXIT_INTERNAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERNAL)
#define SHCTIL_EXIT_INTERRUPT SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERRUPT)
#define SHCTIL_EXIT_FATAL_SIGNAL                                               \
    SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL_SIGNAL)

#endif // SHCTIL_TYPES_H
