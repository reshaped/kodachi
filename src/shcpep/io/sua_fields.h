// Fields shared by .sua machine instructions and pseudo-instructions.
#ifndef SHCPEP_SUA_FIELDS_H
#define SHCPEP_SUA_FIELDS_H

#include "shcpep_alloc.h"
#include "shcpep_input.h"
#include "shcpep_io.h"
#include "shcpep_records.h"

#define SUA_FLAGS 0xe3

#define SUA_ALLOCATE(slot)                                                     \
    do {                                                                       \
        (slot) = alloc_zeroed(sizeof(*(slot)));                                \
        if ((slot) == 0) {                                                     \
            report_compiler_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);      \
        }                                                                      \
    } while (0)

#define SUA_READ_POSITION(rec, bytes)                                          \
    do {                                                                       \
        SHCPEP_COPY_B2_FROM((rec)->filno, (bytes));                            \
        SHCPEP_COPY_B2_FROM((rec)->linno, (bytes) + 2);                        \
    } while (0)

#endif // SHCPEP_SUA_FIELDS_H
