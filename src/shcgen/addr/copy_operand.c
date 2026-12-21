#include "shcgen_addr.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"

shcgen_ea *SHC_CDECL copy_ea(const shcgen_ea *src)
{
    shcgen_ea *dst;

    // Neither report here ever runs, since alloc_zeroed ends the run when it
    // can't allocate.
    dst = (shcgen_ea *)alloc_zeroed(sizeof(*dst));
    if (dst == 0) {
        report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
    }
    copy_ea_into(dst, src);
    return dst;
}

shcgen_label_ref *SHC_CDECL copy_label_ref_list(shcgen_label_ref *src)
{
    shcgen_label_ref *dst;
    shcgen_label_ref *first;
    shcgen_label_ref *prev;

    first = 0;
    prev = 0;
    while (src != 0) {
        dst = (shcgen_label_ref *)alloc_zeroed(sizeof(*dst));
        if (dst == 0) {
            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
        }
        if (first == 0) {
            first = dst;
        }
        if (prev != 0) {
            prev->next = dst;
        }
        copy_words(dst, src, (int)(sizeof(*dst) / 4));
        dst->next = 0;
        prev = dst;
        src = src->next;
    }
    return first;
}

void SHC_CDECL copy_ea_into(shcgen_ea *dst, const shcgen_ea *src)
{
    unsigned char mode;

    copy_words(dst, src, (int)(sizeof(*dst) / 4));
    mode = src->type & SHC_EA_MODE_MASK;
    if ((mode == SHCGEN_EA_DIRECT_MEMORY || mode == SHC_EA_IMMEDIATE ||
         mode == SHC_EA_INDIRECT || mode == SHC_EA_DISP) &&
        src->labels != 0) {
        dst->labels = copy_label_ref_list(src->labels);
    }
}
