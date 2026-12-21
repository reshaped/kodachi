// A pool of small zeroed blocks. Blocks of one size come from chunks of their
// own, and a chunk goes back to the C library once every block in it has been
// freed.

#include "shcasm_crt.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"

// The pool serves the multiples of this up to SHCASM_POOL_BYTES.
#define SHCASM_POOL_SIZE_UNIT 4

void *SHC_CDECL pool_alloc(int size)
{
#define OUT_OF_MEMORY()                                                        \
    report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0)
#include "pool_element.inc"
    if (result != 0) {
        for (index = 0; index < size; index++) {
            result[index] = 0;
        }
    } else {
        OUT_OF_MEMORY();
    }
    return result;
#undef OUT_OF_MEMORY
}

char *SHC_CDECL pool_try_alloc(int size)
{
#define OUT_OF_MEMORY() (result = 0)
#include "pool_element.inc"
    if (result != 0) {
        for (index = 0; index < size; index++) {
            result[index] = 0;
        }
    }
    return result;
#undef OUT_OF_MEMORY
}

char *SHC_CDECL alloc_from_pool_chunks(shcasm_pool_chunk **head_ptr, int size)
{
    char *new_block;
    shcasm_pool_chunk *chunk;

    new_block = 0;
    if (*head_ptr == 0) {
        *head_ptr = new_pool_chunk();
    }
    if (*head_ptr == 0) {
        return 0;
    }
    chunk = *head_ptr;
    while (chunk != 0) {
        if (chunk->free_ptr + size <= chunk->end) {
            new_block = chunk->free_ptr;
            chunk->free_ptr += size;
            break;
        } else if (chunk->free_list != 0) {
            new_block = (char *)chunk->free_list;
            chunk->free_list = *(void **)chunk->free_list;
            chunk->free_count--;
            break;
        }
        chunk = chunk->next;
    }
    if (new_block == 0) {
        chunk = new_pool_chunk();
        if (chunk == 0) {
            return 0;
        }
        chunk->next = *head_ptr;
        *head_ptr = chunk;
        new_block = chunk->free_ptr;
        chunk->free_ptr += size;
    }
    return new_block;
}

shcasm_pool_chunk *SHC_CDECL new_pool_chunk(void)
{
    shcasm_pool_chunk *chunk;
    int malloc_size;

    // R26 and R28 store the 0 first. Without it they are 7 bytes shorter.
    chunk = 0;
    malloc_size = SHCASM_POOL_BYTES;
    malloc_size += (int)sizeof(shcasm_pool_chunk);
    chunk = (shcasm_pool_chunk *)stock_malloc(malloc_size);
    if (chunk != 0) {
        chunk->next = 0;
        chunk->free_ptr = (char *)chunk + sizeof(shcasm_pool_chunk);
        chunk->end = (char *)chunk + (short)malloc_size;
        chunk->free_list = 0;
        chunk->free_count = 0;
    }
    return chunk;
}

void SHC_CDECL pool_free(void *ptr, int size)
{
    int found;
    shcasm_pool_class_block *directory;
    int index;

    // VC4 stores the two in the order written, and the originals store
    // directory first. With found first, 13 bytes differ in R26 and R28 and 9
    // in R03.
    directory = g_pool_size_classes;
    found = 0;
    for (; directory != 0; directory = directory->next) {
        for (index = 0; index < directory->count; index++) {
            if (size == directory->entries[index].elem_size) {
                found = 1;
                goto done;
            }
        }
    }
done:
    if (found == 0) {
        report_message_at_source_line(0, 0, SHCASM_MSG_NO_SIZE_CLASS, 0, 0);
    } else {
        free_to_pool_chunks(&directory->entries[index].chunks, (char *)ptr,
                            size);
    }
}

void SHC_CDECL free_to_pool_chunks(shcasm_pool_chunk **head_ptr, char *ptr,
                                   int size)
{
    void *listed_block;
    char *start_of_blocks;
    shcasm_pool_chunk *previous_link;
    int missing;
    shcasm_pool_chunk *chunk;

    missing = -1;
    // The loop sets previous_link before any read, but every original clears
    // it first. Without the store every release differs.
    previous_link = 0;
    // R26 and R28 store the 0 first. Without it they are 7 bytes shorter.
    start_of_blocks = 0;
    chunk = *head_ptr;
    while (chunk != 0) {
        start_of_blocks = chunk->end;
        start_of_blocks -= SHCASM_POOL_BYTES;
        if (start_of_blocks <= ptr && ptr < chunk->end) {
            listed_block = chunk->free_list;
            while (listed_block != 0) {
                if (ptr == listed_block) {
                    report_message_at_source_line(0, 0, SHCASM_MSG_FREED_TWICE,
                                                  0, 0);
                }
                listed_block = *(void **)listed_block;
            }
            *(void **)ptr = chunk->free_list;
            chunk->free_list = ptr;
            chunk->free_count++;
            if (chunk->free_count == SHCASM_POOL_BYTES / size) {
                if (chunk == *head_ptr) {
                    *head_ptr = chunk->next;
                } else {
                    previous_link->next = chunk->next;
                }
                stock_free(chunk);
            }
            missing = 0;
            break;
        }
        previous_link = chunk;
        chunk = chunk->next;
    }
    if (missing != 0) {
        report_message_at_source_line(0, 0, SHCASM_MSG_NOT_IN_CHUNK, 0, 0);
    }
    // R26's and R28's unoptimized originals have this jump.
    return;
}
