// The scratch pool, which keeps freed blocks on a list for their size, and
// the IL node pool's allocations, one node at a time.
#include "shcmdl_driver.h"

void *SHC_CDECL pool_alloc(int size)
{
    shcmdl_pool_bucket *prev;
    shcmdl_pool_bucket *cur;
    shcmdl_pool_bucket *bucket;
    void **block;

    cur = g_pool_size_list;
    prev = cur;
    while (cur != 0 && cur->size <= size) {
        prev = cur;
        cur = cur->next;
    }
    if (prev == 0 || prev->size != size) {
        bucket = (shcmdl_pool_bucket *)stock_malloc(sizeof(shcmdl_pool_bucket));
        if (bucket != 0) {
            bucket->size = (short)size;
            bucket->next = cur;
            bucket->free_list = 0;
            if (cur == g_pool_size_list) {
                g_pool_size_list = bucket;
            } else {
                prev->next = bucket;
            }
        }
        prev = bucket;
    }
    if (prev == 0) {
        return 0;
    }
    if (prev->free_list != 0) {
        block = prev->free_list;
        prev->free_list = (void **)*block;
    } else {
        block = (void **)stock_malloc((unsigned int)size);
        if (block == 0) {
            pool_release_free_lists();
            block = (void **)stock_malloc((unsigned int)size);
        }
    }
    if (block != 0) {
        clear_bytes((char *)block, size);
    }
    g_pool_bytes_in_use += (unsigned int)size;
    return block;
}

void SHC_CDECL pool_release_free_lists(void)
{
    shcmdl_pool_bucket *bucket;
    void **block;
    void **next;

    for (bucket = g_pool_size_list; bucket != 0; bucket = bucket->next) {
        for (block = bucket->free_list; block != 0; block = next) {
            next = (void **)*block;
            stock_free(block);
        }
        bucket->free_list = 0;
    }
}

void SHC_CDECL clear_bytes(char *dst, int size)
{
    while (size-- != 0) {
        *dst++ = 0;
    }
}

void SHC_CDECL pool_free(void *ptr, int size)
{
    shcmdl_pool_bucket *bucket;

    for (bucket = g_pool_size_list; bucket != 0 && bucket->size != size;
         bucket = bucket->next) {
    }
    if (bucket != 0) {
        *(void **)ptr = bucket->free_list;
        bucket->free_list = (void **)ptr;
        g_pool_bytes_in_use -= (unsigned int)size;
    }
}

void SHC_CDECL link_pool_nodes(void)
{
    int i;

    for (i = 0; i < g_node_pool_count - 1; i++) {
        ((il_node *)g_node_pool_ptrs[i])->next =
            (il_node *)g_node_pool_ptrs[i + 1];
    }
    ((il_node *)g_node_pool_ptrs[i])->next = 0;
}

void *SHC_CDECL alloc_pool_nodes(int elem_size, int count)
{
    il_node *node;
    int i;
    // VC6 builds R04 to R13's original only with this cursor: 12 of 96 bytes
    // differ with the indexed loop. Under VC4.1 the cursor makes the function
    // 105 bytes, not 88.
#if SHC_VC6
    void **slot;
#endif

    g_node_pool_count = 0;
#if SHC_VC6
    i = 0;
    if (i >= count) {
        return g_node_pool_ptrs[0];
    }
    slot = g_node_pool_ptrs;
    while (i < count) {
#else
    for (i = 0; i < count; i++) {
#endif
        node = (il_node *)stock_malloc((unsigned int)elem_size);
        if (node == 0) {
            return 0;
        }
        clear_bytes((char *)node, elem_size);
        g_node_pool_count++;
#if SHC_VC6
        i++;
        *slot++ = node;
#else
        g_node_pool_ptrs[i] = node;
#endif
    }
    return g_node_pool_ptrs[0];
}
