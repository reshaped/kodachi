// The nearest earlier block that has a final record.
#include "shcpep_branches.h"
#include "shcpep_literals.h"
#include "shcpep_state.h"

shcpep_node *SHC_CDECL find_preceding_nonempty_block(shcpep_node *blk)
{
    shcpep_node *cur;
    shcpep_node *prev;

    prev = 0;
    if (blk != 0) {
        // The list is singly linked. Each empty predecessor costs another
        // walk from the head.
        cur = g_current_node_list;
        while (blk != cur) {
            while (cur != 0) {
                if (cur == blk) {
                    if (find_block_final_record(prev) != 0) {
                        return prev;
                    }
                    blk = prev;
                    break;
                }
                prev = cur;
                cur = cur->next_block;
            }
            if (cur == 0 && prev == g_last_block) {
                if (find_block_final_record(g_last_block) != 0) {
                    return g_last_block;
                }
                blk = g_last_block;
            }
            cur = g_current_node_list;
        }
    }
    return 0;
}
