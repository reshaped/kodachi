// Copy an operand's list of label references.
#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_crt.h"
#include "shcpep_debug.h"
#include "shcpep_state.h"

// Even a native trace reads only the Win32 entry size.
#define LABEL_DUMP_BYTES 8

shcpep_label_ref *SHC_CDECL copy_label_ref_list(shcpep_label_ref *src)
{
    shcpep_label_ref *head;
    shcpep_label_ref *tail;

    if ((g_stage_flags & SHCPEP_TRACE_LABELS) != 0) {
        stock_printf(g_fmt_copylab_start, src);
        dump_memory_hex(src, g_fmt_copylab_src, LABEL_DUMP_BYTES);
    }
    if (src == 0) {
        return 0;
    }
    tail = alloc_zeroed_flushing_blocks(sizeof(*tail));
    tail->lab0 = src->lab0;
    tail->lab1 = src->lab1;
    head = tail;
    for (src = src->next; src != 0; src = src->next) {
        tail->next = alloc_zeroed_flushing_blocks(sizeof(*tail));
        tail = tail->next;
        tail->lab0 = src->lab0;
        tail->lab1 = src->lab1;
    }
    if ((g_stage_flags & SHCPEP_TRACE_LABELS) != 0) {
        dump_memory_hex(tail, g_fmt_copylab_dst, LABEL_DUMP_BYTES);
        stock_printf(g_fmt_copylab_end, tail);
    }
    return head;
}
