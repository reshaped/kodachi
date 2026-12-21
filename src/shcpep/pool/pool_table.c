// The literal table's entries, the final pool flag, and the tests of a
// literal's symbol.
#include "shcpep_alloc.h"
#include "shcpep_io.h"
#include "shcpep_literals.h"
#include "shcpep_records.h"

#define MSG_POOL_COUNT_MISMATCH 4850

// Reordering terms leaves the bucket unchanged. The sum wraps at 32
// bits before the reduction.
#define LITERAL_BUCKET(bucket, p, value, labels)                               \
    do {                                                                       \
        (bucket) = (unsigned int)(value);                                      \
        for ((p) = (labels); (p) != 0; (p) = (p)->next) {                      \
            (bucket) += (unsigned int)((p)->lab0 + (p)->lab1);                 \
        }                                                                      \
        (bucket) %= SHCPEP_LITERAL_BUCKETS;                                    \
    } while (0)

#if SHC_RELEASE >= 5103
int SHC_CDECL find_pool_literal(shcpep_pool_table *table, int value,
                                shcpep_label_ref *labels, int mode)
#else
int SHC_CDECL find_pool_literal(shcpep_pool_table *table, int value,
                                shcpep_label_ref *labels)
#endif
{
    int found;
    unsigned int bucket;
    shcpep_label_ref *term;
    shcpep_pool_entry *entry;

#if SHC_RELEASE >= 5103
    (void)mode;
#endif
    found = 0;
    LITERAL_BUCKET(bucket, term, value, labels);
    for (entry = table->buckets[bucket]; entry != 0; entry = entry->hash_next) {
        found = pool_literal_matches(entry, value, labels);
        if (found == 1) {
            break;
        }
    }
    return found;
}

#if SHC_RELEASE >= 5103
void SHC_CDECL add_pool_literal(shcpep_pool_table *table, int value,
                                shcpep_label_ref *labels, int mode)
#else
void SHC_CDECL add_pool_literal(shcpep_pool_table *table, int value,
                                shcpep_label_ref *labels)
#endif
{
    unsigned int bucket;
    shcpep_label_ref *term;
    shcpep_label_ref *copy;
    shcpep_pool_entry *entry;
    shcpep_pool_entry *last;

#if SHC_RELEASE >= 5103
    (void)mode;
#endif
    LITERAL_BUCKET(bucket, term, value, labels);
    entry = alloc_zeroed(sizeof(*entry));
    entry->value = value;
#if SHC_RELEASE >= 5103
    // SHCASM counts reuse from R04 on. In SHCPEP the field stays
    // at one and goes unread.
    entry->reference_count = 1;
#endif
    if (labels != 0) {
        copy = alloc_zeroed(sizeof(*copy));
        copy->lab0 = labels->lab0;
        copy->lab1 = labels->lab1;
        entry->labels = copy;
        for (term = labels->next; term != 0; term = term->next) {
            copy->next = alloc_zeroed(sizeof(*copy));
            copy->next->lab0 = term->lab0;
            copy->next->lab1 = term->lab1;
            copy = copy->next;
        }
    }
    last = table->buckets[bucket];
    if (last != 0) {
        for (; last->hash_next != 0; last = last->hash_next) {
        }
        last->hash_next = entry;
    } else {
        table->buckets[bucket] = entry;
    }
    if (table->head == 0) {
        table->head = entry;
        table->tail = entry;
    } else {
        table->tail->next_all = entry;
        table->tail = entry;
    }
    ++table->count;
}

void SHC_CDECL clear_pool_literal_table(shcpep_pool_table *table)
{
    int freed;
    int bucket;
    shcpep_pool_entry *entry;
    shcpep_pool_entry *next_entry;
    shcpep_label_ref *term;
    shcpep_label_ref *next_term;

    freed = 0;
    for (entry = table->head; entry != 0; entry = next_entry) {
        next_entry = entry->next_all;
        term = entry->labels;
        while (term != 0) {
            next_term = term->next;
            pool_free(term, sizeof(*term));
            term = next_term;
        }
        pool_free(entry, sizeof(*entry));
        ++freed;
    }
    for (bucket = 0; bucket < SHCPEP_LITERAL_BUCKETS; ++bucket) {
        table->buckets[bucket] = 0;
    }
    if (freed != table->count) {
        report_compiler_message(0, 0, MSG_POOL_COUNT_MISMATCH, 0, 0);
    }
    table->head = 0;
    table->tail = 0;
    table->count = 0;
}

void SHC_CDECL write_final_literal_pool_flag(shc_file *fp)
{
    unsigned char keep;

    keep = 1;
    if (write_file_bytes(fp, &keep, sizeof(keep)) == -1) {
        report_compiler_message(0, 0, SHC_MSG_WRITE_FAILED, 0, 0);
    }
}

int SHC_CDECL is_word_symbol_literal(int value, shcpep_label_ref *labels)
{
    int word;

    (void)value;
    word = 0;
    if (labels != 0 && labels->lab1 == 0) {
        if (label_uses_abs16(labels->lab0) != 0) {
            word = 1;
        }
    }
    return word;
}

int SHC_CDECL get_marked_symbol_kind(shcpep_label_ref *labels)
{
    int kind;

    kind = 0;
    if (labels != 0 && labels->lab1 == SHC_LABEL_GBR_BASE &&
        labels->next == 0) {
        kind = get_symbol_gbr_bits(labels->lab0);
    }
    return kind;
}
