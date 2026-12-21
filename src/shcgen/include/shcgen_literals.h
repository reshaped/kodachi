// Literal pools with optimization off. literal_place.c places them before
// branch relaxation, and keeps a table each for the segment's word, long and
// frame-offset literals. literal_table.c has the tables, and what a literal's
// labels say of its size and GBR base.
//
// The segment is the run of records since the last pool. A transfer is RTS,
// RTE, BRA, JUMP, JMP, EXIT or RETURN.
#ifndef SHCGEN_LITERALS_H
#define SHCGEN_LITERALS_H

#include "shcgen_state.h"

typedef struct shcgen_literal_entry shcgen_literal_entry;
typedef struct shcgen_literal_table shcgen_literal_table;
#define SHCGEN_LITERAL_BUCKETS 127

// A literal: a value plus its label list. An entry is on two lists.
// next_all keeps insertion order, which clearing walks, and hash_next
// links its bucket, which lookup walks. reference_count is 1 once the
// entry is added, and a lookup leaves it as it is.
struct shcgen_literal_entry {
    struct shcgen_literal_entry *next_all;
    struct shcgen_literal_entry *hash_next;
    int value;
    SHCGEN_R03_FIELD(unsigned short reference_count;
                     unsigned char unused_0e[6];)
    shcgen_label_ref *labels;
};

// The next_all list from head to tail, and its length in count. An
// entry's bucket is its value plus every label number, mod
// SHCGEN_LITERAL_BUCKETS. A zeroed table is empty.
struct shcgen_literal_table {
    struct shcgen_literal_entry *head;
    struct shcgen_literal_entry *tail;
    int count;
    struct shcgen_literal_entry *buckets[SHCGEN_LITERAL_BUCKETS];
};

// Count rec's code and new literals into the segment. Return the bytes to
// reserve for a pool at rec, a halfword of alignment included, or 0 for none.
//
// A transfer ends the segment with a pool of the segment's literals and its
// own, and always writes a .lit byte to lit_out. A record that would carry the
// segment out of reach splits it: the split's pool takes the segment before
// that record. An ASM of unknown size ends the segment too. A split or such an
// ASM writes no byte for an empty pool. A CASEJMP reserves 1024 bytes and a
// halfword, more than any reach, and writes none.
//
// A failed write reports SHCGEN_MSG_WRITE_FAILED, and a PIC literal that the
// tables already hold SHCGEN_MSG_SHARED_PIC_LITERAL. Either ends the run. From
// R04 on the result is unsigned, and emit_psd_record narrows it to a short.
#if SHC_RELEASE < 5104
short SHC_CDECL decide_literal_pool_placement(shcgen_psd *rec,
                                              shcgen_file *lit_out);
#else
unsigned int
    SHC_CDECL decide_literal_pool_placement(shcgen_psd *rec,
                                            shcgen_file *lit_out);
#endif

// Write the .lit byte about the last pool to fp: 1, which keeps that pool
// where it is. A failed write reports SHCGEN_MSG_WRITE_FAILED, which ends
// the run.
void SHC_CDECL write_final_literal_pool_flag(shcgen_file *fp);

// Return 1 if labels' first pair names one symbol, with lab1 0, whose address
// label_uses_abs16 says is 16-bit, so that a word can hold it. Return 0
// otherwise. disp goes unused.
int SHC_CDECL is_word_symbol_literal(int disp,
                                     const shcgen_label_ref *labels);

// Add value and a copy of labels to table as a new entry, which the table owns
// until it is cleared. An equal entry isn't looked for, so adding a literal
// twice makes two. The mode that R03 adds is always 0, and goes unused.
#if SHC_RELEASE < 5103
void SHC_CDECL add_pool_literal(shcgen_literal_table *table,
                                int value,
                                shcgen_label_ref *labels);
#else
void SHC_CDECL add_pool_literal(shcgen_literal_table *table,
                                int value,
                                shcgen_label_ref *labels,
                                int mode);
#endif

// Return 1 if entry holds value and the same labels as labels, each as often,
// whatever their order and pairing. Return 0 if not. The original marks the
// labels it has matched in a buffer for ten pairs, and a longer list overruns
// it. The native build takes a longer list as no match.
int SHC_CDECL pool_literal_matches(shcgen_literal_entry *entry,
                                   int value,
                                   shcgen_label_ref *labels);

// Return the GBR base of the symbol in a displacement from $G0, which is a
// single pair with SHC_LABEL_GBR_BASE in lab1: SHCGEN_ATTR_GBR_BASE,
// SHCGEN_ATTR_GBR_BASE1 or 0, as get_symbol_gbr_bits gives it. Any other list
// returns 0.
int SHC_CDECL get_displacement_gbr_bits(const shcgen_label_ref *labels);

// Free every entry and its labels, and leave table empty. A count of entries
// that disagrees with table->count reports SHCGEN_MSG_BAD_LITERAL_COUNT, which
// ends the run.
void SHC_CDECL clear_pool_literal_table(shcgen_literal_table *table);

// Return 1 if an entry of table matches value and labels, as
// pool_literal_matches says. Return 0 if none does. The mode that R03 adds is
// always 0, and goes unused.
#if SHC_RELEASE < 5103
int SHC_CDECL find_pool_literal(shcgen_literal_table *table,
                                int value,
                                shcgen_label_ref *labels);
#else
int SHC_CDECL find_pool_literal(shcgen_literal_table *table,
                                int value,
                                shcgen_label_ref *labels,
                                int mode);
#endif

#endif // SHCGEN_LITERALS_H
