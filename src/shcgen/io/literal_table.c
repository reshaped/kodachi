// The tables of the segment's literals, which literal_place.c keeps, and what
// a literal's labels say of its size and GBR base.
#include "shcgen_crt.h"
#include "shcgen_literals.h"
#include "shcgen_memory.h"
#include "shcgen_request.h"
#include "shcgen_sym_io.h"

#if SHC_RELEASE < 5103
int SHC_CDECL find_pool_literal(shcgen_literal_table *table, int value,
                                shcgen_label_ref *labels)
#else
int SHC_CDECL find_pool_literal(shcgen_literal_table *table, int value,
                                shcgen_label_ref *labels, int mode)
#endif
{
    shcgen_literal_entry *entry;
    unsigned int hash;
    int found;
    shcgen_label_ref *ref;

#if SHC_RELEASE >= 5103
    (void)mode;
#endif
    found = 0;
    hash = value;
    for (ref = labels; ref != 0; ref = ref->next) {
        hash += ref->lab0 + ref->lab1;
    }
    entry = table->buckets[hash % SHCGEN_LITERAL_BUCKETS];
    while (entry != 0 &&
           (found = pool_literal_matches(entry, value, labels)) != 1) {
        entry = entry->hash_next;
    }
    return found;
}

// Slots for the two labels of each of ten nodes.
#define POOL_LABEL_SLOTS 20

int SHC_CDECL pool_literal_matches(shcgen_literal_entry *entry, int value,
                                   shcgen_label_ref *labels)
{
    int equal;
    int matched_labels;
    int matched;
    signed char slot_used[POOL_LABEL_SLOTS];
    shcgen_label_ref *entry_ref;
    shcgen_label_ref *ref;
    int slot;
    short second;

    equal = 0;
    if (value == entry->value) {
#if !defined(_MSC_VER)
        // The original runs past slot_used for more than ten nodes. The
        // native build finds no match for them instead.
        slot = 0;
        for (ref = labels; ref != 0; ref = ref->next) {
            if (slot == POOL_LABEL_SLOTS) {
                return 0;
            }
            slot += 2;
        }
#endif
        matched = 1;
        memset(slot_used, 0, sizeof(slot_used));
        matched_labels = 0;
        for (entry_ref = entry->labels; entry_ref != 0 && matched == 1;
             entry_ref = entry_ref->next) {
            matched = 0;
            slot = 0;
            for (ref = labels; ref != 0; ref = ref->next) {
                if ((slot_used[slot++] == 0 && entry_ref->lab0 == ref->lab0) ||
                    (slot_used[slot++] == 0 && entry_ref->lab0 == ref->lab1)) {
                    slot_used[slot - 1] = 1;
                    matched = 1;
                    break;
                }
            }
            if (matched == 1) {
                matched_labels++;
                second = entry_ref->lab1;
                if (second != 0) {
                    matched = 0;
                    slot = 0;
                    for (ref = labels; ref != 0; ref = ref->next) {
                        if ((slot_used[slot++] == 0 && second == ref->lab0) ||
                            (slot_used[slot++] == 0 && second == ref->lab1)) {
                            slot_used[slot - 1] = 1;
                            matched = 1;
                            break;
                        }
                    }
                    if (matched == 1) {
                        matched_labels++;
                    }
                }
            }
        }
        if (matched == 1) {
            // Each label of entry has matched a slot of its own. labels can
            // still hold more, so matched_labels must equal labels' count of
            // lab0s and nonzero lab1s.
            slot = 0;
            for (ref = labels; ref != 0; ref = ref->next) {
                slot++;
                if (ref->lab1 != 0) {
                    slot++;
                }
            }
            if (matched_labels == slot) {
                equal = 1;
            }
        }
    }
    return equal;
}

#if SHC_RELEASE < 5103
void SHC_CDECL add_pool_literal(shcgen_literal_table *table, int value,
                                shcgen_label_ref *labels)
