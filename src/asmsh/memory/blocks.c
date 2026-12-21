// The free lists of the macro processor's blocks. A free block's first word
// links it to the next free block of its class.
#include "asmsh_diagnostic.h"
#include "asmsh_memory.h"

void *SHC_CDECL next_block(void *block)
{
    return *(void **)block;
}

void SHC_CDECL link_block(void *next, void *block)
{
    *(void **)block = next;
}

void *SHC_CDECL acquire_block(int kind)
{
    short length;
    void *block;

    length = g_block_classes[kind].size;
    if (length % 4) {
        length += 4 - length % 4;
    }
    if (!g_block_classes[kind].head) {
        block = malloc(length);
        if (!block) {
            report_memory_overflow();
        }
    } else {
        block = g_block_classes[kind].head;
        g_block_classes[kind].head = next_block(block);
    }
    if (g_block_classes[kind].alignment == CLEARED_BY_HALVES) {
        clear_halves(block, length);
    } else {
        clear_words(block, length);
    }
    return block;
}

void SHC_CDECL release_block(int kind, void **block)
{
    link_block(g_block_classes[kind].head, *block);
    g_block_classes[kind].head = *block;
    *block = NULL;
}
