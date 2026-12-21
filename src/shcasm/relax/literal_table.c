// The tables that collect a pool's literals, and the two tests of a label sum
// that decide a literal's size.

#include "shcasm_iop.h"
#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_platform.h"
#include "shcasm_state.h"

// Set bucket to the one that holds the literal val plus labels' terms.
#define FIND_BUCKET(bucket, val, labels, hash, term)                           \
    do {                                                                       \
        (hash) = (unsigned int)(val);                                          \
        for ((term) = (labels); (term) != 0; (term) = (term)->next) {          \
            (hash) += (unsigned int)((term)->sym1 + (term)->sym2);             \
        }                                                                      \
        (bucket) = (hash) % SHCASM_LITERAL_BUCKETS;                            \
    } while (0)

// Note a new literal's first use, and each use after it, for the .iop file.
#if SHC_RELEASE >= 5104
#define SET_IOP_FLAGS(literal, mode)                                           \
    do {                                                                       \
        if (g_request->iop_enabled && ((mode) & SHCASM_LITERAL_FRAME)) {       \
            (literal)->iop_flags = (unsigned char)(mode);                      \
        } else {                                                               \
            (literal)->iop_flags = 0;                                          \
        }                                                                      \
    } while (0)
#define NOTE_FIRST_USE(literal, mode)                                          \
    do {                                                                       \
        (literal)->reference_count = 1;                                        \
        (literal)->literal_no = g_iop_literal_no = ++g_iop_last_literal_no;    \
        SET_IOP_FLAGS(literal, mode);                                          \
    } while (0)
#define NOTE_USE(literal, mode)                                                \
    do {                                                                       \
        (literal)->reference_count++;                                          \
        SET_IOP_FLAGS(literal, mode);                                          \
        g_iop_literal_no = (literal)->literal_no;                              \
    } while (0)
#elif SHC_RELEASE == 5103
#define NOTE_FIRST_USE(literal, mode)                                          \
    ((void)(mode), (literal)->reference_count = 1)
#define NOTE_USE(literal, mode) ((void)(mode))
#else
#define NOTE_FIRST_USE(literal, mode) ((void)0)
#define NOTE_USE(literal, mode) ((void)0)
#endif

int SHC_CDECL
find_pool_literal(shcasm_literal_table *tbl, int val,
                  shcasm_label_ref *labels SHCASM_LITERAL_MODE(int mode))
{
    int found;
    unsigned int hash;
    shcasm_pool_literal *listed;
    unsigned int bucket;
    shcasm_label_ref *label_term;

    found = 0;
    FIND_BUCKET(bucket, val, labels, hash, label_term);
    for (listed = tbl->buckets[bucket]; listed != 0;
         listed = listed->hash_next) {
        found = pool_literal_matches(listed, val, labels);
        if (found == 1) {
            NOTE_USE(listed, mode);
            break;
        }
    }
    return found;
}

// Each node of labels takes two slots, for sym1 and sym2.
#define MATCH_SLOTS 20

int SHC_CDECL pool_literal_matches(shcasm_pool_literal *entry, int val,
                                   shcasm_label_ref *labels)
{
    int found_count;
    char used_slots[MATCH_SLOTS];
    int same;
    int input_count;
    shcasm_label_ref *own_label;
    shcasm_label_ref *wanted_label_ref;
    int used_slot_index;
    int term_seen;

    same = 0;
    if (val == entry->value) {
        term_seen = 1;
        for (used_slot_index = 0; used_slot_index < MATCH_SLOTS;
             used_slot_index++) {
            used_slots[used_slot_index] = 0;
        }
        found_count = 0;
        for (own_label = entry->labels; own_label != 0 && term_seen == 1;
             own_label = own_label->next) {
            term_seen = 0;
            used_slot_index = 0;
            for (wanted_label_ref = labels; wanted_label_ref != 0;
                 wanted_label_ref = wanted_label_ref->next) {
                if ((used_slots[used_slot_index++] == 0 &&
                     own_label->sym1 == wanted_label_ref->sym1) ||
                    (used_slots[used_slot_index++] == 0 &&
                     own_label->sym1 == wanted_label_ref->sym2)) {
                    used_slots[used_slot_index - 1] = 1;
                    term_seen = 1;
                    break;
                }
            }
            if (term_seen == 1) {
                found_count++;
                if (own_label->sym2 != 0) {
                    term_seen = 0;
                    used_slot_index = 0;
                    for (wanted_label_ref = labels; wanted_label_ref != 0;
                         wanted_label_ref = wanted_label_ref->next) {
                        if ((used_slots[used_slot_index++] == 0 &&
                             own_label->sym2 == wanted_label_ref->sym1) ||
                            (used_slots[used_slot_index++] == 0 &&
                             own_label->sym2 == wanted_label_ref->sym2)) {
                            used_slots[used_slot_index - 1] = 1;
                            term_seen = 1;
                            break;
                        }
                    }
                    if (term_seen == 1) {
                        found_count++;
                    }
                }
            }
        }
        if (term_seen == 1) {
            input_count = 0;
            for (own_label = labels; own_label != 0;
                 own_label = own_label->next) {
                input_count++;
                if (own_label->sym2 != 0) {
                    input_count++;
                }
            }
            if (found_count == input_count) {
                same = 1;
            }
        }
    }
    return same;
}

