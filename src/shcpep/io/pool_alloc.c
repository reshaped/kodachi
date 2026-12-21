// The allocator that reports SHC_MSG_MEMORY_OVERFLOW when it fails.
#include "shcpep_alloc.h"
#include "shcpep_io.h"

#define ALLOCATE alloc_zeroed
#define OUT_OF_MEMORY()                                                        \
    report_compiler_message(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0)
#include "pool_element.inc"
