// The search and allocation that pool_alloc and pool_try_alloc share. result
// ends as an uncleared block. It is null for a size that the pool doesn't
// serve, and after OUT_OF_MEMORY where an allocation fails.
char *result;
shcasm_pool_class_block *directory;
shcasm_pool_class_block *first_size_directory;
int index;
int found;

result = 0;
if (size <= SHCASM_POOL_BYTES && size > 0 &&
    (size % SHCASM_POOL_SIZE_UNIT) == 0) {
    // VC6 in R04 to R13 reads the list's head once. Read twice, as before R04,
    // pool_alloc is 10 bytes shorter.
#if SHC_VC6
    first_size_directory = g_pool_size_classes;
#define FIRST_DIRECTORY first_size_directory
#else
#define FIRST_DIRECTORY g_pool_size_classes
#endif
    if (FIRST_DIRECTORY != 0) {
        directory = FIRST_DIRECTORY;
        found = 0;
        for (; directory != 0; directory = directory->next) {
            for (index = 0; index < directory->count; index++) {
                if (size == directory->entries[index].elem_size) {
                    found = 1;
                    break;
                }
            }
            if (found == 1) {
                break;
            }
        }
        if (found == 0) {
            for (directory = FIRST_DIRECTORY; directory->next != 0;
                 directory = directory->next) {
            }
            if (directory->count >= SHCASM_POOL_CLASSES) {
                first_size_directory = (shcasm_pool_class_block *)stock_malloc(
                    sizeof(shcasm_pool_class_block));
                if (first_size_directory != 0) {
                    directory->next = first_size_directory;
                    first_size_directory->count = 1;
                    first_size_directory->next = 0;
                    directory = first_size_directory;
                    index = 0;
                    directory->entries[index].elem_size = (short)size;
                    directory->entries[index].chunks = 0;
                } else {
                    directory = 0;
                }
            } else {
                index = directory->count;
                directory->count++;
                directory->entries[index].elem_size = (short)size;
                directory->entries[index].chunks = 0;
            }
        }
        if (directory != 0) {
            result =
                alloc_from_pool_chunks(&directory->entries[index].chunks, size);
        } else {
            OUT_OF_MEMORY();
        }
    } else {
        g_pool_size_classes = (shcasm_pool_class_block *)stock_malloc(
            sizeof(shcasm_pool_class_block));
        if (g_pool_size_classes != 0) {
            first_size_directory = g_pool_size_classes;
            first_size_directory->count = 1;
            first_size_directory->next = 0;
            first_size_directory->entries[0].elem_size = (short)size;
            first_size_directory->entries[0].chunks = 0;
            result = alloc_from_pool_chunks(
                &first_size_directory->entries[0].chunks, size);
        } else {
            OUT_OF_MEMORY();
        }
    }
}
#undef FIRST_DIRECTORY
