// Memory: the pool that is never freed, a copy of bytes and a comparison of
// names (memory/pool.c), the free lists of the macro processor's blocks
// (memory/blocks.c), and the small helpers (memory/words.c).
#ifndef ASMSH_MEMORY_H
#define ASMSH_MEMORY_H

#include "asmsh_abi.h"

// The pool: where the next allocation comes from, the room left in the
// block it comes from, and a block's size, 1024.
extern unsigned char *g_pool_next;
extern int g_pool_available;
extern short g_pool_block_size;

// Return size bytes of the pool, uncleared and aligned for a pointer: the
// originals round size up to 4, and the native build to a pointer's size. A
// size over
// the room left takes a new block, and the old block's remainder is
// abandoned. Return NULL if the new block can't be allocated, which leaves
// the pool as it was, or for a size over a block's, after taking the new
// block.
unsigned char *SHC_CDECL pool_alloc(int size);

// A class of blocks: its free list, a block's size and its alignment.
// acquire_block clears a block of alignment CLEARED_BY_HALVES by halfwords
// and any other by words. Every class has that alignment.
#define BLOCK_CLASSES 20
#define CLEARED_BY_HALVES 2
typedef struct asmsh_block_class {
    void *head;
    short size;
    short alignment;
} asmsh_block_class;
extern asmsh_block_class g_block_classes[BLOCK_CLASSES];

// Return a cleared block of class kind, a BLOCK_ class: the first of its
// free list, or a new one. A failed allocation reports
// ASMSH_MEMORY_OVERFLOW_906.
void *SHC_CDECL acquire_block(int kind);

// Put *block on the free list of class kind, and set *block to NULL. The
// block is never returned to the C heap.
void SHC_CDECL release_block(int kind, void **block);

// Return the pointer in block's first word, or store next there.
void *SHC_CDECL next_block(void *block);
void SHC_CDECL link_block(void *next, void *block);

// Clear the bytes at out by halfwords, or by words. The bytes left over,
// too few for one, keep what they held. A short counts the halfwords or the
// words, so neither clears more than 32767 of them.
void SHC_CDECL clear_halves(unsigned short *out, int bytes);
void SHC_CDECL clear_words(unsigned int *out, int bytes);

// Copy source to out up to its terminator, which is not copied.
void SHC_CDECL copy_text(const char *source, char *out);

// Copy length bytes from src to dst, the first byte first.
void SHC_CDECL copy_bytes(const unsigned char *src,
                          unsigned char *dst, int length);

// Compare length bytes of key and name. Return 0 if they are equal,
// KEY_SORTS_FIRST or NAME_SORTS_FIRST. With fold 1, the length bytes of
// name are first put in upper case, in place and past its terminator.
#define NAME_SORTS_FIRST 1
#define KEY_SORTS_FIRST 2
int SHC_CDECL compare_name(const char *key, char *name,
                           int length, int fold);

// Nothing calls these. append_value_bytes copies 8 bytes from value to
// *cursor and moves it past them. copy_word_pair copies *src[0] to
// *out[0] and *src[1] to *out[1]. The other four load or store a halfword
// or a word.
void SHC_CDECL append_value_bytes(const unsigned char *value,
                                  unsigned char **cursor);
void SHC_CDECL copy_word_pair(const unsigned int **src,
                              unsigned int **out);
unsigned int SHC_CDECL load_word(const unsigned int *p);
unsigned short SHC_CDECL load_half(const unsigned short *p);
void SHC_CDECL store_half(unsigned short *p, unsigned int value);
void SHC_CDECL store_word(unsigned int *p, unsigned int value);

#endif // ASMSH_MEMORY_H
