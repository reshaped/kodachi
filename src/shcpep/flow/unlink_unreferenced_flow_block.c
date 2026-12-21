// Unlink a flow block that no edge enters, then simplify its target if that
// loses its last edge.
#include "shcpep_alloc.h"
#include "shcpep_flow.h"
#include "shcpep_records.h"

char SHC_CDECL unlink_unreferenced_flow_block(shcpep_flow_block *block)
{
    shcpep_flow_block *target;
    shcpep_flow_block *prev;
    shcpep_flow_block *next;
    shcpep_flow_edge *edge;
    shcpep_flow_edge *removed;

    if (block == 0 || block->prev == 0 || block->preds != 0 ||
        (block->flags & SHCPEP_FLOW_ASM) != 0) {
        return 0;
    }
#if SHC_VC6
    // VC6 in R04 to R13 tests each pointer in a register. The spelling below
    // reloads both and adds four bytes.
    target = block->target;
    if (target != 0) {
        edge = target->preds;
        if (edge != 0) {
#else
    if (block->target != 0) {
        target = block->target;
        if (target->preds != 0) {
            edge = target->preds;
#endif
            if (edge->block == block) {
                target->preds = edge->next;
                pool_free(edge, sizeof(*edge));
            } else {
                while (edge != 0) {
                    if (edge->next != 0 && edge->next->block == block) {
                        removed = edge->next;
                        edge->next = removed->next;
                        pool_free(removed, sizeof(*removed));
                        break;
                    }
                    edge = edge->next;
                }
            }
        }
        decrement_label_ref_count(target->code->labno);
        block->target = 0;
        if (target->preds == 0) {
            while (target != block && simplify_flow_block(target) != 0) {
                next = target->next;
                free_flow_block(target);
                target = next;
            }
        }
    }
    prev = block->prev;
    prev->next = block->next;
    prev->code->next_block = block->code->next_block;
    if (block->next != 0) {
        block->next->prev = block->prev;
    }
    return 1;
}
