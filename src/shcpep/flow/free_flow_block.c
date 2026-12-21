// Free one flow block, or the whole graph.
#include "shcpep_alloc.h"
#include "shcpep_driver.h"
#include "shcpep_flow.h"

void SHC_CDECL free_flow_block(shcpep_flow_block *block)
{
    shcpep_flow_block *next;
    shcpep_flow_edge *edge;
    shcpep_flow_edge *following;

    if (block != 0) {
        for (edge = block->preds; edge != 0; edge = following) {
            following = edge->next;
            pool_free(edge, sizeof(*edge));
        }
        if (block->code != 0) {
            free_node_list(block->code);
        }
        pool_free(block, sizeof(*block));
    } else if (g_flow_blocks != 0) {
        for (block = g_flow_blocks; block != 0; block = next) {
            next = block->next;
            for (edge = block->preds; edge != 0; edge = following) {
                following = edge->next;
                pool_free(edge, sizeof(*edge));
            }
            pool_free(block, sizeof(*block));
        }
        g_flow_blocks = 0;
    }
}
