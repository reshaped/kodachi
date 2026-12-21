// Collect the blocks on the paths back from a block to an earlier one.
#include "shcpep_flow.h"

int SHC_CDECL collect_pred_blocks_back_to_origin(shcpep_flow_block *origin,
                                                 shcpep_flow_block *target,
                                                 shcpep_flow_block **out_blocks,
                                                 int max_count)
{
    shcpep_flow_block *pred;
    shcpep_flow_edge *edge;
    // The originals clear index before anything else. Clearing it in the for
    // below makes VC4.1's function six bytes shorter and VC6's four longer.
    int index = 0;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    // With last first in R32, whose build R01 links, VC4.1 reverses
    // both comparisons of the index with the end of the queue.
    int i;
    int last;
#else
    int last;
    int i;
#endif
    signed char reached;

    last = 0;
    reached = 0;
    if (origin == 0 || target == 0 || origin == target || out_blocks == 0 ||
        max_count < 1) {
        return -1;
    }
    for (i = 0; i < max_count; i++) {
        out_blocks[i] = 0;
    }
    if (target->prev == 0) {
        return -1;
    }
    pred = target->prev;
    if ((pred->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0) {
        if (pred == origin) {
            reached = 1;
            if (target->preds == 0) {
                return 0;
            }
        } else {
            out_blocks[0] = pred;
        }
    }
    for (edge = target->preds; edge != 0; edge = edge->next) {
        pred = edge->block;
        if (pred == 0) {
            return -1;
        }
        if (pred == origin) {
            reached = 1;
        } else if (out_blocks[0] == 0) {
            out_blocks[0] = pred;
        } else if (pred != out_blocks[0]) {
            last++;
            if (last >= max_count) {
                return -1;
            }
            out_blocks[last] = pred;
        }
    }
    if (out_blocks[0] == 0) {
        return reached == 1 ? 0 : -1;
    }
    // out_blocks doubles as a queue. Entries before index have
    // already contributed their predecessors.
    reached = 0;
    for (; index < max_count; index++) {
        pred = out_blocks[index]->prev;
        if (pred == 0) {
            return -1;
        }
        if (pred == origin && (pred->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0) {
            reached = 1;
        } else if ((pred->flags & SHCPEP_FLOW_NO_FALLTHROUGH) == 0) {
            for (i = 0; i <= last; i++) {
                if (pred == out_blocks[i]) {
                    break;
                }
            }
            if (i > last) {
                last++;
                if (last >= max_count) {
                    return -1;
                }
                out_blocks[last] = pred;
            }
        } else if (out_blocks[index]->preds == 0) {
            return -1;
        }
        for (edge = out_blocks[index]->preds; edge != 0; edge = edge->next) {
            pred = edge->block;
            if (pred == 0) {
                return -1;
            }
            if (pred == origin) {
                reached = 1;
            } else {
                for (i = 0; i <= last; i++) {
                    if (pred == out_blocks[i]) {
                        break;
                    }
                }
                if (i > last) {
                    last++;
                    if (last >= max_count) {
                        return -1;
                    }
                    out_blocks[last] = pred;
                }
            }
        }
        if (last == index) {
            if (reached == 1) {
                return index + 1;
            }
            return -1;
        }
    }
    return -1;
}
