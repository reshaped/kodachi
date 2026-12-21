// Both entry points have their own directory scan. OUT_OF_MEMORY
// either reports the error or leaves result null for a retry.
void *SHC_CDECL ALLOCATE(int size)
{
    void *result;
    // Moving slot below fresh changes VC4.1's R10 try_alloc_zeroed
    // from 342 to 337 bytes.
#if defined(TRY_ALLOC) && SHC_VC4 && SHC_RELEASE == 5010
    int slot;
#endif
    shcpep_pool_dir *dir;
    // VC4.1 re-reads the head in try_alloc_zeroed. Saving it in first
    // adds fourteen bytes in R26.
#if SHC_VC4 && defined(TRY_ALLOC)
#define FIRST_DIRECTORY g_pool_dir_head
#else
    shcpep_pool_dir *first;
#define FIRST_DIRECTORY first
#endif
    shcpep_pool_dir *fresh;
#if !defined(TRY_ALLOC) || !SHC_VC4 || SHC_RELEASE != 5010
    int slot;
#endif
    int found;

    result = 0;
    if (size <= SHCPEP_POOL_CHUNK_BYTES && size > 0 &&
        size % SHCPEP_POOL_SIZE_UNIT == 0) {
#if !SHC_VC4 || !defined(TRY_ALLOC)
        first = g_pool_dir_head;
#endif
        if (FIRST_DIRECTORY != 0) {
            found = 0;
            for (dir = FIRST_DIRECTORY; dir != 0; dir = dir->next) {
                for (slot = 0; slot < dir->count; ++slot) {
                    if (size == dir->slots[slot].elem_size) {
                        found = 1;
                        break;
                    }
                }
                if (found == 1) {
                    break;
                }
            }
            if (!found) {
                dir = FIRST_DIRECTORY;
                while (dir->next != 0) {
                    dir = dir->next;
                }
                if (dir->count >= SHCPEP_POOL_SLOTS) {
                    fresh = stock_malloc(sizeof(*fresh));
                    if (fresh != 0) {
                        dir->next = fresh;
                        dir = fresh;
                        dir->count = 1;
                        dir->next = 0;
                        slot = 0;
                        dir->slots[slot].elem_size = (short)size;
                        dir->slots[slot].chunks = 0;
                    } else {
                        dir = 0;
                    }
                } else {
                    slot = dir->count++;
                    dir->slots[slot].elem_size = (short)size;
                    dir->slots[slot].chunks = 0;
                }
            }
            if (dir != 0) {
                result = alloc_from_chunks(&dir->slots[slot].chunks, size);
            } else {
                OUT_OF_MEMORY();
            }
        } else {
            dir = g_pool_dir_head = stock_malloc(sizeof(*dir));
            if (dir != 0) {
                dir->count = 1;
                dir->next = 0;
                dir->slots[0].elem_size = (short)size;
                dir->slots[0].chunks = 0;
                result = alloc_from_chunks(&dir->slots[0].chunks, size);
            } else {
                OUT_OF_MEMORY();
            }
        }
    }
    if (result != 0) {
        // size is already known to be positive, but the originals test it
        // again before clearing. Without the test both allocators are four
        // bytes shorter under VC4.1. VC6 in R04 to R13 keeps the test before
        // REP STOS only for the byte loop. With memset it drops the test.
#if SHC_VC6
        for (slot = 0; slot < size; ++slot) {
            ((char *)result)[slot] = 0;
        }
#else
        if (size > 0) {
            memset(result, 0, size);
        }
#endif
#ifndef TRY_ALLOC
    } else {
        OUT_OF_MEMORY();
#endif
    }
    return result;
}
