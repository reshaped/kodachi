// The pool, which hands out memory that is never freed, a copy of bytes and
// a comparison of names.
#include "asmsh_crt.h"
#include "asmsh_memory.h"

// What the pool's sizes are rounded up to, which aligns a pointer.
#if defined(_MSC_VER)
#define POOL_ALIGNMENT 4
#else
#define POOL_ALIGNMENT ((int)sizeof(void *))
#endif

void SHC_CDECL copy_bytes(const unsigned char *src, unsigned char *dst,
                          int length)
{
    int offset;

    for (offset = 0; offset < length; offset++) {
        *dst++ = *src++;
    }
}

int SHC_CDECL compare_name(const char *key, char *name, int length, int fold)
{
    char *cursor;
    int index, order, result;

    if (fold == 1) {
        cursor = name;
        for (index = 0; index < length; index++) {
            if (*cursor >= 'a' && *cursor <= 'z') {
                *cursor -= 'a' - 'A';
            }
            cursor++;
        }
    }
    order = strncmp(key, name, length);
    // R10's original keeps the answer in a local and returns it once. VC4.0
    // builds that only from a single return.
    if (order == 0) {
        result = 0;
    } else if (order < 0) {
        result = KEY_SORTS_FIRST;
    } else {
        result = NAME_SORTS_FIRST;
    }
    return result;
}

#if SHC_VC4
// R26's original loads and stores the pool's position and room at each use,
// as VC4.0 at /O2 does only for volatile objects. R10's code is the same
// either way.
#define POOL_NEXT (*(unsigned char *volatile *)&g_pool_next)
#define POOL_AVAILABLE (*(volatile int *)&g_pool_available)
#else
#define POOL_NEXT g_pool_next
#define POOL_AVAILABLE g_pool_available
#endif

unsigned char *SHC_CDECL pool_alloc(int size)
{
    unsigned char *block;

    if (size % POOL_ALIGNMENT) {
        size += POOL_ALIGNMENT - size % POOL_ALIGNMENT;
    }
    if (POOL_AVAILABLE < size) {
        block = malloc(g_pool_block_size);
        if (!block) {
            return NULL;
        }
        POOL_NEXT = block;
        POOL_AVAILABLE = g_pool_block_size;
    }
    // R10's original jumps past the else after this return. VC4.0 builds
    // that jump only for an else.
    if (POOL_AVAILABLE < size) {
        return NULL;
    } else {
        block = POOL_NEXT;
        // The rounding left size even, so this never adds a byte.
        if (size % 2 == 1) {
            size++;
        }
        POOL_NEXT += size;
        POOL_AVAILABLE -= size;
        return block;
    }
}
