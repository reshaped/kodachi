// The blocks of local labels.
#include "asmsh_diagnostic.h"
#include "asmsh_symbol.h"

#if SHC_VC4
// R26's original adds to the block's number in memory and compares it
// there. VC4.0 at /O2 does so only for a volatile object, and works on a
// plain one in EAX. R10's code is the same either way.
#define g_local_block (*(volatile int *)&g_local_block)
#endif

void SHC_CDECL begin_local_block(void)
{
    g_local_block++;
    if (g_local_block >= LOCAL_BLOCK_LIMIT) {
        report_error(ASMSH_LOCAL_BLOCK_NUMBER_OVERFLOW, NULL);
    }
}
