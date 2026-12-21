// The allocator that returns null when it fails, for a caller that can
// flush a block and retry.
#include "shcpep_alloc.h"
#include "shcpep_crt.h"

#define TRY_ALLOC
#define ALLOCATE try_alloc_zeroed
#define OUT_OF_MEMORY() (result = 0)
#include "pool_element.inc"
