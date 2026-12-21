// A branch carries its edge along when it changes targets.
#include "shcpep_flow.h"

char SHC_CDECL unlink_from_target_preds(shcpep_flow_block *block)
{
    shcpep_flow_block *target;
    shcpep_flow_edge *edge;
    char removed = 0;

    if (block != 0 && block->target != 0 && block->code->target_labno != 0) {
        target = block->target;
        edge = target->preds;
        if (edge != 0) {
            if (edge->block == block) {
                target->preds = edge->next;
                return 1;
            }
            while (edge->next != 0 && edge->next->block != block) {
                edge = edge->next;
            }
            if (edge->next != 0) {
                edge->next = edge->next->next;
                removed = 1;
            }
        }
    }
    return removed;
}

char SHC_CDECL append_pred_edges(shcpep_flow_block *block,
                                 shcpep_flow_edge *edges)
{
    shcpep_flow_edge *tail;
    shcpep_flow_edge *next;
    char appended = 0;

    if (block != 0 && block->code->labno != 0 && edges != 0 &&
        edges->block != 0) {
        tail = block->preds;
        if (tail == 0) {
            block->preds = edges;
            return 1;
        }
        if (tail->block != edges->block) {
            for (next = tail->next; next != 0 && next->block != edges->block;
                 next = next->next) {
                tail = next;
            }
            if (next == 0) {
                tail->next = edges;
                appended = 1;
            }
        }
    }
    return appended;
}
