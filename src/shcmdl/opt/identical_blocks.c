// Identical blocks: the pairs tail merging records, and the search for them
// among predecessors.
#include "shcmdl_driver.h"

#if SHC_VC4 && SHC_RELEASE == 5103
// VC4.1 builds R03's record_identical_blocks and match_predecessor_lists only
// with these names declared first, and the four typedefs in
// match_predecessor_lists: without both, 18 of the second's 499 bytes
// differ.
typedef void r03_tail_sig(bblock *b1, bblock *b2, int gap1, int gap2, int gap3,
                          il_node *n1, il_node *n2);
#endif

void SHC_CDECL record_identical_blocks(const bblock *id_b1, const bblock *id_b2)
{
    ident_block_rec *rec;
    ident_block_rec *cur;
    ident_block_rec *prev;
    int h;

    rec = (ident_block_rec *)pool_alloc(sizeof(ident_block_rec));
    if (rec == 0) {
        free_merge_tables_and_abort();
    }
    h = g_merge_pair_count & (MERGE_BUCKETS - 1);
    rec->block_a = id_b1;
    rec->block_b = id_b2;
    rec->pair_id = g_merge_pair_count;
    prev = g_identical_block_buckets[h];
    if (prev != 0) {
        if (prev->block_a->number == id_b1->number) {
            rec->same_next = prev;
            rec->hash_next = g_identical_block_buckets[h]->hash_next;
            g_identical_block_buckets[h]->hash_next = 0;
            g_identical_block_buckets[h] = rec;
        } else {
            // VC6 builds R04's to R13's originals only with the head read
            // again: from cur = prev, 164 of 217 bytes differ.
            cur = prev = g_identical_block_buckets[h];
            while (cur != 0) {
                if (cur->block_a->number == id_b1->number) {
                    rec->same_next = cur;
                    rec->hash_next = cur->hash_next;
                    prev->hash_next = rec;
                    cur->hash_next = 0;
                    break;
                }
                prev = cur;
                cur = cur->hash_next;
            }
            if (cur == 0) {
                rec->hash_next = g_identical_block_buckets[h];
                g_identical_block_buckets[h] = rec;
            }
        }
    } else {
        rec->hash_next = prev;
        g_identical_block_buckets[h] = rec;
    }
}

