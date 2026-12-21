// The record after a given one, past DUMMY, LINE, BBGN and BEND.
#include "shcpep_crt.h"
#include "shcpep_literals.h"
#include "shcpep_state.h"

shcpep_psd *SHC_CDECL find_next_psd_record(shcpep_node *node,
                                           shcpep_psd *target)
{
    shcpep_psd *rec;
    short slot;

    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_nextfind_start, target, node);
    }
    for (; node != 0; node = node->next) {
        rec = node->recs;
        for (slot = 0; slot < SHCPEP_NODE_CAPACITY; ++slot, ++rec) {
            if (rec == target) {
                goto found;
            }
        }
    }
    // VC4.1 in R10 to R03 keeps a second way into the scan. A direct return
    // after the search drops its spill and shortens the function by 46
    // bytes.
    if (node == 0) {
        if (g_stage_flags & SHCPEP_TRACE_SCAN) {
            stock_printf(g_fmt_nextfind_none);
        }
        return 0;
    }
    goto scan;
found:
    ++rec;
scan:
    while (node != 0) {
        ++slot;
        if (slot < SHCPEP_NODE_CAPACITY) {
            for (; slot < SHCPEP_NODE_CAPACITY; ++slot, ++rec) {
                if (!SHCPEP_FLOW_IGNORED(rec->op)) {
                    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                        stock_printf(g_fmt_nextfind_psd, rec);
                        stock_printf(g_fmt_nextfind_node, node);
                    }
                    return rec;
                }
            }
        } else {
            for (node = node->next; node != 0; node = node->next) {
                rec = node->recs;
                for (slot = 0; slot < SHCPEP_NODE_CAPACITY; ++slot, ++rec) {
                    if (!SHCPEP_FLOW_IGNORED(rec->op)) {
                        if (g_stage_flags & SHCPEP_TRACE_SCAN) {
                            stock_printf(g_fmt_nextfind_psd, rec);
                            stock_printf(g_fmt_nextfind_node, node);
                        }
                        return rec;
                    }
                }
            }
            if (node == 0) {
                break;
            }
        }
        node = node->next;
#if !defined(_MSC_VER)
        // Taking the address of a slot in a null node lets the native
        // compiler assume that the loop cannot end here.
        if (node == 0) {
            break;
        }
#endif
        rec = node->recs;
        slot = -1;
    }
    if (g_stage_flags & SHCPEP_TRACE_SCAN) {
        stock_printf(g_fmt_nextfind_none);
    }
    return 0;
}
