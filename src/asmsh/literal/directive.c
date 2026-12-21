// The step of a section's literal pool at a directive.
#include "asmsh_literal.h"

void SHC_CDECL advance_directive_pool(void)
{
    if (g_section->pool && g_operation->directive.steps_pool == 1) {
        switch (CURRENT_POOL.state) {
        case POOL_BRANCHED:
            CURRENT_POOL.state = POOL_WAITING;
            break;
        case POOL_DUE:
            WRITE_DUE_POOL();
            break;
        }
    }
}
