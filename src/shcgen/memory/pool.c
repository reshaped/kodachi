// The allocator behind SHCGEN's small records. It keeps a list of chunks for
// each element size it has been asked for.
#include "shcgen_crt.h"
#include "shcgen_memory.h"
#include "shcgen_request.h"

#if !defined(_MSC_VER)
// Round size up to a multiple of a pointer's, since a freed element holds a
// pointer. Return 0 for a size alloc_zeroed refuses.
static int element_stride(int size)
{
    int alignment = (int)sizeof(void *);

    if (size <= 0 || size > SHCGEN_POOL_CHUNK_BYTES || size % 4 != 0) {
        return 0;
    }
    return (size + alignment - 1) / alignment * alignment;
}
#endif

void *SHC_CDECL alloc_zeroed(int size)
{
    void *element;
    shcgen_pool_dir *dir;
    shcgen_pool_dir *new_dir;
    int slot;
    int found;

    element = 0;
    found = 0;
    if (size <= SHCGEN_POOL_CHUNK_BYTES && size > 0 && size % 4 == 0) {
        // VC6 builds R04 and later only with the list's head in a local. Using
        // g_pool_dir_head directly gives 352 bytes, not 362.
        shcgen_pool_dir *head = g_pool_dir_head;
        if (head != 0) {
            dir = head;
            while (dir != 0) {
                for (slot = 0; slot < dir->count; slot++) {
                    if (size == dir->slots[slot].elem_size) {
                        found = 1;
                        break;
                    }
                }
                if (found == 1) {
                    break;
                }
                dir = dir->next;
            }
            // A new size takes the next slot of the last directory, or the
            // first of one chained after it.
            if (!found) {
                dir = head;
                while (dir->next != 0) {
                    dir = dir->next;
                }
                if (dir->count >= SHCGEN_POOL_DIR_SLOTS) {
                    new_dir = stock_malloc(sizeof *new_dir);
                    if (new_dir != 0) {
                        dir->next = new_dir;
                        new_dir->count = 1;
                        new_dir->next = 0;
                        new_dir->slots[0].elem_size = (short)size;
                        dir = new_dir;
                        slot = 0;
                        dir->slots[0].chunks = 0;
                    } else {
                        dir = 0;
                    }
                } else {
                    slot = dir->count;
                    dir->count++;
                    dir->slots[slot].elem_size = (short)size;
                    dir->slots[slot].chunks = 0;
                }
            }
            if (dir != 0) {
                element = alloc_from_chunks(&dir->slots[slot].chunks, size);
            } else {
                report_compiler_message(0, 0, SHCGEN_MSG_NO_MEMORY, 0, 0);
            }
        } else {
            dir = stock_malloc(sizeof *dir);
            g_pool_dir_head = dir;
            if (dir != 0) {
                dir->count = 1;
                dir->next = 0;
                dir->slots[0].elem_size = (short)size;
                dir->slots[0].chunks = 0;
                element = alloc_from_chunks(&dir->slots[0].chunks, size);
            } else {
                report_compiler_message(0, 0, SHCGEN_MSG_NO_MEMORY, 0, 0);
            }
        }
    }
    if (element != 0) {
        // VC6 builds the originals of R04 and later only from the loop. VC4
        // builds its originals only from memset. The memset's test of size
        // can't fail here. Without it, VC4's function has 388 bytes, not
        // 392.
#if SHC_VC6
        for (slot = 0; slot < size; slot++) {
            ((unsigned char *)element)[slot] = 0;
        }
#else
        if (size > 0) {
            memset(element, 0, (unsigned int)size);
        }
#endif
    } else {
        report_compiler_message(0, 0, SHCGEN_MSG_NO_MEMORY, 0, 0);
    }
    return element;
}

