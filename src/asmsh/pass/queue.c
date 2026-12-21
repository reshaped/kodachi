// The queues between the passes. A record is a node of the pool with the
// record's bytes after its link, and a queue reads its records back in the
// order they were written.
#include "asmsh_memory.h"
#include "asmsh_pass.h"

// Byte i of node's record, which follows its link. VC4.0 builds R10's
// queue_record only from this order of the sum: from
// ((unsigned char *)(node + 1))[i] it loads the two addends the other way
// round.
#define RECORD_BYTE(node, i)                                                   \
    (*((unsigned char *)(node) + (i) + sizeof(asmsh_record_node)))

FILE *SHC_CDECL open_record_queue(asmsh_record_queue *queue, const char *mode)
{
    if (*mode == 'r' || *mode == 'R') {
        queue->current = NULL;
        queue->writing = 0;
        queue->position = 0;
    } else {
        queue->first = NULL;
        queue->current = NULL;
        queue->writing = 1;
        queue->position = 0;
    }
    return (FILE *)queue;
}

short SHC_CDECL queue_record(const unsigned char *src, int size,
                             asmsh_record_queue *queue)
{
    asmsh_record_node *node;
    int i;

#if !defined(_MSC_VER)
    // The pool keeps 4-byte alignment, and a node starts with a pointer:
    // the native build pads the pool to a pointer's alignment first, and
    // rounds the record to it.
    int pad;

    pad = (int)((sizeof(void *) - (size_t)g_pool_next % sizeof(void *)) %
                sizeof(void *));
    if (pad && g_pool_available >= pad) {
        pool_alloc(pad);
    }
    node = (asmsh_record_node *)pool_alloc(
        (int)(sizeof(asmsh_record_node) +
              (size + sizeof(void *) - 1) / sizeof(void *) * sizeof(void *)));
#else
    node = (asmsh_record_node *)pool_alloc(sizeof(asmsh_record_node) + size);
#endif
    if (!node) {
        return 0;
    }
    if (!queue->first) {
        queue->first = node;
    } else {
        queue->current->next = node;
    }
    queue->current = node;
    queue->current->next = NULL;
    queue->position = size;
    for (i = 0; i < size; i++) {
        RECORD_BYTE(node, i) = src[i];
    }
    return (short)size;
}

short SHC_CDECL next_record(unsigned char *dst, int size,
                            asmsh_record_queue *queue)
{
    asmsh_record_node *node;
    int i;

    if (!queue->current) {
        if (!queue->first) {
            return 0;
        }
        queue->current = queue->first;
    } else {
        if (!queue->current->next) {
            return 0;
        }
        queue->current = queue->current->next;
    }
    node = queue->current;
    queue->position = size;
    for (i = 0; i < size; i++) {
        dst[i] = RECORD_BYTE(node, i);
    }
    return (short)size;
}

short SHC_CDECL read_record_bytes(unsigned char *dst, int size,
                                  asmsh_record_queue *queue)
{
    asmsh_record_node *node;
    int i;

    if (!queue->current) {
        return 0;
    }
    node = queue->current;
    for (i = 0; i < size; i++) {
        dst[i] = RECORD_BYTE(node, queue->position + i);
    }
    queue->position += size;
    return (short)size;
}
