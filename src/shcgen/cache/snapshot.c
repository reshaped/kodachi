// Snapshots of the register cache, both banks, kept on two stacks. An if, a ?:
// or a switch saves one before its branches, for each branch to restore.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_memory.h"

// The 32-bit words of a slot that a snapshot copies: those up to its free
// ranges. A 64-bit host's label pointer widens them.
#define SAVED_WORDS                                                            \
    ((int)(sizeof(shcgen_reg_content_saved_entry) / sizeof(unsigned int)))

// VC6 builds R04 and later only with the slot being saved read through entry, a
// pointer of its own. VC4.1 builds the earlier releases
// only with it indexed.
#if SHC_VC6
#define CACHE_SLOT(bank) (*entry)
#else
#define CACHE_SLOT(bank) ((bank)[i])
#endif

void SHC_CDECL save_register_contents(void)
{
    shcgen_reg_content_save *save;
    short i;
#if SHC_VC6
    const shcgen_reg_content *entry;
#endif

    // save is each stack's new top in turn, but the originals copy into it
    // through the global. Through save, VC4.1's function has 227 bytes, not
    // 248. VC6's function has 192, not 229.
    save = alloc_zeroed((int)sizeof *save);
    save->prev = g_gpr_contents_stack;
    g_gpr_contents_stack = save;
    for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
#if SHC_VC6
        entry = &g_gpr_contents[i];
#endif
        copy_words(&g_gpr_contents_stack->entry[i], &g_gpr_contents[i],
                   SAVED_WORDS);
        if ((CACHE_SLOT(g_gpr_contents).flags & SHCGEN_CACHE_CONSTANT) != 0 &&
            CACHE_SLOT(g_gpr_contents).u.labels != 0) {
            g_gpr_contents_stack->entry[i].u.labels =
                copy_label_ref_list(g_gpr_contents_stack->entry[i].u.labels);
        }
    }

    save = alloc_zeroed((int)sizeof *save);
    save->prev = g_fpr_contents_stack;
    g_fpr_contents_stack = save;
    for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
#if SHC_VC6
        entry = &g_fpr_contents[i];
#endif
        copy_words(&g_fpr_contents_stack->entry[i], &g_fpr_contents[i],
                   SAVED_WORDS);
        if ((CACHE_SLOT(g_fpr_contents).flags & SHCGEN_CACHE_CONSTANT) != 0 &&
            CACHE_SLOT(g_fpr_contents).u.labels != 0) {
            g_fpr_contents_stack->entry[i].u.labels =
                copy_label_ref_list(g_fpr_contents_stack->entry[i].u.labels);
        }
    }
}

void SHC_CDECL restore_register_contents(void)
{
    short i;

    for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
        copy_words(&g_gpr_contents[i], &g_gpr_contents_stack->entry[i],
                   SAVED_WORDS);
        if ((g_gpr_contents[i].flags & SHCGEN_CACHE_CONSTANT) != 0 &&
            g_gpr_contents[i].u.labels != 0) {
            g_gpr_contents[i].u.labels =
                copy_label_ref_list(g_gpr_contents[i].u.labels);
        }
    }

    for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
        copy_words(&g_fpr_contents[i], &g_fpr_contents_stack->entry[i],
                   SAVED_WORDS);
        if ((g_fpr_contents[i].flags & SHCGEN_CACHE_CONSTANT) != 0 &&
            g_fpr_contents[i].u.labels != 0) {
            g_fpr_contents[i].u.labels =
                copy_label_ref_list(g_fpr_contents[i].u.labels);
        }
    }
}

void SHC_CDECL drop_saved_register_contents(void)
{
    shcgen_reg_content_save *block;
    short i;

    // block is the top of each stack in turn, but the originals read its slots
    // through the global. Through block, VC4.1's function has 157 bytes, not
    // 165. With VC6, 142 of 144 bytes differ.
    block = g_gpr_contents_stack;
    for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
        if ((g_gpr_contents_stack->entry[i].flags & SHCGEN_CACHE_CONSTANT) !=
                0 &&
            g_gpr_contents_stack->entry[i].u.labels != 0) {
            free_label_ref_list(g_gpr_contents_stack->entry[i].u.labels);
        }
    }
    g_gpr_contents_stack = g_gpr_contents_stack->prev;
    pool_free(block, (int)sizeof *block);

    block = g_fpr_contents_stack;
    for (i = 0; i < SHCGEN_CACHE_SLOTS; i++) {
        if ((g_fpr_contents_stack->entry[i].flags & SHCGEN_CACHE_CONSTANT) !=
                0 &&
            g_fpr_contents_stack->entry[i].u.labels != 0) {
            free_label_ref_list(g_fpr_contents_stack->entry[i].u.labels);
        }
    }
    g_fpr_contents_stack = g_fpr_contents_stack->prev;
    pool_free(block, (int)sizeof *block);
}

// The two structs must agree on the prefix copy_words copies, on any host.
#define CHECK_SAVED_OFFSET(member)                                             \
    SHC_STATIC_ASSERT_OFFSETOF(                                                \
        shcgen_reg_content, member,                                            \
        SHC_OFFSETOF(shcgen_reg_content_saved_entry, member))
CHECK_SAVED_OFFSET(value);
CHECK_SAVED_OFFSET(u);
CHECK_SAVED_OFFSET(type);
CHECK_SAVED_OFFSET(flags);
CHECK_SAVED_OFFSET(stamp);
