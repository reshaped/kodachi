// The allocator behind alloc_zeroed and pool_free, which keeps a list of chunks
// for each element size, and the loops that copy and clear words.
#ifndef SHCGEN_MEMORY_H
#define SHCGEN_MEMORY_H

#include "shc_abi.h"

#define SHCGEN_POOL_CHUNK_BYTES 1024
#define SHCGEN_POOL_DIR_SLOTS 32

typedef struct shcgen_pool_chunk shcgen_pool_chunk;
typedef struct shcgen_pool_slot shcgen_pool_slot;
typedef struct shcgen_pool_dir shcgen_pool_dir;

// SHCGEN_POOL_CHUNK_BYTES of elements follow this header. Those from cur up to
// end have never been handed out. free_list links the free_count elements that
// came back, each through its first word.
struct shcgen_pool_chunk {
    shcgen_pool_chunk *next;
    char *cur;
    char *end;
    void **free_list;
    int free_count;
};

// The chunks of one element size. A slot stays after its last chunk is
// freed.
struct shcgen_pool_slot {
    short elem_size; // In bytes, as the caller asked.
    short pad;
    shcgen_pool_chunk *chunks;
};

// The first count slots are in use. Once all are, the next new size goes to a
// directory after this one.
struct shcgen_pool_dir {
    short count;
    short pad;
    shcgen_pool_dir *next;
    shcgen_pool_slot slots[SHCGEN_POOL_DIR_SLOTS];
};

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shcgen_pool_chunk, 0x14);
SHC_STATIC_ASSERT_SIZEOF(shcgen_pool_slot, 0x08);
SHC_STATIC_ASSERT_SIZEOF(shcgen_pool_dir, 0x108);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_pool_chunk, free_count, 0x10);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_pool_dir, slots, 0x08);
#endif

extern shcgen_pool_dir *g_pool_dir_head;

// Return a cleared element of size bytes, which pool_free takes back. size must
// be a multiple of four from 4 to SHCGEN_POOL_CHUNK_BYTES. Any other size, and
// a failed allocation, report SHCGEN_MSG_NO_MEMORY, which ends the run. The
// result is never null.
void *SHC_CDECL alloc_zeroed(int size);

// Return ptr, an element from alloc_zeroed, to the pool. size must be the size
// it was asked for with. A size the pool never saw reports
// SHCGEN_MSG_NO_POOL_SLOT, a pointer outside that size's chunks
// SHCGEN_MSG_NOT_IN_CHUNK, and an element already freed SHCGEN_MSG_FREED_TWICE.
// Each ends the run.
void SHC_CDECL pool_free(void *ptr, int size);

// Return an uncleared element of size bytes from the first chunk at *head with
// room for one. A chunk hands out its fresh elements first, then those on its
// free list, the last freed first. With no room, a new chunk goes first in the
// list. Return null if stock_malloc fails. Every element of one list must have
// the same size. The native build rounds size up to a pointer's alignment, and
// returns null for a size alloc_zeroed refuses.
void *SHC_CDECL alloc_from_chunks(shcgen_pool_chunk **head,
                                  int size);

// Return a new chunk with no element handed out, or null if stock_malloc
// fails.
shcgen_pool_chunk *SHC_CDECL pool_new_chunk(void);

// Put the element at ptr, of size bytes, on the free list of its chunk, one of
// those at *head. A chunk leaves the list and is freed once its free list holds
// SHCGEN_POOL_CHUNK_BYTES / size elements, all it can. pool_free's contract
// gives the messages. The native build rounds size as alloc_from_chunks does,
// and reports SHCGEN_MSG_NO_POOL_SLOT for one it refuses.
void SHC_CDECL pool_free_in_chunk_list(shcgen_pool_chunk **head,
                                       void *ptr, int size);

// Copy count four-byte words from src to dst, lowest address first. Where dst
// starts within the words at src, the copy repeats words. A count of zero or
// less copies nothing.
void SHC_CDECL copy_words(void *dst, const void *src,
                          int count);

// Clear the count four-byte words at dst. A count of zero or less clears
// none.
void SHC_CDECL zero_words(void *dst, int count);

#endif // SHCGEN_MEMORY_H
