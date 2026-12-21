#include "shcgen_addr.h"
#include "shcgen_memory.h"

// Whether ea's labels are a list. A double immediate keeps its second word
// there instead. Before R31, free_ea reads that word as a list.
#if SHC_RELEASE >= 5031
#define HAS_LABEL_LIST(ea) (SHCGEN_EA_MODE(ea) != SHCGEN_EA_DOUBLE_IMMEDIATE)
#else
#define HAS_LABEL_LIST(ea) 1
#endif

void SHC_CDECL free_ea(shcgen_ea *ea)
{
    shcgen_label_ref *next;
    shcgen_label_ref *ref;

    if (ea != 0) {
        if (HAS_LABEL_LIST(ea)) {
            ref = ea->labels;
            while (ref != 0) {
                next = ref->next;
                pool_free(ref, (int)sizeof *ref);
                ref = next;
            }
        }
        pool_free(ea, (int)sizeof *ea);
    }
}
