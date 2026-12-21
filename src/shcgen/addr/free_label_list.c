#include "shcgen_addr.h"
#include "shcgen_memory.h"

void SHC_CDECL free_label_ref_list(shcgen_label_ref *list)
{
    if (list != 0) {
        free_label_ref_list(list->next);
        pool_free(list, sizeof *list);
    }
}
