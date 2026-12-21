// SHCPEP keeps one list of chunks for each element size.
#ifndef SHCPEP_ALLOC_H
#define SHCPEP_ALLOC_H

#include "shc_abi.h"

#define SHCPEP_POOL_SIZE_UNIT 4
#define SHCPEP_POOL_CHUNK_BYTES 1024
#define SHCPEP_POOL_SLOTS 32

// The bytes from cur up to end have never been handed out. Each free
// element holds the link to the next one on free_list.
typedef struct shcpep_pool_chunk {
    struct shcpep_pool_chunk *next;
    char *cur;
    char *end;
    void **free_list;
    int free_count;
} shcpep_pool_chunk;

typedef struct shcpep_pool_slot {
    short elem_size;
    short pad;
    shcpep_pool_chunk *chunks;
} shcpep_pool_slot;

// The first count slots are in use. A slot survives its last chunk.
typedef struct shcpep_pool_dir {
    short count;
    short pad;
    struct shcpep_pool_dir *next;
    shcpep_pool_slot slots[SHCPEP_POOL_SLOTS];
} shcpep_pool_dir;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcpep_pool_chunk) == 0x14 &&
                      SHC_OFFSETOF(shcpep_pool_chunk, free_count) == 0x10 &&
                      sizeof(shcpep_pool_slot) == 0x08 &&
                      SHC_OFFSETOF(shcpep_pool_slot, elem_size) == 0 &&
                      SHC_OFFSETOF(shcpep_pool_slot, pad) == 2 &&
                      SHC_OFFSETOF(shcpep_pool_slot, chunks) == 4 &&
                      sizeof(shcpep_pool_dir) == 0x108 &&
                      SHC_OFFSETOF(shcpep_pool_dir, count) == 0 &&
                      SHC_OFFSETOF(shcpep_pool_dir, next) == 4 &&
                      SHC_OFFSETOF(shcpep_pool_dir, slots) == 8,
                  shcpep_pool_layout);
#endif

extern shcpep_pool_dir *g_pool_dir_head;
extern void *g_last_allocation;

// Return a cleared element of size bytes, adding a slot for a new size.
// size must be a multiple of four from 4 to 1024. Give the element back
// to pool_free with the same size. An invalid size or a failed allocation
// reports message 3021 and ends the run.
void *SHC_CDECL alloc_zeroed(int size);

// Allocate as in alloc_zeroed, returning null on either failure. A new
// slot stays in the directory even if its first chunk allocation fails.
void *SHC_CDECL try_alloc_zeroed(int size);

// Retry try_alloc_zeroed with a valid size until it succeeds. Return the
// element and leave it in g_last_allocation. After each failure, write
// the first block of g_current_node_list to the output streams, remove
// it and free its nodes. A failure with no block left dereferences null.
//
// For a block with a target label, g_current_symbol becomes that label's
// symbol. Clear the head edge's block if it matches, then unlink and free
// the first later matching edge. The original carries the predecessor
// across retries. It can update an earlier list instead and leave the
// freed edge linked from the head.
void *SHC_CDECL alloc_zeroed_flushing_blocks(int size);

// Return a live element to its size's chunk list. A missing slot reports
// message 4840 and ends the run. An element must have room and alignment
// for a pointer at its start, including on a 64-bit host.
void SHC_CDECL pool_free(void *ptr, int size);

// Return a new chunk with 1024 unused bytes after its header, or null
// when the CRT cannot allocate the two together.
shcpep_pool_chunk *SHC_CDECL pool_new_chunk(void);

// Return an uncleared element of size bytes from the first chunk in
// *head with room for one. Each chunk uses fresh bytes before its free
// list. If none has room, prepend a new chunk or return null on failure.
void *SHC_CDECL alloc_from_chunks(shcpep_pool_chunk **head,
                                  int size);

// Put ptr on its chunk's free list. Release the chunk to the CRT only
// when all 1024 / size elements are on the list. A pointer outside the
// chunks in *head reports 4842. A pointer already on the free list
// reports 4843. Either ends the run.
void SHC_CDECL pool_free_in_chunk_list(shcpep_pool_chunk **head,
                                       void *ptr, int size);

#endif // SHCPEP_ALLOC_H
