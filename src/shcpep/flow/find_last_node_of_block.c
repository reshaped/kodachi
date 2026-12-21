// The last node of a block.
#include "shcpep_flow.h"

shcpep_node *SHC_CDECL find_last_node_of_block(shcpep_node *node)
{
    while (node->next != 0) {
        node = node->next;
    }
    return node;
}
