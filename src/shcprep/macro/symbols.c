// The table of macros and keywords, and the pools its entries come from.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

#define BUCKET_POOL_COUNT 1537
#define MACRO_POOL_COUNT 1024

void SHC_CDECL alloc_bucket_pool(void)
{
    shcprep_symbol_bucket *bucket;
    int i;
    shcprep_symbol_bucket *previous;

    g_bucket_free_list = stock_calloc(BUCKET_POOL_COUNT, sizeof(*bucket));
    if (g_bucket_free_list == 0) {
        return;
    }
    bucket = g_bucket_free_list;
    for (i = 1; i < BUCKET_POOL_COUNT; ++i) {
        previous = bucket;
        ++bucket;
        previous->next = bucket;
    }
    bucket->next = 0;
}

void SHC_CDECL alloc_macro_pool(void)
{
    shcprep_symbol *macro;
    int i;
    shcprep_symbol *previous;

    g_macro_free_list = stock_calloc(MACRO_POOL_COUNT, sizeof(*macro));
    if (g_macro_free_list == 0) {
        return;
    }
    macro = g_macro_free_list;
    for (i = 1; i < MACRO_POOL_COUNT; ++i) {
        previous = macro;
        ++macro;
        previous->next = macro;
    }
    macro->next = 0;
}

int SHC_CDECL hash_identifier(const char *name, int len)
{
    int hash;
    int position;

    hash = 0;
    for (position = 1; position <= len; ++position) {
        hash += (signed char)*name++ * position;
    }
    return hash & (SHCPREP_HASH_SLOTS - 1);
}

void SHC_CDECL fatal_macro_error(int code)
{
    REPORT_LINE(code, 0);
    finish_and_exit(SHC_STAGE_STATUS_FATAL);
}

shcprep_symbol *SHC_CDECL lookup_symbol(int hash, int mask, const char *name,
                                        int len, int unused)
{
    int matched;
    int selected;
    int bit SHCPREP_NATIVE_INIT(0);
    int difference;

    (void)unused;
    g_cur_bucket = g_sym_hash_table[hash];
    // The search and the selection below each test g_cur_bucket again.
    // VC4.1 builds R26 to R03 only with an empty slot sent straight to a
    // miss. Left to those tests, VC4.1's lookup_symbol is 290 bytes, not
    // 294. VC6 builds R04 to R13 only with this test. Without it, VC6
    // clears matched before its first test of the slot, not after it.
    if (g_cur_bucket == 0) {
        goto absent;
    }
    matched = 0;
    while (g_cur_bucket && matched == 0) {
        difference = len == g_cur_bucket->name_len
                         ? stock_strncmp(name, g_cur_bucket->name, len)
                         : 1;
        if (difference == 0) {
            matched = 1;
        } else {
            g_cur_bucket = g_cur_bucket->next;
        }
    }
    if (g_cur_bucket) {
        selected = 0;
        g_found_sym = g_cur_bucket->sym_list;
        while (g_found_sym && selected == 0) {
            switch (g_found_sym->kind) {
            case SHCPREP_SYM_MACRO:
                bit = SHCPREP_SYM_MACRO;
                break;
            case SHCPREP_SYM_KEYWORD:
                bit = SHCPREP_SYM_KEYWORD;
                break;
            default:
                REPORT_LINE(SHCPREP_MSG_BAD_LOOKUP_KIND, 0);
                finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
                break;
            }
            if (mask & bit) {
                selected = 1;
            } else {
                g_found_sym = g_found_sym->next;
            }
        }
    } else {
    absent:
        g_found_sym = 0;
    }
    return g_found_sym;
}

void SHC_CDECL unlink_sym_bucket(shcprep_symbol_bucket *bucket)
{
    *bucket->prev_or_slot = bucket->next;
    if (bucket->next) {
        bucket->next->prev_or_slot = bucket->prev_or_slot;
        if (bucket->is_head == 1) {
            bucket->next->flag_08 = 1;
        }
    }
    bucket->next = g_bucket_free_list;
    g_bucket_free_list = bucket;
    stock_free(bucket->name);
}

// Attach a new spelling to an empty slot or to the last bucket. Keep
// the address of the link so unlink_sym_bucket can replace it directly.
#define ADD_BUCKET(slot, head)                                                 \
    do {                                                                       \
        g_cur_bucket = g_bucket_free_list;                                     \
        if (g_cur_bucket == 0) {                                               \
            alloc_bucket_pool();                                               \
            if (g_bucket_free_list == 0) {                                     \
                fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);                    \
            }                                                                  \
            g_cur_bucket = g_bucket_free_list;                                 \
        }                                                                      \
        g_bucket_free_list = g_bucket_free_list->next;                         \
        (slot) = g_cur_bucket;                                                 \
        zero_dwords(g_cur_bucket, sizeof(*g_cur_bucket) / 4);                  \
        g_cur_bucket->next = 0;                                                \
        g_cur_bucket->prev_or_slot = &(slot);                                  \
        g_cur_bucket->flag_08 = 0;                                             \
        g_cur_bucket->is_head = (head);                                        \
        g_cur_bucket->name_len = (short)len;                                   \
        g_cur_bucket->name = name;                                             \
    } while (0)