void *SHC_CDECL alloc_from_chunks(shcgen_pool_chunk **head, int size)
{
    shcgen_pool_chunk *chunk;
    shcgen_pool_chunk *new_chunk;
    void *element;

#if !defined(_MSC_VER)
    size = element_stride(size);
    if (!size) {
        return 0;
    }
#endif
    element = 0;
    if (*head == 0) {
        *head = pool_new_chunk();
    }
    if (*head == 0) {
        return 0;
    }
    chunk = *head;
    while (chunk != 0) {
        // cur + size can pass the chunk's end, where C defines no pointer. The
        // native build subtracts instead.
#if !defined(_MSC_VER)
        if (chunk->end - chunk->cur >= size) {
#else
        if (chunk->cur + size <= chunk->end) {
#endif
            element = chunk->cur;
            chunk->cur += size;
            break;
        }
        if (chunk->free_list != 0) {
            element = chunk->free_list;
            chunk->free_list = (void **)(*chunk->free_list);
            chunk->free_count--;
            break;
        }
        chunk = chunk->next;
    }
    if (element == 0) {
        new_chunk = pool_new_chunk();
        if (new_chunk == 0) {
            return 0;
        }
        new_chunk->next = *head;
        *head = new_chunk;
        element = new_chunk->cur;
        new_chunk->cur += size;
    }
    return element;
}

shcgen_pool_chunk *SHC_CDECL pool_new_chunk(void)
{
    shcgen_pool_chunk *chunk;

    chunk = stock_malloc(SHCGEN_POOL_CHUNK_BYTES + sizeof *chunk);
    if (chunk != 0) {
        chunk->next = 0;
        chunk->cur = (char *)chunk + sizeof *chunk;
        chunk->end = (char *)chunk + sizeof *chunk + SHCGEN_POOL_CHUNK_BYTES;
        chunk->free_list = 0;
        chunk->free_count = 0;
    }
    return chunk;
}

void SHC_CDECL pool_free(void *ptr, int size)
{
    shcgen_pool_dir *dir;
    int found;
    int slot;

    dir = g_pool_dir_head;
    found = 0;
    while (dir != 0) {
        for (slot = 0; slot < dir->count; slot++) {
            if (size == dir->slots[slot].elem_size) {
                found = 1;
                goto done;
            }
        }
        dir = dir->next;
    }
done:
    if (!found) {
        report_compiler_message(0, 0, SHCGEN_MSG_NO_POOL_SLOT, 0, 0);
        return;
    }
    pool_free_in_chunk_list(&dir->slots[slot].chunks, ptr, size);
}

void SHC_CDECL pool_free_in_chunk_list(shcgen_pool_chunk **head, void *ptr,
                                       int size)
{
    shcgen_pool_chunk *chunk;
    shcgen_pool_chunk *prev;
    void **link;
    int missing;
    int free_count;

#if !defined(_MSC_VER)
    size = element_stride(size);
    if (!size) {
        report_compiler_message(0, 0, SHCGEN_MSG_NO_POOL_SLOT, 0, 0);
        return;
    }
#endif
    missing = -1;
    prev = 0;
    chunk = *head;
    while (chunk != 0) {
        // C orders pointers only within one object, and ptr may lie in another
        // chunk. The native build compares them as integers.
#if !defined(_MSC_VER)
        if ((size_t)(chunk->end - SHCGEN_POOL_CHUNK_BYTES) <= (size_t)ptr &&
            (size_t)ptr < (size_t)chunk->end) {
#else
        if (chunk->end - SHCGEN_POOL_CHUNK_BYTES <= (char *)ptr &&
            (char *)ptr < chunk->end) {
#endif
            link = chunk->free_list;
            while (link != 0) {
                if (ptr == (void *)link) {
                    report_compiler_message(0, 0, SHCGEN_MSG_FREED_TWICE, 0, 0);
                }
                link = (void **)(*link);
            }
            *(void **)ptr = chunk->free_list;
            chunk->free_list = (void **)ptr;
            free_count = ++chunk->free_count;
            if (free_count == SHCGEN_POOL_CHUNK_BYTES / size) {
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
        report_compiler_message(0, 0, SHCGEN_MSG_NOT_IN_CHUNK, 0, 0);
    }
}