int SHC_CDECL match_predecessor_lists(block_list *p1, block_list *p2,
                                      bblock *s1, bblock *s2)
{
    // Every arm in this function computes the same result, and differs only
    // for its compiler. VC4.1 orders the comparisons in the successor tests
    // and around the recursive calls by these locals' order.
#if SHC_RELEASE == 5028
    bblock *b1;
    bblock *b2;
    block_list *n1;
    block_list *sc1;
    block_list *sc2;
    int c1;
    int c2;
    bblock *mp;
    block_list *pred;
    il_node *ls2;
    bblock *m;
    il_node *ls1;
    int res;
    bblock *other;
    block_list *n2;
#elif SHC_RELEASE == 5101
    bblock *b1;
    bblock *b2;
    block_list *n1;
    block_list *n2;
    int res;
    block_list *sc1;
    block_list *sc2;
    int c1;
    int c2;
    bblock *mp;
    block_list *pred;
    bblock *m;
    bblock *other;
    il_node *ls1;
    il_node *ls2;
#else
    bblock *b1;
    bblock *b2;
    int res;
    block_list *sc1;
    block_list *sc2;
#if SHC_RELEASE >= 5103
    int c2;
    int c1;
#else
    int c1;
    int c2;
#endif
    bblock *mp;
#if SHC_RELEASE == 5031 || SHC_RELEASE == 5032
    block_list *pred;
#endif
#if SHC_VC4 && SHC_RELEASE == 5103
    // With these four names, VC4.1 compares R03's s2 with other as CMP ESI,
    // EBP.
    typedef int r03_other_1, r03_other_2, r03_other_3, r03_other_4;
#endif
    bblock *other;
    bblock *m;
    il_node *ls1;
    il_node *ls2;
    block_list *n1;
    block_list *n2;
#if SHC_VC6
    int distance;
#endif
#endif

    b1 = p1->block;
    b2 = p2->block;
    // VC6 builds R04's to R13's originals only with s1->number read through a
    // volatile pointer, which makes it subtract before it loads s1->number:
    // from a plain read, 45 of 518 bytes differ.
#if SHC_VC6
    distance = b1->number - b2->number;
    if (distance != ((const volatile bblock *)s1)->number - s2->number) {
#elif SHC_RELEASE == 5028 || SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101
    if ((int)(b1->number - b2->number) + s2->number != s1->number) {
#else
    if ((int)(b2->number - b1->number) + s1->number != s2->number) {
#endif
        return MATCH_NONE;
    }
#if SHC_VC6
    if (b1 == b2) {
#else
    if (b2 == b1) {
#endif
        return MATCH_WHOLE;
    }
    if ((b1->flag & BB_TAIL_MATCH) != 0 || (b2->flag & BB_TAIL_MATCH) != 0) {
        if ((b1->flag & BB_TAIL_MATCH) != 0 &&
            (b2->flag & BB_TAIL_MATCH) != 0) {
            return MATCH_WHOLE;
        }
        return MATCH_NONE;
    }
    res = compare_blocks(b1, b2);
    if (res != MATCH_NONE) {
        sc1 = b1->suclst;
        c1 = 0;
        while (sc1 != 0) {
            sc1 = sc1->next;
            c1++;
        }
        sc2 = b2->suclst;
        c2 = 0;
        while (sc2 != 0) {
            sc2 = sc2->next;
            c2++;
        }
        if (c1 != c2 || c1 >= 3) {
            res = MATCH_NONE;
        } else {
            for (sc1 = b1->suclst; sc1 != 0; sc1 = sc1->next) {
                if (s1 != sc1->block) {
                    for (sc2 = b2->suclst; sc2 != 0; sc2 = sc2->next) {
                        other = sc2->block;
                        if (s2 != other) {
                            for (m = sc1->block->merge_next; m != 0;
                                 m = m->merge_next) {
                                if (m == other) {
                                    break;
                                }
                            }
                            if (m == 0 && sc1->block->number != other->number) {
                                m = b1->merge_next;
                                mp = b1;
                                while (m != 0) {
                                    if (m == b2) {
                                        mp->merge_next = m->merge_next;
                                        break;
                                    }
                                    mp = m;
                                    m = m->merge_next;
                                }
                                b1->flag &= ~BB_TAIL_MATCH;
                                b2->flag &= ~BB_TAIL_MATCH;
                                res = MATCH_NONE;
                            }
                        }
                    }
                }
            }
        }
    }
    if (res == MATCH_WHOLE) {
        record_identical_blocks(b1, b2);
    } else if (res == MATCH_TAIL) {
        ls1 = last_statement_of_list(b1->ilnode);
        ls2 = last_statement_of_list(b2->ilnode);
        match_statement_tails(ls1, ls2, b1, b2);
    }
#if SHC_RELEASE == 5028 || SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101
    if (res == MATCH_WHOLE && (n2 = b1->prelst) != 0 &&
        (pred = b2->prelst) != 0 && pred->block != n2->block) {
        match_predecessor_lists(n2, pred, b1, b2);
    }
#else
    if (res == MATCH_WHOLE && (n2 = b1->prelst) != 0 &&
        (n1 = b2->prelst) != 0 &&
#if SHC_VC6
        n2->block != n1->block) {
#else
        n1->block != n2->block) {
#endif
        match_predecessor_lists(n2, n1, b1, b2);
    }
#endif
    n1 = p1->next;
#if SHC_RELEASE >= 5101
    sc2 = p2->next;
    while (n1 != 0 && sc2 != 0) {
        if (n1->block != sc2->block) {
            match_predecessor_lists(n1, sc2, s1, s2);
        }
        n1 = n1->next;
        sc2 = sc2->next;
    }
#else
    n2 = p2->next;
    while (n1 != 0 && n2 != 0) {
        if (n1->block != n2->block) {
            match_predecessor_lists(n1, n2, s1, s2);
        }
        n1 = n1->next;
        n2 = n2->next;
    }
#endif
    return res;
}
