// Return an operand and its label references to the pool.
#include "shcpep_alloc.h"
#include "shcpep_records.h"

void SHC_CDECL free_ea(shcpep_ea *ea)
{
    shcpep_label_ref *ref;
    shcpep_label_ref *next;

    if (ea == 0) {
        return;
    }
#if SHC_RELEASE >= 5031
    if (SHC_EA_MODE(ea) != 0x0e) {
#endif
        for (ref = ea->labels; ref != 0; ref = next) {
            next = ref->next;
            pool_free(ref, sizeof(*ref));
        }
#if SHC_RELEASE >= 5031
    }
#endif
    pool_free(ea, sizeof(*ea));
}
