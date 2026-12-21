// An allocation that writes out and frees leading blocks until it succeeds.
#include "shcpep_alloc.h"
#include "shcpep_driver.h"
#include "shcpep_output.h"
#include "shcpep_state.h"

void *SHC_CDECL alloc_zeroed_flushing_blocks(int size)
{
    shcpep_node *block;
    shcpep_sym_ref_edge *head;
    shcpep_sym_ref_edge *edge;
    shcpep_sym_ref_edge *prev;
    short i;
    char *bytes;

    // The original resets prev once per call. When the next block's
    // edge follows its list head, prev can still name an earlier list.
    prev = 0;
    g_last_allocation = try_alloc_zeroed(size);
    while (g_last_allocation == 0) {
        block = g_current_node_list;
        // With no block left the flush does nothing. The original
        // then follows next_block through null.
        flush_block_to_output(block);
        g_current_node_list = g_current_node_list->next_block;
        if (block->target_labno != 0) {
            g_current_symbol =
                g_label_hash_table[block->target_labno % SHCPEP_LABEL_BUCKETS];
            while (g_current_symbol->labno != block->target_labno) {
                g_current_symbol = g_current_symbol->hash_next;
            }
            head = g_current_symbol->ref_edges;
            if (head != 0) {
                if (head->block == block) {
                    head->block = 0;
                }
                for (edge = head->next; edge != 0; edge = edge->next) {
                    // block is never null here. Without the originals' test the
                    // function is ten bytes shorter under VC4.1 and six under
                    // VC6.
                    if (edge->block != 0 && edge->block == block) {
                        edge->block = 0;
                        if (prev == 0) {
                            prev = head;
                        }
                        prev->next = edge->next;
                        pool_free(edge, sizeof(*edge));
                        break;
                    }
                    prev = edge;
                }
            }
        }
        free_node_list(block);
        g_last_allocation = try_alloc_zeroed(size);
    }
    // try_alloc_zeroed has already cleared the block. The original clears
    // it again.
    bytes = g_last_allocation;
    for (i = 0; i < size; ++i) {
        *bytes++ = 0;
    }
    return g_last_allocation;
}