shcprep_symbol *SHC_CDECL insert_symbol(int hash, int kind, char *name, int len,
                                        int unused)
{
    shcprep_symbol_bucket *tail SHCPREP_NATIVE_INIT(0);
    shcprep_symbol *sym;
    shcprep_symbol *prev;

    (void)unused;
    if (g_sym_hash_table[hash] == 0) {
        ADD_BUCKET(g_sym_hash_table[hash], 1);
    } else {
        g_cur_bucket = g_sym_hash_table[hash];
        while (g_cur_bucket) {
            if (!compare_sized_strings(len, g_cur_bucket->name_len, name,
                                       g_cur_bucket->name)) {
                break;
            }
            tail = g_cur_bucket;
            g_cur_bucket = g_cur_bucket->next;
        }
        if (g_cur_bucket == 0) {
            ADD_BUCKET(tail->next, 0);
        }
    }

    switch (kind) {
    case SHCPREP_SYM_MACRO:
        g_cur_sym = g_macro_free_list;
        if (g_cur_sym == 0) {
            alloc_macro_pool();
            if (g_macro_free_list == 0) {
                fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);
            }
            g_cur_sym = g_macro_free_list;
        }
        g_macro_free_list = g_macro_free_list->next;
        zero_dwords(g_cur_sym, sizeof(*g_cur_sym) / 4);
        g_cur_sym->kind = SHCPREP_SYM_MACRO;
        if (g_debug_flags & SHCPREP_DEBUG_NEW_MACRO) {
            stock_printf(g_fmt_new_macro_ptr, (unsigned long)g_cur_sym);
            stock_printf(g_fmt_symtab_no, g_cmn_info->symbol_count);
        }
        break;
    case SHCPREP_SYM_KEYWORD:
        g_cur_sym = &g_kw_pool_ptr->symbol;
        ++g_kw_pool_ptr;
        zero_dwords(g_cur_sym, sizeof(*g_kw_pool_ptr) / 4);
        g_cur_sym->kind = SHCPREP_SYM_KEYWORD;
        break;
    default:
        REPORT_LINE(SHCPREP_MSG_BAD_INSERT_KIND, 0);
        finish_and_exit(SHC_STAGE_STATUS_INTERNAL);
        break;
    }

    // The newest symbol of each kind comes first.
    sym = g_cur_bucket->sym_list;
    prev = 0;
    while (sym && sym->kind < kind) {
        prev = sym;
        sym = sym->next;
    }
    if (prev == 0) {
        g_cur_sym->next = g_cur_bucket->sym_list;
        g_cur_bucket->sym_list = g_cur_sym;
        g_cur_sym->back.bucket = g_cur_bucket;
        g_cur_sym->is_head = 1;
        if (g_cur_sym->next) {
            g_cur_sym->next->back.prev = g_cur_sym;
            g_cur_sym->next->is_head = 0;
        }
    } else if (prev == g_cur_bucket->sym_list &&
               g_cur_bucket->sym_list->kind >= kind) {
        // The original tests this case, but the loop only assigns prev
        // for a symbol with a smaller kind.
        g_cur_sym->next = g_cur_bucket->sym_list;
        g_cur_bucket->sym_list = g_cur_sym;
        g_cur_sym->back.bucket = g_cur_bucket;
        if (g_cur_sym->next) {
            g_cur_sym->next->back.prev = g_cur_sym;
            g_cur_sym->next->is_head = 0;
        } else {
            g_cur_sym->is_head = 1;
        }
    } else {
        g_cur_sym->next = prev->next;
        g_cur_sym->back.prev = prev;
        prev->next = g_cur_sym;
        if (g_cur_sym->next) {
            g_cur_sym->next->back.prev = g_cur_sym;
        }
    }
    return g_cur_sym;
}

void SHC_CDECL unlink_macro_sym(shcprep_symbol *macro)
{
    shcprep_symbol_bucket *owner;

    if (macro->next == 0) {
        unlink_sym_bucket(macro->back.bucket);
    } else {
        owner = macro->back.bucket;
        owner->sym_list = macro->next;
        macro->next->back.bucket = owner;
        macro->next->is_head = 1;
    }
    macro->next = g_macro_free_list;
    g_macro_free_list = macro;
}