void SHC_CDECL
add_pool_literal(shcasm_literal_table *tbl, int val,
                 shcasm_label_ref *labels SHCASM_LITERAL_MODE(int mode))
{
    shcasm_label_ref *node;
    shcasm_label_ref *term_copy;
    shcasm_pool_literal *new_entry;
    unsigned int chain_index;
    unsigned int hash;
    shcasm_pool_literal *tail_entry;

    FIND_BUCKET(chain_index, val, labels, hash, node);
    new_entry = (shcasm_pool_literal *)pool_alloc(sizeof(shcasm_pool_literal));
    new_entry->value = val;
    NOTE_FIRST_USE(new_entry, mode);
    if (labels != 0) {
        term_copy = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
        term_copy->sym1 = labels->sym1;
        term_copy->sym2 = labels->sym2;
        new_entry->labels = term_copy;
        for (node = labels->next; node != 0; node = node->next) {
            term_copy->next =
                (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
            term_copy->next->sym1 = node->sym1;
            term_copy->next->sym2 = node->sym2;
            term_copy = term_copy->next;
        }
    }
    tail_entry = tbl->buckets[chain_index];
    if (tail_entry != 0) {
        for (; tail_entry->hash_next != 0; tail_entry = tail_entry->hash_next) {
        }
        tail_entry->hash_next = new_entry;
    } else {
        tbl->buckets[chain_index] = new_entry;
    }
    if (tbl->head == 0) {
        tbl->head = new_entry;
        tbl->tail = new_entry;
    } else {
        tbl->tail->next = new_entry;
        tbl->tail = new_entry;
    }
    tbl->count++;
}

void SHC_CDECL clear_pool_literal_table(shcasm_literal_table *tbl)
{
    shcasm_label_ref *node;
    shcasm_pool_literal *item;
    shcasm_pool_literal *following_entry;
    shcasm_label_ref *next_label_ref;
    int num_freed;
    int index;

    num_freed = 0;
    for (item = tbl->head; item != 0; item = following_entry) {
        following_entry = item->next;
        for (node = item->labels; node != 0; node = next_label_ref) {
            next_label_ref = node->next;
            pool_free(node, sizeof(shcasm_label_ref));
        }
        pool_free(item, sizeof(shcasm_pool_literal));
        num_freed++;
    }
    for (index = 0; index < SHCASM_LITERAL_BUCKETS; index++) {
        tbl->buckets[index] = 0;
    }
    if (num_freed != tbl->count) {
        report_message_at_source_line(0, 0, SHCASM_MSG_LITERAL_COUNT, 0, 0);
    }
    tbl->head = 0;
    tbl->tail = 0;
    tbl->count = 0;
}

void SHC_CDECL write_pool_keep_flag(shc_file *fp)
{
    char keep;

    keep = 1;
    SHCASM_WRITE_BYTES(fp, &keep, 1);
}

int SHC_CDECL is_word_symbol_literal(int val, shcasm_label_ref *labels)
{
    int is_word;

    (void)val;
    is_word = 0;
    if (labels != 0 && labels->sym2 == 0 &&
        symbol_address_is_abs16(labels->sym1)) {
        is_word = 1;
    }
    return is_word;
}

int SHC_CDECL get_gbr_symbol_attribute_bits(shcasm_label_ref *labels)
{
    int attributes;

    attributes = 0;
    if (labels != 0 && labels->sym2 == SHC_LABEL_GBR_BASE &&
        labels->next == 0) {
        attributes = get_symbol_attribute_bits(labels->sym1);
    }
    return attributes;
}
