// The .asb writers report a failed transfer without a source position.
#ifndef SHCPEP_ASB_WRITE_H
#define SHCPEP_ASB_WRITE_H

#include "shcpep_io.h"
#include "shcpep_state.h"

#define WRITE_ASB(data, bytes)                                                 \
    do {                                                                       \
        if (write_file_bytes(g_asb_fp, data, bytes) == -1) {                   \
            report_fatal_message(0, 0, SHC_MSG_WRITE_FAILED);                  \
        }                                                                      \
    } while (0)

#endif // SHCPEP_ASB_WRITE_H