#else
void SHC_CDECL add_pool_literal(shcgen_literal_table *table, int value,
                                shcgen_label_ref *labels, int mode)
#endif
{
    unsigned int hash;
    shcgen_label_ref *ref;
    shcgen_label_ref *copy;
    shcgen_literal_entry *entry;
    shcgen_literal_entry *bucket_tail;

#if SHC_RELEASE >= 5103
    (void)mode;
#endif
    // The bucket is value plus every lab0 and lab1, summed unsigned mod
    // SHCGEN_LITERAL_BUCKETS, as find_pool_literal hashes.
    // SHC_LABEL_GBR_BASE adds -32768. Labels in another order or pairing
    // land in the same bucket, where pool_literal_matches compares them.
    hash = value;
    for (ref = labels; ref != 0; ref = ref->next) {
        hash += ref->lab0 + ref->lab1;
    }
    hash %= SHCGEN_LITERAL_BUCKETS;
    entry = alloc_zeroed(sizeof *entry);
    entry->value = value;
#if SHC_RELEASE >= 5103
    // Nothing in SHCGEN reads reference_count.
    entry->reference_count = 1;
#endif
    // The entry owns a copy of labels until clear_pool_literal_table frees it.
    // A caller may free labels at once.
    if (labels != 0) {
        copy = alloc_zeroed(sizeof *copy);
        copy->lab0 = labels->lab0;
        copy->lab1 = labels->lab1;
        entry->labels = copy;
        for (ref = labels->next; ref != 0; ref = ref->next) {
            copy->next = alloc_zeroed(sizeof *copy);
            copy->next->lab0 = ref->lab0;
            copy->next->lab1 = ref->lab1;
            copy = copy->next;
        }
    }
    bucket_tail = table->buckets[hash];
    // VC4.1 builds the originals only from a for with an empty body here.
    // With a while loop, 25 of R26's 216 bytes differ.
    if (bucket_tail != 0) {
        for (; bucket_tail->hash_next != 0;
             bucket_tail = bucket_tail->hash_next) {
        }
        bucket_tail->hash_next = entry;
    } else {
        table->buckets[hash] = entry;
    }
    if (table->head == 0) {
        table->head = entry;
    } else {
        table->tail->next_all = entry;
    }
    table->tail = entry;
    table->count++;
}

void SHC_CDECL clear_pool_literal_table(shcgen_literal_table *table)
{
    int freed_count;
    shcgen_literal_entry *entry;
    shcgen_literal_entry *next_entry;
    shcgen_label_ref *ref;
    shcgen_label_ref *next_ref;
    int i;

    freed_count = 0;
    for (entry = table->head; entry != 0; entry = next_entry) {
        next_entry = entry->next_all;
        ref = entry->labels;
        while (ref != 0) {
            next_ref = ref->next;
            pool_free(ref, sizeof *ref);
            ref = next_ref;
        }
        pool_free(entry, sizeof *entry);
        freed_count++;
    }
    for (i = 0; i < SHCGEN_LITERAL_BUCKETS; i++) {
        table->buckets[i] = 0;
    }
    if (freed_count != table->count) {
        report_compiler_message(0, 0, SHCGEN_MSG_BAD_LITERAL_COUNT, 0, 0);
    }
    table->head = 0;
    table->tail = 0;
    table->count = 0;
}

int SHC_CDECL is_word_symbol_literal(int disp, const shcgen_label_ref *labels)
{
    int is_word;

    (void)disp;
    is_word = 0;
    if (labels != 0 && labels->lab1 == 0 &&
        label_uses_abs16(labels->lab0) != 0) {
        is_word = 1;
    }
    return is_word;
}

int SHC_CDECL get_displacement_gbr_bits(const shcgen_label_ref *labels)
{
    int gbr_attr;

    gbr_attr = 0;
    if (labels != 0 && labels->lab1 == SHC_LABEL_GBR_BASE &&
        labels->next == 0) {
        gbr_attr = get_symbol_gbr_bits(labels->lab0);
    }
    return gbr_attr;
}
