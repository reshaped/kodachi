// Pool elements of one size come from 1024-byte chunks. Each chunk keeps
// its own free list.
#include "shcpep_alloc.h"
#include "shcpep_crt.h"
#include "shcpep_io.h"

#define MSG_NO_POOL_SLOT 4840
#define MSG_NOT_IN_POOL 4842
#define MSG_FREED_TWICE 4843

void *SHC_CDECL alloc_from_chunks(shcpep_pool_chunk **head, int size)
{
    shcpep_pool_chunk *chunk;
    shcpep_pool_chunk *fresh;
    void *element;

    element = 0;
    if (*head == 0) {
        *head = pool_new_chunk();
    }
    if (*head == 0) {
        return 0;
    }
    chunk = *head;
    while (chunk != 0) {
        // VC4.1 and VC6 compare cur plus size with end as unsigned
        // integers, as the originals do. The native build compares size with
        // the room left. Using that check here changes seven bytes under VC4.1
        // and six under VC6.
#if defined(_MSC_VER)
        if ((unsigned int)chunk->cur + size <= (unsigned int)chunk->end) {
#else
        if (chunk->end - chunk->cur >= size) {
#endif
            element = chunk->cur;
            chunk->cur += size;
            break;
        }
        if (chunk->free_list != 0) {
            element = chunk->free_list;
            chunk->free_list = *chunk->free_list;
            --chunk->free_count;
            break;
        }
        chunk = chunk->next;
    }
    if (element == 0) {
        fresh = pool_new_chunk();
        if (fresh == 0) {
            return 0;
        }
        fresh->next = *head;
        *head = fresh;
        element = fresh->cur;
        fresh->cur += size;
    }
    return element;
}

shcpep_pool_chunk *SHC_CDECL pool_new_chunk(void)
{
    shcpep_pool_chunk *chunk;

    chunk = stock_malloc(sizeof(*chunk) + SHCPEP_POOL_CHUNK_BYTES);
    if (chunk != 0) {
        chunk->next = 0;
        chunk->cur = (char *)(chunk + 1);
        chunk->end = (char *)(chunk + 1) + SHCPEP_POOL_CHUNK_BYTES;
        chunk->free_list = 0;
        chunk->free_count = 0;
    }
    return chunk;
}

void SHC_CDECL pool_free(void *ptr, int size)
{
    shcpep_pool_dir *dir;
    int found;
    int slot;

    dir = g_pool_dir_head;
    found = 0;
    while (dir != 0) {
        for (slot = 0; slot < dir->count; ++slot) {
            if (size == dir->slots[slot].elem_size) {
                found = 1;
                goto done;
            }
        }
        dir = dir->next;
    }
done:
    if (!found) {
        report_compiler_message(0, 0, MSG_NO_POOL_SLOT, 0, 0);
        return;
    }
    pool_free_in_chunk_list(&dir->slots[slot].chunks, ptr, size);
}

void SHC_CDECL pool_free_in_chunk_list(shcpep_pool_chunk **head, void *ptr,
                                       int size)
{
    shcpep_pool_chunk *chunk;
    shcpep_pool_chunk *prev;
    void **link;
    int missing;
    int capacity;

    missing = -1;
    prev = 0;
    chunk = *head;
    while (chunk != 0) {
        // C leaves the order of pointers into different allocations
        // undefined. The native build compares integer addresses.
#if defined(_MSC_VER)
        if (chunk->end - SHCPEP_POOL_CHUNK_BYTES <= (char *)ptr &&
            (char *)ptr < chunk->end) {
#else
        if ((size_t)ptr >= (size_t)(chunk->end - SHCPEP_POOL_CHUNK_BYTES) &&
            (size_t)ptr < (size_t)chunk->end) {
#endif
            for (link = chunk->free_list; link != 0; link = *link) {
                if (ptr == link) {
                    report_compiler_message(0, 0, MSG_FREED_TWICE, 0, 0);
                }
            }
            *(void **)ptr = chunk->free_list;
            chunk->free_list = ptr;
            capacity = SHCPEP_POOL_CHUNK_BYTES / size;
            if (++chunk->free_count == capacity) {
                if (chunk == *head) {
                    *head = chunk->next;
                } else {
                    prev->next = chunk->next;
                }
                stock_free(chunk);
            }
            missing = 0;
            break;
        }
        prev = chunk;
        chunk = chunk->next;
    }
    if (missing != 0) {
        report_compiler_message(0, 0, MSG_NOT_IN_POOL, 0, 0);
    }
}
