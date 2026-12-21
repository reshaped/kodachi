// The pool that IL nodes come from: a free list that alloc_node takes from at
// the head and free_node gives back to at the tail.
#include "shcgen_crt.h"
#include "shcgen_ilb.h"

short SHC_CDECL init_node_pool(short node_size, short count)
{
    int node_bytes;
    shcgen_node *cur;
    short i;

    if (node_size < (short)SHC_OFFSETOF(shcgen_node, desc) || count <= 0) {
        return -1;
    }
    node_bytes = (int)node_size;
    g_node_size = node_bytes;
    g_node_free_head = stock_calloc(1, node_bytes);
    if (g_node_free_head == 0) {
        return -1;
    }
    cur = g_node_free_head;
    for (i = 1; i < count; i++) {
        cur->next = stock_calloc(1, node_bytes);
        if (cur->next == 0) {
            return -1;
        }
        // calloc has cleared both links, but the originals clear them again.
        // Without the stores, VC4.1's function has 181 bytes, not 196. VC6's
        // function has 160, not 162.
        cur->parent = 0;
        cur->child = 0;
        cur = cur->next;
    }
    cur->next = 0;
    cur->parent = 0;
    cur->child = 0;
    g_node_free_tail = cur;
    g_ilb_operand_counts =
        stock_calloc(SHCGEN_ILB_LEVELS, sizeof *g_ilb_operand_counts);
    return (short)(g_ilb_operand_counts == 0 ? -1 : 0);
}

shcgen_node *SHC_CDECL alloc_node(unsigned char op)
{
    shcgen_node *node;

    node = g_node_free_head;
    if (node == g_node_free_tail) {
        (*g_node_exhausted_handler)();
        return 0;
    }
    g_node_free_head = g_node_free_head->next;
    node->next = 0;
    node->op = op;
    return node;
}

void SHC_CDECL free_node(shcgen_node *node)
{
    g_node_free_tail->next = node;
    g_node_free_tail = node;
    node->op = SHCGEN_IL_FILE;
    node->type = 0;
    node->bit_offset = 0;
    node->bit_width = 0;
    node->symx = 0;
    node->call_param_count = 0;
    node->parent = 0;
    node->child = 0;
    node->next = 0;
    node->filn = 0;
    node->line = 0;
    node->val = 0;
    node->val2 = 0;
    node->val3 = 0;
    node->lreg = 0;
    node->listno = 0;
    // A pool's nodes can end at desc, as init_node_pool allows.
    if (g_node_size > (int)SHC_OFFSETOF(shcgen_node, desc)) {
        int offset;
        int tail_bytes = g_node_size - (int)SHC_OFFSETOF(shcgen_node, desc);

        for (offset = 0; offset < tail_bytes; offset++) {
            ((unsigned char *)
                 node)[offset + (int)SHC_OFFSETOF(shcgen_node, desc)] = 0;
        }
    }
}

void SHC_CDECL free_node_subtree(shcgen_node *node)
{
    shcgen_node *first;
    shcgen_node *child;
    shcgen_node *sibling;

    if (node->parent == 0 && node->op == SHCGEN_IL_FILE) {
        g_ilb_cursor = 0;
    }
    if (node == g_ilb_cursor) {
        g_ilb_cursor = g_unlink_parent;
    }
    // free_node clears node's links, so its first two operands are read before
    // it.
    first = node->child;
    sibling = (first != 0) ? first->next : 0;
    free_node(node);
    child = first;
    while (child != 0) {
        free_node_subtree(child);
        child = sibling;
        if (sibling != 0) {
            sibling = sibling->next;
        }
    }
}

short SHC_CDECL set_node_exhausted_handler(void(SHC_CDECL *handler)(void))
{
    if (handler == 0) {
        return -1;
    }
    g_node_exhausted_handler = handler;
    return 0;
}
